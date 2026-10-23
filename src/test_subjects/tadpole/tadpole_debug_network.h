// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_debug_network.h — минимальная отладочная сеть головастика
// Все типы нейронов и синапсов, правильная архитектура CPG+brainstem+sensory+motor.
// Для отладки плавания без генеративной сети.

#pragma once
#include "../../data_model.h"

// Генерирует минимальную отладочную сеть головастика (2 CPG-сегмента, все типы нейронов)
void generate_debug_tadpole_network(NetworkModel& model);
