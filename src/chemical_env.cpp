// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "chemical_env.h"
#include <imgui.h>
#include <cmath>
#include <cstring>
#include <algorithm>

ChemicalEnvironment::ChemicalEnvironment() {
    name = TR("panel.chemical_env.title");
}

void ChemicalEnvironment::init() {
    int total = grid_size * grid_size * grid_size;
    grid_.assign(total, Voxel{});
    history_.clear();

    // Начальное пятно в центре
    int cx = grid_size / 2, cy = grid_size / 2, cz = grid_size / 2;
    for (int z = cz - 2; z <= cz + 2; ++z) {
        for (int y = cy - 2; y <= cy + 2; ++y) {
            for (int x = cx - 2; x <= cx + 2; ++x) {
                if (x >= 0 && x < grid_size && y >= 0 && y < grid_size && z >= 0 && z < grid_size) {
                    auto& v = grid_[index(x, y, z)];
                    v.nt[0] = 0.5f;  // Глутамат в центре
                    v.ions[0] = 10.0f; // Na+
                }
            }
        }
    }

    initialized_ = true;
    running = true;
}

void ChemicalEnvironment::step(float dt, NetworkModel* network) {
    if (!network || !running) return;

    // Источники из синапсов сети
    for (auto& syn : network->synapses) {
        // Проецируем позицию синапса на воксельную сетку
        int sx = (int)(syn.pre_pos.x / voxel_size + grid_size / 2);
        int sy = (int)(syn.pre_pos.y / voxel_size + grid_size / 2);
        int sz = (int)(syn.pre_pos.z / voxel_size + grid_size / 2);
        sx = std::clamp(sx, 0, grid_size - 1);
        sy = std::clamp(sy, 0, grid_size - 1);
        sz = std::clamp(sz, 0, grid_size - 1);

        auto& v = grid_[index(sx, sy, sz)];
        for (int i = 0; i < NT_COUNT; ++i) {
            v.nt[i] += syn.cleft_nt[i] * dt * 0.01f;
        }
    }

    // Диффузия и распад
    diffuse(dt);
    decay(dt);

    // Сохранение в историю
    if ((int)history_.size() >= history_depth)
        history_.erase(history_.begin());
    history_.push_back(grid_);
    current_history_frame = (int)history_.size() - 1;
}

void ChemicalEnvironment::render_visualization() {
    if (!ImGui::Begin(TR("panel.chemical_env.title"), &running)) {
        return;
    }

    // Выбор вещества
    const char* substances[] = {
        TR("data.visual_mode.glutamate"),TR("data.visual_mode.gaba"),TR("data.visual_mode.dopamine"),TR("data.visual_mode.serotonin"),
        TR("data.visual_mode.acetylcholine"),TR("data.visual_mode.adenosine"),TR("data.visual_mode.noradrenaline"),TR("data.visual_mode.glycine"),
        TR("data.visual_mode.histamine"),TR("data.visual_mode.endocannabinoid"),TR("data.visual_mode.atp"),TR("data.visual_mode.melatonin"),
        TR("data.visual_mode.na"),TR("data.visual_mode.k"),TR("data.visual_mode.ca"),TR("data.visual_mode.cl")
    };
    ImGui::Combo(TR("panel.probe.substance"), &selected_substance, substances, 16);

    // Слайдер времени
    if (!history_.empty()) {
        ImGui::SliderInt("Кадр истории", &current_history_frame, 0, (int)history_.size() - 1);
        if (current_history_frame < 0) current_history_frame = 0;
    }

    // Параметры
    ImGui::SliderFloat("Скорость диффузии", &diffusion_rate, 0.0f, 1.0f);
    ImGui::SliderInt("Глубина истории", &history_depth, 10, 500);

    // Визуализация воксельной сетки (срез Z)
    ImVec2 canvas_size(300, 300);
    ImVec2 canvas_pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    dl->AddRectFilled(canvas_pos, ImVec2(canvas_pos.x + canvas_size.x, canvas_pos.y + canvas_size.y),
                      IM_COL32(10, 10, 20, 255));

    int slice_z = grid_size / 2;
    float cell_w = canvas_size.x / grid_size;
    float cell_h = canvas_size.y / grid_size;

    const auto& frame = (current_history_frame >= 0 && current_history_frame < (int)history_.size())
                        ? history_[current_history_frame] : grid_;

    float max_conc = 0.01f;  // Минимальное значение для избежания деления на ноль
    for (int z = 0; z < grid_size; ++z) {
        for (int y = 0; y < grid_size; ++y) {
            for (int x = 0; x < grid_size; ++x) {
                const auto& v = frame[index(x, y, z)];
                float conc = 0.0f;
                if (selected_substance < 12) conc = v.nt[selected_substance];
                else                         conc = v.ions[selected_substance - 12];
                if (conc > max_conc) max_conc = conc;
            }
        }
    }

    for (int y = 0; y < grid_size; ++y) {
        for (int x = 0; x < grid_size; ++x) {
            // Усреднение по Z для полупрозрачности
            float sum = 0.0f;
            int count = 0;
            for (int z = std::max(0, slice_z - 2); z < std::min(grid_size, slice_z + 3); ++z) {
                const auto& v = frame[index(x, y, z)];
                if (selected_substance < 12) sum += v.nt[selected_substance];
                else                         sum += v.ions[selected_substance - 12];
                ++count;
            }
            float avg = (count > 0) ? sum / count : 0.0f;

            float t = (max_conc > 0.0f) ? std::clamp(avg / max_conc, 0.0f, 1.0f) : 0.0f;

            // Зелёный → Жёлтый → Красный
            unsigned char r, g, b, a;
            if (t < 0.5f) {
                r = (unsigned char)(t * 2.0f * 255);
                g = 255;
                b = 0;
                a = (unsigned char)(50 + t * 2.0f * 155);
            } else {
                r = 255;
                g = (unsigned char)((1.0f - (t - 0.5f) * 2.0f) * 255);
                b = 0;
                a = (unsigned char)(50 + t * 155);
            }

            dl->AddRectFilled(
                ImVec2(canvas_pos.x + x * cell_w, canvas_pos.y + y * cell_h),
                ImVec2(canvas_pos.x + (x + 1) * cell_w, canvas_pos.y + (y + 1) * cell_h),
                IM_COL32(r, g, b, a));
        }
    }

    // Сетка
    for (int i = 0; i <= grid_size; ++i) {
        float pos = i * cell_w;
        dl->AddLine(ImVec2(canvas_pos.x + pos, canvas_pos.y),
                    ImVec2(canvas_pos.x + pos, canvas_pos.y + canvas_size.y),
                    IM_COL32(50, 50, 50, 50));
        dl->AddLine(ImVec2(canvas_pos.x, canvas_pos.y + pos),
                    ImVec2(canvas_pos.x + canvas_size.x, canvas_pos.y + pos),
                    IM_COL32(50, 50, 50, 50));
    }

    ImGui::Dummy(canvas_size);

    float conc_at_center = 0.0f;
    if (selected_substance < 12)
        conc_at_center = frame[index(grid_size/2, grid_size/2, grid_size/2)].nt[selected_substance];
    else
        conc_at_center = frame[index(grid_size/2, grid_size/2, grid_size/2)].ions[selected_substance - 12];
    ImGui::Text("Концентрация в центре: %.4f", conc_at_center);
    ImGui::Text("Кадр: %d / %zu", current_history_frame, history_.size());

    if (ImGui::Button("Сброс среды")) init();

    ImGui::End();
}

