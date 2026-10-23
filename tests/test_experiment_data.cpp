// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// Тесты ExperimentData: структуры .bexp, индексация кадров, граничные случаи
#include <gtest/gtest.h>
#include "experiment_data.h"

// ═══════════════════════════════════════════════════════════════════
// Константы формата
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, BexpMagicIsValid) {
    EXPECT_NE(BEXP_MAGIC, 0u);
    EXPECT_EQ(BEXP_VERSION, 1u);
}

// ═══════════════════════════════════════════════════════════════════
// ExperimentMeta — значения по умолчанию
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, MetaDefaults) {
    ExperimentMeta meta;
    EXPECT_TRUE(meta.name.empty());
    EXPECT_TRUE(meta.description.empty());
    EXPECT_TRUE(meta.date.empty());
    EXPECT_TRUE(meta.model_name.empty());
    EXPECT_TRUE(meta.cell_type.empty());
    EXPECT_EQ(meta.probe_count, 0u);
    EXPECT_EQ(meta.tick_count, 0u);
}

// ═══════════════════════════════════════════════════════════════════
// ExperimentProbeConfig — значения по умолчанию
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, ProbeConfigDefaults) {
    ExperimentProbeConfig cfg;
    EXPECT_EQ(cfg.type, ProbeType::ELECTRODE);
    EXPECT_EQ(cfg.segment_id, 0u);
    EXPECT_STREQ(cfg.label, "Probe");
    EXPECT_TRUE(cfg.record_vm);
    EXPECT_FALSE(cfg.record_ions[0]);
    EXPECT_FALSE(cfg.record_ions[1]);
    EXPECT_FALSE(cfg.record_ions[2]);
    EXPECT_FALSE(cfg.record_ions[3]);
    EXPECT_FLOAT_EQ(cfg.color[0], 1.0f);
    EXPECT_FLOAT_EQ(cfg.color[1], 0.5f);
    EXPECT_FLOAT_EQ(cfg.color[2], 0.2f);
    EXPECT_EQ(cfg.channels, 0u);
}

// ═══════════════════════════════════════════════════════════════════
// ExperimentEvent — значения по умолчанию
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, EventDefaults) {
    ExperimentEvent ev;
    EXPECT_EQ(ev.tick, 0u);
    EXPECT_EQ(ev.probe_index, 0u);
    EXPECT_EQ(ev.type, ExperimentEventType::STIM_START);
    for (int i = 0; i < 8; i++) {
        EXPECT_FLOAT_EQ(ev.params[i], 0.0f);
    }
}

// ═══════════════════════════════════════════════════════════════════
// ExperimentData — состояние по умолчанию
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, DataDefaults) {
    ExperimentData data;
    EXPECT_EQ(data.meta.tick_count, 0u);
    EXPECT_EQ(data.total_channels, 0u);
    EXPECT_EQ(data.frame_stride, 0u);
    EXPECT_TRUE(data.probes.empty());
    EXPECT_TRUE(data.frames.empty());
    EXPECT_TRUE(data.events.empty());
    EXPECT_TRUE(data.empty());
}

// ═══════════════════════════════════════════════════════════════════
// frame_data — граничные случаи
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, FrameDataEmpty) {
    ExperimentData data;
    EXPECT_EQ(data.frame_data(0), nullptr);
    EXPECT_EQ(data.frame_data(10), nullptr);
}

TEST(ExperimentData, FrameDataBoundary) {
    ExperimentData data;
    data.meta.tick_count = 5;
    data.total_channels = 2;
    data.frame_stride = 1 + 2;  // tick + 2 channels = 3 floats
    data.frames = {0, 100, 200, 1, 101, 201, 2, 102, 202, 3, 103, 203, 4, 104, 204};

    // В пределах границ
    const float* f0 = data.frame_data(0);
    ASSERT_NE(f0, nullptr);
    EXPECT_FLOAT_EQ(f0[0], 0.0f);   // tick
    EXPECT_FLOAT_EQ(f0[1], 100.0f); // channel 0
    EXPECT_FLOAT_EQ(f0[2], 200.0f); // channel 1

    const float* f4 = data.frame_data(4);
    ASSERT_NE(f4, nullptr);
    EXPECT_FLOAT_EQ(f4[0], 4.0f);

    // За границей
    EXPECT_EQ(data.frame_data(5), nullptr);
    EXPECT_EQ(data.frame_data(999), nullptr);
}

// ═══════════════════════════════════════════════════════════════════
// frame_tick — извлечение тика из кадра
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, FrameTick) {
    ExperimentData data;
    data.meta.tick_count = 3;
    data.total_channels = 1;
    data.frame_stride = 2;
    data.frames = {10, 1.5f, 20, 2.5f, 30, 3.5f};

    EXPECT_EQ(data.frame_tick(0), 10u);
    EXPECT_EQ(data.frame_tick(1), 20u);
    EXPECT_EQ(data.frame_tick(2), 30u);
    // За границей
    EXPECT_EQ(data.frame_tick(3), 0u);
}

