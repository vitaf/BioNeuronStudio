// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_converter_modifiers.cpp — Валидация морфотип-зависимого назначения модификаторов
//
// Проверяет логику assignCompartmentModifiers() через эквивалентные формулы.
// Функция статическая внутри converter_panel.cpp, поэтому тестируем расчётные значения.
//
// Проверки:
// 1. Сома: 4 модификатора с правильными типами и базовыми density
// 2. Аксон: 3 модификатора без Ca²⁺, NaK density > сомы
// 3. Дендрит: NaK density < сомы (биологично)
// 4. Пресинапс: Ca density максимальный
// 5. Радиус-фактор: rf = 0.3 + 0.7*r/(r+2)
// 6. Все density в диапазоне [0.01, 3.0]
// 7. Интеграция: модель из createTestNeuron() имеет сегменты с модификаторами
// 8. CPU vs GPU сравнение

#include <gtest/gtest.h>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <thread>
#include <chrono>
#include <vector>

#include "../src/data_model.h"
#include "../src/serialization.h"
#include "../src/simulation_bridge.h"

// ═══════════════════════════════════════════════════════════════════════════════
// Константы из assignCompartmentModifiers() в converter_panel.cpp
// (дублированы для тестирования — должны совпадать с оригиналом)
// ═══════════════════════════════════════════════════════════════════════════════

static inline float radiusFactor(float r) {
    if (r < 0.01f) r = 0.01f;
    return 0.3f + 0.7f * r / (r + 2.0f);
}

struct CompartmentDensities {
    float nak, ca, pump, kv7;
    int expected_count;  // сколько модификаторов должно быть (ca>0 считается)
};

