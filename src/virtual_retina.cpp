// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "virtual_retina.h"
#include <imgui.h>
#include <cmath>
#include <cstdio>
#include <algorithm>

VirtualRetina::VirtualRetina() {
    name = TR("panel.virtual_retina.title");
}

void VirtualRetina::init() {
    current_frame_.resize(grid_width * grid_height, 0.5f);
    frame_timer_ = 0.0f;
    initialized_ = true;
    running = true;
}

void VirtualRetina::step(float dt, NetworkModel* network) {
    if (!network || !running) return;

    frame_timer_ += dt;

    // Генерация тестового паттерна: бегущая полоса
    float phase = fmodf(frame_timer_ * 0.01f, 1.0f);
    for (int y = 0; y < grid_height; ++y) {
        for (int x = 0; x < grid_width; ++x) {
            float val = (fmodf((float)x / grid_width + phase, 1.0f) > 0.5f) ? 0.9f : 0.1f;
            // Вертикальная модуляция
            val *= 0.5f + 0.5f * sinf((float)y / grid_height * 3.14159f * 2.0f);
            current_frame_[y * grid_width + x] = val;
        }
    }

    // Подача на сегменты с физическим сенсором
    int pixel = 0;
    for (auto& seg : network->segments) {
        bool has_sensor = false;
        for (int m = 0; m < seg.modifier_count; ++m) {
            if (seg.modifiers[m].mod_type() == ModifierType::MOD_PHYSICAL_SENSOR) {
                has_sensor = true;
                break;
            }
        }
        if (has_sensor && pixel < grid_width * grid_height) {
            float brightness = current_frame_[pixel];
            seg.V_m += (brightness - 0.5f) * 2.0f * dt * 0.01f;
            seg.intra_ions[0] += brightness * 0.001f * dt;
            ++pixel;
        }
    }
}

void VirtualRetina::render_visualization() {
    if (!ImGui::Begin(TR("panel.virtual_retina.title"), &running)) {
        return;
    }

    ImGui::Text("Источник: %s", video_source.empty() ? "тестовый паттерн" : video_source.c_str());
    ImGui::Text("Разрешение: %d x %d", grid_width, grid_height);

    // Визуализация текущего кадра
    ImVec2 canvas_size(256, 256);
    ImVec2 canvas_pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    dl->AddRectFilled(canvas_pos, ImVec2(canvas_pos.x + canvas_size.x, canvas_pos.y + canvas_size.y),
                      IM_COL32(30, 30, 30, 255));

    float cell_w = canvas_size.x / grid_width;
    float cell_h = canvas_size.y / grid_height;

    for (int y = 0; y < grid_height; ++y) {
        for (int x = 0; x < grid_width; ++x) {
            float val = current_frame_[y * grid_width + x];
            unsigned char c = (unsigned char)(val * 255.0f);
            dl->AddRectFilled(
                ImVec2(canvas_pos.x + x * cell_w, canvas_pos.y + y * cell_h),
                ImVec2(canvas_pos.x + (x + 1) * cell_w, canvas_pos.y + (y + 1) * cell_h),
                IM_COL32(c, c, c, 255));
        }
    }

    ImGui::Dummy(canvas_size);

    if (ImGui::Button("Сброс")) {
        init();
    }

    ImGui::End();
}

void VirtualRetina::shutdown() {
    running = false;
}
