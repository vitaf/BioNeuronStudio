// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "plot_window.h"
#include "color_maps.h"
#include <imgui.h>
#include <implot.h>
#include <cmath>
#include <algorithm>

void PlotWindow::Render(const NetworkModel& model,
                        const std::vector<SegmentHistory>& histories,
                        bool live_simulation) {
    (void)live_simulation;
    if (!ImGui::Begin(TR("menu.window.plot"))) return;

    uint32_t selId = model.selected_id;

    if (ImGui::BeginTabBar("PlotTabs")) {

        if (ImGui::BeginTabItem("V_m")) {
            RenderVmTab(model, histories, selId);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Ions")) {
            RenderIonsTab(model, histories, selId);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Spike raster")) {
            RenderSpikeRasterTab(model, model.current_tick);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Currents")) {
            RenderCurrentsTab(model);
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

// ── Вкладка V_m: осциллограф выделенного сегмента ────────────────────────
void PlotWindow::RenderVmTab(const NetworkModel& model,
                             const std::vector<SegmentHistory>& histories,
                             uint32_t selected_id) {
    auto* mseg = const_cast<NetworkModel&>(model).find_segment(selected_id);

    if (mseg) {
        ImGui::Text("Сегмент #%u: V_m = %.2f мВ", mseg->id, mseg->V_m);
    }

    // Найти историю для выбранного сегмента
    const SegmentHistory* hist = nullptr;
    for (size_t i = 0; i < model.segments.size(); i++) {
        if (model.segments[i].id == selected_id && i < histories.size()) {
            hist = &histories[i];
            break;
        }
    }

    ImGui::Checkbox("Авто-следование", &auto_follow);
    ImGui::SameLine();
    ImGui::DragFloat("Окно (тиков)", &history_window, 1.0f, 50.0f, 5000.0f);

    if (ImPlot::BeginPlot("##VmPlot", ImVec2(-1, -1))) {
        ImPlot::SetupAxes("Тик", "V_m (мВ)");
        ImPlot::SetupAxisLimits(ImAxis_X1, 0, history_window, ImGuiCond_Once);
        ImPlot::SetupAxisLimits(ImAxis_Y1, -100, 50);

        if (hist && !hist->ticks.empty()) {
            static std::vector<float> ticks, vm;
            ticks.assign(hist->ticks.begin(), hist->ticks.end());
            vm.assign(hist->vm.begin(), hist->vm.end());
            ImPlot::PlotLine("V_m", ticks.data(), vm.data(), (int)ticks.size());

            // Auto-fit if following
            if (auto_follow && !ticks.empty()) {
                float x_max = ticks.back();
                float x_min = x_max - history_window;
                if (x_min < 0) x_min = 0;
                ImPlot::SetupAxisLimits(ImAxis_X1, x_min, x_max + 10, ImGuiCond_Always);
            }
        }

        // Горизонтальные линии: пороги
        static double rest_y = -70.0;
        static double spike_y = -20.0;
        ImPlot::DragLineY(0, &rest_y, ImVec4(0.5f, 0.5f, 0.5f, 0.5f));
        ImPlot::DragLineY(1, &spike_y, ImVec4(1.0f, 0.3f, 0.3f, 0.5f));

        ImPlot::EndPlot();
    }

    if (hist && ImGui::Button("Экспорт CSV")) {
        hist->exportCSV("vm_export.csv");
    }
}

// ── Вкладка Ions: временные ряды Na+, K+ ─────────────────────────────────
void PlotWindow::RenderIonsTab(const NetworkModel& model,
                               const std::vector<SegmentHistory>& histories,
                               uint32_t selected_id) {
    auto* mseg = const_cast<NetworkModel&>(model).find_segment(selected_id);

    if (!mseg) {
        ImGui::TextUnformatted("Выберите сегмент для отображения ионов");
        ImGui::EndTabItem();
        return;
    }

    // Найти историю
    const SegmentHistory* hist = nullptr;
    for (size_t i = 0; i < model.segments.size(); i++) {
        if (model.segments[i].id == selected_id && i < histories.size()) {
            hist = &histories[i];
            break;
        }
    }

    if (hist && !hist->ticks.empty() && ImPlot::BeginPlot("##IonsPlot", ImVec2(-1, -1))) {
        ImPlot::SetupAxes("Тик", "мМ");
        ImPlot::SetupAxisLimits(ImAxis_Y1, 0, 200);

        static std::vector<float> ticks, na, k, ca_vec, cl_vec;
        ticks.assign(hist->ticks.begin(), hist->ticks.end());
        na.assign(hist->na.begin(), hist->na.end());
        k.assign(hist->k.begin(), hist->k.end());
        ca_vec.clear();
        cl_vec.clear();
        for (auto v : hist->ca) ca_vec.push_back(v * 100000.0f);
        for (auto v : hist->cl) cl_vec.push_back(v);

        ImPlot::PlotLine("Na+", ticks.data(), na.data(), (int)ticks.size());
        ImPlot::PlotLine("K+", ticks.data(), k.data(), (int)ticks.size());
        ImPlot::PlotLine("Ca2+ x10^5", ticks.data(), ca_vec.data(), (int)ticks.size());
        ImPlot::PlotLine("Cl-", ticks.data(), cl_vec.data(), (int)ticks.size());

        ImPlot::EndPlot();
    } else if (!hist || hist->ticks.empty()) {
        // Статический показ текущих значений
        if (ImPlot::BeginPlot("##IonsPlot", ImVec2(-1, -1))) {
            ImPlot::SetupAxes("", "Концентрация");
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0, 200);

            float xs[] = {1.0f, 2.0f, 3.0f, 4.0f};
            float ys[4];
            for (int i = 0; i < 4; ++i) {
                if (i == 2) ys[i] = mseg->intra_ions[i] * 100000.0f;
                else        ys[i] = mseg->intra_ions[i];
            }
            ImPlot::PlotBars("Ионы", xs, ys, 4, 0.5f);
            ImPlot::EndPlot();
        }
    }

    if (hist && ImGui::Button("Экспорт CSV")) {
        hist->exportCSV("ions_export.csv");
    }
}

// ── Вкладка Spike raster ─────────────────────────────────────────────────
void PlotWindow::RenderSpikeRasterTab(const NetworkModel& model, int current_tick) {
    if (ImPlot::BeginPlot("##RasterPlot", ImVec2(-1, -1))) {
        ImPlot::SetupAxes("Тик", "Нейрон #");
        float x_min = (float)current_tick - 200.0f;
        if (x_min < 0) x_min = 0;
        ImPlot::SetupAxisLimits(ImAxis_X1, x_min, (float)current_tick + 10);
        ImPlot::SetupAxisLimits(ImAxis_Y1, -0.5f, (float)model.segments.size());

        static std::vector<float> spike_x, spike_y;
        spike_x.clear(); spike_y.clear();
        for (size_t i = 0; i < model.segments.size(); ++i) {
            if (model.segments[i].V_m > -20.0f) {
                spike_x.push_back((float)current_tick);
                spike_y.push_back((float)i);
            }
        }

        if (!spike_x.empty()) {
            ImPlot::PlotScatter("Спайки", spike_x.data(), spike_y.data(), (int)spike_x.size());
        }

        ImPlot::EndPlot();
    }
}

// ── Вкладка Currents ─────────────────────────────────────────────────────
void PlotWindow::RenderCurrentsTab(const NetworkModel& model) {
    auto* mseg = const_cast<NetworkModel&>(model).find_segment(model.selected_id);

    if (!mseg) {
        ImGui::TextUnformatted("Выберите сегмент для отображения токов");
        return;
    }

    if (ImPlot::BeginPlot("##CurrentsPlot", ImVec2(-1, -1))) {
        ImPlot::SetupAxes("Тик", "Ток (пА)");
        ImPlot::SetupAxisLimits(ImAxis_Y1, -200, 200);

        float na_current = (mseg->intra_ions[0] - 15.0f) * 10.0f;
        float k_current  = (mseg->intra_ions[1] - 140.0f) * 5.0f;
        float cl_current = (mseg->intra_ions[3] - 10.0f) * 8.0f;
        float pump_current = 5.0f * (1.0f - mseg->modifiers[0].density);

        float xs[] = {1.0f, 2.0f, 3.0f, 4.0f};
        float ys[] = {na_current, k_current, cl_current, pump_current};

        ImPlot::PlotBars("Токи", xs, ys, 4, 0.5f);
        ImPlot::EndPlot();
    }
}
