// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// experiment_manager.cpp — реализация ExperimentManager
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "experiment_manager.h"
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cmath>
#include <climits>
#include <algorithm>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>

// ── Вспомогательные: минимальный JSON-парсер ────────────────────────────────

static bool json_extract_string(const char* json, const char* key,
                                 char* out, size_t out_size) {
    // Ищем "key"
    char search[128];
    snprintf(search, sizeof(search), "\"%s\"", key);
    const char* pos = strstr(json, search);
    if (!pos) return false;
    pos += strlen(search);
    // Пропускаем : и пробелы
    while (*pos && (*pos == ':' || *pos == ' ' || *pos == '\t')) pos++;
    if (*pos != '"') return false;
    pos++;
    size_t n = 0;
    while (*pos && *pos != '"' && n < out_size - 1) {
        if (*pos == '\\' && *(pos+1)) {
            pos++;
            switch (*pos) {
                case 'n':  out[n++] = '\n'; break;
                case 't':  out[n++] = '\t'; break;
                case '\\': out[n++] = '\\'; break;
                case '"':  out[n++] = '"';  break;
                default:   out[n++] = *pos; break;
            }
        } else {
            out[n++] = *pos;
        }
        pos++;
    }
    out[n] = '\0';
    return true;
}

static bool json_extract_int(const char* json, const char* key, int& out) {
    char buf[32];
    if (!json_extract_string(json, key, buf, sizeof(buf))) {
        // Попробуем как число без кавычек
        char search[128];
        snprintf(search, sizeof(search), "\"%s\"", key);
        const char* pos = strstr(json, search);
        if (!pos) return false;
        pos += strlen(search);
        while (*pos && (*pos == ':' || *pos == ' ' || *pos == '\t')) pos++;
        out = (int)strtol(pos, nullptr, 10);
        return true;
    }
    out = (int)strtol(buf, nullptr, 10);
    return true;
}

static bool json_extract_float(const char* json, const char* key, float& out) {
    char buf[32];
    if (!json_extract_string(json, key, buf, sizeof(buf))) {
        char search[128];
        snprintf(search, sizeof(search), "\"%s\"", key);
        const char* pos = strstr(json, search);
        if (!pos) return false;
        pos += strlen(search);
        while (*pos && (*pos == ':' || *pos == ' ' || *pos == '\t')) pos++;
        out = strtof(pos, nullptr);
        return true;
    }
    out = strtof(buf, nullptr);
    return true;
}

static bool json_extract_bool(const char* json, const char* key, bool& out) {
    char search[128];
    snprintf(search, sizeof(search), "\"%s\"", key);
    const char* pos = strstr(json, search);
    if (!pos) return false;
    pos += strlen(search);
    while (*pos && (*pos == ':' || *pos == ' ' || *pos == '\t')) pos++;
    if (strncmp(pos, "true", 4) == 0) { out = true; return true; }
    if (strncmp(pos, "false", 5) == 0) { out = false; return true; }
    return false;
}

static bool json_extract_float3(const char* json, const char* key, float* out) {
    char search[128];
    snprintf(search, sizeof(search), "\"%s\"", key);
    const char* pos = strstr(json, search);
    if (!pos) return false;
    pos += strlen(search);
    while (*pos && (*pos == ':' || *pos == ' ' || *pos == '\t')) pos++;
    if (*pos != '[') return false;
    pos++;
    for (int i = 0; i < 3; i++) {
        while (*pos && (*pos == ' ' || *pos == ',' || *pos == '\t')) pos++;
        out[i] = strtof(pos, const_cast<char**>(&pos));
    }
    return true;
}

static bool json_extract_bool_array(const char* json, const char* key, bool* out, int count) {
    char search[128];
    snprintf(search, sizeof(search), "\"%s\"", key);
    const char* pos = strstr(json, search);
    if (!pos) return false;
    pos += strlen(search);
    while (*pos && (*pos == ':' || *pos == ' ' || *pos == '\t')) pos++;
    if (*pos != '[') return false;
    pos++;
    for (int i = 0; i < count; i++) {
        while (*pos && (*pos == ' ' || *pos == ',' || *pos == '\t')) pos++;
        if (strncmp(pos, "true", 4) == 0) { out[i] = true; pos += 4; }
        else if (strncmp(pos, "false", 5) == 0) { out[i] = false; pos += 5; }
        else break;
    }
    return true;
}

// ── Сериализация строки для JSON ───────────────────────────────────────────
static std::string json_escape(const char* s) {
    std::string out;
    out.reserve(strlen(s) + 8);
    for (const char* p = s; *p; p++) {
        switch (*p) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:   out += *p;     break;
        }
    }
    return out;
}

// ── ExperimentManager ────────────────────────────────────────────────────────

ExperimentManager::ExperimentManager() {}

std::string ExperimentManager::getCurrentTimestamp() {
    time_t now = time(nullptr);
    struct tm tm_buf;
    localtime_r(&now, &tm_buf);
    char buf[32];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02d",
             tm_buf.tm_year + 1900, tm_buf.tm_mon + 1, tm_buf.tm_mday,
             tm_buf.tm_hour, tm_buf.tm_min, tm_buf.tm_sec);
    return std::string(buf);
}

std::string ExperimentManager::getDefaultExperimentsDir() {
    // ~/BioNeuronStudio/experiments/
    const char* home = getenv("HOME");
    if (!home) home = ".";
    std::string dir(home);
    dir += "/BioNeuronStudio/experiments";
    return dir;
}

uint32_t ExperimentManager::computeTotalChannels(
        const std::vector<ExperimentProbeConfig>& probes) const {
    uint32_t total = 0;
    for (const auto& p : probes) total += p.channels;
    return total;
}

// ── Запись ──────────────────────────────────────────────────────────────────

