// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// experiment_data.h — структуры данных для записи/воспроизведения экспериментов
#include "data_model.h"
#include <string>
#include <vector>
#include <cstdint>

// ── Константы формата .bexp ────────────────────────────────────────────────
constexpr uint32_t BEXP_MAGIC   = 0x50584542;  // "BEXP" little-endian
constexpr uint32_t BEXP_VERSION = 1;

// ── Метаданные эксперимента ─────────────────────────────────────────────────
// ── Детекция эксперимента (опционально, встраивается в .bexp) ──────────────────
struct ExperimentDetectionMeta {
    bool     enabled = false;
    std::string metric;
    std::string condition;
    float    expected_min = 0.0f;
    float    expected_max = 0.0f;
    std::string probe_label;
    uint32_t output_segment_id = 0;
};

struct ExperimentMeta {
    std::string name;
    std::string description;
    std::string date;           // ISO 8601, фиксируется при старте записи
    std::string model_name;     // имя .bion файла модели
    std::string bion_file_path; // абсолютный путь к .bion (для повтора)
    std::string cell_type;      // "Пирамидный нейрон", "Интернейрон", ...
    uint32_t    probe_count = 0;
    uint32_t    tick_count = 0;
    ExperimentDetectionMeta detection;  // опциональная детекция
};

// ── Конфигурация проба в эксперименте ──────────────────────────────────────
struct ExperimentProbeConfig {
    ProbeType type = ProbeType::ELECTRODE;
    uint32_t  segment_id = 0;
    char      label[32] = "Probe";
    bool      record_vm = true;
    bool      record_ions[ION_COUNT] = {false, false, false, false, false};
    float     color[3] = {1.0f, 0.5f, 0.2f};
    uint32_t  channels = 0;     // 1 (vm) + количество активных record_ions
    CannulaPlacement cannula_placement = CannulaPlacement::INTRACELLULAR;
    int       placement = -1;   // -1=N/A, 0=extracellular, 1=intracellular
    int       recorded_substances[8] = {-1}; // индексы записанных веществ
    uint8_t   substance_count = 0;
    // Инжекция (только для CANNULE)
    bool      inject_enabled = false;
    int       inject_substance = 0;  // индекс иона (0-4) или NT (5+)
    float     inject_amount = 0.0f;  // мМ/тик
    bool      inject_is_ion = true;  // true=ION, false=LIGAND
    // Стимуляция (только для ELECTRODE)
    bool      stim_enabled = false;
    float     stim_amplitude_pA = 0.0f;
    float     stim_duration_ms = 0.0f;
    float     stim_delay_ms = 0.0f;
    int       stim_type = 0;  // 0=single, 1=ramp, 2=train
};

// ── Событие (стимул / инжекция) ────────────────────────────────────────────
enum class ExperimentEventType : uint32_t {
    STIM_START = 0,
    STIM_END   = 1,
    INJECT     = 2
};

struct ExperimentEvent {
    uint32_t tick = 0;
    uint32_t probe_index = 0;
    ExperimentEventType type = ExperimentEventType::STIM_START;
    float params[8] = {};
    // STIM_START/END: params[0]=amplitude_pA, params[1]=duration_ms, params[2]=delay_ms
    // INJECT:        params[0]=ion_idx, params[1]=amount_mM
};

// ── Загруженный в память эксперимент ────────────────────────────────────────
struct ExperimentData {
    ExperimentMeta meta;
    std::vector<ExperimentProbeConfig> probes;
    std::vector<float> frames;       // плоский массив кадров
    std::vector<ExperimentEvent> events;

    uint32_t total_channels = 0;     // сумма probe.channels
    uint32_t frame_stride = 0;       // 1 (tick) + total_channels (в float)

    const float* frame_data(uint32_t idx) const {
        if (frame_stride == 0) return nullptr;
        size_t off = (size_t)idx * frame_stride;
        if (idx >= meta.tick_count || off + frame_stride > frames.size()) return nullptr;
        return &frames[off];
    }

    uint32_t frame_tick(uint32_t idx) const {
        const float* f = frame_data(idx);
        return (f && frame_stride>0) ? (uint32_t)f[0] : 0;
    }

    void clear() {
        meta = ExperimentMeta{};
        probes.clear();
        frames.clear();
        events.clear();
        total_channels = 0;
        frame_stride = 0;
    }

    bool empty() const { return meta.tick_count == 0; }
};

// ── Запись в индексном файле ────────────────────────────────────────────────
struct ExperimentIndexEntry {
    std::string name;
    std::string description;
    std::string date;
    std::string cell_type;
    std::string file_path;
    uint32_t    tick_count = 0;
};
