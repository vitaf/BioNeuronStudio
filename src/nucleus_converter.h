// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// nucleus_converter.h — конвертер Core Nucleus (сырые байты) → NucleusSnapshot
// Не зависит от ImGui/i18n — может использоваться в тестах.

#pragma once
#include "data_model.h"

inline void NucleusToSnapshot(const void* raw, NucleusSnapshot& ns) {
    const uint8_t* p = (const uint8_t*)raw;
    ns.neuron_id              = *(const uint32_t*)(p + 0);
    ns.enabled                = *(const uint8_t*)(p + 4) != 0;
    ns.consolidation_mode     = *(const uint8_t*)(p + 5);
    ns.consolidation_interval = *(const uint32_t*)(p + 8);
    ns.last_consolidation_tick = *(const uint32_t*)(p + 12);
    for (int i = 0; i < GENE_COUNT_STUDIO; i++) {
        ns.gene_activity[i] = *(const float*)(p + 16 + i * 4);
        ns.protein_level[i] = *(const float*)(p + 200 + i * 4);
    }
    ns.protein_synthesis_rate = *(const float*)(p + 384);
    ns.pcreb_level            = *(const float*)(p + 388);
    ns.erk_level              = *(const float*)(p + 392);
    ns.nfkb_level             = *(const float*)(p + 396);
    ns.mtorc1_level           = *(const float*)(p + 400);
    ns.amino_acid_level       = *(const float*)(p + 404);
}

inline void SnapshotToNucleus(const NucleusSnapshot& ns, void* raw) {
    uint8_t* p = (uint8_t*)raw;
    *(uint32_t*)(p + 0)   = ns.neuron_id;
    *(uint8_t*)(p + 4)    = ns.enabled ? 1 : 0;
    *(uint8_t*)(p + 5)    = ns.consolidation_mode;
    *(uint32_t*)(p + 8)   = ns.consolidation_interval;
    *(uint32_t*)(p + 12)  = ns.last_consolidation_tick;
    for (int i = 0; i < GENE_COUNT_STUDIO; i++) {
        *(float*)(p + 16 + i * 4)   = ns.gene_activity[i];
        *(float*)(p + 200 + i * 4)  = ns.protein_level[i];
    }
    *(float*)(p + 384) = ns.protein_synthesis_rate;
    *(float*)(p + 388) = ns.pcreb_level;
    *(float*)(p + 392) = ns.erk_level;
    *(float*)(p + 396) = ns.nfkb_level;
    *(float*)(p + 400) = ns.mtorc1_level;
    *(float*)(p + 404) = ns.amino_acid_level;
}
