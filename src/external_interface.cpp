// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "debug_log.h"
#include "external_interface.h"
#include <imgui.h>
#include <glm/glm.hpp>
#include <cstring>
#include <cstdio>

ExternalInterfaceWindow::ExternalInterfaceWindow() {
    strcpy(new_port_name_, "Порт");
}

void ExternalInterfaceWindow::Render(NetworkModel& model, float dt) {
    if (!ImGui::Begin(TR("menu.window.external_interfaces"))) return;

    // ── Входные порты ────────────────────────────────────────────────
    if (ImGui::CollapsingHeader("↓ Входные порты", ImGuiTreeNodeFlags_DefaultOpen)) {
        RenderInputPortsSection(model);
    }

    // ── Выходные порты ───────────────────────────────────────────────
    if (ImGui::CollapsingHeader("↑ Выходные порты", ImGuiTreeNodeFlags_DefaultOpen)) {
        RenderOutputPortsSection(model);
    }

    // ── Подключения (Эмуляции) ───────────────────────────────────────
    if (ImGui::CollapsingHeader("◆ Подключения", ImGuiTreeNodeFlags_DefaultOpen)) {
        RenderEmulationsSection();
    }

    ImGui::End();
}

// ── Секция входных портов ────────────────────────────────────────────────
void ExternalInterfaceWindow::RenderInputPortsSection(NetworkModel& model) {
    if (ImGui::Button("+ Добавить входной порт")) {
        InputPort p;
        p.name = new_port_name_;
        p.type = (InputPort::Type)new_input_type_;
        input_ports.push_back(p);
    }

    ImGui::SameLine();
    ImGui::SetNextItemWidth(100);
    const char* input_types[] = {"I-Clamp", "NT Wave", "Mechanical", "Temperature", "Light"};
    ImGui::Combo("##input_type", &new_input_type_, input_types, 5);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(100);
    ImGui::InputText("##input_name", new_port_name_, sizeof(new_port_name_));

    ImGui::Separator();

    for (int i = 0; i < (int)input_ports.size(); ++i) {
        auto& p = input_ports[i];
        ImGui::PushID(i);

        const char* type_str = TR("data.segment_type.unknown");
        switch (p.type) {
            case InputPort::I_CLAMP:     type_str = "I-Clamp"; break;
            case InputPort::NT_WAVE:     type_str = "NT Wave"; break;
            case InputPort::MECHANICAL:  type_str = "Mechanical"; break;
            case InputPort::TEMPERATURE: type_str = "Temperature"; break;
            case InputPort::LIGHT:       type_str = "Light"; break;
        }

        if (ImGui::TreeNode(p.name.c_str(), "%s [%s] → Сегмент #%u",
                            p.name.c_str(), type_str, p.target_segment_id)) {

            ImGui::InputScalar("Target Segment ID", ImGuiDataType_U32, &p.target_segment_id);

            switch (p.type) {
                case InputPort::I_CLAMP:
                    ImGui::DragFloat("Amplitude (пА)", &p.amplitude, 1.0f, 0.0f, 1000.0f);
                    ImGui::DragFloat("Duration (мс)", &p.duration, 1.0f, 0.0f, 10000.0f);
                    ImGui::DragFloat("Delay (мс)", &p.delay, 1.0f, 0.0f, 10000.0f);
                    ImGui::DragFloat("Interval (мс)", &p.interval, 1.0f, 0.0f, 10000.0f);
                    break;
                case InputPort::NT_WAVE:
                    ImGui::DragFloat("Amplitude (мМ)", &p.nt_amplitude, 0.01f, 0.0f, 10.0f);
                    ImGui::DragFloat("Duration (мс)", &p.nt_duration, 1.0f, 0.0f, 10000.0f);
                    ImGui::Combo("NT Type", &p.nt_type,
                                 "Глутамат\0ГАМК\0Дофамин\0Серотонин\0"
                                 "Ацетилхолин\0Аденозин\0Норадреналин\0Глицин\0"
                                 "Гистамин\0Эндоканнабиноид\0АТФ\0Мелатонин\0");
                    break;
                case InputPort::MECHANICAL:
                    ImGui::DragFloat("Force", &p.force, 0.1f, 0.0f, 100.0f);
                    ImGui::DragFloat3("Direction", &p.direction.x, 0.1f);
                    break;
                case InputPort::TEMPERATURE:
                    ImGui::DragFloat("Temperature (K)", &p.temperature, 1.0f, 273.0f, 400.0f);
                    break;
                case InputPort::LIGHT:
                    ImGui::DragFloat("Intensity", &p.intensity, 0.1f, 0.0f, 10.0f);
                    ImGui::DragFloat("Wavelength (нм)", &p.wavelength, 1.0f, 300.0f, 800.0f);
                    break;
            }

            ImGui::Text("Timer: %.1f мс", p.timer);

            if (ImGui::Button("▶ Тест")) {
                p.test_pulse();
            }

            ImGui::TreePop();
        }

        ImGui::SameLine();
        if (ImGui::Button("×")) {
            input_ports.erase(input_ports.begin() + i);
        }

        ImGui::PopID();
    }
}