bool ExperimentManager::startRecording(const NetworkModel& model,
                                       const char* name,
                                       const char* description,
                                       const char* cell_type,
                                       int record_interval) {
    if (recording_) return false;

    record_interval_ = (record_interval > 0) ? record_interval : 1;

    active_experiment_.clear();
    active_exp_name_ = name ? name : "";
    active_exp_desc_ = description ? description : "";
    active_exp_cell_type_ = cell_type ? cell_type : "";

    // Захват конфигурации пробов
    active_experiment_.probes.resize(model.probes.size());
    for (size_t i = 0; i < model.probes.size(); i++) {
        const Probe& src = model.probes[i];
        ExperimentProbeConfig& dst = active_experiment_.probes[i];
        dst.type = src.type;
        dst.segment_id = src.segment_id;
        memcpy(dst.label, src.label, sizeof(dst.label));
        dst.record_vm = src.record_vm;
        memcpy(dst.record_ions, src.record_ions, sizeof(dst.record_ions));
        memcpy(dst.color, src.color, sizeof(dst.color));
        dst.cannula_placement = src.cannula_placement;
        dst.channels = (src.record_vm ? 1u : 0u);
        for (int j = 0; j < ION_COUNT; j++)
            if (src.record_ions[j]) dst.channels++;
        // Стимуляция
        dst.stim_enabled = src.stim_enabled;
        dst.stim_amplitude_pA = src.stim_amplitude_pA;
        dst.stim_duration_ms = src.stim_duration_ms;
        dst.stim_delay_ms = src.stim_delay_ms;
        // Инжекция
        dst.inject_enabled = src.inject_enabled;
        dst.inject_is_ion = (src.substance_type == CannulaSubstance::ION);
        dst.inject_substance = src.inject_substance_idx;
        dst.inject_amount = src.inject_amount_mM;
    }

    total_channels_ = computeTotalChannels(active_experiment_.probes);
    frame_stride_ = 1 + total_channels_;  // tick(float) + channels
    event_buffer_.clear();

    active_model_name_ = model.bion_filename;
    // Абсолютный путь для возможности повтора
    {
        char resolved[PATH_MAX];
        if (!model.bion_filename.empty() && realpath(model.bion_filename.c_str(), resolved)) {
            active_bion_path_ = resolved;
        } else {
            active_bion_path_ = model.bion_filename;
        }
    }

    // ── Потоковая запись: открываем файл и пишем заголовок ──────────
    stream_frame_count_ = 0;
    {
        std::string dir = getDefaultExperimentsDir();
        mkdir(dir.c_str(), 0755);  // создаём если нет
        stream_path_ = dir + "/._tmp_stream_" + getCurrentTimestamp() + ".bexp";
    }
    stream_file_ = fopen(stream_path_.c_str(), "wb");
    if (stream_file_) {
        // Заголовок .bexp: magic + version + JSON-header
        uint32_t magic = BEXP_MAGIC;
        uint32_t version = BEXP_VERSION;
        fwrite(&magic, 4, 1, stream_file_);
        fwrite(&version, 4, 1, stream_file_);

        // JSON-заголовок
        ExperimentMeta meta;
        meta.name = active_exp_name_;
        meta.description = active_exp_desc_;
        meta.date = getCurrentTimestamp();
        meta.model_name = active_model_name_;
        meta.bion_file_path = active_bion_path_;
        meta.cell_type = active_exp_cell_type_;
        meta.probe_count = (uint32_t)active_experiment_.probes.size();
        std::string json_str;
        {
            char tmpname[256];
            snprintf(tmpname, sizeof(tmpname), "%s.json_hdr", stream_path_.c_str());
            FILE* jf = fopen(tmpname, "w");
            if (jf) {
                writeJsonHeader(jf, meta, active_experiment_.probes);
                fclose(jf);
                jf = fopen(tmpname, "r");
                if (jf) {
                    fseek(jf, 0, SEEK_END); long sz = ftell(jf); fseek(jf, 0, SEEK_SET);
                    json_str.resize(sz);
                    fread(&json_str[0], 1, sz, jf);
                    fclose(jf);
                }
                unlink(tmpname);
            }
        }
        uint32_t json_len = (uint32_t)json_str.size();
        fwrite(&json_len, 4, 1, stream_file_);
        fwrite(json_str.data(), 1, json_len, stream_file_);

        // placeholder'ы для frame_count, frame_stride, frame_bytes —
        // обновим в stopRecording
        stream_count_offs_ = ftell(stream_file_);
        uint32_t placeholder = 0xFFFFFFFF;
        fwrite(&placeholder, 4, 1, stream_file_);  // frame_count placeholder
        fwrite(&frame_stride_, 4, 1, stream_file_);
        fwrite(&placeholder, 4, 1, stream_file_);  // frame_bytes placeholder
        fflush(stream_file_);
    }

    recording_ = true;
    return true;
}

void ExperimentManager::stopRecording() {
    recording_ = false;
    paused_ = false;

    // ── Финализация потокового файла ──────────────────────────────
    if (stream_file_) {
        // Записываем события
        uint32_t events_count = (uint32_t)event_buffer_.size();
        fwrite(&events_count, 4, 1, stream_file_);
        if (events_count > 0)
            fwrite(event_buffer_.data(), sizeof(ExperimentEvent), events_count, stream_file_);

        // Обновляем заголовок: frame_count и frame_bytes
        uint32_t frame_bytes = stream_frame_count_ * frame_stride_ * sizeof(float);
        long end_pos = ftell(stream_file_);
        fseek(stream_file_, stream_count_offs_, SEEK_SET);
        fwrite(&stream_frame_count_, 4, 1, stream_file_);  // frame_count
        fseek(stream_file_, 4, SEEK_CUR);                   // skip frame_stride (already written)
        fwrite(&frame_bytes, 4, 1, stream_file_);           // frame_bytes
        fseek(stream_file_, end_pos, SEEK_SET);
        fflush(stream_file_);
        fclose(stream_file_);
        stream_file_ = nullptr;
    }

    // Заполняем метаданные для UI/сохранения
    active_experiment_.meta.name = active_exp_name_;
    active_experiment_.meta.description = active_exp_desc_;
    active_experiment_.meta.date = getCurrentTimestamp();
    active_experiment_.meta.model_name = active_model_name_;
    active_experiment_.meta.bion_file_path = active_bion_path_;
    active_experiment_.meta.cell_type = active_exp_cell_type_;
    active_experiment_.meta.probe_count = (uint32_t)active_experiment_.probes.size();
    active_experiment_.meta.tick_count = stream_frame_count_;

    active_experiment_.total_channels = total_channels_;
    active_experiment_.frame_stride = frame_stride_;

    event_buffer_.clear();
    frame_buffer_.clear();
}

