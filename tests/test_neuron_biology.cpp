// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Биологический аудит ВСЕХ типов клеток библиотеки NeuronLibrary.
// Вызывает фабрики напрямую — без ImGui-зависимостей CellLibraryPanel.

#include <gtest/gtest.h>
#include "neuron_library.h"
#include "data_model.h"
#include "blueprint_assembly.h"
#include <set>
#include <vector>
#include <cstring>
#include <queue>
#include <unordered_map>

using namespace NeuronLibrary;

// Все blueprint-ы из единого реестра NeuronLibrary (all_blueprints) — без ручного перечисления.
static std::vector<const NeuronBlueprint*> all_cells;

static void registerAll() {
    if (!all_cells.empty()) return;
    for (const NeuronBlueprint* bp : all_blueprints()) {
        if (bp) all_cells.push_back(bp);
    }
}

// ── Helpers ────────────────────────────────────────────────────────────

static bool hasSomaMod(const NeuronBlueprint& bp, ModifierType t) {
    for (int i = 0; i < bp.soma_modifier_count; i++)
        if (bp.soma_modifiers[i].type == t) return true;
    return false;
}
static bool hasReceptor(const NeuronBlueprint& bp, ModifierType t) {
    for (int i = 0; i < bp.receptor_count; i++)
        if (bp.expressed_receptors[i] == t) return true;
    return false;
}

#define MOD(x) ModifierType::MOD_##x

// ── Tests ──────────────────────────────────────────────────────────────

class NeuronBiology : public ::testing::Test {
protected:
    void SetUp() override { registerAll(); }
};

TEST_F(NeuronBiology, Count) {
    EXPECT_GE(all_cells.size(), 220u);
}

TEST_F(NeuronBiology, UniqueNames) {
    std::set<std::string> names;
    for (const NeuronBlueprint* e : all_cells) ASSERT_TRUE(names.insert(e->name).second) << "DUP: " << e->name;
}

TEST_F(NeuronBiology, KLeak) {
    for (const NeuronBlueprint* e : all_cells) {
        const NeuronBlueprint& bp = *e;
        bool ok = hasSomaMod(bp, MOD(K2P_LEAK)) || hasSomaMod(bp, MOD(TASK)) ||
                  hasSomaMod(bp, MOD(KIR_CHANNEL)) || hasSomaMod(bp, MOD(GLIAL_KIR41)) ||
                  hasSomaMod(bp, MOD(KATP));  // K_ATP — resting K⁺-канал β-клетки (Kir6.2/SUR1)
        EXPECT_TRUE(ok) << e->name;
    }
}

TEST_F(NeuronBiology, VRest) {
    for (const NeuronBlueprint* e : all_cells) {
        const NeuronBlueprint& bp = *e;
        EXPECT_GE(bp.resting_V_m, -85.0f) << e->name;
        EXPECT_LE(bp.resting_V_m, -20.0f) << e->name;  // градуальные клетки (фоторецепторы/горизонтальные) деполяризованы
    }
}

TEST_F(NeuronBiology, SomaModLimit) {
    for (const NeuronBlueprint* e : all_cells) {
        const NeuronBlueprint& bp = *e;
        EXPECT_LE(bp.soma_modifier_count, 24) << e->name << " has " << bp.soma_modifier_count;
    }
}

TEST_F(NeuronBiology, Pump) {
    for (const NeuronBlueprint* e : all_cells) {
        const NeuronBlueprint& bp = *e;
        bool ok = hasSomaMod(bp, MOD(PUMP_NAK)) || hasSomaMod(bp, MOD(GLIAL_NAK_PUMP));
        EXPECT_TRUE(ok) << e->name;
    }
}

TEST_F(NeuronBiology, InhibitoryReceptors) {
    for (const NeuronBlueprint* e : all_cells) {
        const NeuronBlueprint& bp = *e;
        if (bp.nt_released < 0) continue;
        bool ok = hasReceptor(bp, MOD(NT_RECEPTOR_GABAA)) ||
                  hasReceptor(bp, MOD(NT_RECEPTOR_GLYCINE)) ||
                  hasReceptor(bp, MOD(NT_RECEPTOR_GABAB));
        EXPECT_TRUE(ok) << e->name << " NT=" << bp.nt_released;
    }
}

