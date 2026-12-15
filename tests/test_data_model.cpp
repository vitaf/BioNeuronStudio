// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include <gtest/gtest.h>
#include "data_model.h"

// ── VisualMode: 18 значений ─────────────────────────────────────────────
TEST(DataModel, VisualModeCount) {
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_VM_HEATMAP), 1);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_ION_NA), 2);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_ION_K), 3);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_ION_CA), 4);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_ION_CL), 5);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_NT_GLUTAMATE), 6);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_NT_GABA), 7);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_NT_DOPAMINE), 8);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_NT_SEROTONIN), 9);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_NT_ACETYLCHOLINE), 10);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_NT_ADENOSINE), 11);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_NT_NORADRENALINE), 12);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_NT_GLYCINE), 13);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_NT_HISTAMINE), 14);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_NT_ENDOCANNABINOID), 15);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_NT_ATP), 16);
    EXPECT_EQ(static_cast<int>(VisualMode::VIS_NT_MELATONIN), 17);
}

// ── ModifierType: 63 значения ───────────────────────────────────────────
TEST(DataModel, ModifierCount) {
    EXPECT_EQ(static_cast<int>(ModifierType::MOD_NT_RECEPTOR_H1), 62);
    // Всего 63 модификатора (0..62)
}

TEST(DataModel, ModifierNamesNotPlaceholder) {
    // Проверяем, что для каждого модификатора есть корректное имя
    for (int i = 0; i <= 62; ++i) {
        const char* name = ModifierName(static_cast<ModifierType>(i));
        EXPECT_NE(std::string(name), "???");
        EXPECT_GT(strlen(name), 0u);
    }
}

// ── Все 14 нейромедиаторов ──────────────────────────────────────────────
TEST(DataModel, NeurotransmitterCount) {
    EXPECT_EQ(NT_COUNT, 17);
}

TEST(DataModel, NeurotransmitterNames) {
    EXPECT_STREQ(NeurotransmitterName(0),  "Глутамат");
    EXPECT_STREQ(NeurotransmitterName(1),  "ГАМК");
    EXPECT_STREQ(NeurotransmitterName(2),  "Дофамин");
    EXPECT_STREQ(NeurotransmitterName(3),  "Серотонин");
    EXPECT_STREQ(NeurotransmitterName(4),  "Ацетилхолин");
    EXPECT_STREQ(NeurotransmitterName(5),  "Аденозин");
    EXPECT_STREQ(NeurotransmitterName(6),  "Норадреналин");
    EXPECT_STREQ(NeurotransmitterName(7),  "Глицин");
    EXPECT_STREQ(NeurotransmitterName(8),  "Гистамин");
    EXPECT_STREQ(NeurotransmitterName(9),  "Эндоканнабиноид");
    EXPECT_STREQ(NeurotransmitterName(10), "АТФ");
    EXPECT_STREQ(NeurotransmitterName(11), "Мелатонин");
    EXPECT_STREQ(NeurotransmitterName(12), "Магний (Mg²⁺)");
    EXPECT_STREQ(NeurotransmitterName(13), "Никотин");
    EXPECT_STREQ(NeurotransmitterName(14), "Капсаицин (агонист TRPV1)");
    EXPECT_STREQ(NeurotransmitterName(15), "Октопамин");
    EXPECT_STREQ(NeurotransmitterName(16), "Тирамин");
}

// ── Все 4 иона ──────────────────────────────────────────────────────────
TEST(DataModel, IonCount) {
    EXPECT_EQ(ION_COUNT, 6);
}

TEST(DataModel, IonNames) {
    EXPECT_STREQ(IonName(0), "Na⁺");
    EXPECT_STREQ(IonName(1), "K⁺");
    EXPECT_STREQ(IonName(2), "Ca²⁺");
    EXPECT_STREQ(IonName(3), "Cl⁻");
    EXPECT_STREQ(IonName(4), "Mg²⁺");
}