void ChemicalEnvironment::shutdown() {
    running = false;
}

float ChemicalEnvironment::get_concentration(int x, int y, int z, int substance) const {
    if (x < 0 || x >= grid_size || y < 0 || y >= grid_size || z < 0 || z >= grid_size)
        return 0.0f;
    const auto& v = grid_[index(x, y, z)];
    if (substance < NT_COUNT) return v.nt[substance];
    return v.ions[substance - NT_COUNT];
}

// ── Диффузия (упрощённый лапласиан) ─────────────────────────────────────
void ChemicalEnvironment::diffuse(float dt) {
    auto new_grid = grid_;
    float rate = diffusion_rate * dt * 0.01f;

    for (int z = 1; z < grid_size - 1; ++z) {
        for (int y = 1; y < grid_size - 1; ++y) {
            for (int x = 1; x < grid_size - 1; ++x) {
                int idx = index(x, y, z);
                for (int s = 0; s < NT_COUNT; ++s) {
                    float center = grid_[idx].nt[s];
                    float neighbors =
                        grid_[index(x+1,y,z)].nt[s] + grid_[index(x-1,y,z)].nt[s] +
                        grid_[index(x,y+1,z)].nt[s] + grid_[index(x,y-1,z)].nt[s] +
                        grid_[index(x,y,z+1)].nt[s] + grid_[index(x,y,z-1)].nt[s];
                    new_grid[idx].nt[s] += rate * (neighbors - 6.0f * center);
                }
                for (int s = 0; s < ION_COUNT; ++s) {
                    float center = grid_[idx].ions[s];
                    float neighbors =
                        grid_[index(x+1,y,z)].ions[s] + grid_[index(x-1,y,z)].ions[s] +
                        grid_[index(x,y+1,z)].ions[s] + grid_[index(x,y-1,z)].ions[s] +
                        grid_[index(x,y,z+1)].ions[s] + grid_[index(x,y,z-1)].ions[s];
                    new_grid[idx].ions[s] += rate * (neighbors - 6.0f * center);
                }
            }
        }
    }
    grid_ = new_grid;
}

// ── Распад концентраций ─────────────────────────────────────────────────
void ChemicalEnvironment::decay(float dt) {
    float decay_factor = 1.0f - dt * 0.001f;
    for (auto& v : grid_) {
        for (int i = 0; i < NT_COUNT; ++i)  v.nt[i] *= decay_factor;
        for (int i = 0; i < ION_COUNT; ++i) v.ions[i] *= decay_factor;
    }
}