void ExperimentManager::pauseRecording() {
    if (recording_) paused_ = true;
}

void ExperimentManager::resumeRecording() {
    if (recording_) paused_ = false;
}

void ExperimentManager::recordTick(const NetworkModel& model,
                                    const ProbeManager& probe_manager,
                                    uint32_t current_tick) {
    if (!recording_ || paused_) return;

    // Потоковая запись: пишем кадр прямо в файл (не буферизуем в памяти)
    if (stream_file_) {
        float tick_f = (float)current_tick;
        fwrite(&tick_f, 4, 1, stream_file_);

        for (size_t pi = 0; pi < active_experiment_.probes.size(); pi++) {
            const auto& cfg = active_experiment_.probes[pi];
            bool have_rec = (pi < probe_manager.recordings.size());
            const auto& rec = have_rec ? probe_manager.recordings[pi] : ProbeRecording{};
            size_t latest = (have_rec && rec.count > 0)
                ? (rec.head - 1 + ProbeRecording::kMaxSamples) % ProbeRecording::kMaxSamples : 0;

            if (cfg.record_vm) {
                float v = (have_rec && rec.count > 0) ? rec.vm[latest] : 0.0f;
                fwrite(&v, 4, 1, stream_file_);
            }
            for (int i = 0; i < ION_COUNT; i++) {
                if (cfg.record_ions[i]) {
                    float v = (have_rec && rec.count > 0) ? rec.ions[i][latest] : 0.0f;
                    fwrite(&v, 4, 1, stream_file_);
                }
            }
        }
        stream_frame_count_++;
        if (stream_frame_count_ % 1000 == 0) fflush(stream_file_);
    }

    // Сохраняем в frame_buffer_ для обратной совместимости (small buffer)
    // Ограничиваем размер — храним только последние 100 кадров для UI
    size_t cap = 100 * frame_stride_;
    if (frame_buffer_.size() >= cap) {
        // Сдвигаем: удаляем старые кадры
        size_t keep = 50 * frame_stride_;
        memmove(frame_buffer_.data(), frame_buffer_.data() + frame_buffer_.size() - keep, keep * sizeof(float));
        frame_buffer_.resize(keep);
    }
    size_t base = frame_buffer_.size();
    frame_buffer_.resize(base + frame_stride_);
    frame_buffer_[base] = (float)current_tick;
    base++;

    for (size_t pi = 0; pi < active_experiment_.probes.size(); pi++) {
        if (pi >= probe_manager.recordings.size()) break;
        const auto& cfg = active_experiment_.probes[pi];
        const auto& rec = probe_manager.recordings[pi];
        size_t latest = rec.count > 0
            ? (rec.head - 1 + ProbeRecording::kMaxSamples) % ProbeRecording::kMaxSamples : 0;

        if (cfg.record_vm) {
            frame_buffer_[base] = rec.count > 0 ? rec.vm[latest] : 0.0f;
            base++;
        }
        for (int i = 0; i < ION_COUNT; i++) {
            if (cfg.record_ions[i]) {
                frame_buffer_[base] = rec.count > 0 ? rec.ions[i][latest] : 0.0f;
                base++;
            }
        }
    }
}

// ── События ─────────────────────────────────────────────────────────────────

void ExperimentManager::recordStimulusStart(uint32_t probe_index,
                                             float amplitude_pA,
                                             float duration_ms,
                                             float delay_ms) {
    ExperimentEvent ev;
    ev.tick = active_experiment_.meta.tick_count > 0
        ? (uint32_t)active_experiment_.meta.tick_count : 0;
    ev.probe_index = probe_index;
    ev.type = ExperimentEventType::STIM_START;
    ev.params[0] = amplitude_pA;
    ev.params[1] = duration_ms;
    ev.params[2] = delay_ms;
    event_buffer_.push_back(ev);
}

void ExperimentManager::recordStimulusEnd(uint32_t probe_index) {
    ExperimentEvent ev;
    ev.tick = active_experiment_.meta.tick_count > 0
        ? (uint32_t)active_experiment_.meta.tick_count : 0;
    ev.probe_index = probe_index;
    ev.type = ExperimentEventType::STIM_END;
    event_buffer_.push_back(ev);
}

void ExperimentManager::recordInjection(uint32_t probe_index,
                                         int ion_idx, float amount_mM) {
    ExperimentEvent ev;
    ev.tick = active_experiment_.meta.tick_count > 0
        ? (uint32_t)active_experiment_.meta.tick_count : 0;
    ev.probe_index = probe_index;
    ev.type = ExperimentEventType::INJECT;
    ev.params[0] = (float)ion_idx;
    ev.params[1] = amount_mM;
    event_buffer_.push_back(ev);
}

// ── Сохранение .bexp ────────────────────────────────────────────────────────

