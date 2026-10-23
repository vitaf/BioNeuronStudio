// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "tadpole_myotome.h"
#include <algorithm>
#include <cmath>

void TadpoleMyotomeModel::Init(int n_segments) {
    cfg_.num_segments = n_segments;
    segs_.resize(n_segments);
    joint_angles_.resize(n_segments);
    positions_.resize(n_segments + 1); // +1 для кончика хвоста
    // Инициализация: прямой хвост
    for (int i = 0; i < n_segments; i++) {
        segs_[i] = {};
        joint_angles_[i] = 0.0f;
    }
    for (int i = 0; i <= n_segments; i++)
        positions_[i] = {0, 0, 0};
    thrust_ = 0.0f;
    turn_torque_ = 0.0f;
}

void TadpoleMyotomeModel::Step(float dt,
                                const float* left_mn_act,
                                const float* right_mn_act,
                                float body_speed) {
    // Копируем MN активации в сегменты
    for (int i = 0; i < cfg_.num_segments; i++) {
        segs_[i].mn_left  = std::clamp(left_mn_act[i],  0.0f, 1.0f);
        segs_[i].mn_right = std::clamp(right_mn_act[i], 0.0f, 1.0f);
    }

    ComputeJointAngles(dt, body_speed);
    ComputePositions();
    ComputeThrust(body_speed, dt);
}

void TadpoleMyotomeModel::ComputeJointAngles(float dt, float body_speed) {
    const float L = cfg_.segment_length;
    // Момент инерции сегмента: I ≈ mL²/12.
    // Масса сегмента ~ объём цилиндра × плотность воды (~1 г/см³).
    // r ≈ 0.5 мм = 0.05 см, L ≈ 0.375 мм = 0.0375 см → объём ≈ πr²L ≈ 2.95e-4 см³.
    // I ≈ 1e-3 г·см² — используем нормализованное значение.
    const float I_seg = 0.001f;

    for (int i = 0; i < cfg_.num_segments; i++) {
        auto& s = segs_[i];
        float mn_act = (s.mn_left + s.mn_right) * 0.5f;
        float asymmetry = s.mn_right - s.mn_left;

        // 1. Сократительный момент (от MN активации)
        float tau_contract = cfg_.contract_gain * mn_act * (1.0f - std::fabs(joint_angles_[i]) / cfg_.max_angle);

        // 2. Асимметричный момент (L/R разница → поворот)
        float tau_asym = cfg_.asym_gain * asymmetry;

        // 3. Пассивная жёсткость (возврат к прямому положению)
        float tau_stiffness = -cfg_.joint_stiffness * joint_angles_[i];

        // 4. Вязкое демпфирование
        float tau_damping = -cfg_.joint_damping * s.angular_velocity;

        // 5. Сопротивление воды (drag)
        // Боковая скорость сегмента относительно воды
        float v_lateral = body_speed * std::sin(joint_angles_[i]) + L * s.angular_velocity;
        float v_abs = std::fabs(v_lateral);
        float tau_drag = -cfg_.drag_coeff * cfg_.lateral_drag_ratio * v_lateral * v_abs;

        // Суммарный момент
        float tau_net = tau_contract + tau_asym + tau_stiffness + tau_damping + tau_drag;

        // Интеграция Эйлера
        float angular_accel = tau_net / I_seg;
        s.angular_velocity += angular_accel * dt;
        joint_angles_[i] += s.angular_velocity * dt;

        // Clamp
        joint_angles_[i] = std::clamp(joint_angles_[i], -cfg_.max_angle, cfg_.max_angle);
        s.torque = tau_net;
    }
}

void TadpoleMyotomeModel::ComputePositions() {
    const float L = cfg_.segment_length;
    // positions_[0] = начало хвоста (крепится к туловищу на (0,0,0) в body-local координатах)
    positions_[0] = {0.0f, 0.0f, 0.0f};

    float cumulative_angle = 0.0f;
    for (int i = 1; i <= cfg_.num_segments; i++) {
        cumulative_angle += joint_angles_[i - 1];
        // Хвост растёт вдоль локальной оси Z (назад от головы)
        positions_[i] = positions_[i - 1] + glm::vec3(
            L * std::sin(cumulative_angle),  // X — боковое смещение
            0.0f,                             // Y — без вертикального изгиба
            -L * std::cos(cumulative_angle)   // Z — назад (отрицательное Z = хвостовое направление)
        );
    }
}

void TadpoleMyotomeModel::ComputeThrust(float body_speed, float dt) {
    // Тяга от реактивных сил сопротивления воды
    // Принцип: каждый сегмент толкает воду → вода толкает сегмент обратно → тяга
    thrust_ = 0.0f;
    turn_torque_ = 0.0f;
    const float L = cfg_.segment_length;

    for (int i = 0; i < cfg_.num_segments; i++) {
        // Лобовое сопротивление сегмента (вдоль направления движения)
        float v_axial = body_speed * std::cos(joint_angles_[i]);
        float v_axial_abs = std::fabs(v_axial);
        float drag_axial = cfg_.drag_coeff * v_axial * v_axial_abs;

        // Реактивная тяга: сегмент всегда толкает воду НАЗАД (против движения тела),
        // независимо от направления свинга. |v_lateral| * |sin(angle)| — всегда вперёд.
        float v_lateral = L * segs_[i].angular_velocity;
        float thrust_from_seg = cfg_.drag_coeff * cfg_.lateral_drag_ratio *
                                 std::fabs(v_lateral) * std::fabs(std::sin(joint_angles_[i])) * L;
        thrust_ += thrust_from_seg;

        // Момент поворота: асимметрия боковых сил L/R → yaw
        // Дальние сегменты = больше рычаг. v_lateral несёт знак направления свинга.
        float lever_arm = L * (cfg_.num_segments - i);
        float lateral_force = cfg_.drag_coeff * cfg_.lateral_drag_ratio *
                               v_lateral * std::fabs(v_lateral);
        turn_torque_ += lateral_force * lever_arm;
    }

    // Нормировка: thrust должен быть ~0..5 в безразмерных единицах для TadpoleEmulation
    (void)dt;
}

float TadpoleMyotomeModel::stretch_amplitude(int seg_idx) const {
    if (seg_idx < 0 || seg_idx >= (int)joint_angles_.size()) return 0.0f;
    // Растяжение пропорционально кривизне (разнице углов)
    if (seg_idx == 0)
        return std::min(1.0f, std::fabs(joint_angles_[0]) * 1.5f);
    float curvature = joint_angles_[seg_idx] - joint_angles_[seg_idx - 1];
    return std::min(1.0f, std::fabs(curvature) * 1.5f);
}