// ── Секция выходных портов ───────────────────────────────────────────────
void ExternalInterfaceWindow::RenderOutputPortsSection(NetworkModel& model) {
    if (ImGui::Button("+ Добавить выходной порт")) {
        OutputPort p;
        p.name = new_port_name_;
        p.type = (OutputPort::Type)new_output_type_;
        output_ports.push_back(p);
    }

    ImGui::SameLine();
    ImGui::SetNextItemWidth(120);
    const char* output_types[] = {"Spike Detector", "V_m Monitor", "Ion Monitor"};
    ImGui::Combo("##output_type", &new_output_type_, output_types, 3);

    ImGui::Separator();

    for (int i = 0; i < (int)output_ports.size(); ++i) {
        auto& p = output_ports[i];
        ImGui::PushID(i + 1000);

        const char* type_str = TR("data.segment_type.unknown");
        switch (p.type) {
            case OutputPort::SPIKE_DETECTOR: type_str = "Spike Detector"; break;
            case OutputPort::VM_MONITOR:     type_str = "V_m Monitor"; break;
            case OutputPort::ION_MONITOR:    type_str = "Ion Monitor"; break;
        }

        if (ImGui::TreeNode(p.name.c_str(), "%s [%s] ← Сегмент #%u",
                            p.name.c_str(), type_str, p.source_segment_id)) {

            ImGui::InputScalar("Source Segment ID", ImGuiDataType_U32, &p.source_segment_id);

            if (p.type == OutputPort::SPIKE_DETECTOR) {
                ImGui::DragFloat("Threshold (мВ)", &p.threshold, 0.5f, -100.0f, 50.0f);
            }

            ImGui::Text("История: %zu значений", p.history.size());
            if (!p.history.empty()) {
                ImGui::Text("Последнее: %.2f", p.last_value());
            }
            ImGui::Text("Лог: %s", p.log_file ? "открыт" : "закрыт");

            if (ImGui::Button("▶ Мониторинг")) {
                char path[128];
                snprintf(path, sizeof(path), "output_%s.csv", p.name.c_str());
                p.open_log(path);
            }
            ImGui::SameLine();
            if (ImGui::Button(TR("menu.simulation.stop"))) {
                p.close_log();
            }

            ImGui::TreePop();
        }

        ImGui::SameLine();
        if (ImGui::Button("×##del")) {
            p.close_log();
            output_ports.erase(output_ports.begin() + i);
        }

        ImGui::PopID();
    }
}