bool ExperimentManager::writeJsonHeader(FILE* f, const ExperimentMeta& meta,
        const std::vector<ExperimentProbeConfig>& probes) const {
    std::string json;
    json.reserve(2048);
    json += "{\n";
    json += "  \"name\": \"" + json_escape(meta.name.c_str()) + "\",\n";
    json += "  \"description\": \"" + json_escape(meta.description.c_str()) + "\",\n";
    json += "  \"date\": \"" + json_escape(meta.date.c_str()) + "\",\n";
    json += "  \"model_name\": \"" + json_escape(meta.model_name.c_str()) + "\",\n";
    json += "  \"bion_file_path\": \"" + json_escape(meta.bion_file_path.c_str()) + "\",\n";
    json += "  \"cell_type\": \"" + json_escape(meta.cell_type.c_str()) + "\",\n";
    json += "  \"probe_count\": " + std::to_string(probes.size()) + ",\n";
    json += "  \"tick_count\": " + std::to_string(meta.tick_count) + ",\n";
    // Детекция (опционально)
    if (meta.detection.enabled) {
        json += "  \"detection\": {\n";
        json += "    \"metric\": \"" + json_escape(meta.detection.metric.c_str()) + "\",\n";
        json += "    \"condition\": \"" + json_escape(meta.detection.condition.c_str()) + "\",\n";
        json += "    \"expected_min\": " + std::to_string(meta.detection.expected_min) + ",\n";
        json += "    \"expected_max\": " + std::to_string(meta.detection.expected_max) + ",\n";
        json += "    \"probe_label\": \"" + json_escape(meta.detection.probe_label.c_str()) + "\",\n";
        json += "    \"output_segment_id\": " + std::to_string(meta.detection.output_segment_id) + "\n";
        json += "  },\n";
    }
    json += "  \"probes\": [\n";

    for (size_t i = 0; i < probes.size(); i++) {
        const auto& p = probes[i];
        char buf[1024];
        snprintf(buf, sizeof(buf),
            "    {\n"
            "      \"type\": \"%s\",\n"
            "      \"segment_id\": %u,\n"
            "      \"label\": \"%s\",\n"
            "      \"record_vm\": %s,\n"
            "      \"record_ions\": [%s, %s, %s, %s, %s],\n"
            "      \"color\": [%.2f, %.2f, %.2f],\n"
            "      \"channels\": %u,\n"
            "      \"placement\": %d,\n"
            "      \"cannula_placement\": \"%s\",\n"
            "      \"inject_enabled\": %s,\n"
            "      \"inject_is_ion\": %s,\n"
            "      \"inject_substance\": %d,\n"
            "      \"inject_amount\": %.4f,\n"
            "      \"stim_enabled\": %s,\n"
            "      \"stim_amplitude_pA\": %.2f,\n"
            "      \"stim_duration_ms\": %.2f,\n"
            "      \"stim_delay_ms\": %.2f,\n"
            "      \"stim_type\": %d\n"
            "    }%s\n",
            // type
            p.type == ProbeType::CANNULE ? "CANNULA" : (p.type == ProbeType::ION_SELECTIVE ? "ION_SELECTIVE" : "ELECTRODE"),
            p.segment_id,
            json_escape(p.label).c_str(),
            // record_vm
            p.record_vm ? "true" : "false",
            // record_ions (5 элементов)
            p.record_ions[0] ? "true" : "false",
            p.record_ions[1] ? "true" : "false",
            p.record_ions[2] ? "true" : "false",
            p.record_ions[3] ? "true" : "false",
            p.record_ions[4] ? "true" : "false",
            // color
            p.color[0], p.color[1], p.color[2],
            p.channels,
            p.placement,
            // cannula_placement
            p.cannula_placement == CannulaPlacement::EXTRACELLULAR ? "EXTRACELLULAR" : "INTRACELLULAR",
            // inject
            p.inject_enabled ? "true" : "false",
            p.inject_is_ion ? "true" : "false",
            p.inject_substance,
            p.inject_amount,
            // stim
            p.stim_enabled ? "true" : "false",
            p.stim_amplitude_pA,
            p.stim_duration_ms,
            p.stim_delay_ms,
            p.stim_type,
            // trailing comma
            i + 1 < probes.size() ? "," : "");
        json += buf;
    }
    json += "  ]\n}\n";

    fputs(json.c_str(), f);
    fputc('\0', f);  // NUL-terminator
    return true;
}

bool ExperimentManager::saveToFile(const char* path) {
    // ── Если есть потоковый файл — копируем его в target ──────
    if (!stream_path_.empty() && !stream_file_) {
        FILE* src = fopen(stream_path_.c_str(), "rb");
        if (src) {
            FILE* dst = fopen(path, "wb");
            if (dst) {
                char buf[65536]; size_t n;
                while ((n = fread(buf, 1, sizeof(buf), src)) > 0) fwrite(buf, 1, n, dst);
                fclose(dst);
                fclose(src);
                unlink(stream_path_.c_str());  // удаляем временный
                stream_path_.clear();
                return true;
            }
            fclose(src);
        }
        // Если файла нет — fallback к старому пути
        stream_path_.clear();
    }

    // ── Fallback: старый путь через память (для совместимости) ──
    FILE* f = fopen(path, "wb");
    if (!f) return false;

    const auto& exp = active_experiment_;
    uint32_t magic = BEXP_MAGIC;
    uint32_t version = BEXP_VERSION;

    std::string json_str;
    {
        char tmpname[256];
        snprintf(tmpname, sizeof(tmpname), "%s.json_tmp", path);
        FILE* jf = fopen(tmpname, "w");
        if (!jf) { fclose(f); return false; }
        writeJsonHeader(jf, exp.meta, exp.probes);
        fclose(jf);
        jf = fopen(tmpname, "r");
        if (!jf) { fclose(f); return false; }
        fseek(jf, 0, SEEK_END);
        long sz = ftell(jf);
        fseek(jf, 0, SEEK_SET);
        json_str.resize(sz);
        fread(&json_str[0], 1, sz, jf);
        fclose(jf);
        unlink(tmpname);
    }

    uint32_t json_len = (uint32_t)json_str.size();
    uint32_t frame_count = exp.meta.tick_count;
    uint32_t frame_stride = exp.frame_stride;
    uint32_t frame_bytes = frame_count * frame_stride * sizeof(float);
    uint32_t events_count = (uint32_t)exp.events.size();

    fwrite(&magic, 4, 1, f);
    fwrite(&version, 4, 1, f);
    fwrite(&json_len, 4, 1, f);
    fwrite(json_str.data(), 1, json_len, f);
    fwrite(&frame_count, 4, 1, f);
    fwrite(&frame_stride, 4, 1, f);
    fwrite(&frame_bytes, 4, 1, f);
    if (frame_count > 0 && !exp.frames.empty())
        fwrite(exp.frames.data(), sizeof(float), frame_count * frame_stride, f);
    fwrite(&events_count, 4, 1, f);
    if (events_count > 0)
        fwrite(exp.events.data(), sizeof(ExperimentEvent), events_count, f);

    fclose(f);
    return true;
}

