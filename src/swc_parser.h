// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// swc_parser.h — парсер SWC-файлов (нейроморфология) во внутреннее представление
#include <vector>
#include <string>
#include <cstdio>

struct SwcPoint {
    int index;
    int type;       // 1=soma, 2=axon, 3=basal dendrite, 4=apical dendrite
    float x, y, z;
    float radius;   // в микронах
    int parent;     // -1 = корень
};

struct SwcMorphology {
    std::vector<SwcPoint> points;
    std::string error_msg;  // сообщение об ошибке (пусто = OK)

    // Вычисляемые метрики (в микронах)
    float total_extent = 0;
    float soma_extent = 0;
    float axon_extent = 0;
    float basal_extent = 0;
    float apical_extent = 0;
    float custom_extent = 0;   // типы 5+
    int point_count = 0;

    // Вычисление метрик по дереву
    void compute_metrics();

    // Поиск точки по индексу
    const SwcPoint* find(int index) const;
};

// Парсинг SWC файла. Возвращает структуру с точками.
// При ошибке points.empty() == true.
SwcMorphology swc_parse(const char* filename);
