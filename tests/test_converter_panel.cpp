// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.

// test_converter_panel.cpp — unit-тесты ConverterPanel (SWC→BION конвертация)

#include <gtest/gtest.h>
#include <cstdio>

#include "../src/converter_panel.h"
#include "../src/swc_parser.h"
#include "../src/data_model.h"

// ── createTestNeuron ─────────────────────────────────────────────────

TEST(ConverterPanelTest, CreateTestNeuron) {
    ConverterPanel panel;
    NetworkModel model;
    panel.createTestNeuron(model);

    EXPECT_GT(model.segments.size(), 2u) << "Should have soma + axon + dendrite";
    EXPECT_GT(model.neurons.size(), 0u) << "Should have at least one neuron";
    EXPECT_GT(model.connections.size(), 0u) << "Should have connections";
}

// ── convertSwcToModel with pre-built morphology ──────────────────────

TEST(ConverterPanelTest, ConvertSimpleMorphology) {
    SwcMorphology morph;
    morph.points = {
        {1, 1, 0.0f, 0.0f, 0.0f, 8.0f, -1},
        {2, 3, 50.0f, 0.0f, 0.0f, 3.0f, 1},
        {3, 3, -30.0f, 20.0f, 0.0f, 4.0f, 1},
        {4, 2, 100.0f, 0.0f, 0.0f, 2.0f, 2},
    };
    morph.compute_metrics();

    ConverterPanel panel;
    NetworkModel model;
    panel.convertSwcToModel(model, morph);

    EXPECT_GT(model.segments.size(), 1u) << "Should have converted segments";
    EXPECT_GT(model.neurons.size(), 0u) << "Should have at least one neuron";
    EXPECT_GT(model.connections.size(), 0u) << "Should have connections";
}

TEST(ConverterPanelTest, ConvertSinglePointMorphology) {
    SwcMorphology morph;
    morph.points = {{1, 1, 0.0f, 0.0f, 0.0f, 8.0f, -1}};
    morph.compute_metrics();

    ConverterPanel panel;
    NetworkModel model;
    panel.convertSwcToModel(model, morph);
    EXPECT_GT(model.segments.size(), 0u);
}

TEST(ConverterPanelTest, EmptyMorphologySilent) {
    SwcMorphology morph;
    morph.compute_metrics();

    ConverterPanel panel;
    NetworkModel model;
    panel.convertSwcToModel(model, morph);
    // Empty morphology should not crash — may return empty model
    SUCCEED() << "Empty morphology handled without crash";
}

// ── Segment types ────────────────────────────────────────────────────

TEST(ConverterPanelTest, SegmentTypesPresent) {
    ConverterPanel panel;
    NetworkModel model;
    panel.createTestNeuron(model);

    bool has_soma = false, has_axon = false, has_dendrite = false;
    for (auto& seg : model.segments) {
        if (seg.type == SegmentType::SOMA) has_soma = true;
        if (seg.type == SegmentType::AXON) has_axon = true;
        if (seg.type == SegmentType::DENDRITE) has_dendrite = true;
    }
    EXPECT_TRUE(has_soma);
    EXPECT_TRUE(has_axon);
    EXPECT_TRUE(has_dendrite);
}

// ── Branching morphology ─────────────────────────────────────────────

TEST(ConverterPanelTest, ConvertBranchingMorphology) {
    SwcMorphology morph;
    morph.points = {
        {1, 1, 0.0f, 0.0f, 0.0f, 8.0f, -1},     // soma root
        {2, 3, 50.0f, 0.0f, 0.0f, 3.0f, 1},      // branch 1
        {3, 3, -50.0f, 0.0f, 0.0f, 3.0f, 1},     // branch 2
        {4, 3, 100.0f, 20.0f, 0.0f, 2.0f, 2},    // branch 1→sub
        {5, 3, -100.0f, -20.0f, 0.0f, 2.0f, 3},   // branch 2→sub
    };
    morph.compute_metrics();

    ConverterPanel panel;
    NetworkModel model;
    panel.convertSwcToModel(model, morph);

    EXPECT_GT(model.segments.size(), 3u) << "Branching should produce multiple segments";
}

// ── Ion initialization ───────────────────────────────────────────────

TEST(ConverterPanelTest, IonsInitialized) {
    ConverterPanel panel;
    NetworkModel model;
    panel.createTestNeuron(model);

    for (auto& seg : model.segments) {
        // Verify essential ions are set
        EXPECT_GT(seg.intra_ions[0], 0.0f) << "Na+ should be set";
        EXPECT_GT(seg.intra_ions[1], 0.0f) << "K+ should be set";
        EXPECT_GT(seg.extra_ions[0], 0.0f) << "Extra Na+ should be set";
        EXPECT_GT(seg.extra_ions[1], 0.0f) << "Extra K+ should be set";
    }
}
