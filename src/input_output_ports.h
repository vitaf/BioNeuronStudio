// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"
#include <string>
#include <vector>
#include <cstdio>

// ── Входной порт ─────────────────────────────────────────────────────────
struct InputPort {
    std::string name;
    enum Type { I_CLAMP, NT_WAVE, MECHANICAL, TEMPERATURE, LIGHT };
    Type type = I_CLAMP;
    uint32_t target_segment_id = 0;

    // I_CLAMP
    float amplitude = 100.0f;   // пА
    float duration = 100.0f;    // мс
    float delay = 0.0f;         // мс
    float interval = 500.0f;    // мс

    // NT_WAVE
    float nt_amplitude = 0.1f;  // мМ
    float nt_duration = 50.0f;  // мс
    int   nt_type = 0;          // 0..11

    // MECHANICAL
    float force = 1.0f;
    Vec3  direction = {0, -1, 0};

    // TEMPERATURE
    float temperature = 310.0f; // K

    // LIGHT
    float intensity = 1.0f;
    float wavelength = 550.0f;  // нм

    float timer = 0.0f;
    bool  active = false;

    void apply(NetworkModel* network, float dt);
    void test_pulse();
};

// ── Выходной порт ────────────────────────────────────────────────────────
struct OutputPort {
    std::string name;
    enum Type { SPIKE_DETECTOR, VM_MONITOR, ION_MONITOR };
    Type type = VM_MONITOR;
    uint32_t source_segment_id = 0;
    float threshold = -20.0f;     // для spike detector (мВ)

    std::vector<float> history;   // кольцевой буфер значений
    static constexpr int MAX_HISTORY = 10000;

    FILE* log_file = nullptr;

    void record(NetworkModel* network);
    void open_log(const char* path);
    void close_log();
    float last_value() const;
};
