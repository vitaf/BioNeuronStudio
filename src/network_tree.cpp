// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "network_tree.h"
#include <imgui.h>
#include <cstdio>
#include <cstring>

void NetworkTree::Render(NetworkModel& model) {
    ImGui::Begin(TR("menu.window.network_tree"));

    // ── Заголовок сети ─────────────────────────────────────────────────
    const char* mode_str = (model.bion_mode == BION_MODE_BIOLOGICAL) ? "BIOLOGICAL" : "ARBITRARY";
    ImVec4 mode_color = (model.bion_mode == BION_MODE_BIOLOGICAL)
                        ? ImVec4(0.3f, 0.8f, 0.3f, 1.0f)
                        : ImVec4(0.8f, 0.6f, 0.2f, 1.0f);

    char title[256];
    const char* fname = model.bion_filename.empty() ? TR("panel.network_tree.new_network") : model.bion_filename.c_str();
    // Извлекаем только имя файла
    const char* basename = strrchr(fname, '/');
    if (basename) basename++; else basename = fname;

    snprintf(title, sizeof(title), "Сеть \"%s\"###NetworkRoot", basename);
    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::TreeNode(title)) {
        ImGui::SameLine();
        ImGui::TextColored(mode_color, "[%s]", mode_str);
        RenderNetworkNode(model);
        ImGui::TreePop();
    }

    ImGui::End();
}

void NetworkTree::RenderNetworkNode(NetworkModel& model) {
    // ── Нейроны ────────────────────────────────────────────────────────
    for (int ni = 0; ni < (int)model.neurons.size(); ++ni) {
        auto& neuron = model.neurons[ni];
        RenderNeuronNode(model, neuron, ni);
    }

    // ── Синапсы ────────────────────────────────────────────────────────
    RenderSynapseSection(model);
}

void NetworkTree::RenderNeuronNode(NetworkModel& model, NeuronInfo& neuron, int neuron_idx) {
    char label[128];
    snprintf(label, sizeof(label), "Нейрон %u \"%s\"###Neuron%u",
             neuron.id, neuron.name.c_str(), neuron.id);

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen;
    if (ImGui::TreeNodeEx(label, flags)) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120);
        if (ImGui::DragFloat("##thresh", &neuron.threshold, 1.0f, -80.0f, -10.0f, "Порог %.0f mV"))
            model.dirty = true;

        // Контекстное меню нейрона
        if (ImGui::BeginPopupContextItem("NeuronCtxMenu")) {
            if (ImGui::MenuItem(TR("panel.network_tree.focus"))) {
                if (on_focus_neuron) on_focus_neuron(neuron.id);
            }
            ImGui::EndPopup();
        }

        // Сегменты этого нейрона
        uint32_t start = neuron.segment_start;
        uint32_t end   = start + neuron.segment_count;
        if (end > (uint32_t)model.segments.size()) end = (uint32_t)model.segments.size();

        for (uint32_t i = start; i < end; ++i) {
            auto& seg = model.segments[i];
            if (seg.neuron_id != neuron.id) continue;
            RenderSegmentNode(model, seg);
        }

        ImGui::TreePop();
    }
}

void NetworkTree::RenderSegmentNode(NetworkModel& model, SegmentSnapshot& seg) {
    char label[128];
    const char* type_icon = "?";
    switch (seg.type) {
        case SegmentType::SOMA:       type_icon = "сома"; break;
        case SegmentType::DENDRITE:   type_icon = "дендрит"; break;
        case SegmentType::AXON:       type_icon = "аксон"; break;
        case SegmentType::PRESYNAPSE: type_icon = "пресинапс"; break;
        case SegmentType::POSTSYNAPSE: type_icon = "постсинапс"; break;
        case SegmentType::NECK:        type_icon = "перешеек"; break;
    }
    snprintf(label, sizeof(label), "Сегмент %u (%s)###Seg%u", seg.id, type_icon, seg.id);

    // Подсветка выделенного
    bool is_selected = (seg.id == model.selected_id);
    if (is_selected) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.9f, 0.3f, 1.0f));
    }

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow;
    if (ImGui::TreeNodeEx(label, flags)) {
        // V_m в реальном времени
        ImGui::SameLine();
        if (model.simulating) {
            ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.5f, 1.0f), "V_m=%.1f", seg.V_m);
        } else {
            ImGui::TextDisabled("V_m=%.1f", seg.V_m);
        }

        // Клик для выбора
        if (ImGui::IsItemClicked()) {
            model.selected_id = seg.id;
            if (on_select_segment) on_select_segment(seg.id);
        }

        // Контекстное меню
        if (ImGui::BeginPopupContextItem("SegmentCtxMenu")) {
            if (ImGui::MenuItem(TR("viewport.context.disconnect"))) {
                if (on_disconnect_segment) on_disconnect_segment(seg.id);
            }
            if (ImGui::MenuItem(TR("menu.edit.delete"))) {
                if (on_delete_segment) on_delete_segment(seg.id);
            }
            ImGui::EndPopup();
        }

        // Модификаторы
        for (int i = 0; i < seg.modifier_count; ++i) {
            ImGui::PushID(i);
            ImGui::BulletText("%s  d=%.2f",
                              ModifierName(static_cast<ModifierType>(seg.modifiers[i].type)),
                              seg.modifiers[i].density);
            ImGui::SameLine();
            if (ImGui::SmallButton("(?)")) {
                if (on_show_help) on_show_help((int)seg.modifiers[i].type);
            }
            ImGui::PopID();
        }

        ImGui::TreePop();
    }

    if (is_selected) {
        ImGui::PopStyleColor();
    }

    // Клик по сегменту (вне tree node)
    if (ImGui::IsItemClicked()) {
        model.selected_id = seg.id;
        if (on_select_segment) on_select_segment(seg.id);
    }
}