// ── Сохранение шаблона (.bexp_template) ─────────────────────────────────────

bool ExperimentManager::saveAsTemplate(const char* path, const ExperimentData& data) {
    FILE* f = fopen(path, "wb");
    if (!f) return false;

    // Пишем такой же JSON-заголовок, но tick_count=0
    ExperimentMeta tmpl_meta = data.meta;
    tmpl_meta.tick_count = 0;

    // Собираем JSON во временный файл
    std::string json_str;
    {
        char tmpname[256];
        snprintf(tmpname, sizeof(tmpname), "%s.json_tmp", path);
        FILE* jf = fopen(tmpname, "w");
        if (!jf) { fclose(f); return false; }
        writeJsonHeader(jf, tmpl_meta, data.probes);
        fclose(jf);

        jf = fopen(tmpname, "r");
        if (!jf) { fclose(f); return false; }
        fseek(jf, 0, SEEK_END);
        long sz = ftell(jf);
        fseek(jf, 0, SEEK_SET);
        json_str.resize(sz);
        fread(&json_str[0], 1, sz, jf);
        fclose(jf);
        unlink(tmpname);
    }

    uint32_t magic = BEXP_MAGIC;
    uint32_t version = BEXP_VERSION;
    uint32_t json_len = (uint32_t)json_str.size();
    uint32_t frame_count = 0;
    uint32_t frame_stride = 0;
    uint32_t frame_bytes = 0;
    uint32_t events_count = 0;

    fwrite(&magic, 4, 1, f);
    fwrite(&version, 4, 1, f);
    fwrite(&json_len, 4, 1, f);
    fwrite(json_str.data(), 1, json_len, f);
    fwrite(&frame_count, 4, 1, f);
    fwrite(&frame_stride, 4, 1, f);
    fwrite(&frame_bytes, 4, 1, f);
    fwrite(&events_count, 4, 1, f);

    fclose(f);
    return true;
}

// ── Загрузка .bexp ──────────────────────────────────────────────────────────

bool ExperimentManager::readJsonHeader(const char* json, size_t len,
        ExperimentMeta& meta,
        std::vector<ExperimentProbeConfig>& probes) const {
    (void)len;
    // Используем временные буферы
    char buf_name[256] = {};
    char buf_desc[512] = {};
    char buf_date[64] = {};
    char buf_model[256] = {};
    char buf_bion_path[512] = {};
    char buf_cell[64] = {};

    json_extract_string(json, "name", buf_name, sizeof(buf_name));
    json_extract_string(json, "description", buf_desc, sizeof(buf_desc));
    json_extract_string(json, "date", buf_date, sizeof(buf_date));
    json_extract_string(json, "model_name", buf_model, sizeof(buf_model));
    json_extract_string(json, "bion_file_path", buf_bion_path, sizeof(buf_bion_path));
    json_extract_string(json, "cell_type", buf_cell, sizeof(buf_cell));

    meta.name = buf_name;
    meta.description = buf_desc;
    meta.date = buf_date;
    meta.model_name = buf_model;
    meta.bion_file_path = buf_bion_path;
    meta.cell_type = buf_cell;

    int pc = 0;
    json_extract_int(json, "probe_count", pc);
    meta.probe_count = (uint32_t)pc;

    // Парсим detection (опционально)
    {
        const char* det_start = strstr(json, "\"detection\"");
        if (det_start) {
            det_start = strchr(det_start, '{');
            const char* det_end = det_start ? strchr(det_start, '}') : nullptr;
            if (det_start && det_end) {
                std::string det_str(det_start, det_end - det_start + 1);
                char buf_metric[128] = {}, buf_cond[128] = {}, buf_label[64] = {};
                json_extract_string(det_str.c_str(), "metric", buf_metric, sizeof(buf_metric));
                json_extract_string(det_str.c_str(), "condition", buf_cond, sizeof(buf_cond));
                json_extract_string(det_str.c_str(), "probe_label", buf_label, sizeof(buf_label));
                float emin = 0, emax = 0;
                json_extract_float(det_str.c_str(), "expected_min", emin);
                json_extract_float(det_str.c_str(), "expected_max", emax);
                int osid = 0;
                json_extract_int(det_str.c_str(), "output_segment_id", osid);
                meta.detection.enabled = true;
                meta.detection.metric = buf_metric;
                meta.detection.condition = buf_cond;
                meta.detection.expected_min = emin;
                meta.detection.expected_max = emax;
                meta.detection.probe_label = buf_label;
                meta.detection.output_segment_id = (uint32_t)osid;
            }
        }
    }

    // Парсим массив probes
    const char* probes_start = strstr(json, "\"probes\"");
    if (probes_start) {
        probes_start = strchr(probes_start, '[');
    }
    if (probes_start) {
        probes.resize(pc);
        const char* cur = probes_start + 1;
        for (int i = 0; i < pc && cur; i++) {
            const char* obj = strchr(cur, '{');
            if (!obj) break;
            const char* obj_end = strchr(obj, '}');
            if (!obj_end) break;

            // Извлекаем поля из этого объекта
            std::string obj_str(obj, obj_end - obj + 1);

            char type_str[16] = {};
            json_extract_string(obj_str.c_str(), "type", type_str, sizeof(type_str));
            probes[i].type = (strcmp(type_str, "CANNULA") == 0) ? ProbeType::CANNULE
                : (strcmp(type_str, "ION_SELECTIVE") == 0) ? ProbeType::ION_SELECTIVE
                : ProbeType::ELECTRODE;

            char placement_str[32] = {};
            json_extract_string(obj_str.c_str(), "cannula_placement",
                               placement_str, sizeof(placement_str));
            probes[i].cannula_placement = (strcmp(placement_str, "EXTRACELLULAR") == 0)
                ? CannulaPlacement::EXTRACELLULAR : CannulaPlacement::INTRACELLULAR;

            int sid = 0;
            json_extract_int(obj_str.c_str(), "segment_id", sid);
            probes[i].segment_id = (uint32_t)sid;

            json_extract_string(obj_str.c_str(), "label", probes[i].label,
                               sizeof(probes[i].label));

            json_extract_bool(obj_str.c_str(), "record_vm", probes[i].record_vm);
            json_extract_bool_array(obj_str.c_str(), "record_ions",
                                   probes[i].record_ions, ION_COUNT);
            json_extract_float3(obj_str.c_str(), "color", probes[i].color);

            int ch = 1;
            json_extract_int(obj_str.c_str(), "channels", ch);
            probes[i].channels = (uint32_t)ch;

            int pl = -1;
            json_extract_int(obj_str.c_str(), "placement", pl);
            probes[i].placement = pl;

            json_extract_bool(obj_str.c_str(), "inject_enabled", probes[i].inject_enabled);
            json_extract_bool(obj_str.c_str(), "inject_is_ion", probes[i].inject_is_ion);
            int isub = 0; json_extract_int(obj_str.c_str(), "inject_substance", isub);
            probes[i].inject_substance = isub;
            float iamt = 0; json_extract_float(obj_str.c_str(), "inject_amount", iamt);
            probes[i].inject_amount = iamt;
            json_extract_bool(obj_str.c_str(), "stim_enabled", probes[i].stim_enabled);
            float amp = 0; json_extract_float(obj_str.c_str(), "stim_amplitude_pA", amp); probes[i].stim_amplitude_pA = amp;
            float sdur = 0; json_extract_float(obj_str.c_str(), "stim_duration_ms", sdur); probes[i].stim_duration_ms = sdur;
            float sdelay = 0; json_extract_float(obj_str.c_str(), "stim_delay_ms", sdelay); probes[i].stim_delay_ms = sdelay;
            int stype = 0; json_extract_int(obj_str.c_str(), "stim_type", stype); probes[i].stim_type = stype;

            cur = obj_end + 1;
        }
    }

    return true;
}

