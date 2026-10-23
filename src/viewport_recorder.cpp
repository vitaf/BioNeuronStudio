// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// viewport_recorder.cpp — потоковая запись в AVI/MJPEG без буферизации в памяти.
// Каждый кадр пишется на диск сразу, в памяти только вектор смещений (4 байта/кадр).
// 1 час при 30 fps = 108K кадров × 4 байта = 432 KB — пренебрежимо.

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include "viewport_recorder.h"
#include <cstring>
#include <cstdlib>
#include <sys/stat.h>
#include <sys/types.h>
#include <cstdio>

ViewportRecorder::~ViewportRecorder() {
    if (recording_) StopRecording();
    // На всякий случай: writer_thread_ должен быть уже завершён в StopRecording
    if (writer_thread_.joinable()) writer_thread_.join();
}

static std::string expand_path(const char* path) {
    if (!path || !path[0]) return "";
    if (path[0] == '~') {
        const char* home = getenv("HOME");
        if (home) return std::string(home) + (path + 1);
    }
    return path;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Управление записью
// ═══════════════════════════════════════════════════════════════════════════════

bool ViewportRecorder::StartRecording(const char* path, int w, int h, float fps, RecordFormat fmt) {
    if (recording_) return false;
    if (w <= 0 || h <= 0 || fps <= 0.0f) return false;
    width_ = w; height_ = h; fps_ = fps;
    format_ = fmt;
    std::string expanded = expand_path(path);
    filepath_ = expanded;

    size_t slash = expanded.rfind('/');
    if (slash != std::string::npos) {
        std::string dir = expanded.substr(0, slash);
        mkdir(dir.c_str(), 0755);
    }

    file_ = fopen(expanded.c_str(), "wb");
    if (!file_) {
        printf("[Recorder] Cannot open: %s\n", expanded.c_str());
        return false;
    }

    frame_offsets_.clear();
    frame_offsets_.reserve(3600 * 30);  // preallocate for ~1 hour
    frames_written_.store(0);
    frames_captured_.store(0);
    movi_data_total_ = 0;
    elapsed_sim_time_ = 0.0f;
    last_capture_time_ = -1.0f;
    recording_ = true;
    paused_ = false;
    writer_stop_ = false;

    WriteHeader();

    // Запускаем фоновый поток кодирования/записи
    writer_thread_ = std::thread(&ViewportRecorder::WriterThreadFunc, this);

    printf("[Recorder] Streaming start: %s, %dx%d, %.0f fps, fmt=%d\n",
           expanded.c_str(), w, h, fps, (int)fmt);
    return true;
}

void ViewportRecorder::Pause() {
    paused_ = true;
}

void ViewportRecorder::Resume() {
    paused_ = false;
}

bool ViewportRecorder::StopRecording() {
    if (!recording_) return false;
    recording_ = false;
    paused_ = false;

    // Останавливаем фоновый поток и ждём завершения очереди
    {
        std::lock_guard<std::mutex> lock(writer_mutex_);
        writer_stop_ = true;
    }
    writer_cv_.notify_all();
    if (writer_thread_.joinable()) writer_thread_.join();

    int fc = frames_written_.load();
    if (fc == 0 || !file_) {
        printf("[Recorder] No frames recorded\n");
        if (file_) { fclose(file_); file_ = nullptr; }
        return false;
    }

    printf("[Recorder] Finalizing %d frames (%u bytes movi data)...\n",
           fc, movi_data_total_);

    FinalizeAndClose();
    printf("[Recorder] Done: %s (%d frames)\n", filepath_.c_str(), fc);
    return true;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Захват кадра — пишет прямо в файл
// ═══════════════════════════════════════════════════════════════════════════════

void ViewportRecorder::CaptureFrame(const uint8_t* rgb_data, int w, int h, float sim_time) {
    if (!recording_ || paused_ || !file_) return;

    // Соблюдаем fps в симуляционном времени
    if (sim_time - last_capture_time_ < 1.0f / fps_ && last_capture_time_ >= 0) return;
    last_capture_time_ = sim_time;
    elapsed_sim_time_ = sim_time;

    // OpenGL glReadPixels даёт bottom-up. Переворачиваем строки.
    int row_size = w * 3;
    size_t frame_rgb = (size_t)w * h * 3;
    flipped_buf_.resize(frame_rgb);
    for (int row = 0; row < h; row++)
        memcpy(flipped_buf_.data() + row * row_size, rgb_data + (h - 1 - row) * row_size, row_size);

    // Копируем перевёрнутый кадр в очередь фонового потока.
    // JPEG-кодирование и запись на диск — в WriterThreadFunc (не блокирует UI).
    {
        std::unique_lock<std::mutex> lock(writer_mutex_);
        // Ждём если очередь переполнена (писатель не успевает)
        if (writer_queue_.size() >= kMaxQueueSize) {
            // Пропускаем кадр — лучше дропнуть чем блокировать UI
            return;
        }
        writer_queue_.push(std::move(flipped_buf_));
        frames_captured_++;
        flipped_buf_.clear();  // будет пересоздан при следующем кадре
    }
    writer_cv_.notify_one();

    // Обновляем счётчик смещений (писатель использует file_ напрямую)
    // WriterThreadFunc сам вызовет fwrite и обновит offsets
}

// ── Ожидание слива очереди (для тестов) ────────────────────────────
void ViewportRecorder::WaitForQueueEmpty() {
    std::unique_lock<std::mutex> lock(writer_mutex_);
    writer_cv_.wait(lock, [this]() {
        return writer_queue_.empty() && frames_written_.load() >= frames_captured_.load();
    });
}

// ── Фоновый поток: JPEG-кодирование + запись на диск ────────────────────
void ViewportRecorder::WriterThreadFunc() {
    std::vector<uint8_t> frame_data;
    int frame_w = width_, frame_h = height_;
    size_t frame_rgb = (size_t)frame_w * frame_h * 3;
    bool is_mjpeg = (format_ == RecordFormat::AVI_MJPEG);

    while (true) {
        std::vector<uint8_t> rgb;
        {
            std::unique_lock<std::mutex> lock(writer_mutex_);
            writer_cv_.wait(lock, [this]() {
                return writer_stop_ || !writer_queue_.empty();
            });
            if (writer_stop_ && writer_queue_.empty()) break;
            rgb = std::move(writer_queue_.front());
            writer_queue_.pop();
        }

        if (rgb.empty()) continue;
        if (rgb.size() != frame_rgb) continue;  // кадр не того размера — дропаем

        // JPEG-кодирование (CPU-тяжёлое — здесь ему место, не в UI-потоке)
        bool is_jpeg = false;
        uint32_t data_size;
        if (is_mjpeg) {
            if (EncodeJPEG(rgb.data(), frame_w, frame_h, frame_data)) {
                is_jpeg = true;
                data_size = (uint32_t)frame_data.size();
            } else {
                data_size = (uint32_t)frame_rgb;
                frame_data.resize(data_size);
                memcpy(frame_data.data(), rgb.data(), data_size);
            }
        } else {
            data_size = (uint32_t)frame_rgb;
            frame_data.resize(data_size);
            memcpy(frame_data.data(), rgb.data(), data_size);
        }

        // Запись на диск (может быть медленным — не блокирует UI)
        uint32_t chunk_size = 8 + data_size;
        if (data_size % 2) chunk_size++;

        // Аккумулируем offsets и пишем под writer_mutex_ для потокобезопасности
        {
            std::lock_guard<std::mutex> lock(writer_mutex_);
            frame_offsets_.push_back(movi_data_total_ + 4);
            movi_data_total_ += chunk_size;

            fwrite(is_jpeg ? "00dc" : "00db", 1, 4, file_);
            fwrite_le32(data_size);
            fwrite(frame_data.data(), 1, data_size, file_);
            if (data_size % 2) fputc(0, file_);

            int fc = ++frames_written_;
            if (fc % 300 == 0) fflush(file_);
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Заголовок AVI (вызывается при StartRecording)
// ═══════════════════════════════════════════════════════════════════════════════

void ViewportRecorder::WriteHeader() {
    bool is_mjpeg = (format_ == RecordFormat::AVI_MJPEG);
    uint32_t frame_rgb_size = width_ * height_ * 3;

    // Хелперы — пишем напрямую без лямбд
    auto tag = [this](const char* s) { fwrite(s, 1, 4, file_); };

    // ── RIFF ───────────────────────────────────────────
    tag("RIFF");
    riff_size_offs_ = ftell(file_);
    this->fwrite_le32(0xFFFFFFFF);  // placeholder — обновим при финализации
    tag("AVI ");

    // ── hdrl LIST ──────────────────────────────────────
    tag("LIST");
    hdrl_content_offs_ = ftell(file_);
    this->fwrite_le32(0xFFFFFFFF);  // placeholder

    // hdrl FOURCC уже учтён в hdrl_content
    // Мы запишем hdrl_tag отдельно от LIST content для простоты финализации
    // На самом деле hdrl content включает "hdrl" FOURCC + подчанки.
    // Давайте запишем ВСЁ содержимое hdrl сразу и запомним начало.

    long hdrl_content_start = ftell(file_);
    tag("hdrl");

    // avih (56 байт данных)
    tag("avih");
    this->fwrite_le32(56);
    uint32_t us_per_frame = (uint32_t)(1000000.0f / fps_);
    uint32_t max_bytes_per_sec = frame_rgb_size * (uint32_t)fps_;
    uint32_t suggested_buf = is_mjpeg ? (frame_rgb_size / 2) : frame_rgb_size;
    this->fwrite_le32(us_per_frame);
    this->fwrite_le32(max_bytes_per_sec);
    this->fwrite_le32(0);  // padding granularity
    this->fwrite_le32(0x10 | 0x100 | 0x800);  // HASINDEX | ISINTERLEAVED | WASCAPTUREFILE
    nframes_offs_ = ftell(file_);
    this->fwrite_le32(0xFFFFFFFF);  // dwTotalFrames — placeholder
    this->fwrite_le32(0);  // dwInitialFrames
    this->fwrite_le32(1);  // dwStreams
    this->fwrite_le32(suggested_buf);
    this->fwrite_le32(width_);                   // dwWidth
    this->fwrite_le32((uint32_t)height_);        // dwHeight
    this->fwrite_le32(0); this->fwrite_le32(0); this->fwrite_le32(0); this->fwrite_le32(0);  // reserved

    // strl LIST
    tag("LIST");
    // strl content size = 4 (strl) + strh(8+56) + strf(8+40)
    this->fwrite_le32(4 + 64 + 48);
    tag("strl");

    // strh (56)
    tag("strh");
    this->fwrite_le32(56);
    tag("vids");
    tag(is_mjpeg ? "MJPG" : "DIB ");
    this->fwrite_le32(0);  // flags
    this->fwrite_le16(0); this->fwrite_le16(0);  // priority, language
    this->fwrite_le32(0);  // initial frames
    this->fwrite_le32(1);  // scale
    this->fwrite_le32((uint32_t)fps_);  // rate
    this->fwrite_le32(0);  // start
    this->fwrite_le32(0xFFFFFFFF);  // length — placeholder (some players use this)
    this->fwrite_le32(0);  // suggested buf size
    this->fwrite_le32(0xFFFFFFFF);  // quality
    this->fwrite_le32(0);  // sample size
    this->fwrite_le16(0); this->fwrite_le16(0);  // rcFrame left, top
    this->fwrite_le16((uint16_t)width_); this->fwrite_le16((uint16_t)height_);  // rcFrame right, bottom

    // strf (BITMAPINFOHEADER = 40)
    tag("strf");
    this->fwrite_le32(40);
    this->fwrite_le32(40);  // biSize
    this->fwrite_le32(width_);
    this->fwrite_le32((int32_t)height_);  // biHeight: POSITIVE = bottom-up.
    // OpenGL glReadPixels даёт bottom-up (строка 0 = низ изображения).
    // Положительный biHeight говорит декодеру: «данные снизу вверх, переверни для показа».
    // Старый код имел отрицательный biHeight → перевёрнутое видео.
    this->fwrite_le16(1);  // planes
    this->fwrite_le16(24);  // bit count
    if (is_mjpeg) {
        tag("MJPG");
        this->fwrite_le32(frame_rgb_size);
    } else {
        this->fwrite_le32(0);  // BI_RGB
        this->fwrite_le32(frame_rgb_size);
    }
    this->fwrite_le32(0); this->fwrite_le32(0);  // XPelsPerMeter, YPelsPerMeter
    this->fwrite_le32(0); this->fwrite_le32(0);  // clrUsed, clrImportant

    // JUNK (совместимость)
    tag("JUNK");
    this->fwrite_le32(4);
    tag("\0\0\0\0");

    // Конец hdrl — запоминаем размер
    long hdrl_content_end = ftell(file_);
    uint32_t hdrl_content_size = (uint32_t)(hdrl_content_end - hdrl_content_start);

    // ── movi LIST ──────────────────────────────────────
    tag("LIST");
    movi_content_offs_ = ftell(file_);
    this->fwrite_le32(0xFFFFFFFF);  // placeholder — обновим при финализации
    tag("movi");

    movi_data_start_ = (uint32_t)ftell(file_);

    // Обновим hdrl_content_size в заголовке
    fseek(file_, hdrl_content_offs_, SEEK_SET);
    this->fwrite_le32(hdrl_content_size);
    fseek(file_, 0, SEEK_END);

    fflush(file_);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Финализация: обновление заголовка + idx1
// ═══════════════════════════════════════════════════════════════════════════════

void ViewportRecorder::FinalizeAndClose() {
    if (!file_) return;

    // Пишем idx1
    int fc = frames_written_.load();
    uint32_t idx1_size = fc * 16;
    fwrite("idx1", 1, 4, file_);
    fwrite_le32(idx1_size);

    for (int i = 0; i < fc; i++) {
        // Каждый кадр — ключевой (AVIIF_KEYFRAME) для MJPEG
        fwrite("00dc", 1, 4, file_);
        fwrite_le32(0x10);  // AVIIF_KEYFRAME
        fwrite_le32(frame_offsets_[i]);
        // Размер чанка: вычислим из разницы смещений
        uint32_t chunk_start = frame_offsets_[i] - 4;  // -4 = без "movi"
        uint32_t chunk_end = (i + 1 < fc)
            ? (frame_offsets_[i + 1] - 4)
            : (movi_data_start_ + movi_data_total_);
        uint32_t chunk_len = chunk_end - chunk_start;
        fwrite_le32(chunk_len);
    }

    uint32_t file_size = (uint32_t)ftell(file_);

    // Обновляем nframes в avih
    fseek(file_, nframes_offs_, SEEK_SET);
    fwrite_le32(fc);

    // Обновляем movi LIST content size
    uint32_t movi_content = 4 + movi_data_total_;  // "movi" + frame chunks
    fseek(file_, movi_content_offs_, SEEK_SET);
    fwrite_le32(movi_content);

    // Обновляем RIFF size (весь файл минус 8 байт RIFF-заголовка)
    fseek(file_, riff_size_offs_, SEEK_SET);
    fwrite_le32(file_size - 8);

    fclose(file_);
    file_ = nullptr;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Вспомогательные: запись в текущую позицию файла
// ═══════════════════════════════════════════════════════════════════════════════

void ViewportRecorder::fwrite_le32(uint32_t v) {
    uint8_t b[4] = {(uint8_t)(v&0xFF),(uint8_t)((v>>8)&0xFF),(uint8_t)((v>>16)&0xFF),(uint8_t)((v>>24)&0xFF)};
    fwrite(b, 1, 4, file_);
}
void ViewportRecorder::fwrite_le16(uint16_t v) {
    uint8_t b[2] = {(uint8_t)(v&0xFF),(uint8_t)((v>>8)&0xFF)};
    fwrite(b, 1, 2, file_);
}

// ── Статические версии (для совместимости, если нужны) ──────────────────────
void ViewportRecorder::WriteU32LE(uint8_t* dst, uint32_t val) {
    dst[0] = val & 0xFF; dst[1] = (val >> 8) & 0xFF;
    dst[2] = (val >> 16) & 0xFF; dst[3] = (val >> 24) & 0xFF;
}
void ViewportRecorder::WriteU16LE(uint8_t* dst, uint16_t val) {
    dst[0] = val & 0xFF; dst[1] = (val >> 8) & 0xFF;
}

// ═══════════════════════════════════════════════════════════════════════════════
// JPEG encoder (stb_image_write)
// ═══════════════════════════════════════════════════════════════════════════════

bool ViewportRecorder::EncodeJPEG(const uint8_t* rgb, int w, int h, std::vector<uint8_t>& out) {
    if (!rgb || w <= 0 || h <= 0) return false;
    out.clear();

    // Validate RGB data: catch NaN/Inf from uninitialized GPU framebuffer (U11 fix)
    size_t n_pixels = (size_t)w * h * 3;
    const uint8_t* p = rgb;
    // Quick sanity: first/last/middle pixel check for zero-page or corrupt data
    if (p[0] == 0 && p[1] == 0 && p[2] == 0) {
        // Check a few more points
        bool all_zero = true;
        for (size_t i = n_pixels / 4; i < n_pixels; i += n_pixels / 8) {
            if (p[i] != 0) { all_zero = false; break; }
        }
        if (all_zero) return false;  // blank frame — skip JPEG encode
    }

    out.reserve((size_t)(w * h / 4));  // preallocate ~25% of raw size for JPEG

    int quality = 85;
    int ok = 0;
    try {
        ok = stbi_write_jpg_to_func([](void* ctx, void* data, int size) {
            if (!ctx || !data || size <= 0) return;
            auto* vec = (std::vector<uint8_t>*)ctx;
            vec->insert(vec->end(), (uint8_t*)data, (uint8_t*)data + size);
        }, &out, w, h, 3, rgb, quality);
    } catch (const std::exception& e) {
        printf("[Recorder] JPEG encode exception: %s\n", e.what());
        return false;
    } catch (...) {
        printf("[Recorder] JPEG encode unknown exception\n");
        return false;
    }

    if (!ok || out.empty()) {
        printf("[Recorder] JPEG encode failed for %dx%d frame\n", w, h);
        return false;
    }
    return true;
}
