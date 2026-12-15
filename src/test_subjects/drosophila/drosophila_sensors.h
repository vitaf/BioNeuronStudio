// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// drosophila_sensors.h — сенсорные органы личинки дрозофилы.
// Личинка: доорсальный орган (обоняние), хордотональные органы (механорецепция),
// терминальный орган (вкус/густация), глаза Болвига (фоторецепция).

#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace Drosophila {

// Типы сенсорных органов личинки.
enum class LarvaSensorType : uint8_t {
    Olfactory = 0,   // дорсальный орган (запах)
    Mechano,         // хордотональные органы (прикосновение/вибрация)
    Gustatory,       // терминальный орган (вкус)
    Photoreceptive,  // глаза Болвига (свет)
    COUNT
};

// Один сенсорный орган: тип + чувствительность (0..1).
struct LarvaSensor {
    LarvaSensorType type = LarvaSensorType::Mechano;
    float sensitivity = 1.0f;   // порог/усиление
};

// Сенсорный слой личинки: набор органов + отклик на стимулы.
class LarvaSensors {
public:
    void Init() {
        sensors_.clear();
        // Дорсальный орган (обоняние), терминальный (вкус), Болвига (свет) — по 1;
        // хордотональные — по сегментам (A1–A8).
        sensors_.push_back({LarvaSensorType::Olfactory, 1.0f});
        sensors_.push_back({LarvaSensorType::Gustatory, 1.0f});
        sensors_.push_back({LarvaSensorType::Photoreceptive, 1.0f});
        for (int i = 0; i < 8; i++) sensors_.push_back({LarvaSensorType::Mechano, 1.0f});
    }

    int count() const { return (int)sensors_.size(); }

    // Суммарный отклик заданного типа на стимул (intensity 0..1, линейно по sensitivity).
    float response(LarvaSensorType t, float intensity) const {
        float r = 0.0f;
        for (const auto& s : sensors_)
            if (s.type == t) r += s.sensitivity * intensity;
        return r;
    }

private:
    std::vector<LarvaSensor> sensors_;
};

}  // namespace Drosophila
