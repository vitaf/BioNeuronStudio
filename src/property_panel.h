// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"
#include <functional>

class PropertyPanel {
public:
    std::function<void(uint32_t)> on_delete_segment;
    std::function<void(uint32_t)> on_delete_synapse;
    std::function<void(uint32_t, ModifierType)> on_add_modifier;
    std::function<void(uint32_t conn_id)> on_disconnect_connection;
    std::function<void(int type_id)> on_show_help;
    std::function<void()> on_begin_edit;  // вызывается перед любым изменением модели
    std::function<NucleusSnapshot(uint32_t)> on_get_nucleus;  // генная информация нейрона
    std::function<void()> on_open_gene_panel;  // открыть полную панель генов

    void Render(NetworkModel& model);
};
