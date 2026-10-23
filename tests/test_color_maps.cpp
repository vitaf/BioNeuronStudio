// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include <gtest/gtest.h>
#include "color_maps.h"

// ── VmToColor: граничные значения ───────────────────────────────────────
TEST(ColorMaps, VmToColorExtremes) {
    // < -80 мВ → Синий
    Color c = VmToColor(-90.0f);
    EXPECT_FLOAT_EQ(c.r, 0.0f);
    EXPECT_FLOAT_EQ(c.g, 0.0f);
    EXPECT_FLOAT_EQ(c.b, 1.0f);

    // > 0 мВ → Красный
    c = VmToColor(40.0f);
    EXPECT_FLOAT_EQ(c.r, 1.0f);
    EXPECT_FLOAT_EQ(c.g, 0.0f);
    EXPECT_FLOAT_EQ(c.b, 0.0f);
}

TEST(ColorMaps, VmToColorAlphaAlwaysOne) {
    for (float v = -100.0f; v <= 50.0f; v += 10.0f) {
        Color c = VmToColor(v);
        EXPECT_FLOAT_EQ(c.a, 1.0f);
    }
}

// ── IonToColor: границы ─────────────────────────────────────────────────
TEST(ColorMaps, IonToColorRange) {
    // Минимум → Зелёный
    Color c = IonToColor(5.0f, 5.0f, 150.0f);
    EXPECT_FLOAT_EQ(c.r, 0.0f);
    EXPECT_FLOAT_EQ(c.g, 1.0f);
    EXPECT_FLOAT_EQ(c.b, 0.0f);

    // Максимум → Красный
    c = IonToColor(150.0f, 5.0f, 150.0f);
    EXPECT_FLOAT_EQ(c.r, 1.0f);
    EXPECT_FLOAT_EQ(c.g, 0.0f);
    EXPECT_FLOAT_EQ(c.b, 0.0f);

    // Середина → Жёлтый
    c = IonToColor(77.5f, 5.0f, 150.0f);
    EXPECT_NEAR(c.r, 1.0f, 0.01f);
    EXPECT_NEAR(c.g, 1.0f, 0.01f);
    EXPECT_NEAR(c.b, 0.0f, 0.01f);
}

// ── SegmentTypeColor: структурные цвета ─────────────────────────────────
TEST(ColorMaps, SegmentTypeColors) {
    Color dend = SegmentTypeColor(SegmentType::DENDRITE);
    EXPECT_GT(dend.b, dend.r);  // Синий > Красный

    Color soma = SegmentTypeColor(SegmentType::SOMA);
    EXPECT_GT(soma.r, soma.b);  // Красный > Синий

    Color axon = SegmentTypeColor(SegmentType::AXON);
    EXPECT_GT(axon.r, axon.b);  // Жёлтый = r + g высокие
    EXPECT_GT(axon.g, axon.b);

    Color pre = SegmentTypeColor(SegmentType::PRESYNAPSE);
    EXPECT_GT(pre.g, pre.r);    // Зелёный

    Color post = SegmentTypeColor(SegmentType::POSTSYNAPSE);
    EXPECT_GT(post.r, post.g);  // Фиолетовый = r + b высокие
    EXPECT_GT(post.b, post.g);
}

// ── GetSegmentColor: структурный режим ──────────────────────────────────
TEST(ColorMaps, GetSegmentColorStructural) {
    SegmentSnapshot seg{};
    seg.type = SegmentType::AXON;
    Color c = GetSegmentColor(seg, VisualMode::VIS_STRUCTURAL, 0, 0);
    // Аксон = жёлтый
    EXPECT_GT(c.r, 0.5f);
    EXPECT_GT(c.g, 0.5f);
    EXPECT_LT(c.b, 0.5f);
}

// ── GetSegmentColor: V_m heatmap ─────────────────────────────────────────
TEST(ColorMaps, GetSegmentColorVmHeatmap) {
    SegmentSnapshot seg{};
    seg.V_m = -90.0f;
    Color c = GetSegmentColor(seg, VisualMode::VIS_VM_HEATMAP, 0, 0);
    EXPECT_FLOAT_EQ(c.b, 1.0f);  // Синий

    seg.V_m = 30.0f;
    c = GetSegmentColor(seg, VisualMode::VIS_VM_HEATMAP, 0, 0);
    EXPECT_FLOAT_EQ(c.r, 1.0f);  // Красный
}

// ── NtToColor: границы ──────────────────────────────────────────────────
TEST(ColorMaps, NtToColorRange) {
    Color c = NtToColor(0.0f, 1.0f);
    EXPECT_FLOAT_EQ(c.g, 1.0f);  // Минимум = зелёный

    c = NtToColor(1.0f, 1.0f);
    EXPECT_FLOAT_EQ(c.r, 1.0f);  // Максимум = красный
}
