// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "build_panel.h"
#include "nucleus_converter.h"
#include <imgui.h>
#include <cstring>
#include <cstdio>
#include <map>
#include <vector>
#include <string>

// ── Модификаторы генерируются динамически из Core (все типы, без лимита) — см. BuildPanel::Render(). ──

// ── Шаблоны ──────────────────────────────────────────────────────────────
static const char* kPresetTemplates[] = {
    "Пирамидный нейрон",
    "Интернейрон",
    "Метаботропный модулятор",
    "Модель CPG головастика",
    "Детектор движения (лагер. торможение)",
    "Селектор направления (delay-line)",
    "STDP LTP (Hebb-обучение)",
    "STDP LTD (анти-Hebb)"
};

void BuildPanel::Render(NetworkModel& model) {
    ImGui::Begin(TR("panel.build.title"));

    // ── Базовые элементы ─────────────────────────────────────────────
    if (ImGui::CollapsingHeader(TR("panel.build.basic_elements"), ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::Button(TR("panel.build.create_segment"), ImVec2(-1, 0))) {
            if (on_create_segment) on_create_segment();
        }
        if (ImGui::Button(TR("panel.build.create_neuron"), ImVec2(-1, 0))) {
            if (on_create_neuron) on_create_neuron();
        }
        if (ImGui::Button(TR("panel.build.create_synapse"), ImVec2(-1, 0))) {
            if (on_create_synapse) on_create_synapse();
        }
    }

    // ── Модификаторы (все типы из Core, без лимита) ──────────────────
    int type_count = core_modifier_type_count();
    char modifiers_hdr[64];
    snprintf(modifiers_hdr, sizeof(modifiers_hdr), TR("panel.build.modifiers_count"), type_count);
    if (ImGui::CollapsingHeader(modifiers_hdr)) {
        // Динамическая группировка всех типов по категориям (Core .info)
        std::map<std::string, std::vector<int>> grouped;
        for (int t = 0; t < type_count; ++t) {
            const char* cat = core_modifier_category_by_id((uint8_t)t);
            if (!cat || !cat[0]) cat = "Прочее";
            grouped[cat].push_back(t);
        }
        for (auto& kv : grouped) {
            const std::string& cat = kv.first;
            if (!ImGui::TreeNode(cat.c_str())) continue;
            for (int t : kv.second) {
                const char* name = ModifierName((ModifierType)t);
                if (!name || !name[0]) name = "MOD_?";
                ImGui::PushID(t);
                bool has_mod = false;
                auto* seg = model.find_segment(model.selected_id);
                if (seg) {
                    for (int m = 0; m < seg->modifier_count; ++m)
                        if (seg->modifiers[m].mod_type() == (ModifierType)t) has_mod = true;
                }
                if (has_mod) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.6f, 0.2f, 1.0f));
                if (ImGui::Button(name, ImVec2(-1, 0))) {
                    if (on_add_modifier) on_add_modifier((ModifierType)t);
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("ПКМ — Справка о %s", name);
                if (ImGui::BeginPopupContextItem()) {
                    if (ImGui::MenuItem(TR("menu.help"))) { if (on_show_help) on_show_help(t); }
                    ImGui::EndPopup();
                }
                if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None)) {
                    int type = t;
                    ImGui::SetDragDropPayload("MODIFIER_TYPE", &type, sizeof(int));
                    ImGui::TextUnformatted(name);
                    ImGui::EndDragDropSource();
                }
                if (has_mod) ImGui::PopStyleColor();
                ImGui::PopID();
            }
            ImGui::TreePop();
        }
    }

    // Drag-and-drop приёмник (на сегмент)
    ImGui::Separator();
    ImGui::TextUnformatted("Перетащите модификатор на выделенный сегмент");
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("MODIFIER_TYPE")) {
            int type = *(const int*)payload->Data;
            if (on_add_modifier) on_add_modifier((ModifierType)type);
        }
        ImGui::EndDragDropTarget();
    }

    // ── Гены (mRNA/белки выделенного нейрона) ───────────────────────
    {
        auto* seg = model.find_segment(model.selected_id);
        if (seg && seg->type == SegmentType::SOMA) {
            ImGui::Spacing();
            ImGui::Separator();
            if (ImGui::CollapsingHeader("Гены (mRNA \xe2\x86\x92 \xd0\xb1\xd0\xb5\xd0\xbb\xd0\xbe\xd0\xba)")) {
                NucleusSnapshot ns;
                bool have_data = false;
                int ni = -1;
                for (size_t i = 0; i < model.neurons.size(); i++)
                    if (model.neurons[i].id == seg->neuron_id) { ni = (int)i; break; }
                if (ni >= 0 && on_get_nucleus) {
                    ns = on_get_nucleus((uint32_t)ni);
                    have_data = (ns.neuron_id == (uint32_t)ni);
                }
                if (!have_data)
                    ImGui::TextDisabled("(симуляция не запущена — значения по умолчанию)");
                bool modified = false;
                uint8_t glang = 0;
                switch (i18n_language()) { case Language::EN: glang = 1; break; case Language::ZH: glang = 2; break; default: glang = 0; }
                int gene_count = core_gene_count();
                std::map<std::string, std::vector<int>> gcat;
                for (int g = 0; g < gene_count; g++) {
                    const char* cat = core_gene_category_by_id((uint8_t)g, glang);
                    if (!cat || !cat[0]) cat = "Прочее";
                    gcat[cat].push_back(g);
                }
                for (auto& kv : gcat) {
                    if (!ImGui::TreeNode(kv.first.c_str())) continue;
                    for (int g : kv.second) {
                        const char* gname = core_gene_name_by_id((uint8_t)g, glang);
                        if (!gname || !gname[0]) gname = "GENE";
                        float mrna = have_data ? ns.gene_activity[g] : 0.0f;
                        float prot = have_data ? ns.protein_level[g] : 0.0f;
                        ImGui::TextWrapped("%s", gname);
                        ImGui::Indent(16.0f);
                        ImGui::PushID(g);
                        ImGui::SetNextItemWidth(120);
                        if (ImGui::DragFloat("##mrna", &ns.gene_activity[g], 0.01f, 0.0f, 1.0f, "mRNA %.2f"))
                            modified = true;
                        ImGui::SameLine(150);
                        ImGui::SetNextItemWidth(120);
                        if (ImGui::DragFloat("##prot", &ns.protein_level[g], 0.01f, 0.0f, 1.0f, "prt  %.2f"))
                            modified = true;
                        const char* gdesc = core_gene_description_by_id((uint8_t)g, glang);
                        if (gdesc && gdesc[0] && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", gdesc);
                        ImGui::PopID();
                        ImGui::Unindent(16.0f);
                    }
                    ImGui::TreePop();
                }
                if (modified && on_set_nucleus) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.8f, 0.2f, 1.0f));
                    if (ImGui::Button("Сохранить изменения генов", ImVec2(-1, 0))) {
                        uint8_t raw[52] = {};   // sizeof(Nucleus) v15 sparse
                        SnapshotToNucleus(ns, raw);
                        if (on_set_nucleus((uint32_t)ni, raw)) {
                            have_data = true;
                            modified = false;
                        }
                    }
                    ImGui::PopStyleColor();
                }
                if (on_reset_neuron && ImGui::Button("Сбросить нейрон к исходным", ImVec2(-1, 0)))
                    on_reset_neuron((uint32_t)ni);
                if (on_open_gene_panel && ImGui::Button("Открыть полную панель генов"))
                    on_open_gene_panel();
            }
        }
    }

    // ── Шаблоны ──────────────────────────────────────────────────────
    if (ImGui::CollapsingHeader("Шаблоны")) {
        ImGui::TextUnformatted("Предустановленные:");
        for (const char* tmpl : kPresetTemplates) {
            if (ImGui::Button(tmpl, ImVec2(-1, 0))) {
                if (on_apply_template) on_apply_template(tmpl);
            }
        }

        ImGui::Separator();
        ImGui::TextUnformatted("Пользовательские:");
        // Плейсхолдер для загрузки .bion_template
        if (ImGui::Button("Загрузить шаблон...", ImVec2(-1, 0))) {
            FILE* p = popen("zenity --file-selection --file-filter='BION files (*.bion) | *.bion' 2>/dev/null", "r");
            if (p) {
                char buf[1024];
                if (fgets(buf, sizeof(buf), p)) {
                    std::string path(buf);
                    while (!path.empty() && (path.back() == '\n' || path.back() == '\r')) path.pop_back();
                    if (!path.empty() && on_load_template) on_load_template(path);
                }
                pclose(p);
            }
        }
    }

    ImGui::End();
}
