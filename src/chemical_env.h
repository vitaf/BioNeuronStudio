// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "emulation_base.h"
#include "data_model.h"
#include <vector>
#include <string>

// ── Воксельная химическая среда ─────────────────────────────────────────
class ChemicalEnvironment : public ExternalEmulation {
public:
    ChemicalEnvironment();

    void init() override;
    void step(float dt, NetworkModel* network) override;
    void render_visualization() override;
    void shutdown() override;

    // Параметры сетки
    int grid_size = 16;
    float voxel_size = 1.0f;
    float diffusion_rate = 0.1f;

    // Выбранное вещество для визуализации
    int selected_substance = 0;  // 0..11 (NT) + 12..15 (ионы)

    // Получение концентрации
    float get_concentration(int x, int y, int z, int substance) const;

    // Слайдер времени для истории
    int history_depth = 100;
    int current_history_frame = 0;

private:
    struct Voxel {
        float nt[NT_COUNT] = {};  // 12 нейромедиаторов
        float ions[ION_COUNT] = {}; // 4 иона
    };

    std::vector<Voxel> grid_;           // Текущее состояние
    std::vector<std::vector<Voxel>> history_;  // История кадров

    int index(int x, int y, int z) const {
        return (z * grid_size + y) * grid_size + x;
    }

    void diffuse(float dt);
    void decay(float dt);
    bool initialized_ = false;
};
