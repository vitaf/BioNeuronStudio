// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// nucleus_converter.h — конвертер Core Nucleus (сырые байты, 52 б. sparse) → NucleusSnapshot
// Не зависит от ImGui/i18n — может использоваться в тестах.
// v15: гены разреженные (gene_offset/gene_count → SoA g_gene_storage), НЕ плотный массив в ядре.

#pragma once
#include "data_model.h"

inline void NucleusToSnapshot(const void* raw, NucleusSnapshot& ns) {
    const uint8_t* p = (const uint8_t*)raw;
    ns.neuron_id              = *(const uint32_t*)(p + 0);
    ns.enabled                = *(const uint8_t*)(p + 4) != 0;
    ns.consolidation_mode     = *(const uint8_t*)(p + 5);
    ns.consolidation_interval = *(const uint32_t*)(p + 8);   // consolidation_interval_ticks
    ns.last_consolidation_tick = *(const uint32_t*)(p + 12);
    // Гены (gene_offset @16, gene_count @20) — разреженные, в SoA g_gene_storage, НЕ в Nucleus.
    // gene_activity/protein_level заполняются отдельно из Core SoA (не здесь — см. #125).
    ns.protein_synthesis_rate = *(const float*)(p + 24);
    ns.pcreb_level            = *(const float*)(p + 28);
    ns.erk_level              = *(const float*)(p + 32);
    ns.nfkb_level             = *(const float*)(p + 36);
    ns.mtorc1_level           = *(const float*)(p + 40);
    ns.amino_acid_level       = *(const float*)(p + 44);
}

inline void SnapshotToNucleus(const NucleusSnapshot& ns, void* raw) {
    uint8_t* p = (uint8_t*)raw;
    *(uint32_t*)(p + 0)  = ns.neuron_id;
    *(uint8_t*)(p + 4)   = ns.enabled ? 1 : 0;
    *(uint8_t*)(p + 5)   = ns.consolidation_mode;
    *(uint32_t*)(p + 8)  = ns.consolidation_interval;   // consolidation_interval_ticks
    *(uint32_t*)(p + 12) = ns.last_consolidation_tick;
    // gene_offset/gene_count — геном управляет Core SoA, не трогаем здесь.
    *(float*)(p + 24) = ns.protein_synthesis_rate;
    *(float*)(p + 28) = ns.pcreb_level;
    *(float*)(p + 32) = ns.erk_level;
    *(float*)(p + 36) = ns.nfkb_level;
    *(float*)(p + 40) = ns.mtorc1_level;
    *(float*)(p + 44) = ns.amino_acid_level;
}