bool ExperimentManager::loadFromFile(const char* path, ExperimentData& out_data, std::string& err) {
    FILE* f = fopen(path, "rb");
    if (!f) { err = "Не удалось открыть файл: "; err += path; return false; }

    out_data.clear();

    uint32_t magic = 0, version = 0;
    if (fread(&magic, 4, 1, f) != 1 || magic != BEXP_MAGIC) {
        err = "Неверная сигнатура .bexp файла";
        fclose(f); return false;
    }
    if (fread(&version, 4, 1, f) != 1) {
        err = "Не удалось прочитать версию .bexp";
        fclose(f); return false;
    }
    if (version != BEXP_VERSION) {
        char buf[128]; snprintf(buf,sizeof(buf),"Версия .bexp %u не поддерживается (ожидается %u)",version,BEXP_VERSION);
        err=buf; fclose(f); return false;
    }

    uint32_t json_len = 0;
    if (fread(&json_len, 4, 1, f) != 1) { err="Не удалось прочитать длину JSON-заголовка";fclose(f);return false;}

    std::string json_str(json_len, '\0');
    if (json_len > 0) {
        if (fread(&json_str[0], 1, json_len, f) != json_len) { err="Ошибка чтения JSON-заголовка";fclose(f);return false;}
    }

    readJsonHeader(json_str.data(), json_len, out_data.meta, out_data.probes);

    uint32_t frame_count = 0, frame_stride = 0, frame_bytes = 0;
    if (fread(&frame_count, 4, 1, f) != 1) { err="Ошибка чтения frame_count";fclose(f);return false;}
    if (fread(&frame_stride, 4, 1, f) != 1) { err="Ошибка чтения frame_stride";fclose(f);return false;}
    if (fread(&frame_bytes, 4, 1, f) != 1) { err="Ошибка чтения frame_bytes";fclose(f);return false;}

    if (frame_stride == 0 && frame_count > 0) {
        err="frame_stride=0 при ненулевом frame_count";
        fclose(f); return false;
    }
    if (frame_count > 1000000) { err="frame_count слишком большой (>1M)";fclose(f);return false;}

    out_data.frame_stride = frame_stride;
    out_data.total_channels = frame_stride > 0 ? frame_stride - 1 : 0;
    out_data.meta.tick_count = frame_count;

    if (frame_count > 0 && frame_bytes > 0) {
        size_t count = frame_count * frame_stride;
        out_data.frames.resize(count);
        if (fread(out_data.frames.data(), sizeof(float), count, f) != count) {
            fclose(f); return false;
        }
    }

    // Читаем события (если есть)
    uint32_t events_count = 0;
    if (fread(&events_count, 4, 1, f) == 1 && events_count > 0) {
        out_data.events.resize(events_count);
        fread(out_data.events.data(), sizeof(ExperimentEvent), events_count, f);
    }

    fclose(f);
    return true;
}

// ── Повтор эксперимента ─────────────────────────────────────────────────────

