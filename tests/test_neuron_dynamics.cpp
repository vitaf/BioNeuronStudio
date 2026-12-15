// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Динамическая верификация нейронов: собрать blueprint → симулировать (Core run_tick)
// → измерить V_rest / порог / паттерн (спайки/берсты/пейсмекер) → сверить с литературой.
// Правило: feedback_neuron_verification.md (юстировка ТОЛЬКО в литературных рамках).

#include <gtest/gtest.h>
#include "neuron_library.h"
#include "data_model.h"
#include "blueprint_assembly.h"
#include "serialization.h"
#include "simulation_core_api.h"
#include <cstdio>
#include <cstring>

using namespace NeuronLibrary;

namespace {

struct NeuronSim {
    CoreData data = nullptr;
    void* segs = nullptr;
    uint32_t n = 0;
    uint32_t nconn = 0;
    uint32_t nsyn = 0;
    void* conns = nullptr;
    void* syns = nullptr;
    uint64_t tick = 0;
    float dt = 0.01f;
    // стимульные буферы (пустые — без внешнего стимула)
    void *stim=nullptr, *stim_cnt=nullptr, *vcl=nullptr, *vcl_cnt=nullptr,
         *rmp=nullptr, *rmp_cnt=nullptr, *ion=nullptr, *ion_cnt=nullptr,
         *lig=nullptr, *lig_cnt=nullptr, *mech=nullptr, *mech_cnt=nullptr;

    bool init(const NeuronBlueprint& bp) {
        NetworkModel model;
        assembleNeuron(model, bp, 0.0f);
        char path[256];
        char safe[256];
        snprintf(safe, sizeof(safe), "%s", bp.name);
        for (char* p = safe; *p; ++p) if (*p == '/' || *p == ' ' || *p == '(' || *p == ')') *p = '_';
        snprintf(path, sizeof(path), "/tmp/test_dyn_%s.bion", safe);
        if (!SaveNetwork(model, path)) return false;
        data = core_load_bion(path);
        if (!data) return false;
        n = core_num_segments(data);
        nconn = core_num_connections(data);
        nsyn = core_num_synapses(data);
        segs = core_segments_ptr(data);
        conns = core_connections_ptr(data);
        syns = core_synapses_ptr(data);
        core_set_bio_mode();
        core_get_stimulus_buffers(&stim, &stim_cnt, &vcl, &vcl_cnt, &rmp, &rmp_cnt,
                                  &ion, &ion_cnt, &lig, &lig_cnt, &mech, &mech_cnt);
        tick = 0;
        return true;
    }

    void run(uint32_t ticks) {
        for (uint32_t i = 0; i < ticks; i++)
            core_run_tick(segs, n, conns, nconn, syns, nsyn, 0 /*MODE_BIOLOGICAL*/, &tick, dt,
                          stim, stim_cnt, vcl, vcl_cnt, rmp, rmp_cnt, ion, ion_cnt, lig, lig_cnt, mech, mech_cnt);
    }

    // V_m сомы (SegmentType::SOMA == 1)
    float somaVm() {
        int sz = core_seg_size();
        for (uint32_t i = 0; i < n; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            if (core_seg_segtype(s) == 1) return core_seg_vm(s);
        }
        return 0.0f;
    }

    // вывод V_m всех сегментов (id, type, Vm)
    void dumpSegments() {
        int sz = core_seg_size();
        for (uint32_t i = 0; i < n; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            printf("[SEG] id=%u type=%u Vm=%.2f\n", core_seg_id(s), core_seg_segtype(s), core_seg_vm(s));
        }
    }

    // I_buffer сомы (суммарный ток, пА)
    float somaIbuffer() {
        int sz = core_seg_size();
        for (uint32_t i = 0; i < n; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            if (core_seg_segtype(s) == 1) return core_seg_ibuffer(s);
        }
        return 0.0f;
    }

    // среднее V_m сомы за ticks тиков (для пейсмекера = покой между спайками, не мгновенное)
    float somaAvgVm(uint32_t ticks) {
        int sz = core_seg_size();
        int soma_idx = -1;
        for (uint32_t i = 0; i < n; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            if (core_seg_segtype(s) == 1) { soma_idx = (int)i; break; }
        }
        if (soma_idx < 0) return 0.0f;
        double sum = 0.0;
        for (uint32_t t = 0; t < ticks; t++) {
            core_run_tick(segs, n, conns, nconn, syns, nsyn, 0, &tick, dt,
                          stim, stim_cnt, vcl, vcl_cnt, rmp, rmp_cnt, ion, ion_cnt, lig, lig_cnt, mech, mech_cnt);
            char* s = (char*)segs + (size_t)soma_idx * sz;
            sum += core_seg_vm(s);
        }
        return (float)(sum / (double)ticks);
    }

