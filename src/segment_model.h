// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// segment_model.h — вычисление модельной матрицы сегмента (чистая математика).
// Вынесено из viewport_3d.cpp для тестирования без OpenGL/ImGui зависимостей.
#pragma once
#include "data_model.h"

namespace SegmentModel {
    // Вычисляет 4×4 модельную матрицу (column-major, 16 float) и радиус
    // для рендеринга сегмента. SOMA → сфера, остальные → цилиндр/фрустум.
    void Compute(const SegmentSnapshot& seg, float* out_model16, float& out_radius);
}
