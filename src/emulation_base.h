// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"
#include <string>

// ── Базовый класс внешней эмуляции ───────────────────────────────────────
class ExternalEmulation {
public:
    std::string name;
    bool running = false;

    virtual ~ExternalEmulation() = default;
    virtual void init() = 0;
    virtual void step(float dt, NetworkModel* network) = 0;
    virtual void render_visualization() = 0;
    virtual void shutdown() = 0;
};