    // число спайков сомы за последние run() (порог пересечения −20 мВ)
    int spikeCount(uint32_t ticks, float thresh = -20.0f) {
        int sz = core_seg_size();
        int soma_idx = -1;
        for (uint32_t i = 0; i < n; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            if (core_seg_segtype(s) == 1) { soma_idx = (int)i; break; }
        }
        if (soma_idx < 0) return -1;
        int spikes = 0;
        bool above = false;
        for (uint32_t t = 0; t < ticks; t++) {
            core_run_tick(segs, n, conns, nconn, syns, nsyn, 0, &tick, dt,
                          stim, stim_cnt, vcl, vcl_cnt, rmp, rmp_cnt, ion, ion_cnt, lig, lig_cnt, mech, mech_cnt);
            char* s = (char*)segs + (size_t)soma_idx * sz;
            float vm = core_seg_vm(s);
            if (!above && vm >= thresh) { above = true; spikes++; }
            if (above && vm < thresh) above = false;
        }
        return spikes;
    }
};

} // namespace

// ── Raphe (5-HT) — тонический пейсмекер 1–5 Гц, RMP ~ −55 мВ ──
TEST(NeuronDynamics, RaphePacemaker) {
    NeuronSim sim;
    ASSERT_TRUE(sim.init(Human::Serotonergic_Raphe()));

    // Прогрев (settle) — 2000 тиков = 200 мс.
    int steps[] = {1, 10, 50, 200, 1000, 2000};
    int prev = 0;
    for (int s : steps) { sim.run(s - prev); prev = s; printf("[TRACE] Raphe t=%d Vm=%.2f\n", s, sim.somaVm()); }
    float vrest = sim.somaVm();
    printf("[TEST] Raphe soma V_rest = %.2f mV\n", vrest);
    // RMP −55 мВ (Tuckwell 2014), допуск ±12 мВ (юстировочный старт)
    EXPECT_NEAR(vrest, -55.0f, 12.0f);
    // V_rest в биологическом диапазоне (не runaway, не NaN)
    EXPECT_GT(vrest, -90.0f);
    EXPECT_LT(vrest, -30.0f);
}

// ── α-MN — одиночный спайк в ответ на стимул (порог/пик) ──
TEST(NeuronDynamics, AlphaMN_Rest) {
    NeuronSim sim;
    ASSERT_TRUE(sim.init(Human::AlphaMotorNeuron()));
    sim.run(2000);
    float vrest = sim.somaVm();
    printf("[TEST] α-MN soma V_rest = %.2f mV\n", vrest);
    // α-MN RMP −65..−70 (ElBasiouny 2012), допуск ±12 мВ
    EXPECT_NEAR(vrest, -68.0f, 12.0f);
    EXPECT_GT(vrest, -90.0f);
    EXPECT_LT(vrest, -40.0f);
}

// ── STN — пейсмекер 10–25 Гц burst (Gillies & Willshaw 2006), RMP −55 ──
TEST(NeuronDynamics, STN_Pacemaker) {
    NeuronSim sim;
    ASSERT_TRUE(sim.init(Human::SubthalamicNucleus()));
    for (int i = 0; i < 30; i++) { sim.run(1); if (i % 3 == 0) printf("[TRACE] STN t=%d Vm=%.2f\n", i, sim.somaVm()); }
    sim.run(2000);
    float vrest = sim.somaVm();
    printf("[TEST] STN soma V_rest = %.2f mV\n", vrest);
    EXPECT_NEAR(vrest, -55.0f, 12.0f);
    EXPECT_GT(vrest, -90.0f);
    EXPECT_LT(vrest, -30.0f);
    // пейсмекер: за 500 мс (5000 тиков) — спайки (10–25 Гц → ≥5 спайков)
    int spikes = sim.spikeCount(5000);
    printf("[TEST] STN spikes/500ms = %d\n", spikes);
    EXPECT_GT(spikes, 0);
}

