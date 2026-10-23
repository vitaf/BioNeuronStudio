// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// histology_panel.h — Панель виртуальной гистологии (цифровая патология)

#pragma once
#include "data_model.h"

enum class HistoStain : uint8_t {
    NISSL = 0,  // крезил-виолет — сомы по плотности шероховатого ЭПР
    HE    = 1,  // гематоксилин+эозин — ядра синие, цитоплазма розовая
    GOLGI = 2,  // импрегнация серебром — случайные нейроны полностью
    MYELIN = 3, // Luxol fast blue — миелин синий
};
inline const char* HistoStainName(HistoStain s) {
    switch (s) {
        case HistoStain::NISSL:  return "Nissl (крезил-виолет)";
        case HistoStain::HE:     return "H&E (гематоксилин+эозин)";
        case HistoStain::GOLGI:  return "Golgi (импрегнация серебром)";
        case HistoStain::MYELIN: return "Myelin (Luxol fast blue)";
        default: return "?";
    }
}

enum class SectionPlane : uint8_t {
    CORONAL = 0,   // XY-плоскость, нормаль Z
    SAGITTAL = 1,  // YZ-плоскость, нормаль X
    HORIZONTAL = 2 // XZ-плоскость, нормаль Y
};
inline const char* SectionPlaneName(SectionPlane p) {
    switch (p) {
        case SectionPlane::CORONAL:    return "Корональная (XY)";
        case SectionPlane::SAGITTAL:   return "Сагиттальная (YZ)";
        case SectionPlane::HORIZONTAL: return "Горизонтальная (XZ)";
        default: return "?";
    }
}

struct HistologyConfig {
    bool     active = false;       // панель открыта
    HistoStain stain = HistoStain::NISSL;
    SectionPlane plane = SectionPlane::CORONAL;
    float    section_z = 0.0f;    // позиция среза по оси (мкм)
    float    thickness = 5.0f;    // толщина среза (мкм)
    float    scale_bar_um = 100.0f; // размер масштабной линейки
    bool     show_scale_bar = true;
    int      golgi_seed = 42;     // seed для случайного выбора Golgi-нейронов
    float    golgi_fraction = 0.03f; // доля окрашенных нейронов (Golgi: ~3%)
    float    tissue_shrinkage = 0.85f; // усадка ткани при фиксации
};

class HistologyPanel {
public:
    void Render(HistologyConfig& cfg, const NetworkModel& model);
};
