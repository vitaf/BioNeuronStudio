// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"
#include <functional>

// ── Древовидная панель иерархии сети ────────────────────────────────────
class NetworkTree {
public:
    // Колбэки
    std::function<void(uint32_t segment_id)>          on_select_segment;
    std::function<void(uint32_t synapse_id)>          on_select_synapse;
    std::function<void(uint32_t segment_id, ModifierType)> on_add_modifier;
    std::function<void(uint32_t seg_id)>              on_delete_segment;
    std::function<void(uint32_t syn_id)>              on_delete_synapse;
    std::function<void(uint32_t neuron_id)>           on_focus_neuron;
    std::function<void(uint32_t seg_id)>              on_disconnect_segment;
    std::function<void(int type_id)>                   on_show_help;

    void Render(NetworkModel& model);

private:
    void RenderNetworkNode(NetworkModel& model);
    void RenderNeuronNode(NetworkModel& model, NeuronInfo& neuron, int neuron_idx);
    void RenderSegmentNode(NetworkModel& model, SegmentSnapshot& seg);
    void RenderSynapseSection(NetworkModel& model);
    void RenderSynapseNode(NetworkModel& model, SynapseSnapshot& syn);
    void ShowContextMenu(NetworkModel& model);

    // Состояние UI
    int context_menu_target_ = -1;  // -1 = нет, 0 = сегмент, 1 = синапс
    uint32_t context_menu_id_ = 0;
};