TEST_F(NeuronBiology, GlutamatergicHaveInhibition) {
    for (const NeuronBlueprint* e : all_cells) {
        const NeuronBlueprint& bp = *e;
        if (bp.nt_released != 0) continue;
        // GABA_B (presynaptic inhibition) is valid for primary sensory afferents
        bool ok = hasReceptor(bp, MOD(NT_RECEPTOR_GABAA)) ||
                  hasReceptor(bp, MOD(NT_RECEPTOR_GLYCINE)) ||
                  hasReceptor(bp, MOD(NT_RECEPTOR_GABAB));
        EXPECT_TRUE(ok) << e->name;
    }
}

TEST_F(NeuronBiology, NTConsistency) {
    for (const NeuronBlueprint* e : all_cells) {
        const NeuronBlueprint& bp = *e;
        if (bp.nt_released >= 0) {
            EXPECT_GT(bp.receptor_count, 0) << e->name << " NT=" << bp.nt_released << " no receptors";
        }
    }
}

TEST_F(NeuronBiology, StructuralIntegrity) {
    for (const NeuronBlueprint* e : all_cells) {
        const NeuronBlueprint& bp = *e;
        bool has_axon = bp.axon.count > 0;
        bool has_dend = bp.dendrite_count > 0;
        EXPECT_TRUE(has_axon || has_dend || bp.soma_radius_um > 1.0f) << e->name << ": no compartments";
        if (has_axon) {
            EXPECT_GT(bp.axon.radius_um, 0.01f) << e->name;
            EXPECT_GT(bp.axon.length_um, 0.1f) << e->name;
        }
        for (int i = 0; i < bp.dendrite_count; i++) {
            EXPECT_GT(bp.dendrites[i].radius_um, 0.01f) << e->name << " d" << i;
            EXPECT_GT(bp.dendrites[i].length_um, 0.1f) << e->name << " d" << i;
        }
    }
}

// ── Геометрия ветвления/taper дендритов (сборка blueprint → сегменты) ────

TEST(BlueprintAssembly, DendriteBranchingRall32AndTaper) {
    NeuronBlueprint bp;
    bp.soma_radius_um = 5.0f;
    bp.resting_V_m = -65.0f;
    bp.dendrite_count = 1;
    auto& dd = bp.dendrites[0];
    dd.type = SegmentType::DENDRITE;
    dd.length_um = 10.0f;
    dd.radius_um = 1.0f;
    dd.count = 3;
    dd.dir_x = 0.0f; dd.dir_y = 1.0f; dd.dir_z = 0.0f;
    dd.branch_order = 2;        // 2 бифуркации → 7 ветвей
    dd.taper_ratio = 0.5f;      // дистальный радиус = 0.5 × проксимального
    dd.taper_form = GradientForm::LINEAR;

    NetworkModel model;
    SegmentSnapshot soma;
    soma.id = 1;
    soma.type = SegmentType::SOMA;
    soma.neuron_id = 1;
    soma.radius = 5.0f;
    soma.length = 10.0f;
    soma.V_m = bp.resting_V_m;
    model.segments.push_back(soma);

    float ions[ION_COUNT] = {140.0f, 10.0f, 0.0001f, 10.0f, 1.0f};
    buildDendriteTree(model, bp, dd, soma.position, soma.neuron_id, soma.id, ions);

    // 1 сома + count × (2^(branch_order+1) − 1) = 1 + 3 × 7 = 22
    size_t dend = 0;
    for (auto& s : model.segments) if (s.type == SegmentType::DENDRITE) dend++;
    EXPECT_EQ(dend, 3u * 7u);
    EXPECT_EQ(model.segments.size(), 1u + 3u * 7u);

    // Один входящий IntraConnection на каждый дендритный сегмент.
    EXPECT_EQ(model.connections.size(), 3u * 7u);

    // Taper первичной ветви (линейный): 1.0 → 0.75 → 0.5.
    EXPECT_NEAR(model.segments[1].radius, 1.0f, 1e-5f);
    EXPECT_NEAR(model.segments[2].radius, 0.75f, 1e-5f);
    EXPECT_NEAR(model.segments[3].radius, 0.5f, 1e-5f);

    // Rall 3/2: первый сегмент дочерней ветви = 0.5 × 2^(−2/3) ≈ 0.315.
    const float RALL = powf(2.0f, -2.0f / 3.0f);
    EXPECT_NEAR(model.segments[4].radius, 0.5f * RALL, 1e-4f);

    // Самый дистальный радиус: 1.0 × taper^3 × RALL^2 ≈ 0.0496.
    float expected_min = 1.0f * powf(0.5f, 3) * powf(RALL, 2);
    float actual_min = 1e9f;
    for (auto& s : model.segments)
        if (s.type == SegmentType::DENDRITE && s.radius < actual_min) actual_min = s.radius;
    EXPECT_NEAR(actual_min, expected_min, 1e-4f);
}

