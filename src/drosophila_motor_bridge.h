// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// drosophila_motor_bridge.h — моторный пул (VNC) + мост DN-VNC→МН.
// Мозговой коннектом Winding НЕ содержит моторных нейронов (они в брюшном нервном
// стволе VNC). Поэтому: (1) строим пул aCC/MN (по одному на сегмент A1-A8, ×2 для
// билатерального); (2) мост — нисходящие нейроны DN-VNC (мозг) → МН (nAChR,
// возбуждающий; биологически DN идут на премоторные интернейроны, но для петли —
// прямое упрощение). aCC_MN уже несёт Cav2.1-терминаль (глутамат NMJ) и входы
// nAChR/GABA_A.

#pragma once
#include "data_model.h"
#include "neuron_library.h"
#include "blueprint_assembly.h"
#include <vector>
#include <string>

namespace DrosophilaMotorBridge {

// Построить пул моторных нейронов aCC/MN. bilateral=true → 2×segments (лево/право).
// Возвращает id сом МН (для моста).
inline std::vector<uint32_t> build_motor_pool(NetworkModel& model, int segments = 8, bool bilateral = true) {
    std::vector<uint32_t> mn_soma_ids;
    int n = bilateral ? segments * 2 : segments;
    for (int i = 0; i < n; i++) {
        size_t before = model.segments.size();
        assembleNeuron(model, NeuronLibrary::Drosophila::aCC_MN(), (float)(i * 30.0f));
        if (before < model.segments.size()) {
            // Первый новый сегмент — сома МН (assembleNeuron строит сому первой).
            mn_soma_ids.push_back(model.segments[before].id);
        }
    }
    return mn_soma_ids;
}

// Мост DN-VNC → МН: для каждого нисходящего нейрона (celltype в имени) → все МН (nAChR).
// Честная локализация: pre = аксон-терминаль DN (выброс), post = дендрит МН (вход).
inline uint32_t bridge_dnvnc_to_mn(NetworkModel& model, const std::vector<uint32_t>& mn_soma_ids) {
    // ── Терминали DN (последний аксон сегмент = терминаль с Cav2.1) ──
    std::vector<uint32_t> dn_terminal_ids;
    for (const auto& n : model.neurons) {
        if (n.name.find("DN-VNC") == std::string::npos) continue;
        uint32_t term = 0;
        uint32_t end = n.segment_start + n.segment_count;
        for (uint32_t s = n.segment_start; s < end && s < model.segments.size(); s++)
            if (model.segments[s].type == SegmentType::AXON) term = model.segments[s].id;  // последний аксон
        dn_terminal_ids.push_back(term ? term : model.segments[n.segment_start].id);
    }

    // ── Дендриты МН (по soma id → neuron_id → первый DENDRITE) ──
    std::vector<uint32_t> mn_dendrite_ids;
    for (uint32_t mn : mn_soma_ids) {
        uint32_t nid = 0;
        for (const auto& seg : model.segments) if (seg.id == mn) { nid = seg.neuron_id; break; }
        uint32_t dend = 0;
        if (nid) for (const auto& seg : model.segments)
            if (seg.neuron_id == nid && seg.type == SegmentType::DENDRITE) { dend = seg.id; break; }
        mn_dendrite_ids.push_back(dend ? dend : mn);
    }

    uint32_t added = 0;
    for (uint32_t dn : dn_terminal_ids) {
        for (uint32_t mn : mn_dendrite_ids) {
            SynapseSnapshot sy;
            sy.id = (uint32_t)model.synapses.size() + 1;
            sy.pre_id = dn;
            sy.post_id = mn;
            sy.type = SynapseType::CHEMICAL;
            sy.weight = 1.0f;
            sy.post_receptor_count = 1;
            sy.post_receptors[0].type = (uint8_t)ModifierType::MOD_NT_RECEPTOR_NICOTINIC;  // ACh → nAChR
            sy.post_receptors[0].density = 0.5f;
            model.synapses.push_back(sy);
            added++;
        }
    }
    return added;
}

}  // namespace DrosophilaMotorBridge
