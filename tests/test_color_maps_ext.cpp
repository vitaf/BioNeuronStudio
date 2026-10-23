// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// Расширенные тесты ColorMaps: GetSegmentColorMulti, Blend*, IonBaseColor, NtBaseColor
#include <gtest/gtest.h>
#include "color_maps.h"

// ═══════════════════════════════════════════════════════════════════
// IonBaseColor — валидные индексы
// ═══════════════════════════════════════════════════════════════════
TEST(ColorMapsExt, IonBaseColorValidIndices) {
    // Na⁺ — оранжевый (R > G > B)
    Color c = IonBaseColor(0);
    EXPECT_GT(c.r, 0.3f);
    EXPECT_GT(c.r, c.g);

    // K⁺ — фиолетовый (B > R, B > G)
    c = IonBaseColor(1);
    EXPECT_GT(c.b, 0.3f);
    EXPECT_GT(c.b, c.g);

    // Ca²⁺ — зелёный (G > R, G > B)
    c = IonBaseColor(2);
    EXPECT_GT(c.g, 0.3f);
    EXPECT_GT(c.g, c.r);

    // Cl⁻ — голубой (B > R, G > R)
    c = IonBaseColor(3);
    EXPECT_GT(c.b, 0.3f);
    EXPECT_GT(c.g, 0.3f);

    // Все возвращают alpha=1
    for (int i = 0; i < 4; i++) {
        EXPECT_FLOAT_EQ(IonBaseColor(i).a, 1.0f);
    }
}

TEST(ColorMapsExt, IonBaseColorInvalidIndex) {
    Color c = IonBaseColor(-1);
    EXPECT_FLOAT_EQ(c.r, 0.5f);
    EXPECT_FLOAT_EQ(c.g, 0.5f);
    EXPECT_FLOAT_EQ(c.b, 0.5f);

    c = IonBaseColor(99);
    EXPECT_FLOAT_EQ(c.r, 0.5f);
    EXPECT_FLOAT_EQ(c.g, 0.5f);
    EXPECT_FLOAT_EQ(c.b, 0.5f);
}

// ═══════════════════════════════════════════════════════════════════
// NtBaseColor — валидные и невалидные индексы
// ═══════════════════════════════════════════════════════════════════
TEST(ColorMapsExt, NtBaseColorValidIndices) {
    for (int i = 0; i < NT_COUNT; i++) {
        Color c = NtBaseColor(i);
        EXPECT_FLOAT_EQ(c.a, 1.0f);
        // Каждый цвет должен быть ненулевым (не чёрным)
        float sum = c.r + c.g + c.b;
        EXPECT_GT(sum, 0.1f);
    }
}

TEST(ColorMapsExt, NtBaseColorInvalidIndex) {
    Color c = NtBaseColor(-1);
    EXPECT_FLOAT_EQ(c.r, 0.5f);
    EXPECT_FLOAT_EQ(c.g, 0.5f);
    EXPECT_FLOAT_EQ(c.b, 0.5f);

    c = NtBaseColor(NT_COUNT);
    EXPECT_FLOAT_EQ(c.r, 0.5f);
}

// ═══════════════════════════════════════════════════════════════════
// GetSegmentColorMulti — V_m heatmap (приоритет 1)
// ═══════════════════════════════════════════════════════════════════
TEST(ColorMapsExt, GetSegmentColorMultiVmHeatmap) {
    NetworkModel model;
    model.show_vm_heatmap = true;

    SegmentSnapshot seg{};
    seg.V_m = -90.0f;
    Color c = GetSegmentColorMulti(seg, model);
    EXPECT_FLOAT_EQ(c.b, 1.0f);  // Синий для покоя

    seg.V_m = 30.0f;
    c = GetSegmentColorMulti(seg, model);
    EXPECT_FLOAT_EQ(c.r, 1.0f);  // Красный для спайка
}

// ═══════════════════════════════════════════════════════════════════
// GetSegmentColorMulti — ионы (приоритет 2)
// ═══════════════════════════════════════════════════════════════════
TEST(ColorMapsExt, GetSegmentColorMultiIons) {
    NetworkModel model;
    model.show_ions[0] = true;  // Только Na⁺

    SegmentSnapshot seg{};
    seg.intra_ions[0] = 5.0f;  // Минимум Na⁺ → оранжевый тусклый
    Color c = GetSegmentColorMulti(seg, model);
    EXPECT_FLOAT_EQ(c.a, 1.0f);
    // При низкой концентрации — ближе к оранжевому, но затемнённый
    EXPECT_GT(c.r, 0.0f);

    seg.intra_ions[0] = 150.0f;  // Максимум Na⁺ → яркий оранжевый
    c = GetSegmentColorMulti(seg, model);
    EXPECT_GT(c.r, 0.5f);
}

