// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "emulation_base.h"
#include "data_model.h"
#include <string>
#include <vector>

// ── Эмуляция виртуального тела ──────────────────────────────────────────
// Сфера (тело) + 4 конечности-цилиндра. Активные мышцы краснеют при спайке.
class VirtualBody : public ExternalEmulation {
public:
    VirtualBody();

    void init() override;
    void step(float dt, NetworkModel* network) override;
    void render_visualization() override;
    void shutdown() override;

    // Состояние конечностей
    struct Limb {
        Vec3  base;       // Точка крепления к телу
        Vec3  tip;        // Конечная точка
        Vec3  rest_tip;   // Исходная позиция
        float length;
        float radius = 0.5f;
        float activation = 0.0f;  // 0..1, 1 = полностью активирована (красная)
        uint32_t motor_neuron_id = 0;
    };

    Vec3 body_position = {0, 0, 0};
    float body_radius = 3.0f;
    Limb limbs[4];

    // Траектория
    std::vector<Vec3> trajectory;
    bool save_trajectory = false;

    void reset_simulation();
    void save_trajectory_file(const char* path);

private:
    bool initialized_ = false;
};