// ═══════════════════════════════════════════════════════════════════
// clear() сбрасывает всё
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, Clear) {
    ExperimentData data;
    data.meta.name = "Test";
    data.meta.tick_count = 100;
    data.total_channels = 3;
    data.frame_stride = 4;
    data.probes.push_back({});
    data.frames.push_back(1.0f);
    data.events.push_back({});

    data.clear();
    EXPECT_TRUE(data.meta.name.empty());
    EXPECT_EQ(data.meta.tick_count, 0u);
    EXPECT_EQ(data.total_channels, 0u);
    EXPECT_EQ(data.frame_stride, 0u);
    EXPECT_TRUE(data.probes.empty());
    EXPECT_TRUE(data.frames.empty());
    EXPECT_TRUE(data.events.empty());
    EXPECT_TRUE(data.empty());
}

// ═══════════════════════════════════════════════════════════════════
// empty() определяется по tick_count
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, EmptyCheck) {
    ExperimentData data;
    EXPECT_TRUE(data.empty());

    data.meta.tick_count = 1;
    EXPECT_FALSE(data.empty());
}

// ═══════════════════════════════════════════════════════════════════
// ExperimentIndexEntry — поля
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, IndexEntryDefaults) {
    ExperimentIndexEntry entry;
    EXPECT_TRUE(entry.name.empty());
    EXPECT_TRUE(entry.description.empty());
    EXPECT_TRUE(entry.date.empty());
    EXPECT_TRUE(entry.cell_type.empty());
    EXPECT_TRUE(entry.file_path.empty());
    EXPECT_EQ(entry.tick_count, 0u);
}

// ═══════════════════════════════════════════════════════════════════
// ExperimentEventType — значения enum
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, EventTypeValues) {
    EXPECT_EQ(static_cast<uint32_t>(ExperimentEventType::STIM_START), 0u);
    EXPECT_EQ(static_cast<uint32_t>(ExperimentEventType::STIM_END), 1u);
    EXPECT_EQ(static_cast<uint32_t>(ExperimentEventType::INJECT), 2u);
}

// ═══════════════════════════════════════════════════════════════════
// bion_file_path — новое поле в ExperimentMeta
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, MetaBionFilePath) {
    ExperimentMeta meta;
    EXPECT_TRUE(meta.bion_file_path.empty());

    meta.bion_file_path = "/home/user/model.bion";
    EXPECT_EQ(meta.bion_file_path, "/home/user/model.bion");
}

// ═══════════════════════════════════════════════════════════════════
// record_ions — все 5 ионов (включая Mg)
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, ProbeConfigAll5Ions) {
    ExperimentProbeConfig cfg;
    // проверяем что массив на 5 элементов и все по умолчанию false
    EXPECT_FALSE(cfg.record_ions[0]);
    EXPECT_FALSE(cfg.record_ions[1]);
    EXPECT_FALSE(cfg.record_ions[2]);
    EXPECT_FALSE(cfg.record_ions[3]);
    EXPECT_FALSE(cfg.record_ions[4]);  // Mg

    // устанавливаем Mg
    cfg.record_ions[4] = true;
    EXPECT_TRUE(cfg.record_ions[4]);
}

// ═══════════════════════════════════════════════════════════════════
// stim_delay_ms — новое поле в ExperimentProbeConfig
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, ProbeConfigStimDelay) {
    ExperimentProbeConfig cfg;
    EXPECT_FLOAT_EQ(cfg.stim_delay_ms, 0.0f);

    cfg.stim_enabled = true;
    cfg.stim_amplitude_pA = 150.0f;
    cfg.stim_duration_ms = 10.0f;
    cfg.stim_delay_ms = 5.0f;
    EXPECT_FLOAT_EQ(cfg.stim_amplitude_pA, 150.0f);
    EXPECT_FLOAT_EQ(cfg.stim_duration_ms, 10.0f);
    EXPECT_FLOAT_EQ(cfg.stim_delay_ms, 5.0f);
}

// ═══════════════════════════════════════════════════════════════════
// inject_is_ion — различение ион/лиганд
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, ProbeConfigInjectIsIon) {
    ExperimentProbeConfig cfg;
    EXPECT_TRUE(cfg.inject_is_ion);  // по умолчанию ион

    cfg.inject_is_ion = false;
    EXPECT_FALSE(cfg.inject_is_ion);
}

// ═══════════════════════════════════════════════════════════════════
// stim_type — тип стимула
// ═══════════════════════════════════════════════════════════════════
TEST(ExperimentData, ProbeConfigStimType) {
    ExperimentProbeConfig cfg;
    EXPECT_EQ(cfg.stim_type, 0);  // single pulse по умолчанию

    cfg.stim_type = 1;  // ramp
    EXPECT_EQ(cfg.stim_type, 1);

    cfg.stim_type = 2;  // train
    EXPECT_EQ(cfg.stim_type, 2);
}
