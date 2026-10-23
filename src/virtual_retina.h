// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "emulation_base.h"
#include "data_model.h"
#include <string>
#include <vector>

// ── Эмуляция виртуальной сетчатки ────────────────────────────────────────
// Подача изображения на фоторецепторы (сегменты с MOD_PHYSICAL_SENSOR)
class VirtualRetina : public ExternalEmulation {
public:
    VirtualRetina();

    void init() override;
    void step(float dt, NetworkModel* network) override;
    void render_visualization() override;
    void shutdown() override;

    // Конфигурация
    std::string video_source = "";  // Путь к файлу или "camera:0"
    int grid_width  = 16;
    int grid_height = 16;
    float pixel_scale = 1.0f;

private:
    std::vector<float> current_frame_;  // Текущий кадр (w×h градаций серого)
    float frame_timer_ = 0.0f;
    bool initialized_ = false;
};
