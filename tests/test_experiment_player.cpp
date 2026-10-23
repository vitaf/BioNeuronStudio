// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.

// test_experiment_player.cpp — unit-тесты ExperimentPlayer (Load/BuildCache/GetChannelValue)

#include <gtest/gtest.h>
#include <cstdio>
#include <cstring>

#include "../src/experiment_player.h"
#include "../src/experiment_data.h"

static ExperimentData makeValidData() {
    ExperimentData d;
    d.meta.name = "TestPlayer";
    d.meta.bion_file_path = "/tmp/test.bion";
    d.meta.tick_count = 10;

    ExperimentProbeConfig cfg;
    cfg.type = ProbeType::ELECTRODE;
    cfg.segment_id = 1;
    strcpy(cfg.label, "ProbeA");
    cfg.record_vm = true;
    cfg.channels = 1;
    d.probes.push_back(cfg);

    d.total_channels = 1;
    d.frame_stride = 2;  // tick (1 float) + 1 channel = 2 floats per frame

    // 10 frames: [tick0, vm0, tick1, vm1, ...]
    for (int i = 0; i < 10; i++) {
        d.frames.push_back(static_cast<float>(i * 10));  // tick
        d.frames.push_back(static_cast<float>(-65.0f + i * 5.0f));  // Vm
    }

    return d;
}

// ── Load validation ──────────────────────────────────────────────────

TEST(ExperimentPlayerTest, LoadValidData) {
    ExperimentPlayer player;
    auto data = makeValidData();
    EXPECT_TRUE(player.Load(data));
}

TEST(ExperimentPlayerTest, LoadEmptyData) {
    ExperimentPlayer player;
    ExperimentData empty;
    EXPECT_FALSE(player.Load(empty));
}

TEST(ExperimentPlayerTest, LoadZeroTicks) {
    ExperimentPlayer player;
    auto data = makeValidData();
    data.meta.tick_count = 0;
    EXPECT_FALSE(player.Load(data));
}

TEST(ExperimentPlayerTest, LoadHugeTickCount) {
    ExperimentPlayer player;
    auto data = makeValidData();
    data.meta.tick_count = 20000000;
    EXPECT_FALSE(player.Load(data));
}

TEST(ExperimentPlayerTest, LoadEmptyName) {
    ExperimentPlayer player;
    auto data = makeValidData();
    data.meta.name.clear();
    EXPECT_FALSE(player.Load(data));
}

TEST(ExperimentPlayerTest, LoadNoProbes) {
    ExperimentPlayer player;
    auto data = makeValidData();
    data.probes.clear();
    EXPECT_FALSE(player.Load(data));
}

TEST(ExperimentPlayerTest, LoadFrameCountMismatch) {
    ExperimentPlayer player;
    auto data = makeValidData();
    data.frames.pop_back();  // break the stride
    EXPECT_FALSE(player.Load(data));
}

TEST(ExperimentPlayerTest, LoadZeroFrameStride) {
    ExperimentPlayer player;
    auto data = makeValidData();
    data.frame_stride = 0;
    EXPECT_FALSE(player.Load(data));
}

// ── BuildCache + GetChannelValue ─────────────────────────────────────

TEST(ExperimentPlayerTest, GetChannelValueAfterLoad) {
    ExperimentPlayer player;
    auto data = makeValidData();
    ASSERT_TRUE(player.Load(data));

    // GetChannelValue accesses the frames array directly
    // Frame 0, probe 0, channel 0 (Vm): value = -65.0 + 0*5 = -65.0
    float v = player.GetChannelValue(0, 0, 0);
    EXPECT_FLOAT_EQ(v, -65.0f);

    // Frame 5, probe 0, channel 0: value = -65.0 + 5*5 = -40.0
    v = player.GetChannelValue(5, 0, 0);
    EXPECT_FLOAT_EQ(v, -40.0f);
}

TEST(ExperimentPlayerTest, GetChannelValueOutOfBounds) {
    ExperimentPlayer player;
    auto data = makeValidData();
    ASSERT_TRUE(player.Load(data));

    float v = player.GetChannelValue(999, 0, 0);
    EXPECT_FLOAT_EQ(v, 0.0f);

    v = player.GetChannelValue(0, 999, 0);
    EXPECT_FLOAT_EQ(v, 0.0f);

    v = player.GetChannelValue(0, 0, 999);
    EXPECT_FLOAT_EQ(v, 0.0f);
}

TEST(ExperimentPlayerTest, UnloadClearsState) {
    ExperimentPlayer player;
    auto data = makeValidData();
    ASSERT_TRUE(player.Load(data));
    player.Unload();
    float v = player.GetChannelValue(0, 0, 0);
    EXPECT_FLOAT_EQ(v, 0.0f);
}
