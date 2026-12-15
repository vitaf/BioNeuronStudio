// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// drosophila_types.h — базовые типы модели дрозофилы (Drosophila melanogaster): типы нейронов, стадии, параметры генерации

#pragma once
#include <cstdint>

// ── Типы нейронов дрозофилы (плейсхолдер, фаза 0) ──────────────────────────
enum class DrosophilaNeuronType : uint8_t {
    KenyonCell = 0,
    ProjectionNeuron,
    LocalNeuron,
    OlfactoryReceptorNeuron,
    aCC_MN,
    GiantFiber,
    MushroomBodyOutput,
    COUNT
};

// ── Стадии развития ────────────────────────────────────────────────────────
enum class DrosophilaStage : uint8_t { LARVA = 0, IMAGO = 1 };

// ── Параметры генерации ────────────────────────────────────────────────────
struct DrosophilaGenerationParams {
    // TODO фаза 1+: стадия, число нейронов, плотности (Günay 2015).
};
