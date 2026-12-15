// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// drosophila_motor.h — моторный выход личинки: МН → глутамат (NMJ) → GluRIIA → мышцы A1–A8.
// Архитектурная граница: нервная система (МН) — ЧЕСТНАЯ; мышцы + соматика — ИМИТАЦИЯ
// (упрощённая τ-механика); интерфейс нерв→мышца — ЧЕСТНЫЙ: глутамат МН (НЕ ACh) →
// GluRIIA (NMJ постсинаптический дрозофилы, катионный Ca²⁺-проницаемый).
// GluRIIA: γ=150 пС, P_Ca/P_Na=9.55, EC50=0.5 (отн.), τ_decay=191 мс (DiAntonio 1999,
// Chang 1994 — см. BioNeuronCore include/units.h GLURIIA_*).

#pragma once
#include "drosophila_muscle.h"
#include <vector>

namespace Drosophila {

// Одна мышечная клетка (имитация механики), управляемая глутаматом МН через GluRIIA.
struct MuscleFiber {
    float contraction = 0.0f;              // 0..1 (0 = расслаблена, 1 = сокращена)
    static constexpr float TAU_MS = 100.0f; // релаксация мышцы (имитация механики)

    // GluRIIA: Hill-активация глутаматом (EC50=0.5 отн. ед., n=2 — тетрамерный рецептор).
    static float gluRIIA_open(float glu) {
        float x = glu / 0.5f;              // EC50 (units.h GLURIIA_EC50_REL)
        return (x * x) / (1.0f + x * x);
    }

    // Шаг: глутамат → GluRIIA → сокращение (τ-релаксация к уровню активации).
    void step(float glu, float dt_ms) {
        float open = gluRIIA_open(glu);
        contraction += (open - contraction) * dt_ms / TAU_MS;
    }
};

// Перистальтика, управляемая МН: 8 сегментов A1–A8, каждый с мышечным волокном.
// В отличие от Peristalsis (фазовая волна), сокращение задаётся глутаматом МН.
class MotorPeristalsis {
public:
    void Init(int n = LARVA_N_SEGMENTS) { fibers_.assign(n, MuscleFiber{}); }
    int size() const { return (int)fibers_.size(); }

    // Обновить мышцы по глутамату МН каждого сегмента (mn_glutamate[i], отн. ед.).
    void Step(const float* mn_glutamate, float dt_ms) {
        for (int i = 0; i < (int)fibers_.size(); i++)
            fibers_[i].step(mn_glutamate[i], dt_ms);
    }

    float contraction(int i) const { return fibers_[i].contraction; }

private:
    std::vector<MuscleFiber> fibers_;
};

}  // namespace Drosophila