void NetworkTree::RenderSynapseSection(NetworkModel& model) {
    char label[64];
    snprintf(label, sizeof(label), "Синапсы (%zu)###SynapsesRoot", model.synapses.size());

    if (ImGui::TreeNode(label)) {
        for (auto& syn : model.synapses) {
            RenderSynapseNode(model, syn);
        }
        ImGui::TreePop();
    }
}

void NetworkTree::RenderSynapseNode(NetworkModel& model, SynapseSnapshot& syn) {
    char label[128];
    const char* stype = "?";
    switch (syn.type) {
        case SynapseType::CHEMICAL:   stype = "chemical"; break;
        case SynapseType::ELECTRICAL: stype = "electrical"; break;
        case SynapseType::BRIDGE:     stype = "bridge"; break;
    }
    snprintf(label, sizeof(label), "Синапс %u: Seg_%u → Seg_%u [%s]###Syn%u",
             syn.id, syn.pre_id, syn.post_id, stype, syn.id);

    bool is_selected = (syn.id == model.selected_id);
    if (is_selected) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.9f, 0.3f, 1.0f));
    }

    if (ImGui::TreeNode(label)) {
        if (ImGui::IsItemClicked()) {
            model.selected_id = syn.id;
            if (on_select_synapse) on_select_synapse(syn.id);
        }

        // Пресинаптические ауторецепторы
        if (syn.pre_autoreceptor_count > 0) {
            ImGui::TextColored(ImVec4(0.5f, 0.8f, 1.0f, 1.0f), "Пре (%d):", syn.pre_autoreceptor_count);
            for (int i = 0; i < syn.pre_autoreceptor_count; ++i) {
                ImGui::PushID(i + 1000);
                ImGui::BulletText("%s  d=%.2f [модулятор выброса]",
                                  ModifierName(static_cast<ModifierType>(syn.pre_autoreceptors[i].type)),
                                  syn.pre_autoreceptors[i].density);
                ImGui::SameLine();
                if (ImGui::SmallButton("(?)")) {
                    if (on_show_help) on_show_help((int)syn.pre_autoreceptors[i].type);
                }
                ImGui::PopID();
            }
        }

        // Постсинаптические рецепторы
        if (syn.post_receptor_count > 0) {
            ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.3f, 1.0f), "Пост (%d):", syn.post_receptor_count);
            for (int i = 0; i < syn.post_receptor_count; ++i) {
                ImGui::PushID(i + 2000);
                ImGui::BulletText("%s  d=%.2f",
                                  ModifierName(static_cast<ModifierType>(syn.post_receptors[i].type)),
                                  syn.post_receptors[i].density);
                ImGui::SameLine();
                if (ImGui::SmallButton("(?)")) {
                    if (on_show_help) on_show_help((int)syn.post_receptors[i].type);
                }
                ImGui::PopID();
            }
        }

        // Контекстное меню
        if (ImGui::BeginPopupContextItem("SynapseCtxMenu")) {
            if (ImGui::MenuItem(TR("menu.edit.delete"))) {
                if (on_delete_synapse) on_delete_synapse(syn.id);
            }
            ImGui::EndPopup();
        }

        ImGui::TreePop();
    }

    if (is_selected) {
        ImGui::PopStyleColor();
    }

    if (ImGui::IsItemClicked()) {
        model.selected_id = syn.id;
        if (on_select_synapse) on_select_synapse(syn.id);
    }
}

void NetworkTree::ShowContextMenu(NetworkModel& model) {
    // Контекстное меню обрабатывается в каждом узле через BeginPopupContextItem
    (void)model;
}