// ── Целостность сборки: все сегменты нейрона связаны через IntraConnection ──
TEST(NeuronAssembly, Connectivity) {
    for (const NeuronBlueprint* bp : NeuronLibrary::all_blueprints()) {
        if (!bp) continue;
        NetworkModel model;
        assembleNeuron(model, *bp, 0.0f);

        std::unordered_map<uint32_t, int> id_to_idx;
        for (int i = 0; i < (int)model.segments.size(); i++)
            id_to_idx[model.segments[i].id] = i;

        // Все IntraConnection ссылаются на существующие id.
        for (auto& c : model.connections) {
            EXPECT_TRUE(id_to_idx.count(c.segment_a)) << bp->name << " conn a=" << c.segment_a;
            EXPECT_TRUE(id_to_idx.count(c.segment_b)) << bp->name << " conn b=" << c.segment_b;
        }

        // Пространственная непрерывность: конец segment_a ≈ начало segment_b (для цилиндров).
        for (auto& c : model.connections) {
            if (!id_to_idx.count(c.segment_a) || !id_to_idx.count(c.segment_b)) continue;
            const auto& A = model.segments[id_to_idx[c.segment_a]];
            const auto& B = model.segments[id_to_idx[c.segment_b]];
            if (A.type == SegmentType::SOMA) continue;  // сома — шар, «конец» не определён
            float ex = A.position.x + A.direction.x * A.length;
            float ey = A.position.y + A.direction.y * A.length;
            float ez = A.position.z + A.direction.z * A.length;
            float dx = ex - B.position.x, dy = ey - B.position.y, dz = ez - B.position.z;
            float gap = sqrtf(dx*dx + dy*dy + dz*dz);
            EXPECT_LE(gap, 0.5f) << bp->name << " зазор " << gap << " мкм (conn "
                                 << c.segment_a << "->" << c.segment_b << ")";
        }

        int soma_idx = -1;
        for (int i = 0; i < (int)model.segments.size(); i++)
            if (model.segments[i].type == SegmentType::SOMA) { soma_idx = i; break; }
        ASSERT_GE(soma_idx, 0) << bp->name << ": нет сомы";

        std::vector<std::vector<int>> adj(model.segments.size());
        for (auto& c : model.connections) {
            if (id_to_idx.count(c.segment_a) && id_to_idx.count(c.segment_b)) {
                int a = id_to_idx[c.segment_a], b = id_to_idx[c.segment_b];
                adj[a].push_back(b);
                adj[b].push_back(a);
            }
        }
        std::vector<bool> visited(model.segments.size(), false);
        std::queue<int> q;
        q.push(soma_idx); visited[soma_idx] = true;
        while (!q.empty()) {
            int cur = q.front(); q.pop();
            for (int nb : adj[cur]) if (!visited[nb]) { visited[nb] = true; q.push(nb); }
        }
        int unvisited = 0;
        for (int i = 0; i < (int)model.segments.size(); i++) if (!visited[i]) unvisited++;
        EXPECT_EQ(unvisited, 0) << bp->name << ": " << unvisited << " оторванных сегментов из "
                                << model.segments.size();
    }
}

// DorsalRaphe soma Nav1.2 must use the density derived in its inline comment
// (gNa = 50 mS/cm2, Tuckwell 2014; gamma = 20.7 pS -> 24.2), not the AIS /
// node-of-Ranvier density (500) that drives runaway somatic firing.
TEST(DorsalRapheBlueprint, SomaNav12Density) {
    const NeuronBlueprint bp = Human::DorsalRaphe();
    int count = 0;
    float density = -1.0f;
    for (int i = 0; i < bp.soma_modifier_count; i++) {
        if (bp.soma_modifiers[i].type == ModifierType::MOD_AXON_NAV12) {
            count++;
            density = bp.soma_modifiers[i].density;
        }
    }
    EXPECT_EQ(count, 1);
    EXPECT_FLOAT_EQ(density, 24.2f);
}
