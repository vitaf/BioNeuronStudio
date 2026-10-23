// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_sensors.h — сенсорный слой головастика
// Преобразует внешние стимулы (тактильный, световой, голод, поток) в активацию нейронов.

#pragma once
#include "tadpole_types.h"
#include "../../data_model.h"
#include "tadpole_body_3d.h"
#include "tadpole_habitat_3d.h"
#include <vector>
#include <functional>
#include <glm/glm.hpp>

class TadpoleBody3D; // forward

class TadpoleSensors {
public:
    TadpoleSensors() = default;

    // ── Тактильный стимул ──────────────────────────────────────────────────
    // Позиция и интенсивность касания (0..1). Активирует ближайшие RB-нейроны.
    void apply_tactile(Vec3 world_pos, float intensity, NetworkModel* network);

    // ── Световой стимул ────────────────────────────────────────────────────
    // Источник света: позиция, интенсивность (0..1).
    // Активирует пинеальные фоторецепторы с falloff 1/r².
    void apply_light(Vec3 light_pos, float intensity, NetworkModel* network);

    // ── Голод ──────────────────────────────────────────────────────────────
    // Мониторит средний ATP_level и активирует гипоталамические нейроны.
    void update_hunger(NetworkModel* network, float dt);

    // ── Водный поток ───────────────────────────────────────────────────────
    // Направление и скорость потока воды. Активирует RB-нейроны вдоль тела.
    void apply_flow(Vec3 flow_dir, float velocity, NetworkModel* network);

    // ── Слух/вибрация (аудиотаксис) ───────────────────────────────────────
    // Источник звука: позиция, частота, амплитуда. Активирует AUDITORY_SENSOR.
    void apply_auditory(const glm::vec3& source_pos, float frequency, float amplitude,
                        NetworkModel* network, TadpoleBody3D& body);

    // ── Вестибулярный аппарат: гравитация + ускорение ─────────────────────
    void apply_vestibular(const glm::vec3& gravity, const glm::vec3& body_vel,
                          float heading, float prev_heading, float dt,
                          NetworkModel* network, TadpoleBody3D& body);

    // ── Рецептивные версии (используют рецептивный аппарат 3D-тела) ───────
    void apply_receptive_touch(const glm::vec3& world_pos, float intensity,
                               NetworkModel* network, TadpoleBody3D& body);
    void apply_receptive_light(const glm::vec3& light_pos, float intensity,
                               NetworkModel* network, TadpoleBody3D& body,
                               TadpoleHabitat3D* habitat = nullptr);
    void apply_lateral_line(const glm::vec3& flow_dir, float velocity,
                            NetworkModel* network, TadpoleBody3D& body);
    void apply_olfactory(NetworkModel* network, TadpoleBody3D& body,
                         const std::vector<TadpoleHabitat3D::FoodParticle>& food,
                         float swim_phase = 0.0f);

    // ── Параметры ──────────────────────────────────────────────────────────
    float tactile_radius  = 30.0f;   // радиус тактильной чувствительности (мкм)
    float tactile_vm_shift = 15.0f;  // сдвиг V_m при касании (мВ) — гарантирует спайк RB
    float light_falloff    = 0.01f;  // коэффициент затухания света
    float hunger_threshold = 0.3f;   // порог ATP для голода (норм. 0..1)
    float flow_sensitivity = 0.5f;   // чувствительность к потоку

    // Отладочная информация
    float current_tactile_intensity_ = 0.0f;
    float current_light_intensity_   = 0.0f;
    float current_hunger_level_      = 0.0f;

    // Коллбэк механо-стимула (task #46): значение → state[state_idx] модификатора.
    // (segment_id, mod_type, state_idx, value) → SimulationBridge::addMechanoStimulus.
    // Устанавливается из TadpoleEmulation::step().
    std::function<void(uint32_t, uint8_t, int, float)> on_set_modifier_state;

private:
    // Поиск сегментов определённого типа нейрона по DV-позиции
    std::vector<int> find_neurons_by_dv(NetworkModel* network, float dv_min, float dv_max);
};
