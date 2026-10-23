// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// Генератор отладочной сети головастика — headless
#include <cstdio>
#include <cstring>
#include "src/data_model.h"
#include "src/test_subjects/tadpole/tadpole_debug_network.h"
#include "src/serialization.h"

int main() {
    printf("Generating debug tadpole network...\n");
    fflush(stdout);

    NetworkModel net;
    generate_debug_tadpole_network(net);

    printf("Generated: %zu segments, %zu synapses\n",
           net.segments.size(), net.synapses.size());

    int glia = 0;
    for (auto& s : net.segments) {
        for (int j = 0; j < s.modifier_count && j < 16; j++) {
            if (s.modifiers[j].mod_type() == ModifierType::MOD_GLIAL_KIR41) { glia++; break; }
        }
    }
    printf("  Glial cells: %d\n", glia);

    const char* path = "network.bion";
    if (!SaveNetwork(net, path)) {
        printf("ERROR: SaveNetwork failed\n");
        return 1;
    }
    printf("Saved: %s\n", path);
    return 0;
}
