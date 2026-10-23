// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include <imgui.h>
#include <cstdint>

class SimulationBridge;

class StimulusDialog {
public:
    bool open = false;

    void Render(SimulationBridge* bridge, uint32_t selectedSegment);
};