// ── Сегменты: базовые операции ──────────────────────────────────────────
TEST(DataModel, CreateSegment) {
    NetworkModel model;
    auto* s = model.create_segment({1, 2, 3}, SegmentType::SOMA);
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(s->id, 1u);
    EXPECT_EQ(s->type, SegmentType::SOMA);
    EXPECT_FLOAT_EQ(s->position.x, 1.0f);
    EXPECT_FLOAT_EQ(s->position.y, 2.0f);
    EXPECT_FLOAT_EQ(s->position.z, 3.0f);
    EXPECT_EQ(model.segments.size(), 1u);
}

// ── Синапсы: базовые операции ───────────────────────────────────────────
TEST(DataModel, CreateSynapse) {
    NetworkModel model;
    model.create_segment({0, 0, 0});
    model.create_segment({10, 0, 0});
    auto* syn = model.create_synapse(1, 2, SynapseType::CHEMICAL);
    ASSERT_NE(syn, nullptr);
    EXPECT_EQ(syn->pre_id, 1u);
    EXPECT_EQ(syn->post_id, 2u);
    EXPECT_EQ(syn->type, SynapseType::CHEMICAL);
}

// ── Модификаторы: добавление/удаление ────────────────────────────────────
TEST(DataModel, AddRemoveModifier) {
    NetworkModel model;
    auto* s = model.create_segment({0, 0, 0});
    s->add_modifier(ModifierType::MOD_AXON_NAV12, 0.8f);
    s->add_modifier(ModifierType::MOD_PUMP_NAK, 0.5f);
    s->add_modifier(ModifierType::MOD_MYELIN, 0.9f);
    EXPECT_EQ(s->modifier_count, 3);
    EXPECT_EQ(s->modifiers[0].mod_type(), ModifierType::MOD_AXON_NAV12);
    EXPECT_EQ(s->modifiers[2].mod_type(), ModifierType::MOD_MYELIN);

    s->remove_modifier(1);
    EXPECT_EQ(s->modifier_count, 2);
    EXPECT_EQ(s->modifiers[1].mod_type(), ModifierType::MOD_MYELIN);
}

// ── Поиск по ID ─────────────────────────────────────────────────────────
TEST(DataModel, FindById) {
    NetworkModel model;
    model.create_segment({0, 0, 0});
    model.create_segment({10, 0, 0});
    model.create_segment({20, 0, 0});

    EXPECT_NE(model.find_segment(1), nullptr);
    EXPECT_NE(model.find_segment(3), nullptr);
    EXPECT_EQ(model.find_segment(999), nullptr);
}

// ── Joint movement: все связанные сегменты двигаются на одинаковую дельту ──
TEST(DataModel, JointMovementConnected) {
    NetworkModel model;
    // Создаём цепочку: soma(1) -> dend(2) -> axon(3) -> pre(4)
    model.create_segment({0, 0, 0}, SegmentType::SOMA);       // id=1
    model.create_segment({0, 10, 0}, SegmentType::DENDRITE);   // id=2
    model.create_segment({0, 20, 0}, SegmentType::AXON);       // id=3
    model.create_segment({0, 30, 0}, SegmentType::PRESYNAPSE); // id=4

    model.connections.push_back({1, 1, 2});  // soma-dend
    model.connections.push_back({2, 2, 3});  // dend-axon
    model.connections.push_back({3, 3, 4});  // axon-pre

    // Перемещаем сегмент 3 (axon) на {5, 25, 0} — дельта {5, 5, 0}
    uint32_t start_id = 3;
    auto* seg = model.find_segment(start_id);
    ASSERT_NE(seg, nullptr);
    Vec3 new_pos = {5, 25, 0};
    Vec3 delta = {new_pos.x - seg->position.x,
                  new_pos.y - seg->position.y,
                  new_pos.z - seg->position.z};
    EXPECT_FLOAT_EQ(delta.x, 5.0f);
    EXPECT_FLOAT_EQ(delta.y, 5.0f);

    // Алгоритм joint movement
    std::vector<uint32_t> visited;
    auto move_connected = [&](auto& self, uint32_t current_id) -> void {
        visited.push_back(current_id);
        auto* s = model.find_segment(current_id);
        if (s) {
            s->position.x += delta.x;
            s->position.y += delta.y;
            s->position.z += delta.z;
        }
        for (const auto& conn : model.connections) {
            uint32_t other = UINT32_MAX;
            if (conn.segment_a == current_id) other = conn.segment_b;
            else if (conn.segment_b == current_id) other = conn.segment_a;
            if (other != UINT32_MAX && std::find(visited.begin(), visited.end(), other) == visited.end()) {
                self(self, other);
            }
        }
    };

    move_connected(move_connected, start_id);

    // Все 4 сегмента должны сместиться на {5, 5, 0}
    auto* s1 = model.find_segment(1);
    auto* s2 = model.find_segment(2);
    auto* s3 = model.find_segment(3);
    auto* s4 = model.find_segment(4);

    EXPECT_FLOAT_EQ(s1->position.x, 5.0f);
    EXPECT_FLOAT_EQ(s1->position.y, 5.0f);
    EXPECT_FLOAT_EQ(s2->position.x, 5.0f);
    EXPECT_FLOAT_EQ(s2->position.y, 15.0f);
    EXPECT_FLOAT_EQ(s3->position.x, 5.0f);
    EXPECT_FLOAT_EQ(s3->position.y, 25.0f);
    EXPECT_FLOAT_EQ(s4->position.x, 5.0f);
    EXPECT_FLOAT_EQ(s4->position.y, 35.0f);
}

