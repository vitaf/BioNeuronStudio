// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include <gtest/gtest.h>
#include "serialization.h"
#include <cstdio>

// ── Сохранение и загрузка ───────────────────────────────────────────────
TEST(Serialization, SaveAndLoadRoundtrip) {
    NetworkModel original;
    original.visual_mode = VisualMode::VIS_STRUCTURAL;

    auto* s1 = original.create_segment({0, 0, 0}, SegmentType::SOMA);
    uint32_t s1_id = s1->id;  // Сохраняем ID до возможной реаллокации
    s1->length = 10.0f;
    s1->radius = 5.0f;
    s1->V_m = -65.0f;
    s1->add_modifier(ModifierType::MOD_AXON_NAV12, 0.8f);

    auto* s2 = original.create_segment({5, 10, 0}, SegmentType::DENDRITE);
    uint32_t s2_id = s2->id;
    s2->length = 15.0f;
    s2->radius = 2.0f;
    s2->add_modifier(ModifierType::MOD_NT_RECEPTOR_AMPA, 0.7f);
    s2->add_modifier(ModifierType::MOD_NT_RECEPTOR_NMDA, 0.5f);

    auto* syn = original.create_synapse(s1_id, s2_id, SynapseType::CHEMICAL);
    ASSERT_NE(syn, nullptr);
    syn->weight = 2.5f;
    syn->delay = 3.0f;

    original.selected_id = s1_id;

    // Сохраняем
    const char* tmp_path = "/tmp/bion_test_roundtrip.bion";
    ASSERT_TRUE(SaveNetwork(original, tmp_path));

    // Загружаем в новую модель
    NetworkModel loaded;
    ASSERT_TRUE(LoadNetwork(loaded, tmp_path));

    // Проверяем
    EXPECT_EQ(loaded.segments.size(), 2u);
    EXPECT_EQ(loaded.synapses.size(), 1u);
    EXPECT_EQ(loaded.selected_id, s1_id);
    EXPECT_EQ(loaded.visual_mode, VisualMode::VIS_STRUCTURAL);

    // Проверяем первый сегмент
    ASSERT_GE(loaded.segments.size(), 1u);
    auto& ls1 = loaded.segments[0];
    EXPECT_EQ(ls1.id, s1_id);
    EXPECT_EQ(ls1.type, SegmentType::SOMA);
    EXPECT_FLOAT_EQ(ls1.length, 10.0f);
    EXPECT_FLOAT_EQ(ls1.radius, 5.0f);
    EXPECT_FLOAT_EQ(ls1.V_m, -65.0f);
    EXPECT_EQ(ls1.modifier_count, 1);
    EXPECT_EQ(ls1.modifiers[0].mod_type(), ModifierType::MOD_AXON_NAV12);
    EXPECT_FLOAT_EQ(ls1.modifiers[0].density, 0.8f);

    // Проверяем второй сегмент
    auto& ls2 = loaded.segments[1];
    EXPECT_EQ(ls2.modifier_count, 2);
    EXPECT_EQ(ls2.modifiers[0].mod_type(), ModifierType::MOD_NT_RECEPTOR_AMPA);
    EXPECT_EQ(ls2.modifiers[1].mod_type(), ModifierType::MOD_NT_RECEPTOR_NMDA);

    // Проверяем синапс
    ASSERT_GE(loaded.synapses.size(), 1u);
    auto& lsy = loaded.synapses[0];
    EXPECT_EQ(lsy.pre_id, s1_id);
    EXPECT_EQ(lsy.post_id, s2_id);
    EXPECT_EQ(lsy.type, SynapseType::CHEMICAL);
    EXPECT_FLOAT_EQ(lsy.weight, 2.5f);
    EXPECT_FLOAT_EQ(lsy.delay, 3.0f);

    std::remove(tmp_path);
}

// ── Сохранение пустой модели ─────────────────────────────────────────────
TEST(Serialization, SaveEmptyNetwork) {
    NetworkModel model;
    const char* tmp_path = "/tmp/bion_test_empty.bion";
    EXPECT_TRUE(SaveNetwork(model, tmp_path));

    NetworkModel loaded;
    EXPECT_TRUE(LoadNetwork(loaded, tmp_path));
    EXPECT_EQ(loaded.segments.size(), 0u);
    EXPECT_EQ(loaded.synapses.size(), 0u);

    std::remove(tmp_path);
}

// ── Загрузка несуществующего файла ───────────────────────────────────────
TEST(Serialization, LoadNonexistentFile) {
    NetworkModel model;
    EXPECT_FALSE(LoadNetwork(model, "/tmp/bion_nonexistent_12345.bion"));
}

// ── Визуальный режим сохраняется ─────────────────────────────────────────
TEST(Serialization, VisualModeRoundtrip) {
    struct TestCase {
        VisualMode mode;
        bool vm, ion, nt;
        int sel_ion, sel_nt;
    };

    TestCase cases[] = {
        { VisualMode::VIS_STRUCTURAL, false, false, false, 0, 0 },
        { VisualMode::VIS_VM_HEATMAP, true,  false, false, 0, 0 },
        { VisualMode::VIS_ION_NA,     false, true,  false, 0, 0 },
        { VisualMode::VIS_ION_K,      false, true,  false, 1, 0 },
        { VisualMode::VIS_NT_GLUTAMATE, false, false, true, 0, 0 },
        { VisualMode::VIS_NT_MELATONIN, false, false, true, 0, 11 },
    };

    for (const auto& tc : cases) {
        NetworkModel model;
        model.visual_mode = tc.mode;
        model.show_vm_heatmap = tc.vm;
        if (tc.ion) model.show_ions[tc.sel_ion] = true;
        if (tc.nt)  model.show_nts[tc.sel_nt] = true;

        const char* path = "/tmp/bion_test_vismode.bion";
        ASSERT_TRUE(SaveNetwork(model, path));

        NetworkModel loaded;
        ASSERT_TRUE(LoadNetwork(loaded, path));

        EXPECT_EQ(loaded.visual_mode, tc.mode);
        EXPECT_EQ(loaded.show_vm_heatmap, tc.vm);
        if (tc.ion) EXPECT_TRUE(loaded.show_ions[tc.sel_ion]);
        if (tc.nt)  EXPECT_TRUE(loaded.show_nts[tc.sel_nt]);

        std::remove(path);
    }
}
