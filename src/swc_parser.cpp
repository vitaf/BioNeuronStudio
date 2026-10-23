// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// swc_parser.cpp — парсинг SWC и вычисление метрик морфологии
#include "swc_parser.h"
#include <cmath>
#include <cstring>
#include <cstdlib>

SwcMorphology swc_parse(const char* filename) {
    SwcMorphology m;
    FILE* f = fopen(filename, "r");
    if (!f) { m.error_msg = "Не удалось открыть файл: "; m.error_msg += filename; return m; }

    char line[512];
    int line_num = 0, malformed = 0, max_malformed = 100;
    while (fgets(line, sizeof(line), f)) {
        line_num++;
        // Пропускаем комментарии и пустые строки
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;

        SwcPoint p;
        int n = sscanf(line, "%d %d %f %f %f %f %d",
                       &p.index, &p.type, &p.x, &p.y, &p.z, &p.radius, &p.parent);
        if (n == 7) {
            m.points.push_back(p);
        } else {
            malformed++;
            if (malformed >= max_malformed) {
                m.error_msg = "Слишком много некорректных строк в SWC (строка ";
                m.error_msg += std::to_string(line_num) + ")";
                break;
            }
        }
    }
    fclose(f);

    if (m.points.empty() && m.error_msg.empty()) {
        m.error_msg = "Файл не содержит корректных SWC-точек";
    }

    m.compute_metrics();
    return m;
}

void SwcMorphology::compute_metrics() {
    point_count = (int)points.size();
    total_extent = 0;
    soma_extent = 0;
    axon_extent = 0;
    basal_extent = 0;
    apical_extent = 0;
    custom_extent = 0;

    for (size_t i = 0; i < points.size(); i++) {
        const SwcPoint& p = points[i];
        if (p.parent < 0) continue;  // корень

        // Ищем родителя
        const SwcPoint* parent = find(p.parent);
        if (!parent) continue;

        float dx = p.x - parent->x;
        float dy = p.y - parent->y;
        float dz = p.z - parent->z;
        float dist = sqrtf(dx*dx + dy*dy + dz*dz);

        total_extent += dist;

        switch (p.type) {
            case 1: soma_extent += dist; break;
            case 2: axon_extent += dist; break;
            case 3: basal_extent += dist; break;
            case 4: apical_extent += dist; break;
            default: custom_extent += dist; break;
        }
    }
}

const SwcPoint* SwcMorphology::find(int index) const {
    for (size_t i = 0; i < points.size(); i++) {
        if (points[i].index == index) return &points[i];
    }
    return nullptr;
}
