// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// drosophila_behavior.h — поведение личинки: моторный выход → смещение/поворот/C-bend.
// Замыкает петлю на уровне «мышцы → поведение». Мышцы — имитация механики (6.3,
// MuscleFiber/GluRIIA); поведение — интерпретация сокращения в 2D (лево/право):
//   · перистальтика (симметричное сокращение) → продвижение вперёд;
//   · C-bend (асимметрия лево/право) → поворот (escape-ответ на касание).

#pragma once
#include "drosophila_motor.h"
#include <vector>

namespace Drosophila {

// Поведение личинки: 2D (лево/право) мышцы A1–A8 → смещение + поворот.
class LarvaBehavior {
public:
    void Init() {
        left_.Init(LARVA_N_SEGMENTS);
        right_.Init(LARVA_N_SEGMENTS);
        head_x_ = 0.0f;
        heading_ = 0.0f;
    }

    // Обновить по глутамату МН левой/правой стороны (отн. ед.).
    // dt_ms — шаг мышц (мс), dt_s — шаг поведения (с).
    void Step(const float* left_glu, const float* right_glu, float dt_ms, float dt_s) {
        left_.Step(left_glu, dt_ms);
        right_.Step(right_glu, dt_ms);
        float mean = 0.5f * (meanContraction(left_) + meanContraction(right_));
        float asym = meanContraction(left_) - meanContraction(right_);
        head_x_ += mean * CRAWL_SPEED_UM_S * dt_s;      // перистальтика → вперёд
        heading_ += asym * TURN_RATE_RAD_S * dt_s;      // C-bend → поворот
    }

    float head_displacement() const { return head_x_; }
    float heading() const { return heading_; }

private:
    static float meanContraction(const MotorPeristalsis& m) {
        float s = 0.0f;
        for (int i = 0; i < m.size(); i++) s += m.contraction(i);
        return m.size() ? s / (float)m.size() : 0.0f;
    }

    MotorPeristalsis left_, right_;
    float head_x_ = 0.0f;   // продвижение (мкм)
    float heading_ = 0.0f;  // поворот (рад)

    // Имитация механики (скорость ползания ~0.5 мм/с, быстрый C-bend).
    static constexpr float CRAWL_SPEED_UM_S = 500.0f;
    static constexpr float TURN_RATE_RAD_S = 3.0f;
};

}  // namespace Drosophila
