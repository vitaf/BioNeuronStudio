// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// viewport_recorder.h — запись 3D-вьюпорта в AVI/MJPEG.
// Потоковая запись: кадры пишутся сразу на диск, не буферизуются в памяти.
// Поддерживает многочасовую запись без роста потребления RAM.

#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <cstdio>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <atomic>

enum class RecordFormat {
    AVI_UNCOMPRESSED = 0,
    AVI_MJPEG        = 1
};

class ViewportRecorder {
public:
    ViewportRecorder() = default;
    ~ViewportRecorder();

    bool StartRecording(const char* path, int w, int h, float fps, RecordFormat fmt);
    void Pause();
    void Resume();
    bool StopRecording();
    void CaptureFrame(const uint8_t* rgb_data, int w, int h, float sim_time);
    void WaitForQueueEmpty();  // блокируется пока все кадры не записаны на диск

    bool IsRecording() const { return recording_; }
    bool IsPaused()    const { return paused_; }
    int  FrameCount()  const { return frames_captured_.load(); }
    float ElapsedSimTime() const { return elapsed_sim_time_; }
    int  Width() const { return width_; }
    int  Height() const { return height_; }
    RecordFormat Format() const { return format_; }

    // Переиспользуемый буфер захвата кадра
    std::vector<uint8_t>& capture_buf() { return capture_buf_; }

private:
    void WriteHeader();
    void FinalizeAndClose();
    bool EncodeJPEG(const uint8_t* rgb, int w, int h, std::vector<uint8_t>& out);
    void WriterThreadFunc();  // фоновый поток: кодирование + запись на диск
    void fwrite_le32(uint32_t v);
    void fwrite_le16(uint16_t v);
    static void WriteU32LE(uint8_t* dst, uint32_t val);
    static void WriteU16LE(uint8_t* dst, uint16_t val);

    FILE*    file_ = nullptr;
    bool     recording_ = false;
    bool     paused_ = false;
    int      width_ = 0, height_ = 0;
    float    fps_ = 30.0f;
    float    elapsed_sim_time_ = 0.0f;
    float    last_capture_time_ = -1.0f;
    std::atomic<int> frames_written_{0};
    std::atomic<int> frames_captured_{0};  // синхронный счётчик (инкремент в CaptureFrame)
    RecordFormat format_ = RecordFormat::AVI_MJPEG;
    std::string filepath_;

    // Смещения в файле для финализации заголовка
    long     riff_size_offs_ = 0;
    long     hdrl_content_offs_ = 0;
    long     nframes_offs_ = 0;
    long     movi_content_offs_ = 0;
    uint32_t movi_data_start_ = 0;
    uint32_t movi_data_total_ = 0;

    // Индекс кадров для idx1
    std::vector<uint32_t> frame_offsets_;
    std::vector<uint8_t> jpeg_work_buf_;

    std::vector<uint8_t> capture_buf_;
    std::vector<uint8_t> flipped_buf_;

    // Фоновый поток записи
    std::thread writer_thread_;
    std::mutex writer_mutex_;
    std::condition_variable writer_cv_;
    std::queue<std::vector<uint8_t>> writer_queue_;
    bool writer_stop_ = false;
    static constexpr size_t kMaxQueueSize = 16;  // ~0.5 сек буфера при 30fps
};