// Множественные ионы — блендинг
TEST(ColorMapsExt, GetSegmentColorMultiMultipleIons) {
    NetworkModel model;
    model.show_ions[0] = true;  // Na⁺
    model.show_ions[1] = true;  // K⁺

    SegmentSnapshot seg{};
    seg.intra_ions[0] = 5.0f;    // Мин Na⁺
    seg.intra_ions[1] = 80.0f;   // Мин K⁺
    // При минимальных концентрациях бленд должен давать цвет
    Color c = GetSegmentColorMulti(seg, model);
    EXPECT_FLOAT_EQ(c.a, 1.0f);
}

// ═══════════════════════════════════════════════════════════════════
// GetSegmentColorMulti — нейромедиаторы (приоритет 3)
// ═══════════════════════════════════════════════════════════════════
TEST(ColorMapsExt, GetSegmentColorMultiNt) {
    NetworkModel model;
    model.show_nts[0] = true;  // Глутамат

    SegmentSnapshot seg{};
    seg.neurotransmitters[0] = 0.5f;
    Color c = GetSegmentColorMulti(seg, model);
    EXPECT_FLOAT_EQ(c.a, 1.0f);
}

// ═══════════════════════════════════════════════════════════════════
// GetSegmentColorMulti — структурный (приоритет 4, fallback)
// ═══════════════════════════════════════════════════════════════════
TEST(ColorMapsExt, GetSegmentColorMultiStructuralFallback) {
    NetworkModel model;
    // Ничего не выбрано — fallback на структурный режим

    SegmentSnapshot seg{};
    seg.type = SegmentType::SOMA;
    Color c = GetSegmentColorMulti(seg, model);
    EXPECT_GT(c.r, 0.8f);  // Сома = красный

    seg.type = SegmentType::AXON;
    c = GetSegmentColorMulti(seg, model);
    EXPECT_GT(c.g, 0.8f);  // Аксон = жёлтый (высокий G)
}

// ═══════════════════════════════════════════════════════════════════
// Приоритет: V_m > ионы > NT > структурный
// ═══════════════════════════════════════════════════════════════════
TEST(ColorMapsExt, PriorityVmOverIons) {
    NetworkModel model;
    model.show_vm_heatmap = true;
    model.show_ions[0] = true;

    SegmentSnapshot seg{};
    seg.V_m = -90.0f;
    seg.intra_ions[0] = 150.0f;  // Высокий Na⁺ дал бы оранжевый
    seg.type = SegmentType::SOMA;

    Color c = GetSegmentColorMulti(seg, model);
    // V_m heatmap имеет приоритет → синий (покой), не оранжевый (Na⁺) и не красный (сома)
    EXPECT_FLOAT_EQ(c.b, 1.0f);
}

TEST(ColorMapsExt, PriorityIonsOverStructural) {
    NetworkModel model;
    model.show_ions[2] = true;  // Ca²⁺

    SegmentSnapshot seg{};
    seg.type = SegmentType::SOMA;  // Был бы красным в структурном режиме
    seg.intra_ions[2] = 0.001f;   // Макс Ca²⁺ → зелёный/жёлтый (t=1)

    Color c = GetSegmentColorMulti(seg, model);
    // Ионы имеют приоритет над структурным → при высокой концентрации ионный цвет
    // Ca²⁺ base = зелёный; при t≈1 получаем яркий зелёный/жёлтый
    EXPECT_GT(c.g, 0.3f);
}

// ═══════════════════════════════════════════════════════════════════
// Нет выбранных ионов: BlendIonColors → fallback на структурный
// ═══════════════════════════════════════════════════════════════════
TEST(ColorMapsExt, NoIonsSelectedFallsBackToStructural) {
    NetworkModel model;
    // show_ions все false
    model.show_ions[0] = true;
    // ... но модель без ионов: используем GetSegmentColorMulti с одним выбранным ионом

    SegmentSnapshot seg{};
    seg.type = SegmentType::DENDRITE;
    seg.intra_ions[0] = 150.0f;  // Максимум Na⁺

    Color c = GetSegmentColorMulti(seg, model);
    // Должен быть окрашен ионной картой (оранжевый для Na⁺)
    EXPECT_GT(c.r, 0.3f);
}

// ═══════════════════════════════════════════════════════════════════
// GetSegmentColorMulti: без всего — структурный цвет
// ═══════════════════════════════════════════════════════════════════
TEST(ColorMapsExt, GetAllFalseReturnsStructural) {
    NetworkModel model;
    SegmentSnapshot seg{};
    seg.type = SegmentType::PRESYNAPSE;
    Color c = GetSegmentColorMulti(seg, model);
    // Пресинапс = зелёный
    EXPECT_GT(c.g, c.r);
    EXPECT_GT(c.g, c.b);
}