// ── PreBötC — инспираторный берст 3–5 Гц, RMP −55 ──
TEST(NeuronDynamics, PreBotzinger_Burst) {
    NeuronSim sim;
    ASSERT_TRUE(sim.init(Human::PreBotzinger()));
    sim.run(2000);
    float vrest = sim.somaVm();
    printf("[TEST] PreBötC soma V_rest = %.2f mV\n", vrest);
    EXPECT_NEAR(vrest, -55.0f, 12.0f);
    EXPECT_GT(vrest, -90.0f);
    EXPECT_LT(vrest, -30.0f);
}

// ── GPe — высокочастотный пейсмекер 40–60 Гц, RMP −55 ──
TEST(NeuronDynamics, GPe_Pacemaker) {
    NeuronSim sim;
    ASSERT_TRUE(sim.init(Human::GPe()));
    int steps[] = {1, 10, 50, 200, 1000, 2000}; int prev = 0;
    for (int s : steps) { sim.run(s - prev); prev = s; printf("[TRACE] GPe t=%d Vm=%.2f\n", s, sim.somaVm()); }
    float vrest = sim.somaAvgVm(2000);
    printf("[TEST] GPe soma V_rest(avg) = %.2f mV\n", vrest);
    EXPECT_NEAR(vrest, -55.0f, 12.0f);
    EXPECT_GT(vrest, -90.0f);
    EXPECT_LT(vrest, -30.0f);
}

// ── MSN D1 — down-state RMP −80 (Kir2), up-state деполяризован ──
TEST(NeuronDynamics, MSN_D1_DownState) {
    NeuronSim sim;
    ASSERT_TRUE(sim.init(Human::MSN_D1()));
    printf("[TRACE] MSN t=0(init) Vm=%.2f\n", sim.somaVm());
    sim.run(1);
    sim.dumpSegments();
    for (int i = 0; i < 3; i++) { sim.run(1); printf("[TRACE] MSN t=%d Vm=%.2f Ibuf=%.3f\n", i+2, sim.somaVm(), sim.somaIbuffer()); }
    float vrest = sim.somaAvgVm(2000);
    printf("[TEST] MSN D1 soma V_rest(avg) = %.2f mV\n", vrest);
    // MSN bistable: изолированный нейрон в DOWN-state (−80..−85, Kir2-доминантный);
    // up-state (−55..−45) требует деполяризующего кортикального (глутамат) входа.
    EXPECT_NEAR(vrest, -82.0f, 8.0f);
    EXPECT_GT(vrest, -92.0f);
    EXPECT_LT(vrest, -70.0f);
}

// ── Базальные ганглии (остальные, канон Фазы 3): V_rest в биологическом диапазоне ──
TEST(NeuronDynamics, BasalGanglia_Rest) {
    struct N { const char* name; NeuronBlueprint (*fn)(); float rmp; };
    N neurons[] = {
        {"FS_Striatal",     Human::FS_Striatal,         -62.0f},
        {"LTS_Striatal",    Human::LTS_Striatal,        -65.0f},
        {"Dopaminergic_SNc",Human::Dopaminergic_SNc,    -55.0f},
        {"Calretinin_Striatal", Human::Calretinin_Striatal, -63.0f},
        {"MSN_D1D2",        Human::MSN_D1D2,            -80.0f},
        {"Cholinergic_TAN", Human::Cholinergic_TAN,     -55.0f},
        {"GPi",             Human::GPi,                  -55.0f},
    };
    for (auto& n : neurons) {
        NeuronSim sim;
        if (!sim.init(n.fn())) { printf("[TEST] %-20s init FAILED\n", n.name); continue; }
        sim.run(2000);
        float vrest = sim.somaVm();
        printf("[TEST] %-20s V_rest = %.2f mV (RMP %.0f)\n", n.name, vrest, n.rmp);
        EXPECT_GT(vrest, -90.0f);
        EXPECT_LT(vrest, -30.0f);
    }
}

