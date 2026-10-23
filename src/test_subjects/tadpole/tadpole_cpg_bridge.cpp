// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_cpg_bridge.cpp — мост между Core POD-типами и Studio.
// Изолированный translation unit: включает ТОЛЬКО Core-заголовки.
// Не включает data_model.h — нет конфликта типов Segment/Synapse.

#include "cpg_config.h"     // cpg::build_cpg, cpg::save_bion
#include <cstdio>

// Генерирует CPG-сеть (6 сегментов) и сохраняет в .bion файл.
// Вызывается из Studio-кода (tadpole_debug_network.cpp).
// Возвращает 0 при успехе, <0 при ошибке.
int cpg_bridge_generate(const char* path) {
    cpg::CpgNetwork net = cpg::build_cpg(cpg::N_SEGMENTS, -1);  // no-kick: все resting, запуск током (вариант A)
    int ret = cpg::save_bion(net, path);
    if (ret != 0) {
        return ret;
    }
    printf("[CPG-Bridge] CPG network saved: %s (%zu segs, %zu syns, %d neurons)\n",
           path, net.segments.size(), net.synapses.size(), net.N_neurons);
    return 0;
}
