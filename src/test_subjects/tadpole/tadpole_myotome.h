// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_myotome.h — сегментарная модель мышц хвоста головастика
// Каждый миотом соответствует спинальному сегменту CPG.
// MN активация → сокращение → момент в суставе → изгиб хвоста → тяга.

#pragma once
#include <vector>
#include <cmath>
#include <glm/glm.hpp>

struct MyotomeConfig {
    int   num_segments     = 16;
    float segment_length   = 3.75f;   // длина сегмента (мировые ед. = мкм)
    float contract_gain    = 0.12f;   // MN→torque коэффициент
    float asym_gain        = 0.04f;   // L/R асимметрия → torque поворота
    float joint_stiffness  = 0.6f;    // пассивная жёсткость (возврат к прямому)
    float joint_damping    = 0.25f;   // вязкое демпфирование
    float drag_coeff       = 0.015f;  // коэффициент лобового сопротивления сегмента
    float lateral_drag_ratio = 3.5f;  // боковое сопротивление / лобовое
    float max_angle        = 0.8f;    // максимальный угол сустава (рад, ~45°)
};

struct MyotomeSegment {
    float joint_angle      = 0.0f;  // текущий угол сустава (рад)
    float angular_velocity = 0.0f;  // угловая скорость (рад/с)
    float torque           = 0.0f;  // суммарный момент
    float mn_left          = 0.0f;  // левая MN активация (0..1)
    float mn_right         = 0.0f;  // правая MN активация (0..1)
};

class TadpoleMyotomeModel {
public:
    TadpoleMyotomeModel() = default;

    void Init(int n_segments = 16);
    void Step(float dt,
              const float* left_mn_act,   // [n_segments]
              const float* right_mn_act,  // [n_segments]
              float body_speed);

    // Доступ к результатам
    int num_segments() const { return cfg_.num_segments; }
    const std::vector<MyotomeSegment>& segments() const { return segs_; }
    const std::vector<float>& joint_angles() const { return joint_angles_; }
    const std::vector<glm::vec3>& segment_positions() const { return positions_; }
    float total_thrust() const { return thrust_; }
    float total_turn_torque() const { return turn_torque_; }

    // Для P3: кривизна/растяжение в сегменте (0..1)
    float stretch_amplitude(int seg_idx) const;

    MyotomeConfig cfg_;

private:
    std::vector<MyotomeSegment> segs_;
    std::vector<float> joint_angles_;     // углы суставов в body-local координатах
    std::vector<glm::vec3> positions_;    // body-local позиции центров сегментов
    float thrust_      = 0.0f;
    float turn_torque_ = 0.0f;

    void ComputeJointAngles(float dt, float body_speed);
    void ComputePositions();
    void ComputeThrust(float body_speed, float dt);
};