static CompartmentDensities getExpectedDensities(SegmentType type, float radius) {
    float rf = radiusFactor(radius);
    CompartmentDensities d;
    switch (type) {
    case SegmentType::SOMA:
        d.nak = 1.0f * rf; d.ca = 0.2f * rf; d.pump = 0.8f * rf; d.kv7 = 0.5f * rf;
        d.expected_count = 4;
        break;
    case SegmentType::AXON:
        d.nak = 1.5f * rf; d.ca = 0.0f; d.pump = 0.3f * rf; d.kv7 = 0.2f * rf;
        d.expected_count = 3;
        break;
    case SegmentType::DENDRITE:
        d.nak = 0.4f * rf; d.ca = 0.3f * rf; d.pump = 0.3f * rf; d.kv7 = 0.4f * rf;
        d.expected_count = 4;
        break;
    case SegmentType::PRESYNAPSE:
        d.nak = 0.8f * rf; d.ca = 1.5f * rf; d.pump = 0.2f * rf; d.kv7 = 0.0f;
        d.expected_count = 3;
        break;
    case SegmentType::POSTSYNAPSE:
        d.nak = 0.4f * rf; d.ca = 0.2f * rf; d.pump = 0.3f * rf; d.kv7 = 0.0f;
        d.expected_count = 3;
        break;
    default:
        d.nak = 0; d.ca = 0; d.pump = 0; d.kv7 = 0; d.expected_count = 0;
    }
    return d;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Тест 1: Сома имеет 4 модификатора с правильными density
// ═══════════════════════════════════════════════════════════════════════════════
TEST(CompartmentModifiers, SomaHasFourModifiers) {
    auto d = getExpectedDensities(SegmentType::SOMA, 10.0f);
    printf("[Soma-r10] rf=%.3f NaK=%.3f Ca=%.3f Pump=%.3f Kv7=%.3f count=%d\n",
           radiusFactor(10.0f), d.nak, d.ca, d.pump, d.kv7, d.expected_count);

    EXPECT_EQ(d.expected_count, 4);
    EXPECT_GT(d.nak, 0.0f);
    EXPECT_GT(d.ca, 0.0f);
    EXPECT_GT(d.pump, 0.0f);
    EXPECT_GT(d.kv7, 0.0f);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Тест 2: Аксон имеет 3 модификатора, без Ca²⁺
// ═══════════════════════════════════════════════════════════════════════════════
TEST(CompartmentModifiers, AxonHasNoCalcium) {
    auto d = getExpectedDensities(SegmentType::AXON, 2.0f);
    printf("[Axon-r2] rf=%.3f NaK=%.3f Ca=%.3f Pump=%.3f Kv7=%.3f count=%d\n",
           radiusFactor(2.0f), d.nak, d.ca, d.pump, d.kv7, d.expected_count);

    EXPECT_EQ(d.expected_count, 3);
    EXPECT_GT(d.nak, 0.0f);
    EXPECT_EQ(d.ca, 0.0f) << "Аксон не должен иметь Ca²⁺-каналы";
    EXPECT_GT(d.pump, 0.0f);
    EXPECT_GT(d.kv7, 0.0f);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Тест 3: Аксон имеет БОЛЬШЕ NaK density чем сома (Nav1.6 clustering)
// ═══════════════════════════════════════════════════════════════════════════════
TEST(CompartmentModifiers, AxonNaKDensityHigherThanSoma) {
    // При одинаковом радиусе (честное сравнение)
    float r = 3.0f;
    auto d_soma = getExpectedDensities(SegmentType::SOMA, r);
    auto d_axon = getExpectedDensities(SegmentType::AXON, r);

    printf("[NaK-r%.0f] Soma=%.3f Axon=%.3f Ratio=%.2f\n",
           r, d_soma.nak, d_axon.nak, d_axon.nak / d_soma.nak);

    EXPECT_GT(d_axon.nak, d_soma.nak)
        << "Аксон должен иметь БОЛЬШЕ Na⁺-каналов: " << d_axon.nak << " > " << d_soma.nak;
    EXPECT_NEAR(d_axon.nak / d_soma.nak, 1.5f, 0.01f)
        << "Отношение axon/soma NaK должно быть 1.5";
}

// ═══════════════════════════════════════════════════════════════════════════════
// Тест 4: Пресинапс имеет максимальную Ca²⁺ density
// ═══════════════════════════════════════════════════════════════════════════════
TEST(CompartmentModifiers, PresynapseHasMaxCalcium) {
    float r = 3.0f;
    auto d_pre  = getExpectedDensities(SegmentType::PRESYNAPSE, r);
    auto d_den  = getExpectedDensities(SegmentType::DENDRITE, r);
    auto d_som  = getExpectedDensities(SegmentType::SOMA, r);
    auto d_axn  = getExpectedDensities(SegmentType::AXON, r);
    auto d_post = getExpectedDensities(SegmentType::POSTSYNAPSE, r);

    printf("[Ca-r%.0f] Pre=%.3f Den=%.3f Som=%.3f Axn=%.3f Post=%.3f\n",
           r, d_pre.ca, d_den.ca, d_som.ca, d_axn.ca, d_post.ca);

    EXPECT_GT(d_pre.ca, d_den.ca)  << "Пресинапс > Дендрит";
    EXPECT_GT(d_pre.ca, d_som.ca)  << "Пресинапс > Сома";
    EXPECT_EQ(d_axn.ca, 0.0f)      << "Аксон = 0 Ca²⁺";
    EXPECT_GT(d_pre.ca, 1.0f)      << "Пресинаптическая Ca²⁺ > 1.0 (высокая для выброса)";
}

// ═══════════════════════════════════════════════════════════════════════════════
// Тест 5: Радиус-фактор: формула, границы, монотонность
// ═══════════════════════════════════════════════════════════════════════════════
TEST(CompartmentModifiers, RadiusFactorBounds) {
    float rf_001  = radiusFactor(0.01f);
    float rf_0_5  = radiusFactor(0.5f);
    float rf_1    = radiusFactor(1.0f);
    float rf_2    = radiusFactor(2.0f);
    float rf_5    = radiusFactor(5.0f);
    float rf_10   = radiusFactor(10.0f);
    float rf_100  = radiusFactor(100.0f);

    printf("[RadiusFactor] r=0.01→%.3f r=0.5→%.3f r=1→%.3f r=2→%.3f r=5→%.3f r=10→%.3f r=100→%.3f\n",
           rf_001, rf_0_5, rf_1, rf_2, rf_5, rf_10, rf_100);

    EXPECT_GE(rf_001, 0.3f);
    EXPECT_NEAR(rf_0_5, 0.44f, 0.01f);
    EXPECT_NEAR(rf_2, 0.65f, 0.01f);
    EXPECT_NEAR(rf_5, 0.80f, 0.01f);
    EXPECT_NEAR(rf_10, 0.884f, 0.01f);
    EXPECT_LT(rf_100, 1.0f);
    EXPECT_GT(rf_100, 0.95f);
    // Монотонность
    EXPECT_LT(rf_0_5, rf_1);
    EXPECT_LT(rf_1, rf_2);
    EXPECT_LT(rf_2, rf_5);
    EXPECT_LT(rf_5, rf_10);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Тест 6: Все density в биологически реалистичном диапазоне
// ═══════════════════════════════════════════════════════════════════════════════
TEST(CompartmentModifiers, AllDensitiesInRange) {
    SegmentType types[] = {SegmentType::SOMA, SegmentType::AXON, SegmentType::DENDRITE,
                           SegmentType::PRESYNAPSE, SegmentType::POSTSYNAPSE};
    float radii[] = {0.1f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f, 50.0f};

    for (auto type : types) {
        for (float r : radii) {
            auto d = getExpectedDensities(type, r);
            float densities[] = {d.nak, d.ca, d.pump, d.kv7};
            for (float den : densities) {
                if (den == 0.0f) continue;  // Ca=0 для аксона — нормально
                EXPECT_GT(den, 0.001f)
                    << "Density type=" << (int)type << " r=" << r << " den=" << den;
                EXPECT_LT(den, 3.0f)
                    << "Density type=" << (int)type << " r=" << r << " den=" << den;
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Тест 7: Интеграционный — модель жива после симуляции с разными типами сегментов
// ═══════════════════════════════════════════════════════════════════════════════
TEST(CompartmentModifiers, MultiCompartmentNeuronStable) {
    NetworkModel m;
    // Создаём нейрон вручную с assignCompartmentModifiers-эквивалентными density
    auto addSeg = [&](SegmentType type, float x, float r, float len) -> SegmentSnapshot* {
        auto* s = m.create_segment({x, 0, 0}, type, {0, 1, 0});
        s->length = len; s->radius = r; s->V_m = -65.0f;
        s->intra_ions[0] = 10.0f; s->intra_ions[1] = 140.0f;
        s->intra_ions[2] = 0.0001f; s->intra_ions[3] = 10.0f;
        auto d = getExpectedDensities(type, r);
        if (d.nak > 0)  s->add_modifier(ModifierType::MOD_AXON_NAV12, d.nak);
        if (d.ca > 0)   s->add_modifier(ModifierType::MOD_CAV13, d.ca);
        if (d.pump > 0) s->add_modifier(ModifierType::MOD_PUMP_NAK, d.pump);
        if (d.kv7 > 0)  s->add_modifier(ModifierType::MOD_KV7_MCURRENT, d.kv7);
        return s;
    };

    auto* soma = addSeg(SegmentType::SOMA, 0, 10.0f, 20.0f);
    auto* dend = addSeg(SegmentType::DENDRITE, 50, 3.0f, 80.0f);
    auto* axon = addSeg(SegmentType::AXON, -50, 1.5f, 100.0f);

    // Связи
    m.connections.push_back({0, soma->id, dend->id, 1});
    m.connections.push_back({0, soma->id, axon->id, 1});
    m.neurons.push_back({0, 0, 3, 0});

    ASSERT_TRUE(::SaveNetwork(m, "/tmp/comp_mod_stable.bion"));

    SimulationBridge sim;
    sim.setBackend(SimulationBridge::Backend::CPU);
    ASSERT_TRUE(sim.loadNetwork("/tmp/comp_mod_stable.bion"));
    sim.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    std::vector<SegmentSnapshot> segs;
    sim.getSegmentsSnapshot(segs);
    sim.stop();

    ASSERT_EQ(segs.size(), 3u);
    for (size_t i = 0; i < segs.size(); i++) {
        printf("[CompStable] seg#%zu V_m=%.2f mV\n", i, segs[i].V_m);
        EXPECT_GT(segs[i].V_m, -200.0f);
        EXPECT_LT(segs[i].V_m, 200.0f);
        EXPECT_FALSE(std::isnan(segs[i].V_m));
    }

    std::remove("/tmp/comp_mod_stable.bion");
}

// ═══════════════════════════════════════════════════════════════════════════════
// Тест 8: CPU vs GPU сравнение для многокомпартментного нейрона
// ═══════════════════════════════════════════════════════════════════════════════
TEST(CompartmentModifiers, CpuGpuParity) {
    NetworkModel m;
    auto addSeg = [&](SegmentType type, float x, float r, float len) -> SegmentSnapshot* {
        auto* s = m.create_segment({x, 0, 0}, type, {0, 1, 0});
        s->length = len; s->radius = r; s->V_m = -65.0f;
        s->intra_ions[0] = 10.0f; s->intra_ions[1] = 140.0f;
        s->intra_ions[2] = 0.0001f; s->intra_ions[3] = 10.0f;
        auto d = getExpectedDensities(type, r);
        if (d.nak > 0)  s->add_modifier(ModifierType::MOD_AXON_NAV12, d.nak);
        if (d.ca > 0)   s->add_modifier(ModifierType::MOD_CAV13, d.ca);
        if (d.pump > 0) s->add_modifier(ModifierType::MOD_PUMP_NAK, d.pump);
        if (d.kv7 > 0)  s->add_modifier(ModifierType::MOD_KV7_MCURRENT, d.kv7);
        return s;
    };

    auto* soma = addSeg(SegmentType::SOMA, 0, 10.0f, 20.0f);
    auto* dend = addSeg(SegmentType::DENDRITE, 50, 3.0f, 80.0f);
    auto* axon = addSeg(SegmentType::AXON, -50, 1.5f, 100.0f);
    m.connections.push_back({0, soma->id, dend->id, 1});
    m.connections.push_back({0, soma->id, axon->id, 1});
    m.neurons.push_back({0, 0, 3, 0});

    ASSERT_TRUE(::SaveNetwork(m, "/tmp/comp_cpugpu.bion"));

    auto run = [](SimulationBridge::Backend backend, const char* label) -> float {
        SimulationBridge sim;
        sim.setBackend(backend);
        if (!sim.loadNetwork("/tmp/comp_cpugpu.bion")) return -999.0f;
        sim.start();
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        std::vector<SegmentSnapshot> segs;
        sim.getSegmentsSnapshot(segs);
        sim.stop();
        float vm = segs.empty() ? -999.0f : segs[0].V_m;
        printf("[CompMOD-CPUvsGPU] %s: soma V_m=%.2f mV\n", label, vm);
        return vm;
    };

    float vm_cpu = run(SimulationBridge::Backend::CPU, "CPU");
    float vm_gpu = run(SimulationBridge::Backend::GPU, "GPU");

    float delta = fabsf(vm_cpu - vm_gpu);
    printf("[CompMOD-CPUvsGPU] delta=%.2f mV\n", delta);
    EXPECT_LT(delta, 5.0f) << "CPU-GPU delta должна быть <5mV";

    std::remove("/tmp/comp_cpugpu.bion");
}
