// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// Утилита: создание тестового .bion-нейрона (v4)
// Собирается вместе с BioNeuronStudio, использует общие заголовки
#include <cstdio>
#include <cstring>
#include <ctime>

// Используем заголовки студии (совместимы с ядром через bion_format.h)
#include "../src/data_model.h"
#include "../src/bion_format.h"

int main() {
    // ── Заголовок ──────────────────────────────────────────────────────────
    BionNetworkHeader hdr = {};
    hdr.magic           = BION_MAGIC;
    hdr.version          = BION_VERSION;
    hdr.mode             = MODE_BIOLOGICAL;
    hdr.diffusion_type   = DIFFUSION_OFF;
    hdr.num_neurons      = 1;
    hdr.num_segments     = 2;
    hdr.num_intra_connections = 1;
    hdr.num_synapses     = 0;
    hdr.timestamp        = (uint64_t)time(nullptr);
    strncpy(hdr.build_id, "util_v1", sizeof(hdr.build_id) - 1);

    // ── Нейрон ─────────────────────────────────────────────────────────────
    BionNeuron neuron = {};
    neuron.id = 0;
    neuron.segment_start = 0;
    neuron.segment_count = 2;
    neuron.soma_index    = 0;
    neuron.threshold     = -40.0f;

    // ── Сегменты ───────────────────────────────────────────────────────────
    BionSegment segs[2] = {};

    // Сома (id=1, не 0 — 0 зарезервирован как «нет выбора» в Studio)
    segs[0].id        = 1;
    segs[0].neuron_id = 0;
    segs[0].position  = {0, 0, 0};
    segs[0].direction = {0, 1, 0};      // v4
    segs[0].length    = 100.0f;
    segs[0].radius    = 10.0f;
    segs[0].V_m       = -65.0f;
    segs[0].intra_ions[0] = 10.0f;      // Na
    segs[0].extra_ions[0] = 140.0f;
    segs[0].intra_ions[1] = 140.0f;     // K
    segs[0].extra_ions[1] = 4.0f;
    segs[0].intra_ions[2] = 0.0001f;    // Ca
    segs[0].extra_ions[2] = 1.0f;
    segs[0].intra_ions[3] = 10.0f;      // Cl
    segs[0].extra_ions[3] = 120.0f;
    segs[0].ATP_level   = 1.0f;
    segs[0].temperature = 310.15f;      // 37°C
    segs[0].segment_type = (uint8_t)SegmentType::SOMA;

    // Na/K канал (44-байтный BionModifier v4)
    segs[0].modifiers[0].type    = 0;   // MOD_AXON_NAV12
    segs[0].modifiers[0].density = 1.0f;
    segs[0].modifiers[0].state[0] = 0.05f;  // m
    segs[0].modifiers[0].state[1] = 0.6f;   // h
    segs[0].modifiers[0].state[2] = 0.3f;   // n
    segs[0].modifiers[0].active_vars = 3;

    // Na/K насос
    segs[0].modifiers[1].type    = 7;   // MOD_PUMP_NAK
    segs[0].modifiers[1].density = 1.0f;
    segs[0].modifier_count = 2;

    // Аксон
    segs[1] = segs[0];  // копируем базовые параметры из сомы
    segs[1].id        = 2;
    segs[1].neuron_id = 0;
    segs[1].position  = {0, 100.0f, 0};
    segs[1].direction = {0, 1, 0};
    segs[1].length    = 200.0f;
    segs[1].radius    = 2.0f;
    segs[1].segment_type = (uint8_t)SegmentType::AXON;
    // Только Na/K канал, без насоса
    segs[1].modifiers[0].type    = 0;
    segs[1].modifiers[0].density = 0.5f;
    segs[1].modifiers[0].active_vars = 3;
    segs[1].modifier_count = 1;

    // ── Внутриклеточная связь ──────────────────────────────────────────────
    BionIntraConnection conn = {};
    conn.segment_a = 0;  // Индекс сомы (0-based)
    conn.segment_b = 1;  // Индекс аксона (0-based)
    conn.coupling_resistance = 100.0f;

    // ── Запись .bion ───────────────────────────────────────────────────────
    const char* filename = "test_neuron.bion";
    FILE* f = fopen(filename, "wb");
    if (!f) {
        fprintf(stderr, "Ошибка: не могу создать файл %s\n", filename);
        return 1;
    }

    fwrite(&hdr, sizeof(hdr), 1, f);
    fwrite(&neuron, sizeof(neuron), 1, f);
    fwrite(segs, sizeof(segs), 1, f);
    fwrite(&conn, sizeof(conn), 1, f);
    fclose(f);

    printf("Создан файл: %s\n", filename);
    printf("  Версия: v4\n");
    printf("  Сегментов: 2 (сома + аксон)\n");
    printf("  Связей: 1\n");
    printf("  Размер: %zu байт\n",
           sizeof(BionNetworkHeader) + sizeof(BionNeuron)
           + 2 * sizeof(BionSegment) + sizeof(BionIntraConnection));
    return 0;
}
