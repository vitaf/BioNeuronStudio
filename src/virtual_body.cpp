// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "virtual_body.h"
#include <imgui.h>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#define GL_GLEXT_PROTOTYPES
#include <GLFW/glfw3.h>

VirtualBody::VirtualBody() {
    name = "Виртуальное тело";
}

void VirtualBody::init() {
    // Инициализация конечностей
    body_position = {0, 5, 0};

    // Левая верхняя
    limbs[0] = { { -body_radius, 0, 0 }, { -body_radius - 4, 0, 0 }, { -body_radius - 4, 0, 0 }, 4.0f };
    // Правая верхняя
    limbs[1] = { { body_radius, 0, 0 }, { body_radius + 4, 0, 0 }, { body_radius + 4, 0, 0 }, 4.0f };
    // Левая нижняя
    limbs[2] = { { -body_radius * 0.5f, -body_radius, 0 }, { -body_radius * 0.5f - 3, -body_radius - 4, 0 }, { -body_radius * 0.5f - 3, -body_radius - 4, 0 }, 4.0f };
    // Правая нижняя
    limbs[3] = { { body_radius * 0.5f, -body_radius, 0 }, { body_radius * 0.5f + 3, -body_radius - 4, 0 }, { body_radius * 0.5f + 3, -body_radius - 4, 0 }, 4.0f };

    trajectory.clear();
    initialized_ = true;
    running = true;
}

void VirtualBody::step(float dt, NetworkModel* network) {
    if (!network || !running) return;

    // Обновление активаций конечностей по спайкам мотонейронов
    for (int i = 0; i < 4; ++i) {
        auto* seg = network->find_segment(limbs[i].motor_neuron_id);
        if (seg) {
            // Спайк = V_m > -20 мВ
            if (seg->V_m > -20.0f) {
                limbs[i].activation = std::min(limbs[i].activation + dt * 0.05f, 1.0f);
                // Сокращение мышцы
                float contract = limbs[i].activation * 2.0f;
                limbs[i].tip.x = limbs[i].rest_tip.x + (limbs[i].base.x - limbs[i].rest_tip.x) * 0.3f * limbs[i].activation;
                limbs[i].tip.y = limbs[i].rest_tip.y - contract;
            } else {
                limbs[i].activation = std::max(limbs[i].activation - dt * 0.02f, 0.0f);
                // Расслабление
                limbs[i].tip.x += (limbs[i].rest_tip.x - limbs[i].tip.x) * dt * 0.03f;
                limbs[i].tip.y += (limbs[i].rest_tip.y - limbs[i].tip.y) * dt * 0.03f;
            }
        }
    }

    // Движение тела (упрощённо)
    float total_force = 0.0f;
    for (int i = 0; i < 4; ++i) total_force += limbs[i].activation;
    body_position.y += (total_force - 0.2f) * dt * 0.02f;
}
void VirtualBody::render_visualization() {
    if (!ImGui::Begin(TR("panel.virtual_body.title"), &running)) {
        return;
    }

    ImVec2 vp_size = ImGui::GetContentRegionAvail();
    if (vp_size.x < 50) vp_size.x = 400;
    if (vp_size.y < 50) vp_size.y = 400;

    ImGui::Text("Тело: (%.1f, %.1f, %.1f)", body_position.x, body_position.y, body_position.z);

    // Кнопки
    if (ImGui::Button("Сброс симуляции")) reset_simulation();
    ImGui::SameLine();
    if (ImGui::Button("Сохранить траекторию")) save_trajectory_file("trajectory.csv");

    // Простая 2D визуализация через ImDrawList
    ImVec2 canvas_pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float cx = canvas_pos.x + vp_size.x * 0.5f;
    float cy = canvas_pos.y + vp_size.y * 0.5f;
    float scale = 20.0f;

    // Фон
    dl->AddRectFilled(canvas_pos, ImVec2(canvas_pos.x + vp_size.x, canvas_pos.y + vp_size.y),
                      IM_COL32(20, 20, 30, 255));

    // Тело (сфера → круг в 2D)
    float br = body_radius * scale;
    dl->AddCircleFilled(ImVec2(cx + body_position.x * scale, cy - body_position.y * scale),
                        br, IM_COL32(100, 150, 200, 255));
    dl->AddCircle(ImVec2(cx + body_position.x * scale, cy - body_position.y * scale),
                  br, IM_COL32(200, 200, 255, 100));

    // Конечности
    for (int i = 0; i < 4; ++i) {
        auto& limb = limbs[i];
        float bx = cx + (body_position.x + limb.base.x) * scale;
        float by = cy - (body_position.y + limb.base.y) * scale;
        float tx = cx + (body_position.x + limb.tip.x) * scale;
        float ty = cy - (body_position.y + limb.tip.y) * scale;

        // Цвет: красный при активации
        unsigned char r = (unsigned char)(100 + 155 * limb.activation);
        unsigned char g = (unsigned char)(150 * (1.0f - limb.activation));
        unsigned char b = (unsigned char)(200 * (1.0f - limb.activation));

        float limb_thickness = limb.radius * scale * (1.0f + limb.activation);
        dl->AddLine(ImVec2(bx, by), ImVec2(tx, ty), IM_COL32(r, g, b, 255), limb_thickness);

        // Сустав
        dl->AddCircleFilled(ImVec2(bx, by), 5.0f, IM_COL32(255, 255, 255, 200));
    }

    // Траектория
    if (save_trajectory && trajectory.size() > 1) {
        for (size_t i = 1; i < trajectory.size(); ++i) {
            float x1 = cx + trajectory[i-1].x * scale;
            float y1 = cy - trajectory[i-1].y * scale;
            float x2 = cx + trajectory[i].x * scale;
            float y2 = cy - trajectory[i].y * scale;
            dl->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), IM_COL32(255, 255, 0, 80), 1.0f);
        }
    }

    ImGui::Dummy(vp_size);

    ImGui::Text("Координаты: X=%.1f Y=%.1f Z=%.1f", body_position.x, body_position.y, body_position.z);
    ImGui::Text("Активации: L1=%.2f R1=%.2f L2=%.2f R2=%.2f",
                limbs[0].activation, limbs[1].activation,
                limbs[2].activation, limbs[3].activation);

    ImGui::End();
}

void VirtualBody::shutdown() {
    running = false;
}

void VirtualBody::reset_simulation() {
    init();
}

void VirtualBody::save_trajectory_file(const char* path) {
    FILE* f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "x,y,z\n");
    for (auto& p : trajectory) {
        fprintf(f, "%.3f,%.3f,%.3f\n", p.x, p.y, p.z);
    }
    fclose(f);
}
