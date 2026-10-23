// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_emulation.h — эмуляция головастика: связывает сенсоры, тело, среду и симуляцию

#pragma once
#include "tadpole_types.h"
#include "tadpole_sensors.h"
#include "tadpole_body_3d.h"
#include "tadpole_habitat_3d.h"
#include "tadpole_myotome.h"
#include "../../emulation_base.h"
#include <functional>

class TadpoleEmulation : public ExternalEmulation {
public:
    TadpoleEmulation();
    ~TadpoleEmulation() override;

    void init() override;
    void step(float dt, NetworkModel* network) override;
    void render_visualization() override;
    void shutdown() override;

    // 3D-рендеринг тела и среды во вьюпорте
    void Render3D(const glm::mat4& view, const glm::mat4& proj);

    // Параметры
    TadpoleGenerationParams gen_params;
    bool show_body = true;
    bool show_habitat = true;
    bool debug_lock_body = false;  // отладка: тело всегда в начале координат

    // Сенсоры и тело (публичные для внешнего управления)
    TadpoleSensors     sensors;
    TadpoleBody3D      body;
    TadpoleHabitat3D   habitat;
    TadpoleMyotomeModel myotome;

    bool use_myotome_model = true;            // true = миотом вместо кинематической синусоиды
    bool use_proprioceptive_feedback = true;  // true = stretch-рецепторы вместо MN→RB I_clamp

    float swim_frequency_ = 15.0f;  // Гц (public для UI)
    bool initialized_ = false;       // public: ленивая инициализация GL из SceneRenderFunc

    // Онтогенез: рост сегментов в процессе симуляции
    bool ontogenesis_enabled = false;
    int  current_segments_ = 2;
    int  target_segments_ = 10;
    int  ticks_per_growth_ = 5000;
    int  ticks_since_growth_ = 0;

    // Коллбэк для перезагрузки симуляции Core после роста онтогенеза
    std::function<void()> on_network_grown;

    // Коллбэк для применения стимула через Core (segment_id, amplitude_pA, duration_ms)
    std::function<void(uint32_t, float, float)> on_apply_stimulus;

    // Коллбэк для voltage clamp через Core (segment_id, target_mV, duration_ms)
    std::function<void(uint32_t, float, float)> on_apply_clamp;

    // Коллбэк механо-стимула (task #46): значение → state[state_idx] модификатора
    // (segment_id, mod_type, state_idx, value) → SimulationBridge::addMechanoStimulus
    std::function<void(uint32_t, uint8_t, int, float)> on_set_modifier_state;

    // CPG kick-start
    bool  kickstart_done_ = false;
    float kickstart_intensity_ = 0.9f;
    float last_cycle_ = -1.0f;  // для детекта фазовых переходов (одна стимуляция на фазу)

    // Сенсорная обратная связь
    int sensory_feedback_ticks_ = 0;

    // Голодовая мотивация
    bool  initial_atp_set_ = false;
    float hunger_level_ = 0.0f;
    int   hunger_drive_ticks_ = 0;
    int   tonic_drive_ticks_ = 0;     // тонический драйв dIN (каждые 5 тиков)
    int   sensory_noise_ticks_ = 0;   // фоновый шум сенсорных нейронов

    // Моторный выход: авто-привязка
    bool motor_wired_ = false;
    void auto_wire_motor_output(NetworkModel* network);

    // Данные графика роста
    std::vector<float> growth_history_ticks;
    std::vector<float> growth_history_segments;
    std::vector<float> growth_history_active;
    int max_growth_points_ = 2000;
    int growth_record_counter_ = 0;

    // Сброс состояния онтогенеза при новом запуске
    void reset_ontogenesis_state();

    // Доступ к внутреннему таймеру для тестов
    float get_elapsed() const { return elapsed_; }

private:
    float elapsed_ = 0.0f;
    // Физическая модель плавания
    float speed_ = 0.0f;              // текущая скорость (инерция)
    float body_mass_ = 10.0f;         // масса тела (нормирована под физику)
    float drag_coeff_ = 0.3f;         // к-т лобового сопротивления
    float thrust_efficiency_ = 1.0f;  // эффективность ундуляции→тяга
    float thrust_gain_ = 5000.0f;     // масштабирование thrust миотома → сила (калибровка)
    float turn_gain_ = 0.05f;         // масштабирование turn_torque миотома → угловое ускорение
    // Вестибулярный трекинг
    float prev_heading_ = 0.0f;
    glm::vec3 prev_body_pos_ = {0, 0, 0};
    float dt_sec_ = 0.01f;            // dt в секундах (из emulation tick)
    // breath_timer заменён на RESP_CPG нейронный ритм-генератор дыхания (R1)
};
