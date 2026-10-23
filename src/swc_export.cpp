// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// swc_export.cpp — Экспорт NetworkModel в формат SWC (ASCII, 7 колонок)
// Формат: index type x y z radius parent
//   type 1 = soma, type 2 = axon, type 3 = dendrite, type 5 = custom (PRE/POST)

#include "swc_export.h"
#include <cstdio>
#include <unordered_map>
#include <cmath>

// Маппинг SegmentType → SWC type
static int swc_type_for(SegmentType t) {
    switch (t) {
        case SegmentType::SOMA:        return 1;
        case SegmentType::AXON:        return 2;
        case SegmentType::DENDRITE:    return 3;
        case SegmentType::PRESYNAPSE:  return 5;
        case SegmentType::POSTSYNAPSE: return 5;
        case SegmentType::NECK:        return 0;  // SWC не имеет типа "перешеек"
        default: return 0;
    }
}

// Построение parent-связей из IntraConnection
static std::unordered_map<uint32_t, uint32_t> build_parent_map(const NetworkModel& model) {
    std::unordered_map<uint32_t, uint32_t> parent;
    for (auto& conn : model.connections) {
        // parent = тот кто соединён с меньшим Z (ближе к соме)
        auto* sa = model.find_segment(conn.segment_a);
        auto* sb = model.find_segment(conn.segment_b);
        if (!sa || !sb) continue;
        if (sa->position.z < sb->position.z)
            parent[sb->id] = sa->id;
        else if (sb->position.z < sa->position.z)
            parent[sa->id] = sb->id;
    }
    return parent;
}

bool ExportSWC(const NetworkModel& model, const char* filename, std::string& err) {
    if (model.segments.empty()) {
        err = "Модель не содержит сегментов";
        return false;
    }

    FILE* f = fopen(filename, "w");
    if (!f) {
        err = std::string("Не удалось открыть файл для записи: ") + filename;
        return false;
    }

    auto parent = build_parent_map(model);

    // SWC header
    fprintf(f, "# SWC file exported by BioNeuronStudio\n");
    fprintf(f, "# Segments: %zu, Connections: %zu, Synapses: %zu\n",
            model.segments.size(), model.connections.size(), model.synapses.size());

    // Index counter (SWC требует 1-based индексы)
    int swc_idx = 1;
    std::unordered_map<uint32_t, int> id_to_swc;
    for (auto& seg : model.segments) id_to_swc[seg.id] = swc_idx++;

    // Вывод сегментов
    for (auto& seg : model.segments) {
        int idx = id_to_swc[seg.id];
        int type = swc_type_for(seg.type);
        int p = 0;
        if (parent.count(seg.id)) {
            auto it = id_to_swc.find(parent[seg.id]);
            if (it != id_to_swc.end()) p = it->second;
        } else if (seg.type == SegmentType::SOMA) {
            p = -1; // сома — корень
        }
        float r = seg.radius;
        if (r < 0.01f) r = 0.5f; // минимальный радиус для SWC
        fprintf(f, "%d %d %.3f %.3f %.3f %.3f %d\n",
                idx, type, seg.position.x, seg.position.y, seg.position.z, r, p);
    }

    fclose(f);
    return true;
}