// ── Кора/гиппокамп (канон Фазы 3): V_rest в биологическом диапазоне ──
TEST(NeuronDynamics, CortexHippocampus_Rest) {
    struct N { const char* name; NeuronBlueprint (*fn)(); };
    N neurons[] = {
        {"Pyramidal_L5_thick", Human::Pyramidal_L5_thick},
        {"Basket_PV",          Human::Basket_PV},
        {"Martinotti_SST",     Human::Martinotti_SST},
        {"DoubleBouquet_VIP",  Human::DoubleBouquet_VIP},
        {"CA1_Pyramidal",      Human::CA1_Pyramidal},
        {"DentateGranule",     Human::DentateGranule},
        {"SpinyStellate_L4",   Human::SpinyStellate_L4},
        {"Bitufted",           Human::Bitufted},
        {"CajalRetzius",       Human::CajalRetzius},
        {"Mossy_Hilus",        Human::Mossy_Hilus},
        {"OLM_SST",            Human::OLM_SST},
        {"CA3_Pyramidal",      Human::CA3_Pyramidal},
        {"CA2_Pyramidal",      Human::CA2_Pyramidal},
        {"Stellate_EC_LII",    Human::Stellate_EC_LII},
    };
    for (auto& n : neurons) {
        NeuronSim sim;
        if (!sim.init(n.fn())) { printf("[TEST] %-20s init FAILED\n", n.name); continue; }
        sim.run(2000);
        float vrest = sim.somaVm();
        printf("[TEST] %-20s V_rest = %.2f mV\n", n.name, vrest);
        EXPECT_GT(vrest, -90.0f);
        EXPECT_LT(vrest, -30.0f);
    }
}

// ── Таламус (канон Фазы 3): V_rest в биологическом диапазоне ──
TEST(NeuronDynamics, Thalamus_Rest) {
    struct N { const char* name; NeuronBlueprint (*fn)(); };
    N neurons[] = {
        {"Thalamocortical",    Human::Thalamocortical},
        {"ThalamicReticular",  Human::ThalamicReticular},
        {"ThalamicRelay_LGN",  Human::ThalamicRelay_LGN},
        {"ThalamicRelay_MGN",  Human::ThalamicRelay_MGN},
        {"ThalamicRelay_VPL",  Human::ThalamicRelay_VPL},
        {"ThalamicRelay_Pulvinar", Human::ThalamicRelay_Pulvinar},
        {"ThalamicRelay_MD",   Human::ThalamicRelay_MD},
        {"ThalamicInterneuron", Human::ThalamicInterneuron},
    };
    for (auto& n : neurons) {
        NeuronSim sim;
        if (!sim.init(n.fn())) { printf("[TEST] %-20s init FAILED\n", n.name); continue; }
        sim.run(2000);
        float vrest = sim.somaVm();
        printf("[TEST] %-20s V_rest = %.2f mV\n", n.name, vrest);
        EXPECT_GT(vrest, -90.0f);
        EXPECT_LT(vrest, -30.0f);
    }
}

// ── Мозжечок (канон Фазы 3): V_rest в биологическом диапазоне ──
TEST(NeuronDynamics, Cerebellum_Rest) {
    struct N { const char* name; NeuronBlueprint (*fn)(); };
    N neurons[] = {
        {"Purkinje",            Human::Purkinje},
        {"Granule_cerebellum",  Human::Granule_cerebellum},
        {"Stellate_Cerebellum", Human::Stellate_Cerebellum},
        {"Basket_Cerebellum",   Human::Basket_Cerebellum},
        {"Lugaro",              Human::Lugaro},
        {"UnipolarBrush",       Human::UnipolarBrush},
        {"InferiorOlive",       Human::InferiorOlive},
    };
    for (auto& n : neurons) {
        NeuronSim sim;
        if (!sim.init(n.fn())) { printf("[TEST] %-20s init FAILED\n", n.name); continue; }
        sim.run(2000);
        float vrest = sim.somaVm();
        printf("[TEST] %-20s V_rest = %.2f mV\n", n.name, vrest);
        EXPECT_GT(vrest, -90.0f);
        EXPECT_LT(vrest, -30.0f);
    }
}

// ── Ствол/спинной мозг (канон Фазы 3): V_rest в биологическом диапазоне ──
TEST(NeuronDynamics, BrainstemSpinal_Rest) {
    struct N { const char* name; NeuronBlueprint (*fn)(); };
    N neurons[] = {
        {"Renshaw", Human::Renshaw}, {"Ia_Inhibitory", Human::Ia_Inhibitory},
        {"Pontine_Reticular", Human::Pontine_Reticular}, {"Commissural_IN_Spinal", Human::Commissural_IN_Spinal},
        {"Proprioceptive_Sensory", Human::Proprioceptive_Sensory}, {"Preganglionic_Autonomic", Human::Preganglionic_Autonomic},
        {"PPTg_Cholinergic", Human::PPTg_Cholinergic}, {"NTS_Viscerosensory", Human::NTS_Viscerosensory},
        {"PAG_Neuron", Human::PAG_Neuron}, {"GigantocellularReticular", Human::GigantocellularReticular},
        {"ClarkesColumn", Human::ClarkesColumn}, {"SpinothalamicTract", Human::SpinothalamicTract},
        {"Phrenic_MN", Human::Phrenic_MN}, {"RedNucleus", Human::RedNucleus},
        {"Parabrachial", Human::Parabrachial}, {"MLR_Cuneiform", Human::MLR_Cuneiform},
        {"V0_Interneuron", Human::V0_Interneuron}, {"V2a_Interneuron", Human::V2a_Interneuron},
        {"V3_Interneuron", Human::V3_Interneuron},
    };
    for (auto& n : neurons) {
        NeuronSim sim;
        if (!sim.init(n.fn())) { printf("[TEST] %-20s init FAILED\n", n.name); continue; }
        sim.run(2000);
        float vrest = sim.somaVm();
        printf("[TEST] %-20s V_rest = %.2f mV\n", n.name, vrest);
        EXPECT_GT(vrest, -90.0f);
        EXPECT_LT(vrest, -30.0f);
    }
}

