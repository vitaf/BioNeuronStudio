// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "stimulus_dialog.h"
#include "simulation_bridge.h"

void StimulusDialog::Render(SimulationBridge* bridge, uint32_t selectedSegment) {
    if (!open) return;

    ImGui::Begin(TR("panel.stimulus.title"), &open);

    // ── Статус ──────────────────────────────────────────────────────────
    if (bridge) {
        if (bridge->isRunning()) {
            ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f),
                               "Симуляция: ЗАПУЩЕНА (тик %u)", bridge->getCurrentTick());
        } else if (bridge->isPaused()) {
            ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
                               "Симуляция: ПАУЗА");
        } else {
            ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f),
                               "Симуляция: ОСТАНОВЛЕНА (нажмите ▶)");
        }
    }

    if (selectedSegment == 0) {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                           "⚠ Сегмент не выбран — выберите сегмент в 3D Viewport");
        ImGui::End();
        return;
    }
    ImGui::Text("Целевой сегмент: %u", selectedSegment);

    ImGui::Separator();
    ImGui::TextUnformatted("Токовая инъекция (I_clamp):");

    static float amplitude = 100.0f;
    static float duration = 2.0f;
    static float delay = 0.0f;
    static bool repeat = false;
    static float interval = 100.0f;
    static int repeatCount = 5;

    ImGui::InputFloat(TR("panel.stimulus.amplitude"), &amplitude, 10.0f, 100.0f, "%.1f");
    ImGui::InputFloat(TR("panel.stimulus.duration"), &duration, 1.0f, 10.0f, "%.1f");
    ImGui::InputFloat(TR("panel.stimulus.delay"), &delay, 1.0f, 10.0f, "%.1f");

    ImGui::Checkbox(TR("panel.stimulus.repeat"), &repeat);
    if (repeat) {
        ImGui::InputFloat("Интервал (мс)", &interval, 10.0f, 100.0f, "%.1f");
        ImGui::InputInt("Количество", &repeatCount);
    }

    if (ImGui::Button("Подать одиночный")) {
        if (bridge) bridge->addCurrentStimulus(selectedSegment, amplitude, duration, delay);
    }
    ImGui::SameLine();
    if (ImGui::Button("Подать серию")) {
        if (bridge) {
            for (int i = 0; i < repeatCount; i++) {
                bridge->addCurrentStimulus(selectedSegment, amplitude, duration,
                                             delay + i * interval);
            }
        }
    }

    ImGui::Separator();
    ImGui::TextUnformatted("Предустановки:");

    if (ImGui::Button("Подпороговый (50 пА, 2 мс)")) {
        amplitude = 50.0f;
        duration  = 2.0f;
        delay     = 0.0f;
    }
    ImGui::SameLine();
    if (ImGui::Button("Надпороговый (500 пА, 2 мс)")) {
        amplitude = 500.0f;
        duration  = 2.0f;
        delay     = 0.0f;
    }
    ImGui::SameLine();
    if (ImGui::Button("Спайк (1 нА, 1 мс)")) {
        amplitude = 1000.0f;
        duration  = 1.0f;
        delay     = 0.0f;
    }
    ImGui::TextDisabled("Заполняет поля; для подачи нажмите «Подать одиночный»");

    // ── Voltage clamp ──────────────────────────────────────────────────
    ImGui::Separator();
    ImGui::TextUnformatted("Voltage clamp (фиксация потенциала):");

    static float vc_target = -20.0f;
    static float vc_duration = 10.0f;

    ImGui::InputFloat("Целевой V_m (мВ)", &vc_target, 1.0f, 10.0f, "%.1f");
    ImGui::InputFloat("Длительность (мс)", &vc_duration, 1.0f, 10.0f, "%.1f");

    if (ImGui::Button("Подать voltage clamp")) {
        if (bridge) bridge->addVoltageClamp(selectedSegment, vc_target, vc_duration);
    }

    // ── Ramp stimulus ──────────────────────────────────────────────────
    ImGui::Separator();
    ImGui::TextUnformatted("Ramp stimulus (нарастающий ток):");

    static float ramp_start = 0.0f;
    static float ramp_end = 500.0f;
    static float ramp_duration = 100.0f;
    static float ramp_delay = 0.0f;

    ImGui::InputFloat("Начальный ток (пА)", &ramp_start, 10.0f, 100.0f, "%.1f");
    ImGui::InputFloat("Конечный ток (пА)", &ramp_end, 10.0f, 100.0f, "%.1f");
    ImGui::InputFloat("Длительность (мс)", &ramp_duration, 10.0f, 100.0f, "%.1f");
    ImGui::InputFloat("Задержка (мс)", &ramp_delay, 1.0f, 10.0f, "%.1f");

    if (ImGui::Button("Подать ramp")) {
        if (bridge) bridge->addRampStimulus(selectedSegment, ramp_start, ramp_end, ramp_duration, ramp_delay);
    }

    // ── Инъекция ионов ────────────────────────────────────────────────
    ImGui::Separator();
    ImGui::TextUnformatted("Инъекция ионов:");

    static int ion_idx = 0;
    static float ion_amount = 1.0f;
    static bool ion_extracellular = false;

    const char* ion_names[] = {"Na+","K+","Ca2+","Cl-","Mg2+"};
    ImGui::Combo("Ион", &ion_idx, ion_names, 5);
    ImGui::InputFloat("Доза (mM)", &ion_amount, 0.1f, 1.0f, "%.2f");
    ImGui::Checkbox("Внеклеточно", &ion_extracellular);

    if (ImGui::Button("Инъецировать ион")) {
        if (bridge) bridge->addIonInjection(selectedSegment, ion_idx, ion_amount, ion_extracellular);
    }

    // ── Инъекция лигандов ──────────────────────────────────────────────
    ImGui::Separator();
    ImGui::TextUnformatted("Инъекция лигандов:");

    static int nt_idx = 0;
    static float nt_amount = 0.1f;
    static bool nt_intracellular = false;

    const char* nt_names[] = {"Глутамат","GABA","Дофамин","Серотонин","Ацетилхолин",
        "Норадреналин","Глицин","Субст.P","Гистамин","Мелатонин",
        "Mg2+","Никотин","Орексин","Вазопрессин"};
    ImGui::Combo("Лиганд", &nt_idx, nt_names, 14);
    ImGui::InputFloat("Доза", &nt_amount, 0.01f, 0.1f, "%.3f");
    ImGui::Checkbox("Внутриклеточно", &nt_intracellular);

    if (ImGui::Button("Инъецировать лиганд")) {
        if (bridge) bridge->addLigandInjection(selectedSegment, nt_idx, nt_amount, nt_intracellular);
    }

    ImGui::Separator();
    if (ImGui::Button("Очистить все стимулы")) {
        if (bridge) bridge->clearAllStimuli();
    }

    ImGui::End();
}
