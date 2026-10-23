// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"
#include <functional>

class BuildPanel {
public:
    // Колбэки на действия
    std::function<void()> on_create_segment;
    std::function<void()> on_create_neuron;
    std::function<void()> on_create_synapse;
    std::function<void(ModifierType)> on_add_modifier;
    std::function<void(const char* template_name)> on_apply_template;
    std::function<void(int type_id)>               on_show_help;
    std::function<NucleusSnapshot(uint32_t)>        on_get_nucleus;
    std::function<void()>                           on_open_gene_panel;
    std::function<bool(uint32_t, const void*)>      on_set_nucleus;   // сохранить ядро
    std::function<bool(uint32_t)>                   on_reset_neuron;  // сбросить нейрон
    std::function<void(const std::string&)>         on_load_template; // загрузить .bion

    void Render(NetworkModel& model);
};