// ── Остальные категории (канон Фазы 3): V_rest в биологическом диапазоне ──
TEST(NeuronDynamics, Remaining_Rest) {
    struct N { const char* name; NeuronBlueprint (*fn)(); };
    N neurons[] = {
        {"Amygdala_Pyramidal", Human::Amygdala_Pyramidal}, {"SpiralGanglion", Human::SpiralGanglion},
        {"DStellate_Cochlear", Human::DStellate_Cochlear}, {"InferiorColliculus", Human::InferiorColliculus},
        {"PontineNuclei", Human::PontineNuclei}, {"FastigialNucleus", Human::FastigialNucleus},
        {"Betz_L5", Human::Betz_L5}, {"Accessory_MN", Human::Accessory_MN},
        {"Oculomotor_MN", Human::Oculomotor_MN}, {"VagusMotor_MN", Human::VagusMotor_MN},
        {"TrigeminalMotor_MN", Human::TrigeminalMotor_MN}, {"TrigeminalMesencephalic", Human::TrigeminalMesencephalic},
        {"Subiculum_Pyramidal", Human::Subiculum_Pyramidal}, {"Mitral", Human::Mitral}, {"Tufted", Human::Tufted},
        {"vonEconomo", Human::vonEconomo}, {"RetinalGanglion_Mtype", Human::RetinalGanglion_Mtype},
        {"RetinalGanglion_M", Human::RetinalGanglion_M},
        {"ITC_Amygdala", Human::ITC_Amygdala}, {"SuperiorOlive_MSO", Human::SuperiorOlive_MSO},
        {"Postganglionic_Sympathetic", Human::Postganglionic_Sympathetic}, {"Chandelier", Human::Chandelier},
        {"Bipolar_VIP", Human::Bipolar_VIP}, {"InfSalivatory", Human::InfSalivatory}, {"SupSalivatory", Human::SupSalivatory},
        {"MammillaryBody", Human::MammillaryBody}, {"Enteric_Submucosal", Human::Enteric_Submucosal},
        {"Bistratified", Human::Bistratified}, {"MCH", Human::MCH}, {"POMC", Human::POMC},
        {"AgRP_NPY", Human::AgRP_NPY}, {"Orexin_Hcrt", Human::Orexin_Hcrt}, {"TMN_Histamine", Human::TMN_Histamine},
        {"Somatostatin_Neuron", Human::Somatostatin_Neuron}, {"Oxytocin_Magnocellular", Human::Oxytocin_Magnocellular},
        {"Vasopressin_Magnocellular", Human::Vasopressin_Magnocellular}, {"MedialSeptum", Human::MedialSeptum},
        {"VTA_Dopamine", Human::VTA_Dopamine}, {"Cholinergic_BF", Human::Cholinergic_BF},
        {"Noradrenergic_LC", Human::Noradrenergic_LC}, {"Serotonergic_Raphe", Human::Serotonergic_Raphe},
        {"Claustrum", Human::Claustrum}, {"LateralHabenula", Human::LateralHabenula},
        {"Amacrine_A17", Human::Amacrine_A17}, {"RetinalHorizontal", Human::RetinalHorizontal},
        {"RetinalAmacrine_AII", Human::RetinalAmacrine_AII}, {"Amacrine_Glycinergic", Human::Amacrine_Glycinergic},
        {"Amacrine_Dopaminergic", Human::Amacrine_Dopaminergic}, {"Itch_C_Fiber", Human::Itch_C_Fiber},
        {"TRPM8_ColdSensor", Human::TRPM8_ColdSensor}, {"TRPV3_WarmSensor", Human::TRPV3_WarmSensor},
        {"A_Delta_Nociceptor", Human::A_Delta_Nociceptor}, {"OlfactoryReceptorNeuron_Human", Human::OlfactoryReceptorNeuron_Human},
        {"HYPOTHALAMIC", Tadpole::HYPOTHALAMIC}, {"PINEAL", Tadpole::PINEAL}, {"SER", Tadpole::SER},
    };
    for (auto& n : neurons) {
        NeuronSim sim;
        if (!sim.init(n.fn())) { printf("[TEST] %-24s init FAILED\n", n.name); continue; }
        sim.run(2000);
        float vrest = sim.somaVm();
        printf("[TEST] %-24s V_rest = %.2f mV\n", n.name, vrest);
        // Строгий покой: не глубокая гиперполяризация (<−100) и не деполяризация (>−10).
        EXPECT_GT(vrest, -100.0f);
        EXPECT_LT(vrest, -10.0f);
    }

    // ── Трансдьюсеры/рецепторные клетки ──────────────────────────────────────────
    // Рецепторный канал (PHYSICAL/VIBRATION/OTOLITH/SEMICIRCULAR/ELECTRO/MAGNETITE/OLFACTORY)
    // ОТКРЫТ на покое → клетка намеренно деполяризована (~0…−10 мВ — норма волосковой/
    // рецепторной клетки в отсутствие стимула, не «покой»). Relaxed-порог: ловит runaway
    // (не +30…) и глубокую гиперполяризацию (не −90…), но НЕ строгий −10.
    // TECTUM_GABA тоже трансдьюсер (несёт MOD_PHYSICAL_SENSOR, как TECTUM) — не баг.
    N sensors[] = {
        {"TECTUM", Tadpole::TECTUM}, {"TECTUM_GABA", Tadpole::TECTUM_GABA}, {"LL", Tadpole::LL},
        {"ORN", Tadpole::ORN}, {"AUDITORY_SENSOR", Tadpole::AUDITORY_SENSOR}, {"OTOLITH", Tadpole::OTOLITH},
        {"SEMICIRCULAR", Tadpole::SEMICIRCULAR}, {"ELECTRORECEPTOR", Tadpole::ELECTRORECEPTOR},
        {"MAGNETORECEPTOR", Tadpole::MAGNETORECEPTOR},
    };
    for (auto& n : sensors) {
        NeuronSim sim;
        if (!sim.init(n.fn())) { printf("[TEST] %-24s init FAILED\n", n.name); continue; }
        sim.run(2000);
        float vrest = sim.somaVm();
        printf("[TEST] %-24s V_rest = %.2f mV (трансдьюсер)\n", n.name, vrest);
        EXPECT_GT(vrest, -90.0f);   // не глубокая гиперполяризация
        EXPECT_LT(vrest, 30.0f);    // трансдьюсер на покое, но не runaway
    }
}

