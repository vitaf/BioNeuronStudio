// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "cell_params_panel.h"
#include "imgui.h"

static const char* SignalPathName(int idx) {
    switch (idx) {
        case 0: return "MAPK/ERK";
        case 1: return "NF-kB (Reconsol)";
        case 2: return "mTORC1";
        case 3: return "Cofilin/Actin";
        case 4: return "MMP-9/TIMP";
        default: return TR("data.segment_type.unknown");
    }
}

CellParametersPanel::CellParametersPanel() {}

void CellParametersPanel::Render(bool* p_open) {
    if (!*p_open) return;

    ImGui::SetNextWindowSize(ImVec2(450, 600), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(TR("menu.window.cell_params"), p_open)) {
        ImGui::End();
        return;
    }

    int n_count = on_get_neuron_count ? on_get_neuron_count(0) : 0;
    if (n_count == 0) {
        ImGui::TextColored(ImVec4(1,1,0,1), "Нет нейронов в сети.");
        ImGui::End();
        return;
    }

    // Навигация по нейронам
    ImGui::PushItemWidth(120);
    if (ImGui::Button("<")) { if (selected_neuron_ > 0) selected_neuron_--; }
    ImGui::SameLine();
    ImGui::InputInt("Нейрон", &selected_neuron_, 1, 1, ImGuiInputTextFlags_ReadOnly);
    ImGui::SameLine();
    if (ImGui::Button(">")) { if (selected_neuron_ < n_count - 1) selected_neuron_++; }
    ImGui::PopItemWidth();
    if (selected_neuron_ < 0) selected_neuron_ = 0;
    if (selected_neuron_ >= n_count) selected_neuron_ = n_count - 1;

    NucleusSnapshot ns;
    if (on_get_nucleus) ns = on_get_nucleus((uint32_t)selected_neuron_);
    else { ImGui::End(); return; }

    ImGui::Separator();

    // ── Гены (mRNA) ──────────────────────────────────────────────────
    if (ImGui::CollapsingHeader("Гены (mRNA)", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Columns(2, "genes", false);
        for (int g = 0; g < GENE_COUNT_STUDIO; g++) {
            char label[64];
            snprintf(label, sizeof(label), "%s", GeneName(g));
            ImGui::ProgressBar(ns.gene_activity[g], ImVec2(-1, 0), label);
            ImGui::SameLine();
            ImGui::Text("%.2f", ns.gene_activity[g]);
            if (g == GENE_COUNT_STUDIO / 2 - 1) ImGui::NextColumn();
        }
        ImGui::Columns(1);
    }

    // ── Белки (трансляция) ───────────────────────────────────────────
    if (ImGui::CollapsingHeader("Белки (трансляция)")) {
        ImGui::Columns(2, "proteins", false);
        for (int g = 0; g < GENE_COUNT_STUDIO; g++) {
            char label[64];
            snprintf(label, sizeof(label), "%s", GeneName(g));
            ImVec4 col = ImVec4(0.3f, 0.7f, 1.0f, 1.0f); // голубой
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, col);
            ImGui::ProgressBar(ns.protein_level[g], ImVec2(-1, 0), label);
            ImGui::PopStyleColor();
            ImGui::SameLine();
            ImGui::Text("%.2f", ns.protein_level[g]);
            if (g == GENE_COUNT_STUDIO / 2 - 1) ImGui::NextColumn();
        }
        ImGui::Columns(1);
    }

    // ── Сигнальные пути ──────────────────────────────────────────────
    if (ImGui::CollapsingHeader("Сигнальные пути", ImGuiTreeNodeFlags_DefaultOpen)) {
        float signals[5] = { ns.erk_level, ns.nfkb_level, ns.mtorc1_level, 0.5f, 0.35f };
        // Cofilin и MMP-9 читаются из белков
        signals[3] = ns.protein_level[GENE_STUDIO_COFILIN];
        signals[4] = ns.protein_level[GENE_STUDIO_MMP9];

        for (int i = 0; i < 5; i++) {
            char label[64];
            snprintf(label, sizeof(label), "%-22s", SignalPathName(i));
            ImGui::ProgressBar(signals[i], ImVec2(-1, 0), label);
            ImGui::SameLine();
            ImGui::Text("%.2f", signals[i]);
        }
    }

    // ── Настройки консолидации ───────────────────────────────────────
    if (ImGui::CollapsingHeader("Консолидация", ImGuiTreeNodeFlags_DefaultOpen)) {
        uint32_t global_interval = on_get_interval ? on_get_interval() : 0;
        int g_int = (int)global_interval;
        ImGui::Text("Глобальный интервал (тиков, 0=OFF):");
        ImGui::SameLine();
        ImGui::PushItemWidth(100);
        if (ImGui::InputInt("##gint", &g_int, 1000, 10000)) {
            if (g_int < 0) g_int = 0;
            if (on_set_interval) on_set_interval((uint32_t)g_int);
        }
        ImGui::PopItemWidth();

        ImGui::Text("Per-neuron интервал: %u тиков", ns.consolidation_interval);

        const char* mode_names[] = {"Выкл", "Консолидация", "Реконсолидация", "Оба"};
        int mode = ns.consolidation_mode;
        if (mode < 0) mode = 0; if (mode > 3) mode = 3;
        ImGui::Text("Режим: %s", mode_names[mode]);

        ImGui::ProgressBar(ns.amino_acid_level, ImVec2(-1, 0), "Аминокислоты");
        ImGui::SameLine();
        ImGui::Text("%.2f", ns.amino_acid_level);

        float synth = ns.protein_synthesis_rate;
        ImGui::ProgressBar(synth, ImVec2(-1, 0), "Синтез белка");
        ImGui::SameLine();
        ImGui::Text("%.2f", synth);

        ImGui::Text("Последняя консолидация: тик %u", ns.last_consolidation_tick);
        uint32_t pending = on_get_pending ? on_get_pending() : 0;
        ImGui::Text("Ожидает событий: %u", pending);

        if (ImGui::Button("Запустить консолидацию")) {
            if (on_start_consolidation) on_start_consolidation();
        }
        ImGui::SameLine();
        if (ImGui::Button("Остановить консолидацию")) {
            if (on_stop_consolidation) on_stop_consolidation();
        }

        if (ImGui::Button("Сбросить гены")) {
            if (on_reset_genes) on_reset_genes();
        }
    }

    ImGui::End();
}
