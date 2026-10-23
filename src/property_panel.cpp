// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "property_panel.h"
#include <imgui.h>
#include <cstdio>
#include <map>
#include <vector>
#include <string>

void PropertyPanel::Render(NetworkModel& model) {
    ImGui::Begin(TR("panel.properties.title"));

    uint32_t sel = model.selected_id;
    if (sel == 0) {
        ImGui::TextUnformatted(TR("panel.properties.nothing_selected"));
        ImGui::End();
        return;
    }

    // ── Проверяем: сегмент или синапс? ───────────────────────────────
    auto* seg = model.find_segment(sel);
    auto* syn = model.find_synapse(sel);

    if (seg) {
        // ── Свойства сегмента ────────────────────────────────────────
        ImGui::Text(TR("panel.properties.segment_label"), seg->id);
        ImGui::Text(TR("panel.properties.neuron_label"), seg->neuron_id);
        ImGui::Text(TR("panel.properties.type_label"), SegmentTypeName(seg->type));
        ImGui::Separator();

        // Геометрия
        if (ImGui::DragFloat(TR("panel.properties.length"), &seg->length, 0.1f, 0.1f, 1000.0f)) {
            if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
            model.dirty = true;
        }
        if (ImGui::DragFloat(TR("panel.properties.radius"), &seg->radius, 0.01f, 0.01f, 100.0f)) {
            if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
            model.dirty = true;
        }
        if (ImGui::DragFloat3(TR("panel.properties.position"), &seg->position.x, 0.1f)) {
            if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
            model.dirty = true;
        }
        if (ImGui::DragFloat3(TR("panel.properties.direction"), &seg->direction.x, 0.01f, -1.0f, 1.0f)) {
            if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
            model.dirty = true;
        }
        ImGui::Separator();

        // ── Информация о нейроне (NeuroML популяции и т.д.) ─────────
        for (auto& n : model.neurons) {
            if (n.id == seg->neuron_id) {
                if (n.population_name.size())
                    ImGui::Text("Популяция: %s", n.population_name.c_str());
                if (n.component_id.size())
                    ImGui::Text("Компонент: %s", n.component_id.c_str());
                if (n.instance_id)
                    ImGui::Text("Инстанс: %u", n.instance_id);
                if (n.instance_location.x != 0 || n.instance_location.y != 0 || n.instance_location.z != 0)
                    ImGui::Text("Позиция инстанса: (%.0f, %.0f, %.0f)",
                        n.instance_location.x, n.instance_location.y, n.instance_location.z);
                const char* cell_types[] = {"Биологическая", "Izhikevich", "Integrate&Fire", "Абстрактная"};
                ImGui::Text("Тип клетки: %s", cell_types[n.cell_type < 4 ? n.cell_type : 0]);
                break;
            }
        }

        // Связанные сегменты (IntraConnection)
        {
            ImGui::Text(TR("panel.properties.connections"));
            bool has_conn = false;
            for (size_t ci = 0; ci < model.connections.size(); ++ci) {
                const auto& conn = model.connections[ci];
                uint32_t other_id = 0;
                if (conn.segment_a == seg->id) other_id = conn.segment_b;
                else if (conn.segment_b == seg->id) other_id = conn.segment_a;
                if (other_id) {
                    has_conn = true;
                    auto* other = model.find_segment(other_id);
                    const char* name = other ? SegmentTypeName(other->type) : TR("data.segment_type.unknown");
                    ImGui::BulletText("Сегмент #%u (%s)", other_id, name);
                    ImGui::SameLine();
                    // Кнопка «→ Синапс» если PRE↔POST
                    if (other && (
                        (seg->type == SegmentType::PRESYNAPSE && other->type == SegmentType::POSTSYNAPSE) ||
                        (seg->type == SegmentType::POSTSYNAPSE && other->type == SegmentType::PRESYNAPSE))) {
                        ImGui::PushID((int)(ci + 10000));
                        if (ImGui::SmallButton("-> Синапс")) {
                            uint32_t pre  = (seg->type == SegmentType::PRESYNAPSE) ? seg->id : other->id;
                            uint32_t post = (seg->type == SegmentType::POSTSYNAPSE) ? seg->id : other->id;
                            auto* syn = model.create_synapse(pre, post, SynapseType::CHEMICAL);
                            if (syn) {
                                if (on_disconnect_connection) on_disconnect_connection(conn.id);
                            }
                        }
                        ImGui::PopID();
                        ImGui::SameLine();
                    }
                    ImGui::PushID((int)ci);
                    if (ImGui::SmallButton("x")) {
                        if (on_disconnect_connection) on_disconnect_connection(conn.id);
                    }
                    ImGui::PopID();
                }
            }
            if (!has_conn) {
                ImGui::TextDisabled(TR("panel.properties.no_connections"));
            }
        }
        ImGui::Separator();

        // Электрофизиология
        ImGui::Text("V_m: %.2f мВ", seg->V_m);
        ImGui::Text("Ионы: Na=%.2f K=%.2f Ca=%.4f Cl=%.2f Mg=%.2f",
                    seg->intra_ions[0], seg->intra_ions[1],
                    seg->intra_ions[2], seg->intra_ions[3],
                    seg->intra_ions[4]);
        ImGui::Separator();

        // Модификаторы
        ImGui::Text(TR("panel.properties.modifiers_count"), seg->modifier_count);
        for (int i = 0; i < seg->modifier_count; ++i) {
            ImGui::PushID(i);
            ImGui::BulletText("%s", ModifierName(static_cast<ModifierType>(seg->modifiers[i].type)));
            ImGui::SameLine();
            if (ImGui::SmallButton("(?)")) {
                if (on_show_help) on_show_help((int)seg->modifiers[i].type);
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(60);
            if (ImGui::DragFloat("##density", &seg->modifiers[i].density, 0.01f, 0.0f, 1.0f)) {
                if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
                model.dirty = true;
            }

            // Кнопка «Параметры» для системных типов (< 80)
            uint8_t mtype = (uint8_t)seg->modifiers[i].type;
            if (mtype < 80) {
                const auto* desc = GetModifierParamDesc(mtype);
                if (desc && desc->param_count > 0) {
                    ImGui::SameLine();
                    char param_label[32];
                    snprintf(param_label, sizeof(param_label), "Параметры##%d", i);
                    if (ImGui::SmallButton(param_label)) {
                        ImGui::OpenPopup(param_label);
                    }
                    if (ImGui::BeginPopup(param_label)) {
                        auto& mod = seg->modifiers[i];
                        for (int p = 0; p < desc->param_count; p++) {
                            int si = desc->active_vars + p;
                            if (si >= 7) break; // state[7] зарезервирован
                            float val = mod.state[si];
                            if (val <= 0.0f) val = desc->params[p].def;
                            char lbl[64];
                            snprintf(lbl, sizeof(lbl), "%s (%s)", desc->params[p].name, desc->params[p].unit);
                            if (ImGui::InputFloat(lbl, &val, 0.0f, 0.0f, "%.4f")) {
                                if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
                                mod.state[si] = val;
                                model.dirty = true;
                            }
                            if (ImGui::IsItemHovered())
                                ImGui::SetTooltip("По умолчанию: %.4f [%.2f–%.2f]",
                                                  (double)desc->params[p].def,
                                                  (double)desc->params[p].min,
                                                  (double)desc->params[p].max);
                        }
                        ImGui::EndPopup();
                    }
                }
            }

            ImGui::SameLine();
            if (ImGui::SmallButton("x")) {
                if (on_begin_edit) on_begin_edit();
                seg->remove_modifier(i);
            }
            ImGui::PopID();
        }

        if (ImGui::Button("+ Добавить модификатор")) {
            if (on_add_modifier) on_add_modifier(sel, ModifierType::MOD_AXON_NAV12);
        }
        ImGui::SameLine();
        if (ImGui::Button(TR("menu.edit.copy"))) {
            if (on_begin_edit) on_begin_edit();
            auto copy = *seg;
            copy.id = model.next_id++;
            model.segments.push_back(copy);
        }
        ImGui::SameLine();
        if (ImGui::Button(TR("menu.edit.delete"))) {
            if (on_delete_segment) on_delete_segment(seg->id);
        }

        // ── Гены (для сомы — показать mRNA/белки нейрона) ──────────
        if (seg->type == SegmentType::SOMA) {
            ImGui::Spacing();
            ImGui::Separator();
            if (ImGui::CollapsingHeader("Гены (mRNA \xe2\x86\x92 \xd0\xb1\xd0\xb5\xd0\xbb\xd0\xbe\xd0\xba)")) {
                // Получаем данные ядра если доступны
                NucleusSnapshot ns;
                bool have_data = false;
                if (on_get_nucleus) {
                    int neuron_idx = -1;
                    for (size_t ni = 0; ni < model.neurons.size(); ni++) {
                        if (model.neurons[ni].id == seg->neuron_id) { neuron_idx = (int)ni; break; }
                    }
                    if (neuron_idx >= 0) {
                        ns = on_get_nucleus((uint32_t)neuron_idx);
                        have_data = (ns.neuron_id == (uint32_t)neuron_idx);
                    }
                }
                if (!have_data) {
                    ImGui::TextDisabled("(симуляция не запущена — значения по умолчанию)");
                }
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
                        ImGui::ProgressBar(mrna, ImVec2(140, 0), mrna > 0.01f ? "mRNA" : "");
                        ImGui::SameLine(150); ImGui::Text("%.2f", mrna);
                        ImGui::SameLine(210); ImGui::ProgressBar(prot, ImVec2(140, 0), prot > 0.01f ? "prt" : "");
                        ImGui::SameLine(360); ImGui::Text("%.2f", prot);
                        ImGui::Unindent(16.0f);
                    }
                    ImGui::TreePop();
                }
                ImGui::Spacing();
                if (on_open_gene_panel && ImGui::Button("Открыть полную панель генов")) {
                    on_open_gene_panel();
                }
            }
        }

    } else if (syn) {
        // ── Свойства синапса ─────────────────────────────────────────
        ImGui::Text("СИНАПС #%u", syn->id);
        ImGui::Separator();
        ImGui::Text("Пресегмент: %u", syn->pre_id);
        ImGui::Text("Постсегмент: %u", syn->post_id);

        const char* stype = TR("data.segment_type.unknown");
        switch (syn->type) {
            case SynapseType::CHEMICAL:   stype = "Химический"; break;
            case SynapseType::ELECTRICAL: stype = "Электрический"; break;
            case SynapseType::BRIDGE:     stype = "Мостик"; break;
        }
        ImGui::Text(TR("panel.properties.type_label"), stype);

        if (ImGui::DragFloat("Вес", &syn->weight, 0.01f, 0.0f, 100.0f)) {
            if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
            model.dirty = true;
        }
        if (ImGui::DragFloat(TR("panel.stimulus.delay"), &syn->delay, 0.1f, 0.0f, 1000.0f)) {
            if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
            model.dirty = true;
        }
        if (ImGui::DragFloat("Pre-area (μm²)", &syn->pre_area, 0.01f, 0.001f, 100.0f)) {
            if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
            model.dirty = true;
        }
        ImGui::SetItemTooltip("Контактная площадь активной зоны (active zone):\n"
                              "∼0.05-0.2 μm² в ЦНС. Определяет число везикул и\n"
                              "плотность ауторецепторов на пресинапсе.");
        if (ImGui::DragFloat("Post-area (μm²)", &syn->post_area, 0.01f, 0.001f, 100.0f)) {
            if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
            model.dirty = true;
        }
        ImGui::SetItemTooltip("Площадь постсинаптического уплотнения (PSD):\n"
                              "∼0.05-0.5 μm². Определяет проводимость постсинапти-\n"
                              "ческих рецепторов (scale для g_max).");
        if (ImGui::DragFloat("Вероятность выброса", &syn->release_probability, 0.01f, 0.0f, 1.0f)) {
            if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
            model.dirty = true;
        }
        if (ImGui::DragFloat("Количество NT", &syn->release_amount, 0.01f, 0.0f, 100.0f)) {
            if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
            model.dirty = true;
        }
        if (ImGui::DragFloat("tau clearance", &syn->tau_clearance, 0.1f, 1.0f, 10000.0f)) {
            if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
            model.dirty = true;
        }

        // ── Пресинаптические ауторецепторы ────────────────────────────
        ImGui::Separator();
        ImGui::TextColored(ImVec4(0.5f, 0.8f, 1.0f, 1.0f),
                           "Пресинаптические ауторецепторы (%d):",
                           syn->pre_autoreceptor_count);
        for (int i = 0; i < syn->pre_autoreceptor_count; ++i) {
            ImGui::PushID(i + 1000);
            ImGui::BulletText("%s (d=%.2f)",
                              ModifierName(static_cast<ModifierType>(syn->pre_autoreceptors[i].type)),
                              syn->pre_autoreceptors[i].density);
            ImGui::SameLine();
            if (ImGui::SmallButton("x")) {
                if (on_begin_edit) on_begin_edit();
                for (int j = i; j < syn->pre_autoreceptor_count - 1; ++j)
                    syn->pre_autoreceptors[j] = syn->pre_autoreceptors[j + 1];
                syn->pre_autoreceptor_count--;
            }
            ImGui::PopID();
        }
        if (syn->pre_autoreceptor_count < MAX_PRE_AUTORECEPTORS) {
            if (ImGui::Button("+ Добавить на пресинапс")) {
                if (on_begin_edit) on_begin_edit();
                auto& ar = syn->pre_autoreceptors[syn->pre_autoreceptor_count++];
                ar.type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_5HT1A);
                ar.density = 0.3f;
            }
        }

        // ── Постсинаптические рецепторы ───────────────────────────────
        ImGui::Separator();
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.3f, 1.0f),
                           "Постсинаптические рецепторы (%d):",
                           syn->post_receptor_count);
        for (int i = 0; i < syn->post_receptor_count; ++i) {
            ImGui::PushID(i + 2000);
            ImGui::BulletText("%s (d=%.2f)",
                              ModifierName(static_cast<ModifierType>(syn->post_receptors[i].type)),
                              syn->post_receptors[i].density);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(60);
            if (ImGui::DragFloat("##pdens", &syn->post_receptors[i].density, 0.01f, 0.0f, 1.0f)) {
                if (ImGui::IsItemActivated() && on_begin_edit) on_begin_edit();
                model.dirty = true;
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("x")) {
                if (on_begin_edit) on_begin_edit();
                for (int j = i; j < syn->post_receptor_count - 1; ++j)
                    syn->post_receptors[j] = syn->post_receptors[j + 1];
                syn->post_receptor_count--;
            }
            ImGui::PopID();
        }
        if (syn->post_receptor_count < MAX_POST_RECEPTORS) {
            if (ImGui::Button("+ Добавить на постсинапс")) {
                if (on_begin_edit) on_begin_edit();
                auto& pr = syn->post_receptors[syn->post_receptor_count++];
                pr.type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_AMPA);
                pr.density = 0.5f;
            }
        }

        // Нейромедиаторы в щели
        ImGui::Separator();
        if (ImGui::TreeNode("Концентрации в щели")) {
            for (int i = 0; i < NT_COUNT; ++i) {
                ImGui::Text("%s: %.3f", NeurotransmitterName(i), syn->cleft_nt[i]);
            }
            ImGui::TreePop();
        }

        ImGui::Separator();
        if (ImGui::Button(TR("menu.edit.copy"))) {
            if (on_begin_edit) on_begin_edit();
            auto copy = *syn;
            copy.id = model.next_id++;
            model.synapses.push_back(copy);
        }
        ImGui::SameLine();
        if (ImGui::Button(TR("menu.edit.delete"))) {
            if (on_delete_synapse) on_delete_synapse(syn->id);
        }
    }

    ImGui::End();
}
