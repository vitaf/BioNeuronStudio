// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Панель «Параметры клетки» — отображение генной активности, уровней белков,
// сигнальных путей и настроек консолидации для выбранного нейрона.

#pragma once
#include "data_model.h"
#include "nucleus_converter.h"
#include <functional>

class CellParametersPanel {
public:
    CellParametersPanel();

    // Коллбэки
    std::function<NucleusSnapshot(uint32_t)> on_get_nucleus;   // получить снимок ядра
    std::function<int(uint32_t)>             on_get_neuron_count; // количество нейронов
    std::function<void(uint32_t)>            on_set_interval;   // установить интервал консолидации
    std::function<uint32_t()>                on_get_interval;   // глобальный интервал
    std::function<uint32_t()>                on_get_pending;    // ожидающие события
    std::function<void()>                    on_reset_genes;    // сброс генной экспрессии
    std::function<void()>                    on_start_consolidation;
    std::function<void()>                    on_stop_consolidation;

    void Render(bool* p_open);

private:
    int selected_neuron_ = 0;
};
