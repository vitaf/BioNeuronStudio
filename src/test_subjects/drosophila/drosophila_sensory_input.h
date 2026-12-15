// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// drosophila_sensory_input.h — стимул-драйв сенсорных нейронов личинки.
// Связывает сенсорный слой (LarvaSensors) с сенсор-гейт каналами нейронов коннектома:
//   свет → Rh1 (MOD_RHODOPSIN) → каскад Gq/PLC/DAG → TRP/TRPL;
//   запах → Orco (MOD_ORCO), касание → NOMPC (MOD_NOMPC), вкус → Gr (MOD_GR).
// Стимул = state[1] канала (интенсивность 0..1) — как в индивидуальных тестах нейронов.

#pragma once
#include "drosophila_sensors.h"
#include "../../data_model.h"
#include "../../simulation_core_api.h"

namespace Drosophila {

// LarvaSensorType → сенсор-гейт канал (state[1] = интенсивность стимула 0..1).
inline ModifierType sensory_channel_for(LarvaSensorType t) {
    switch (t) {
        case LarvaSensorType::Olfactory:      return ModifierType::MOD_ORCO;
        case LarvaSensorType::Mechano:        return ModifierType::MOD_NOMPC;
        case LarvaSensorType::Gustatory:      return ModifierType::MOD_GR;
        case LarvaSensorType::Photoreceptive: return ModifierType::MOD_RHODOPSIN;
        default:                              return ModifierType::MOD_NOMPC;
    }
}

// Применить стимул к загруженной сети (Core-сегменты): у сегментов с сенсор-каналом
// заданного типа → state[1] = intensity. Возвращает число задетых НЕЙРОНОВ (дедуп по neuron_id).
inline uint32_t apply_sensory_stimulus(void* segs, uint32_t n, int seg_size,
                                       LarvaSensorType t, float intensity) {
    ModifierType ch = sensory_channel_for(t);
    uint32_t seen[64] = {0};
    uint32_t seen_n = 0;
    for (uint32_t i = 0; i < n; i++) {
        char* s = (char*)segs + (size_t)i * seg_size;
        uint8_t mc = core_seg_modcount(s);
        for (uint8_t j = 0; j < mc; j++) {
            if (core_seg_modtype(s, j) == (uint8_t)ch) {
                core_mod_state(core_seg_modifier(s, j))[1] = intensity;
                uint32_t nid = core_seg_neuron_id(s);
                bool dup = false;
                for (uint32_t k = 0; k < seen_n; k++) if (seen[k] == nid) { dup = true; break; }
                if (!dup && seen_n < 64) seen[seen_n++] = nid;
                break;   // один сенсор-канал на сегмент (дендрит-трансдьюсер)
            }
        }
    }
    return seen_n;   // число уникальных нейронов
}

}  // namespace Drosophila