// ── Joint movement: цикл (loop) — не зацикливаемся ──
TEST(DataModel, JointMovementCycle) {
    NetworkModel model;
    model.create_segment({0, 0, 0}, SegmentType::SOMA);       // id=1
    model.create_segment({0, 10, 0}, SegmentType::DENDRITE);   // id=2
    model.create_segment({0, -10, 0}, SegmentType::AXON);      // id=3

    // Цикл: 1-2, 2-3, 3-1
    model.connections.push_back({1, 1, 2});
    model.connections.push_back({2, 2, 3});
    model.connections.push_back({3, 3, 1});

    auto* seg = model.find_segment(1u);
    Vec3 new_pos = {10, 0, 0};
    Vec3 delta = {new_pos.x - seg->position.x,
                  new_pos.y - seg->position.y,
                  new_pos.z - seg->position.z};

    std::vector<uint32_t> visited;
    auto move_connected = [&](auto& self, uint32_t current_id) -> void {
        visited.push_back(current_id);
        auto* s = model.find_segment(current_id);
        if (s) {
            s->position.x += delta.x;
            s->position.y += delta.y;
            s->position.z += delta.z;
        }
        for (const auto& conn : model.connections) {
            uint32_t other = UINT32_MAX;
            if (conn.segment_a == current_id) other = conn.segment_b;
            else if (conn.segment_b == current_id) other = conn.segment_a;
            if (other != UINT32_MAX && std::find(visited.begin(), visited.end(), other) == visited.end()) {
                self(self, other);
            }
        }
    };

    move_connected(move_connected, 1u);

    // Все 3 сегмента должны сместиться, и не должно быть бесконечного цикла
    EXPECT_EQ(visited.size(), 3u);
    for (int i = 1; i <= 3; i++) {
        auto* s = model.find_segment(i);
        ASSERT_NE(s, nullptr);
        EXPECT_FLOAT_EQ(s->position.x, 10.0f);
    }
}

// ── Типы сегментов ──────────────────────────────────────────────────────
TEST(DataModel, SegmentTypes) {
    EXPECT_STREQ(SegmentTypeName(SegmentType::DENDRITE), "Дендрит");
    EXPECT_STREQ(SegmentTypeName(SegmentType::SOMA), "Сома");
    EXPECT_STREQ(SegmentTypeName(SegmentType::AXON), "Аксон");
    EXPECT_STREQ(SegmentTypeName(SegmentType::PRESYNAPSE), "Пресинапс");
    EXPECT_STREQ(SegmentTypeName(SegmentType::POSTSYNAPSE), "Постсинапс");
}
