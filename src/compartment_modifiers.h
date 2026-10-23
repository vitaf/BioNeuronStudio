// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// compartment_modifiers.h — общие функции назначения компартмент-специфичных модификаторов.
// Используется при SWC→BION и NML→BION импорте для биологически-корректного
// распределения ионных каналов по морфотипам сегментов.
//
// Биологическое обоснование плотностей:
//   Naᵥ1.6: AIS(10-50×) > аксон(1.5×) > сома(ref) > прокс.дендрит(0.4×) > дист.дендрит(0.1×)
//   Caᵥ: пресинапс(1.5×) > дендрит(0.3×) > сома(0.2×) > аксон(0)
//   Kv7 (M-current): сома(0.5×) > дендрит(0.4×) > аксон(0.2×)
//   Na/K-АТФаза: коррелирует с объёмом цитоплазмы (сома > дендрит > аксон > пресинапс)

#include "data_model.h"
#include <cmath>

// Радиус-фактор для тонкой настройки плотности каналов.
// Отражает биологический факт: очень тонкие отростки (spine necks, филоподии)
// содержат мало каналов из-за ограничений диффузии мембранных белков.
// rf = 0.3 + 0.7*r/(r+2) → rf(0)=0.3, rf(2)=0.65, rf(10)=0.88, rf(∞)→1.0
inline float radiusFactor(float radius_um) {
    if (radius_um < 0.01f) radius_um = 0.01f;
    return 0.3f + 0.7f * radius_um / (radius_um + 2.0f);
}

// Назначение компартмент-специфичных модификаторов.
// Для каждого морфотипа назначает биологически обоснованный набор каналов.
// Если сегмент уже имеет модификаторы (из NML <channelDensity>),
// добавляются только недостающие (насос, Kv7, KCC2).
inline void assignCompartmentModifiers(SegmentSnapshot& seg, SegmentType type, float radius_um) {
    float rf = radiusFactor(radius_um);

    // Проверяем, есть ли уже модификаторы (из NML channelDensity или других источников)
    bool has_nav12 = false, has_kv11 = false, has_ca = false, has_pump = false, has_kv7 = false, has_kcc2 = false;
    for (int i = 0; i < seg.modifier_count; i++) {
        switch (static_cast<ModifierType>(seg.modifiers[i].type)) {
            case ModifierType::MOD_AXON_NAV12:            has_nav12 = true; break;
            case ModifierType::MOD_KV11:               has_kv11 = true;  break;
            case ModifierType::MOD_CAV13:         has_ca = true;   break;
            case ModifierType::MOD_PUMP_NAK:              has_pump = true; break;
            case ModifierType::MOD_KV7_MCURRENT:          has_kv7 = true;  break;
            case ModifierType::MOD_KCC2:                  has_kcc2 = true; break;
            default: break;
        }
    }

    // Добавляем отсутствующие модификаторы
    auto add_if_missing = [&](ModifierType t, float density, bool& flag) {
        if (!flag) { seg.add_modifier(t, density); flag = true; }
    };

    switch (type) {
    case SegmentType::SOMA:
        add_if_missing(ModifierType::MOD_AXON_NAV12, 15.6f * rf, has_nav12);
        add_if_missing(ModifierType::MOD_KV11,     3.84f * rf, has_kv11);
        add_if_missing(ModifierType::MOD_CAV13,  0.2f * rf, has_ca);
        add_if_missing(ModifierType::MOD_PUMP_NAK,       0.8f * rf, has_pump);
        add_if_missing(ModifierType::MOD_KV7_MCURRENT,   0.5f * rf, has_kv7);
        break;
    case SegmentType::AXON:
        add_if_missing(ModifierType::MOD_AXON_NAV12, 23.4f * rf, has_nav12);
        add_if_missing(ModifierType::MOD_KV11,     5.76f * rf, has_kv11);
        // Ca каналы НЕ добавляются в аксон (биологично: Nav1.6 clustering, нет CaV)
        add_if_missing(ModifierType::MOD_PUMP_NAK,       0.3f * rf, has_pump);
        add_if_missing(ModifierType::MOD_KV7_MCURRENT,   0.2f * rf, has_kv7);
        break;
    case SegmentType::DENDRITE:
        add_if_missing(ModifierType::MOD_AXON_NAV12, 6.24f * rf, has_nav12);
        add_if_missing(ModifierType::MOD_KV11,     1.536f * rf, has_kv11);
        add_if_missing(ModifierType::MOD_CAV13,  0.3f * rf, has_ca);
        add_if_missing(ModifierType::MOD_PUMP_NAK,       0.3f * rf, has_pump);
        add_if_missing(ModifierType::MOD_KV7_MCURRENT,   0.4f * rf, has_kv7);
        break;
    case SegmentType::PRESYNAPSE:
        add_if_missing(ModifierType::MOD_AXON_NAV12, 12.48f * rf, has_nav12);
        add_if_missing(ModifierType::MOD_KV11,     3.072f * rf, has_kv11);
        add_if_missing(ModifierType::MOD_CAV13,  1.5f * rf, has_ca);
        add_if_missing(ModifierType::MOD_PUMP_NAK,       0.2f * rf, has_pump);
        break;
    case SegmentType::POSTSYNAPSE:
        add_if_missing(ModifierType::MOD_AXON_NAV12, 6.24f * rf, has_nav12);
        add_if_missing(ModifierType::MOD_KV11,     1.536f * rf, has_kv11);
        add_if_missing(ModifierType::MOD_CAV13,  0.2f * rf, has_ca);
        add_if_missing(ModifierType::MOD_PUMP_NAK,       0.3f * rf, has_pump);
        break;
    case SegmentType::NECK:
        // Перешеек пассивный — без NaK/насоса/Ca, только пассивное проведение
        break;
    }
}

// Стандартные ионные концентрации для новых сегментов (мМ).
// Единые для всех путей импорта (SWC, NML, ручное создание).
struct DefaultIonConcentrations {
    static constexpr float intra_na  = 10.0f;    // Na+ внутри
    static constexpr float intra_k   = 140.0f;   // K+ внутри
    static constexpr float intra_ca  = 0.0001f;  // Ca2+ внутри
    static constexpr float intra_cl  = 10.0f;    // Cl- внутри
    static constexpr float intra_mg  = 1.0f;     // Mg2+ внутри

    static constexpr float extra_na  = 150.0f;   // Na+ снаружи
    static constexpr float extra_k   = 5.0f;     // K+ снаружи
    static constexpr float extra_ca  = 1.5f;     // Ca2+ снаружи
    static constexpr float extra_cl  = 130.0f;   // Cl- снаружи
    static constexpr float extra_mg  = 1.0f;     // Mg2+ снаружи

    // Заполнить внутриклеточные концентрации
    static void fill_intra(SegmentSnapshot& s) {
        s.intra_ions[0] = intra_na;
        s.intra_ions[1] = intra_k;
        s.intra_ions[2] = intra_ca;
        s.intra_ions[3] = intra_cl;
        s.intra_ions[4] = intra_mg;
    }

    // Заполнить внеклеточные концентрации
    static void fill_extra(SegmentSnapshot& s) {
        s.extra_ions[0] = extra_na;
        s.extra_ions[1] = extra_k;
        s.extra_ions[2] = extra_ca;
        s.extra_ions[3] = extra_cl;
        s.extra_ions[4] = extra_mg;
    }

    // Заполнить все ионные концентрации
    static void fill_all(SegmentSnapshot& s) {
        fill_intra(s);
        fill_extra(s);
    }
};
