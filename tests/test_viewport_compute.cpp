// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// Тесты SegmentModel::Compute — фикс stack-use-after-scope (U11).
#include <gtest/gtest.h>
#include "segment_model.h"
#include "data_model.h"
#include <cmath>

static SegmentSnapshot make_seg(uint32_t id, SegmentType type,
                                  float x, float y, float z,
                                  float dx, float dy, float dz,
                                  float len, float r) {
    SegmentSnapshot s = {};
    s.id = id;
    s.type = type;
    s.position = {x, y, z};
    s.direction = {dx, dy, dz};
    s.length = len;
    s.radius = r;
    s.V_m = -65.0f;
    return s;
}

// ═══════════════════════════════════════════════════════════════════════════════
// SOMA: сфера — модель = translate(center) * scale(radius)
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ViewportCompute, Soma_NoNaN) {
    auto seg = make_seg(1, SegmentType::SOMA, 10, 20, 30, 0, 1, 0, 5, 3);
    float model[16];
    float radius;
    SegmentModel::Compute(seg, model, radius);

    // Радиус для сомы — 1.0 (шейдер сам масштабирует)
    EXPECT_FLOAT_EQ(radius, 1.0f);

    // Все 16 элементов матрицы — конечные числа
    for (int i = 0; i < 16; i++) {
        EXPECT_TRUE(std::isfinite(model[i])) << "model[" << i << "] = " << model[i];
    }

    // Позиция — центр сомы (a, не mid)
    // Матрица column-major: translation в столбце 3
    EXPECT_FLOAT_EQ(model[12], 10.0f);  // x
    EXPECT_FLOAT_EQ(model[13], 20.0f);  // y
    EXPECT_FLOAT_EQ(model[14], 30.0f);  // z
}

TEST(ViewportCompute, Soma_ScaleApplied) {
    auto seg = make_seg(2, SegmentType::SOMA, 0, 0, 0, 0, 1, 0, 5, 5);
    float model[16];
    float radius;
    SegmentModel::Compute(seg, model, radius);

    // Масштаб — radius=5 по всем осям
    // Диагональ scale: model[0]=5, model[5]=5, model[10]=5
    EXPECT_NEAR(model[0],  5.0f, 0.001f);
    EXPECT_NEAR(model[5],  5.0f, 0.001f);
    EXPECT_NEAR(model[10], 5.0f, 0.001f);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Не-SOMA (DENDRITE): цилиндр — модель = translate(mid) * rotate * scale(1, len, 1)
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ViewportCompute, Dendrite_NoNaN) {
    auto seg = make_seg(3, SegmentType::DENDRITE, 0, 0, 0, 0, 1, 0, 10, 1);
    float model[16];
    float radius;
    SegmentModel::Compute(seg, model, radius);

    // Радиус — оригинальный
    EXPECT_FLOAT_EQ(radius, 1.0f);

    // Все 16 элементов — конечные
    for (int i = 0; i < 16; i++) {
        EXPECT_TRUE(std::isfinite(model[i])) << "model[" << i << "] = " << model[i];
    }
}

TEST(ViewportCompute, Dendrite_LengthScale) {
    // Вертикальный дендрит (0,1,0), длина 10
    auto seg = make_seg(4, SegmentType::DENDRITE, 5, 0, 0, 0, 1, 0, 10, 0.5f);
    float model[16];
    float radius;
    SegmentModel::Compute(seg, model, radius);

    // Y-компонент масштаба = length = 10
    // Так как направление (0,1,0) совпадает с yAxis(0,1,0), поворота нет
    // model[5] = scale Y = 10
    EXPECT_NEAR(model[5], 10.0f, 0.001f);
}

TEST(ViewportCompute, Dendrite_TiltedAxis) {
    // Дендрит под углом 45° в XZ
    float d = 0.70710678f;  // 1/sqrt(2)
    auto seg = make_seg(5, SegmentType::DENDRITE, 0, 0, 0, d, 0, d, 10, 1);
    float model[16];
    float radius;
    SegmentModel::Compute(seg, model, radius);

    EXPECT_FLOAT_EQ(radius, 1.0f);
    // Все 16 элементов — конечные (поворот не должен дать NaN)
    for (int i = 0; i < 16; i++) {
        EXPECT_TRUE(std::isfinite(model[i])) << "model[" << i << "] = " << model[i];
    }
    // Модельная матрица не identity (есть поворот)
    bool not_identity = false;
    for (int i = 0; i < 16; i++) {
        float expected = (i % 5 == 0) ? 1.0f : 0.0f;
        if (fabsf(model[i] - expected) > 0.001f) { not_identity = true; break; }
    }
    EXPECT_TRUE(not_identity) << "Матрица должна содержать поворот";
}