Probe ExperimentManager::ConfigToProbe(const ExperimentProbeConfig& cfg) {
    Probe p;
    p.type = cfg.type;
    p.segment_id = cfg.segment_id;
    memcpy(p.label, cfg.label, sizeof(p.label));
    p.record_vm = cfg.record_vm;
    memcpy(p.record_ions, cfg.record_ions, sizeof(p.record_ions));
    memcpy(p.color, cfg.color, sizeof(p.color));
    p.cannula_placement = cfg.cannula_placement;
    // Стимуляция
    p.stim_enabled = cfg.stim_enabled;
    p.stim_amplitude_pA = cfg.stim_amplitude_pA;
    p.stim_duration_ms = cfg.stim_duration_ms;
    p.stim_delay_ms = cfg.stim_delay_ms;
    // Инжекция
    p.inject_enabled = cfg.inject_enabled;
    p.substance_type = cfg.inject_is_ion ? CannulaSubstance::ION : CannulaSubstance::LIGAND;
    p.inject_substance_idx = cfg.inject_substance;
    p.inject_amount_mM = cfg.inject_amount;
    return p;
}

void ExperimentManager::ApplyExperimentSetup(NetworkModel& model, const ExperimentData& data) {
    model.probes.clear();
    model.probes.reserve(data.probes.size());
    for (const auto& cfg : data.probes) {
        Probe p = ConfigToProbe(cfg);
        // Назначаем новый уникальный ID
        p.id = model.next_id++;
        model.probes.push_back(p);
    }
}

std::string ExperimentManager::ResolveBionPath(const ExperimentMeta& meta, const char* bexp_path) {
    // 1. Пробуем сохранённый абсолютный путь
    if (!meta.bion_file_path.empty()) {
        FILE* test = fopen(meta.bion_file_path.c_str(), "rb");
        if (test) { fclose(test); return meta.bion_file_path; }
    }
    // 2. Ищем рядом с .bexp файлом
    if (bexp_path && bexp_path[0]) {
        std::string dir(bexp_path);
        size_t slash = dir.rfind('/');
        if (slash != std::string::npos) {
            dir.resize(slash + 1);
            std::string candidate = dir + meta.model_name;
            FILE* test = fopen(candidate.c_str(), "rb");
            if (test) { fclose(test); return candidate; }
            // Пробуем без расширения .bion
            candidate = dir + meta.model_name + ".bion";
            test = fopen(candidate.c_str(), "rb");
            if (test) { fclose(test); return candidate; }
        }
    }
    // 3. Ищем в директории экспериментов по умолчанию
    std::string exp_dir = getDefaultExperimentsDir();
    std::string candidate = exp_dir + "/" + meta.model_name;
    FILE* test = fopen(candidate.c_str(), "rb");
    if (test) { fclose(test); return candidate; }
    // 4. model_name без пути — пробуем как есть
    if (!meta.model_name.empty()) {
        test = fopen(meta.model_name.c_str(), "rb");
        if (test) { fclose(test); return meta.model_name; }
    }
    return "";
}

// ── Индекс ──────────────────────────────────────────────────────────────────

bool ExperimentManager::writeIndexFile(const char* path) const {
    FILE* f = fopen(path, "w");
    if (!f) return false;

    fprintf(f, "[\n");
    for (size_t i = 0; i < index_entries_.size(); i++) {
        const auto& e = index_entries_[i];
        fprintf(f,
            "  {\n"
            "    \"name\": \"%s\",\n"
            "    \"description\": \"%s\",\n"
            "    \"date\": \"%s\",\n"
            "    \"cell_type\": \"%s\",\n"
            "    \"file\": \"%s\",\n"
            "    \"tick_count\": %u\n"
            "  }%s\n",
            json_escape(e.name.c_str()).c_str(),
            json_escape(e.description.c_str()).c_str(),
            json_escape(e.date.c_str()).c_str(),
            json_escape(e.cell_type.c_str()).c_str(),
            json_escape(e.file_path.c_str()).c_str(),
            e.tick_count,
            i + 1 < index_entries_.size() ? "," : "");
    }
    fprintf(f, "]\n");
    fclose(f);
    return true;
}

bool ExperimentManager::readIndexFile(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return false;

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return false; }

    std::string content(sz, '\0');
    fread(&content[0], 1, sz, f);
    fclose(f);

    index_entries_.clear();
    const char* cur = content.c_str();

    while ((cur = strchr(cur, '{'))) {
        const char* end = strchr(cur, '}');
        if (!end) break;
        std::string obj(cur, end - cur + 1);

        ExperimentIndexEntry entry;
        char buf_name[256] = {}, buf_desc[512] = {}, buf_date[64] = {};
        char buf_cell[64] = {}, buf_file[256] = {};

        json_extract_string(obj.c_str(), "name", buf_name, sizeof(buf_name));
        json_extract_string(obj.c_str(), "description", buf_desc, sizeof(buf_desc));
        json_extract_string(obj.c_str(), "date", buf_date, sizeof(buf_date));
        json_extract_string(obj.c_str(), "cell_type", buf_cell, sizeof(buf_cell));
        json_extract_string(obj.c_str(), "file", buf_file, sizeof(buf_file));

        entry.name = buf_name;
        entry.description = buf_desc;
        entry.date = buf_date;
        entry.cell_type = buf_cell;
        entry.file_path = buf_file;

        int tc = 0;
        json_extract_int(obj.c_str(), "tick_count", tc);
        entry.tick_count = (uint32_t)tc;

        index_entries_.push_back(entry);
        cur = end + 1;
    }

    return true;
}