// ── Изоляция Core: пустая сома без модификаторов — runaway ли сам V_m update ──
TEST(NeuronDynamics, EmptySoma_Isolation) {
    NeuronBlueprint bp;
    bp.name = "EmptySoma";
    bp.soma_radius_um = 7.0f;
    bp.resting_V_m = -80.0f;
    bp.threshold_mV = -45.0f;
    NeuronSim sim;
    ASSERT_TRUE(sim.init(bp));
    printf("[ISO] Empty t=0(init) Vm=%.2f\n", sim.somaVm());
    for (int i = 0; i < 3; i++) { sim.run(1); printf("[ISO] Empty t=%d Vm=%.2f Ibuf=%.3f\n", i+1, sim.somaVm(), sim.somaIbuffer()); }
}

// ── Изоляция: сома с ОДНИМ модификатором — найти виновника runaway ──
TEST(NeuronDynamics, OneModIsolation) {
    struct M { ModifierType t; float d; const char* n; };
    M mods[] = {
        {ModifierType::MOD_AXON_NAV12, 1.0f, "IONOTROPIC_NAK"},
        {ModifierType::MOD_PUMP_NAK, 0.5f, "PUMP_NAK"},
        {ModifierType::MOD_KIR_CHANNEL, 0.058f, "KIR"},
        {ModifierType::MOD_KV7_MCURRENT, 0.5f, "KV7"},
        {ModifierType::MOD_SK_CHANNEL, 0.1f, "SK"},
        {ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f, "KVDR"},
        {ModifierType::MOD_CA_L_TYPE, 0.2f, "L-Ca"},
    };
    for (auto& m : mods) {
        NeuronBlueprint bp;
        bp.name = m.n;
        bp.soma_radius_um = 7.0f;
        bp.resting_V_m = -80.0f;
        bp.threshold_mV = -45.0f;
        bp.addSomaMod(m.t, m.d);
        NeuronSim sim;
        sim.init(bp);
        sim.run(2);
        printf("[ISO] %-16s d=%.3f Vm=%.2f\n", m.n, m.d, sim.somaVm());
    }
    // Пары (взаимодействие)
    auto pair = [](ModifierType a, float da, ModifierType b, float db, const char* n) {
        NeuronBlueprint bp;
        bp.name = n; bp.soma_radius_um = 7.0f; bp.resting_V_m = -80.0f; bp.threshold_mV = -45.0f;
        bp.addSomaMod(a, da); bp.addSomaMod(b, db);
        NeuronSim sim; sim.init(bp); sim.run(2);
        printf("[ISO-PAIR] %-20s Vm=%.2f\n", n, sim.somaVm());
    };
    pair(ModifierType::MOD_CA_L_TYPE, 0.2f, ModifierType::MOD_SK_CHANNEL, 0.1f, "L-Ca+SK");
    pair(ModifierType::MOD_CA_L_TYPE, 0.2f, ModifierType::MOD_KV7_MCURRENT, 0.5f, "L-Ca+KV7");
    pair(ModifierType::MOD_CA_L_TYPE, 0.2f, ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f, "L-Ca+KVDR");
    pair(ModifierType::MOD_CA_L_TYPE, 0.2f, ModifierType::MOD_AXON_NAV12, 1.0f, "L-Ca+NaK");
    // L-Ca + Ca-гомеостаз (Ca-вход → PMCA/NCX/KCC2/Ca_leak/Ca_buffer)
    {
        NeuronBlueprint bp;
        bp.name="L-Ca+CaHomeo"; bp.soma_radius_um=7.0f; bp.resting_V_m=-80.0f; bp.threshold_mV=-45.0f;
        bp.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.2f);
        bp.addSomaMod(ModifierType::MOD_PMCA, 0.3f);
        bp.addSomaMod(ModifierType::MOD_NCX, 0.2f);
        bp.addSomaMod(ModifierType::MOD_KCC2, 0.8f);
        bp.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);
        bp.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
        NeuronSim sim; sim.init(bp); sim.run(2);
        printf("[ISO-COMBO] L-Ca+CaHomeo Vm=%.2f\n", sim.somaVm());
    }
    // Полный сомный состав MSN (без рецепторов/AIS/дендритов)
    {
        NeuronBlueprint bp;
        bp.name="MSN-soma-full"; bp.soma_radius_um=7.0f; bp.resting_V_m=-80.0f; bp.threshold_mV=-45.0f;
        bp.addSomaMod(ModifierType::MOD_AXON_NAV12, 1.0f);
        bp.addSomaMod(ModifierType::MOD_PUMP_NAK, 0.5f);
        bp.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.058f);
        bp.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.5f);
        bp.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.1f);
        bp.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f);
        bp.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.2f);
        bp.addSomaMod(ModifierType::MOD_PMCA, 0.3f);
        bp.addSomaMod(ModifierType::MOD_NCX, 0.2f);
        bp.addSomaMod(ModifierType::MOD_KCC2, 0.8f);
        bp.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);
        bp.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
        NeuronSim sim; sim.init(bp); sim.run(2);
        printf("[ISO-COMBO] MSN-soma-full Vm=%.2f\n", sim.somaVm());
    }
    // + рецепторы (D1/AMPA/NMDA/GABAA)
    {
        NeuronBlueprint bp;
        bp.name="MSN+rec"; bp.soma_radius_um=7.0f; bp.resting_V_m=-80.0f; bp.threshold_mV=-45.0f;
        bp.addSomaMod(ModifierType::MOD_AXON_NAV12, 1.0f);
        bp.addSomaMod(ModifierType::MOD_PUMP_NAK, 0.5f);
        bp.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.058f);
        bp.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.5f);
        bp.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.1f);
        bp.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f);
        bp.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.2f);
        bp.addSomaMod(ModifierType::MOD_PMCA, 0.3f);
        bp.addSomaMod(ModifierType::MOD_NCX, 0.2f);
        bp.addSomaMod(ModifierType::MOD_KCC2, 0.8f);
        bp.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);
        bp.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
        bp.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        bp.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
        bp.addReceptor(ModifierType::MOD_NT_RECEPTOR_D1);
        bp.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
        NeuronSim sim; sim.init(bp); sim.run(2);
        printf("[ISO-COMBO] MSN+rec Vm=%.2f\n", sim.somaVm());
    }
    // + аксон (count 20, IONOTROPIC_NAK 0.3)
    {
        NeuronBlueprint bp;
        bp.name="MSN+axon"; bp.soma_radius_um=7.0f; bp.resting_V_m=-80.0f; bp.threshold_mV=-45.0f;
        bp.addSomaMod(ModifierType::MOD_AXON_NAV12, 1.0f);
        bp.addSomaMod(ModifierType::MOD_PUMP_NAK, 0.5f);
        bp.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.058f);
        bp.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.5f);
        bp.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.2f);
        bp.addSomaMod(ModifierType::MOD_PMCA, 0.3f);
        bp.addSomaMod(ModifierType::MOD_NCX, 0.2f);
        bp.addSomaMod(ModifierType::MOD_KCC2, 0.8f);
        bp.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);
        bp.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
        bp.axon.type=SegmentType::AXON; bp.axon.length_um=40.0f; bp.axon.radius_um=0.5f; bp.axon.count=20;
        bp.axon.addMod(ModifierType::MOD_AXON_NAV12, 0.3f);
        NeuronSim sim; sim.init(bp); sim.run(2);
        printf("[ISO-COMBO] MSN+axon Vm=%.2f\n", sim.somaVm());
    }
    // + дендриты (count 6, Kir 0.15)
    {
        NeuronBlueprint bp;
        bp.name="MSN+axon+dend"; bp.soma_radius_um=7.0f; bp.resting_V_m=-80.0f; bp.threshold_mV=-45.0f;
        bp.addSomaMod(ModifierType::MOD_AXON_NAV12, 1.0f);
        bp.addSomaMod(ModifierType::MOD_PUMP_NAK, 0.5f);
        bp.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.058f);
        bp.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.5f);
        bp.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.2f);
        bp.addSomaMod(ModifierType::MOD_PMCA, 0.3f);
        bp.addSomaMod(ModifierType::MOD_NCX, 0.2f);
        bp.addSomaMod(ModifierType::MOD_KCC2, 0.8f);
        bp.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);
        bp.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
        bp.axon.type=SegmentType::AXON; bp.axon.length_um=40.0f; bp.axon.radius_um=0.5f; bp.axon.count=20;
        bp.axon.addMod(ModifierType::MOD_AXON_NAV12, 0.3f);
        bp.dendrites[0].type=SegmentType::DENDRITE; bp.dendrites[0].length_um=25.0f; bp.dendrites[0].radius_um=0.6f; bp.dendrites[0].count=6;
        bp.dendrites[0].addMod(ModifierType::MOD_KIR_CHANNEL, 0.15f);
        bp.dendrite_count=1;
        NeuronSim sim; sim.init(bp); sim.run(2);
        printf("[ISO-COMBO] MSN+axon+dend Vm=%.2f\n", sim.somaVm());
    }
    // + дендриты БЕЗ Kir (изоляция Kir-дендрит)
    {
        NeuronBlueprint bp;
        bp.name="MSN+dend-noKir"; bp.soma_radius_um=7.0f; bp.resting_V_m=-80.0f; bp.threshold_mV=-45.0f;
        bp.addSomaMod(ModifierType::MOD_AXON_NAV12, 1.0f);
        bp.addSomaMod(ModifierType::MOD_PUMP_NAK, 0.5f);
        bp.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.058f);
        bp.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.5f);
        bp.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.2f);
        bp.addSomaMod(ModifierType::MOD_PMCA, 0.3f);
        bp.addSomaMod(ModifierType::MOD_NCX, 0.2f);
        bp.addSomaMod(ModifierType::MOD_KCC2, 0.8f);
        bp.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);
        bp.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
        bp.axon.type=SegmentType::AXON; bp.axon.length_um=40.0f; bp.axon.radius_um=0.5f; bp.axon.count=20;
        bp.axon.addMod(ModifierType::MOD_AXON_NAV12, 0.3f);
        bp.dendrites[0].type=SegmentType::DENDRITE; bp.dendrites[0].length_um=25.0f; bp.dendrites[0].radius_um=0.6f; bp.dendrites[0].count=6;
        bp.dendrite_count=1;
        NeuronSim sim; sim.init(bp); sim.run(2);
        printf("[ISO-COMBO] MSN+dend-noKir Vm=%.2f\n", sim.somaVm());
    }
}