// ═══════════════════════════════════════════════════════════════════════════════
// Граничные случаи
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ViewportCompute, ZeroLength) {
    auto seg = make_seg(6, SegmentType::DENDRITE, 0, 0, 0, 0, 1, 0, 0, 1);
    float model[16];
    float radius;
    SegmentModel::Compute(seg, model, radius);

    // Длина 0 → len = 0.0001f (clamp в коде)
    // Без краша, без NaN
    for (int i = 0; i < 16; i++) {
        EXPECT_TRUE(std::isfinite(model[i])) << "model[" << i << "] = " << model[i];
    }
}

TEST(ViewportCompute, ZeroRadius) {
    auto seg = make_seg(7, SegmentType::SOMA, 0, 0, 0, 0, 1, 0, 5, 0);
    float model[16];
    float radius;
    SegmentModel::Compute(seg, model, radius);

    // radius=0 → scale=0 по всем осям, матрица допустима
    for (int i = 0; i < 16; i++) {
        EXPECT_TRUE(std::isfinite(model[i])) << "model[" << i << "] = " << model[i];
    }
}

TEST(ViewportCompute, NegativeDirection) {
    auto seg = make_seg(8, SegmentType::DENDRITE, 0, 0, 0, 0, -1, 0, 5, 1);
    float model[16];
    float radius;
    SegmentModel::Compute(seg, model, radius);

    // Отрицательное направление — поворот на 180°
    for (int i = 0; i < 16; i++) {
        EXPECT_TRUE(std::isfinite(model[i])) << "model[" << i << "] = " << model[i];
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Множественные вызовы — проверка на утечку/повреждение стека
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ViewportCompute, MultipleCallsNoCorruption) {
    float model[16];
    float radius;

    for (int i = 0; i < 100; i++) {
        auto seg = make_seg(i + 1,
            (i % 2 == 0) ? SegmentType::SOMA : SegmentType::DENDRITE,
            (float)(i * 2), (float)(i * 3), (float)(i * 5),
            0.0f, 1.0f, 0.0f,
            (float)(5 + i % 10), (float)(0.5f + i % 3));
        SegmentModel::Compute(seg, model, radius);
        for (int j = 0; j < 16; j++)
            ASSERT_TRUE(std::isfinite(model[j])) << "call " << i << " model[" << j << "]";
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Воспроизведение бага U11: value_ptr на временном объекте
// До фикса: segfault после ~10 вызовов с SOMA на Release-сборке.
// После фикса: всегда корректная матрица.
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ViewportCompute, U11_Regression_TemporaryValuePtr) {
    // Именно этот код в ComputeSegmentModel раньше давал stack-use-after-scope:
    //   const float* src = glm::value_ptr(glm::translate(mat4(1.0f), center) * rotScale);
    // Временная матрица уничтожалась, src становился висячим указателем.
    float model[16];
    float radius;

    // 500 вызовов с SOMA — достаточно чтобы проявить повреждение стека
    for (int i = 0; i < 500; i++) {
        auto seg = make_seg((uint32_t)i, SegmentType::SOMA,
                             (float)i, (float)(i * 2), (float)(i * 3),
                             0.0f, 1.0f, 0.0f,
                             (float)(1 + i % 5), (float)(0.5f + (i % 10) * 0.5f));
        SegmentModel::Compute(seg, model, radius);

        // Базовая проверка: матрица не NaN
        for (int j = 0; j < 16; j++) {
            ASSERT_TRUE(std::isfinite(model[j]))
                << "U11 regression: NaN at iteration " << i << " element " << j;
        }
        // Позиция сомы — в столбце 3 (translation)
        ASSERT_FLOAT_EQ(model[12], (float)i);
        ASSERT_FLOAT_EQ(model[13], (float)(i * 2));
        ASSERT_FLOAT_EQ(model[14], (float)(i * 3));
    }
}