bool ExperimentManager::scanIndex(const char* experiments_dir) {
    // Пробуем прочитать существующий index.json
    std::string index_path(experiments_dir);
    index_path += "/index.json";

    if (readIndexFile(index_path.c_str())) {
        // Проверяем, что все файлы из индекса существуют
        bool need_rebuild = false;
        for (const auto& e : index_entries_) {
            std::string full_path(experiments_dir);
            full_path += "/" + e.file_path;
            FILE* test = fopen(full_path.c_str(), "rb");
            if (!test) { need_rebuild = true; break; }
            fclose(test);
        }
        // Проверяем, что на диске нет новых .bexp, отсутствующих в индексе
        if (!need_rebuild) {
            struct dirent** nl = nullptr;
            int cnt = scandir(experiments_dir, &nl, nullptr, alphasort);
            if (cnt >= 0) {
                for (int i = 0; i < cnt; i++) {
                    const char* nm = nl[i]->d_name;
                    size_t nl_len = strlen(nm);
                    if (nl_len >= 5 && strcmp(nm + nl_len - 5, ".bexp") == 0) {
                        bool found = false;
                        for (const auto& e : index_entries_) {
                            if (e.file_path == nm) { found = true; break; }
                        }
                        if (!found) { need_rebuild = true; }
                    }
                }
                for (int i = 0; i < cnt; i++) free(nl[i]);
                free(nl);
            }
        }
        if (!need_rebuild) return true;
    }

    // Пересканируем директорию
    index_entries_.clear();

    // Сканируем .bexp файлы в директории
    std::string pattern(experiments_dir);
    pattern += "/*.bexp";

    // Используем glob или scandir
    struct dirent** namelist = nullptr;
    int n = scandir(experiments_dir, &namelist, nullptr, alphasort);
    if (n < 0) {
        // Создаём директорию, если её нет
        mkdir(experiments_dir, 0755);
        return updateIndex(experiments_dir);
    }

    for (int i = 0; i < n; i++) {
        const char* name = namelist[i]->d_name;
        size_t len = strlen(name);
        if (len < 5 || strcmp(name + len - 5, ".bexp") != 0) {
            free(namelist[i]);
            continue;
        }

        std::string full_path(experiments_dir);
        full_path += "/" + std::string(name);

        // Читаем только заголовок .bexp
        FILE* bf = fopen(full_path.c_str(), "rb");
        if (!bf) { free(namelist[i]); continue; }

        uint32_t magic = 0, version = 0, json_len = 0;
        if (fread(&magic, 4, 1, bf) != 1 || magic != BEXP_MAGIC) {
            fclose(bf); free(namelist[i]); continue;
        }
        fread(&version, 4, 1, bf);
        fread(&json_len, 4, 1, bf);

        std::string json_str(json_len, '\0');
        if (json_len > 0) fread(&json_str[0], 1, json_len, bf);
        fclose(bf);

        ExperimentIndexEntry entry;
        char buf_name[256] = {}, buf_desc[512] = {}, buf_date[64] = {};
        char buf_cell[64] = {};

        json_extract_string(json_str.c_str(), "name", buf_name, sizeof(buf_name));
        json_extract_string(json_str.c_str(), "description", buf_desc, sizeof(buf_desc));
        json_extract_string(json_str.c_str(), "date", buf_date, sizeof(buf_date));
        json_extract_string(json_str.c_str(), "cell_type", buf_cell, sizeof(buf_cell));

        entry.name = buf_name;
        entry.description = buf_desc;
        entry.date = buf_date;
        entry.cell_type = buf_cell;
        entry.file_path = name;
        int tc = 0;
        json_extract_int(json_str.c_str(), "tick_count", tc);
        entry.tick_count = (uint32_t)tc;

        index_entries_.push_back(entry);
        free(namelist[i]);
    }
    free(namelist);

    // Сохраняем index.json
    updateIndex(experiments_dir);
    return true;
}

bool ExperimentManager::updateIndex(const char* experiments_dir) {
    std::string index_path(experiments_dir);
    mkdir(experiments_dir, 0755);

    // Атомарная запись: temp + rename
    std::string tmp_path = index_path + ".tmp";
    if (!writeIndexFile(tmp_path.c_str())) return false;
    if (rename(tmp_path.c_str(), (index_path + "/index.json").c_str()) != 0) {
        // Если rename не сработал (разные FS), копируем
        writeIndexFile((index_path + "/index.json").c_str());
        unlink(tmp_path.c_str());
    }
    return true;
}

// ── Удаление эксперимента ───────────────────────────────────────────────────

bool ExperimentManager::deleteExperiment(size_t index, const char* experiments_dir) {
    if (index >= index_entries_.size()) return false;

    // Удаляем .bexp файл
    std::string full_path(experiments_dir);
    full_path += "/" + index_entries_[index].file_path;
    unlink(full_path.c_str());

    // Удаляем из индекса
    index_entries_.erase(index_entries_.begin() + (ptrdiff_t)index);

    // Атомарно сохраняем index.json
    return updateIndex(experiments_dir);
}

// ── Поиск и сортировка ──────────────────────────────────────────────────────

std::vector<size_t> ExperimentManager::search(const char* query) const {
    std::vector<size_t> result;
    if (!query || !query[0]) {
        result.resize(index_entries_.size());
        for (size_t i = 0; i < index_entries_.size(); i++) result[i] = i;
        return result;
    }

    // Case-insensitive search
    std::string q(query);
    for (auto& c : q) c = (char)tolower((unsigned char)c);

    for (size_t i = 0; i < index_entries_.size(); i++) {
        const auto& e = index_entries_[i];
        auto match = [&](const std::string& field) {
            std::string lower(field.size(), '\0');
            for (size_t j = 0; j < field.size(); j++)
                lower[j] = (char)tolower((unsigned char)field[j]);
            return lower.find(q) != std::string::npos;
        };
        if (match(e.name) || match(e.description) || match(e.date) ||
            match(e.cell_type)) {
            result.push_back(i);
        }
    }
    return result;
}

void ExperimentManager::sortIndex(int column, bool ascending) {
    auto cmp = [column, ascending](const ExperimentIndexEntry& a,
                                    const ExperimentIndexEntry& b) -> bool {
        int result = 0;
        switch (column) {
            case 0: result = a.name.compare(b.name); break;
            case 1: result = a.description.compare(b.description); break;
            case 2: result = a.date.compare(b.date); break;
            case 3: result = a.cell_type.compare(b.cell_type); break;
            default: return false;
        }
        return ascending ? (result < 0) : (result > 0);
    };
    std::sort(index_entries_.begin(), index_entries_.end(), cmp);
}