// ── Секция эмуляций ──────────────────────────────────────────────────────
void ExternalInterfaceWindow::RenderEmulationsSection() {
    // VirtualRetina
    {
        bool r = retina_.running;
        ImGui::Text("VirtualRetina: %s", r ? "▶ запущена" : "■ остановлена");
        ImGui::SameLine();
        if (!r) {
            if (ImGui::Button("▶ Запуск##r")) retina_.init();
        } else {
            if (ImGui::Button("|| Пауза##r")) retina_.running = false;
        }
        ImGui::SameLine();
        if (ImGui::Button("⚙ Конфигурация##r")) {
            ImGui::OpenPopup("Конфигурация сетчатки");
        }

        if (ImGui::BeginPopup("Конфигурация сетчатки")) {
            ImGui::SliderInt("Ширина сетки",  &retina_.grid_width,  4, 64);
            ImGui::SliderInt("Высота сетки",  &retina_.grid_height, 4, 64);
            ImGui::DragFloat("Масштаб пикселя", &retina_.pixel_scale, 0.1f, 0.1f, 10.0f);
            ImGui::EndPopup();
        }
    }

    // VirtualBody
    {
        bool r = body_.running;
        ImGui::Text("VirtualBody: %s", r ? "▶ запущено" : "■ остановлено");
        ImGui::SameLine();
        if (!r) {
            if (ImGui::Button("▶ Запуск##b")) body_.init();
        } else {
            if (ImGui::Button("|| Пауза##b")) body_.running = false;
        }
        ImGui::SameLine();
        if (ImGui::Button("⚙ Конфигурация##b")) {
            ImGui::OpenPopup("Конфигурация тела");
        }

        if (ImGui::BeginPopup("Конфигурация тела")) {
            ImGui::DragFloat("Радиус тела", &body_.body_radius, 0.1f, 0.5f, 10.0f);
            for (int i = 0; i < 4; ++i) {
                ImGui::Text("Конечность %d: нейрон #%u", i, body_.limbs[i].motor_neuron_id);
                ImGui::SameLine();
                ImGui::PushID(i + 2000);
                ImGui::InputScalar("##mot", ImGuiDataType_U32, &body_.limbs[i].motor_neuron_id);
                ImGui::PopID();
            }
            ImGui::EndPopup();
        }
    }

    // ChemicalEnvironment
    {
        bool r = chem_.running;
        ImGui::Text("ChemicalEnvironment: %s", r ? "▶ запущена" : "■ остановлена");
        ImGui::SameLine();
        if (!r) {
            if (ImGui::Button("▶ Запуск##c")) chem_.init();
        } else {
            if (ImGui::Button("|| Пауза##c")) chem_.running = false;
        }
        ImGui::SameLine();
        if (ImGui::Button("⚙ Конфигурация##c")) {
            ImGui::OpenPopup("Конфигурация среды");
        }

        if (ImGui::BeginPopup("Конфигурация среды")) {
            ImGui::SliderInt("Размер сетки", &chem_.grid_size, 4, 32);
            ImGui::SliderFloat("Скорость диффузии", &chem_.diffusion_rate, 0.0f, 1.0f);
            ImGui::SliderInt("Глубина истории", &chem_.history_depth, 10, 500);
            ImGui::EndPopup();
        }
    }

    // Головастик (TadpoleEmulation)
    {
        bool r = tadpole_.running;
        ImGui::Separator();
        ImGui::Text("Головастик (Xenopus): %s", r ? "▶ запущен" : "■ остановлен");
        ImGui::SameLine();
        if (!r) {
            if (ImGui::Button("▶ Запуск##t")) tadpole_.init();
        } else {
            if (ImGui::Button("|| Пауза##t")) tadpole_.running = false;
        }
        ImGui::SameLine();
        if (ImGui::Button("⚙ Конфигурация##t")) {
            ImGui::OpenPopup("Конфигурация головастика");
        }

        if (ImGui::BeginPopup("Конфигурация головастика")) {
            ImGui::Checkbox("Показывать тело", &tadpole_.show_body);
            ImGui::Checkbox("Показывать среду", &tadpole_.show_habitat);
            ImGui::SliderFloat("Частота CPG", &tadpole_.swim_frequency_, 5.0f, 30.0f, "%.0f Гц");
            ImGui::EndPopup();
        }

        // Кнопки взаимодействия
        if (r) {
            if (ImGui::Button("Добавить еду")) {
                tadpole_.habitat.AddFood(glm::vec3(0, -10, -50));
                tadpole_.habitat.AddFood(glm::vec3(10, -10, -40));
            }
            ImGui::SameLine();
            if (ImGui::Button("Касание (тактильный)")) {
                tadpole_.habitat.touch_active = !tadpole_.habitat.touch_active;
                tadpole_.habitat.touch_pos = glm::vec3(0, 90, 0);
            }
            ImGui::SameLine();
            if (ImGui::Button("Свет")) {
                tadpole_.habitat.light_intensity =
                    (tadpole_.habitat.light_intensity > 0.5f) ? 0.0f : 1.0f;
            }
        }
    }
}

// ── Шаг всех эмуляций ────────────────────────────────────────────────────
void ExternalInterfaceWindow::StepEmulations(float dt, NetworkModel* network) {
    if (retina_.running)  retina_.step(dt, network);
    if (body_.running)    body_.step(dt, network);
    if (chem_.running)    chem_.step(dt, network);
    static int tad_log = 0;
    if (tadpole_.running) {
        if (tad_log < 3) { LOG("info", "[StepEmu] tadpole RUNNING, calling step"); tad_log++; }
        tadpole_.step(dt, network);
    }
}

// ── Рендер всех визуализаций ─────────────────────────────────────────────
void ExternalInterfaceWindow::RenderAllVisualizations() {
    if (retina_.running)  retina_.render_visualization();
    if (body_.running)    body_.render_visualization();
    if (chem_.running)    chem_.render_visualization();
    if (tadpole_.running) tadpole_.render_visualization();
}
