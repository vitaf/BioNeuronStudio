// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <array>
#include "simulation_core_api.h"
#include "i18n.h"

// ── Базовые математические типы ──────────────────────────────────────────
struct Vec3 { float x = 0, y = 0, z = 0; };
struct Color { float r = 1, g = 1, b = 1, a = 1; };

// ── Константы ────────────────────────────────────────────────────────────
constexpr int ION_COUNT   = 6;   // Na+, K+, Ca2+, Cl-, Mg2+, A-
constexpr int ION_MAX     = 8;   // физический максимум слотов (запас)
constexpr int NT_COUNT    = 17;  // 17 нейромедиаторов (15 позвоночных + октопамин + тирамин)
// Индексы нейромедиаторов (синхронизированы с Core types.h)
constexpr int NT_GLUTAMATE      = 0;
constexpr int NT_GABA           = 1;
constexpr int NT_DOPAMINE       = 2;
constexpr int NT_SEROTONIN      = 3;
constexpr int NT_ACETYLCHOLINE  = 4;
constexpr int NT_NORADRENALINE  = 6;
constexpr int NT_GLYCINE        = 7;
constexpr int NT_SUBSTANCE_P    = 8;
constexpr int NT_CAPSAICIN      = 14;  // капсаицин — экзогенный агонист TRPV1
constexpr int MAX_MODIFIERS_PER_SEGMENT = 32;
constexpr int MAX_PRE_AUTORECEPTORS     = 8;
constexpr int MAX_POST_RECEPTORS        = 8;

// ── Режимы .bion ────────────────────────────────────────────────────────
constexpr uint8_t BION_MODE_BIOLOGICAL = 0;
constexpr uint8_t BION_MODE_ARBITRARY  = 1;

// ── Тип сегмента ─────────────────────────────────────────────────────────
enum class SegmentType : uint8_t {
    DENDRITE   = 0,
    SOMA       = 1,
    AXON       = 2,
    PRESYNAPSE = 3,
    POSTSYNAPSE= 4,
    NECK       = 5   // перешеек бутона/шипика (пассивный, без NaK/насоса)
};

inline const char* SegmentTypeName(SegmentType t) {
    static const char* keys[] = {
        "data.segment_type.dendrite",
        "data.segment_type.soma",
        "data.segment_type.axon",
        "data.segment_type.presynapse",
        "data.segment_type.postsynapse",
        "data.segment_type.neck",
    };
    int idx = static_cast<int>(t);
    if (idx >= 0 && idx < 6) return i18n_tr(keys[idx]);
    return i18n_tr("data.segment_type.unknown");
}

// ── Источник сигнала подсветки активности ──────────────────────────────
enum class ActivitySource : uint8_t {
    Vm   = 0,  // Мембранный потенциал (текущий V_m)
    dVdt = 1   // Скорость изменения V_m (dV/dt = V_m - prev_V_m)
};

// ── Гистологический режим визуализации ─────────────────────────────────
enum class HistologyMode : uint8_t {
    HISTO_ACTUAL       = 0,  // Фактический: цилиндры/сферы реальных радиусов
    HISTO_MINIMALISTIC = 1,  // Минималистичный: сома-кружок, отростки-линии, синапсы-точки
    HISTO_BIOLOGICAL   = 2   // Биологический: 1:1 геометрия импортированных SWC/NML (v0.30.5)
};

// ── Визуальный режим (18 значений) ───────────────────────────────────────
enum class VisualMode : uint8_t {
    VIS_STRUCTURAL          = 0,
    VIS_VM_HEATMAP          = 1,
    // Ионы (5)
    VIS_ION_NA              = 2,
    VIS_ION_K               = 3,
    VIS_ION_CA              = 4,
    VIS_ION_CL              = 5,
    VIS_ION_MG              = 18,
    // Нейромедиаторы (12)
    VIS_NT_GLUTAMATE        = 6,
    VIS_NT_GABA             = 7,
    VIS_NT_DOPAMINE         = 8,
    VIS_NT_SEROTONIN        = 9,
    VIS_NT_ACETYLCHOLINE    = 10,
    VIS_NT_ADENOSINE        = 11,
    VIS_NT_NORADRENALINE    = 12,
    VIS_NT_GLYCINE          = 13,
    VIS_NT_HISTAMINE        = 14,
    VIS_NT_ENDOCANNABINOID  = 15,
    VIS_NT_ATP              = 16,
    VIS_NT_MELATONIN        = 17,
    VIS_MODIFIER_DENSITY    = 19  // раскраска по плотности модификатора
};

inline const char* VisualModeName(VisualMode m) {
    static const char* keys[] = {
        /* 0  VIS_STRUCTURAL        */ "data.visual_mode.structural",
        /* 1  VIS_VM_HEATMAP        */ "data.visual_mode.vm_heatmap",
        /* 2  VIS_ION_NA            */ "data.visual_mode.na",
        /* 3  VIS_ION_K             */ "data.visual_mode.k",
        /* 4  VIS_ION_CA            */ "data.visual_mode.ca",
        /* 5  VIS_ION_CL            */ "data.visual_mode.cl",
        /* 6  VIS_NT_GLUTAMATE      */ "data.visual_mode.glutamate",
        /* 7  VIS_NT_GABA           */ "data.visual_mode.gaba",
        /* 8  VIS_NT_DOPAMINE       */ "data.visual_mode.dopamine",
        /* 9  VIS_NT_SEROTONIN      */ "data.visual_mode.serotonin",
        /* 10 VIS_NT_ACETYLCHOLINE  */ "data.visual_mode.acetylcholine",
        /* 11 VIS_NT_ADENOSINE      */ "data.visual_mode.adenosine",
        /* 12 VIS_NT_NORADRENALINE  */ "data.visual_mode.noradrenaline",
        /* 13 VIS_NT_GLYCINE        */ "data.visual_mode.glycine",
        /* 14 VIS_NT_HISTAMINE      */ "data.visual_mode.histamine",
        /* 15 VIS_NT_ENDOCANNABINOID*/ "data.visual_mode.endocannabinoid",
        /* 16 VIS_NT_ATP            */ "data.visual_mode.atp",
        /* 17 VIS_NT_MELATONIN      */ "data.visual_mode.melatonin",
        /* 18 VIS_ION_MG            */ "data.visual_mode.mg",
    };
    int idx = static_cast<int>(m);
    if (idx >= 0 && idx < 19) return i18n_tr(keys[idx]);
    return "???";
}

inline const char* NeurotransmitterName(int idx) {
    static const char* keys[NT_COUNT] = {
        "data.visual_mode.glutamate",       // 0  Глутамат
        "data.visual_mode.gaba",            // 1  ГАМК
        "data.visual_mode.dopamine",        // 2  Дофамин
        "data.visual_mode.serotonin",       // 3  Серотонин
        "data.visual_mode.acetylcholine",   // 4  Ацетилхолин
        "data.visual_mode.adenosine",       // 5  Аденозин
        "data.visual_mode.noradrenaline",   // 6  Норадреналин
        "data.visual_mode.glycine",         // 7  Глицин
        "data.visual_mode.histamine",       // 8  Гистамин
        "data.visual_mode.endocannabinoid", // 9  Эндоканнабиноид
        "data.visual_mode.atp",             // 10 АТФ
        "data.visual_mode.melatonin",       // 11 Мелатонин
        "data.nt.magnesium",                // 12 Магний (Mg²⁺)
        "data.nt.nicotine",                 // 13 Никотин
        "data.nt.capsaicin",                // 14 Капсаицин
        "data.nt.octopamine",               // 15 Октопамин
        "data.nt.tyramine",                 // 16 Тирамин
    };
    return (idx >= 0 && idx < NT_COUNT) ? i18n_tr(keys[idx]) : "???";
}

inline const char* IonName(int idx) {
    static const char* names[ION_MAX] = { "Na⁺", "K⁺", "Ca²⁺", "Cl⁻", "Mg²⁺", "A⁻", "", "" };
    return (idx >= 0 && idx < ION_COUNT) ? names[idx] : "???";
}

// ── Типы модификаторов (63) ──────────────────────────────────────────────
enum class ModifierType : uint16_t {
    // Базовые (8)
    MOD_RESERVED_0         = 0,  // бывш. MOD_IONOTROPIC_NAK (HH squid) — удалён (Фаза 4)
    MOD_CAV13              = 1,
    MOD_IONOTROPIC_CL      = 2,
    MOD_METABOTROPIC       = 3,
    MOD_MYELIN             = 4,
    MOD_SYNAPTIC_RELEASE   = 5,
    MOD_PHYSICAL_SENSOR    = 6,
    MOD_PUMP_NAK           = 7,

    // Ионотропные рецепторы (9)
    MOD_NT_RECEPTOR_AMPA       = 8,
    MOD_NT_RECEPTOR_NMDA       = 9,
    MOD_NT_RECEPTOR_KAINATE    = 10,
    MOD_NT_RECEPTOR_GABAA      = 11,
    MOD_NT_RECEPTOR_GLYCINE    = 12,
    MOD_NT_RECEPTOR_NICOTINIC  = 13,
    MOD_NT_RECEPTOR_5HT3       = 14,
    MOD_NT_RECEPTOR_P2X        = 15,
    MOD_NT_RECEPTOR_TRPV1      = 16,

    // Метаботропные Gi/o (24)
    MOD_NT_RECEPTOR_GABAB      = 17,
    MOD_NT_RECEPTOR_5HT1A      = 18,
    MOD_NT_RECEPTOR_5HT1B      = 19,
    MOD_NT_RECEPTOR_5HT1D      = 20,
    MOD_NT_RECEPTOR_5HT1F      = 21,
    MOD_NT_RECEPTOR_D2         = 22,
    MOD_NT_RECEPTOR_D3         = 23,
    MOD_NT_RECEPTOR_D4         = 24,
    MOD_NT_RECEPTOR_M2         = 25,
    MOD_NT_RECEPTOR_M4         = 26,
    MOD_NT_RECEPTOR_A1         = 27,
    MOD_NT_RECEPTOR_A3         = 28,
    MOD_NT_RECEPTOR_MGLUR2     = 29,
    MOD_NT_RECEPTOR_MGLUR3     = 30,
    MOD_NT_RECEPTOR_MGLUR4     = 31,
    MOD_NT_RECEPTOR_MGLUR6     = 32,
    MOD_NT_RECEPTOR_MGLUR7     = 33,
    MOD_NT_RECEPTOR_MGLUR8     = 34,
    MOD_NT_RECEPTOR_ALPHA2     = 35,
    MOD_NT_RECEPTOR_CB1        = 36,
    MOD_NT_RECEPTOR_CB2        = 37,
    MOD_NT_RECEPTOR_H3         = 38,
    MOD_NT_RECEPTOR_MT1        = 39,
    MOD_NT_RECEPTOR_MT2        = 40,

    // Метаботропные Gs (11)
    MOD_NT_RECEPTOR_5HT4       = 41,
    MOD_NT_RECEPTOR_5HT6       = 42,
    MOD_NT_RECEPTOR_5HT7       = 43,
    MOD_NT_RECEPTOR_D1         = 44,
    MOD_NT_RECEPTOR_D5         = 45,
    MOD_NT_RECEPTOR_A2A        = 46,
    MOD_NT_RECEPTOR_A2B        = 47,
    MOD_NT_RECEPTOR_BETA1      = 48,
    MOD_NT_RECEPTOR_BETA2      = 49,
    MOD_NT_RECEPTOR_H2         = 50,
    MOD_NT_RECEPTOR_TAAR1      = 51,

    // Метаботропные Gq/11 (11)
    MOD_NT_RECEPTOR_5HT2A      = 52,
    MOD_NT_RECEPTOR_5HT2B      = 53,
    MOD_NT_RECEPTOR_5HT2C      = 54,
    MOD_NT_RECEPTOR_ALPHA1A    = 55,
    MOD_NT_RECEPTOR_ALPHA1B    = 56,
    MOD_NT_RECEPTOR_M1         = 57,
    MOD_NT_RECEPTOR_M3         = 58,
    MOD_NT_RECEPTOR_M5         = 59,
    MOD_NT_RECEPTOR_MGLUR1     = 60,
    MOD_NT_RECEPTOR_MGLUR5     = 61,
    MOD_NT_RECEPTOR_H1         = 62,

    // NB_-Рецепторы (Neuroblox.jl, 8)
    MOD_NB_NMDA_MORADI_FULL    = 63,
    MOD_NB_AMPA_STA            = 64,
    MOD_NB_D1_MODULATOR        = 65,
    MOD_NB_D2_MODULATOR        = 66,
    MOD_NB_ALPHA7_ER_NACHR     = 67,
    MOD_NB_BETA2_NACHR         = 68,
    MOD_NB_CA_TRPM4R           = 69,
    MOD_NB_MUSCARINIC_R        = 70,

    // NB_-Destexhe (6)
    MOD_NB_AMPA_DESTEXHE       = 71,
    MOD_NB_NMDA_DESTEXHE       = 72,
    MOD_NB_GABAA_DESTEXHE      = 73,
    MOD_NB_GABAB_DESTEXHE      = 74,
    MOD_NB_MSN_NMDAR           = 75,
    MOD_NB_MSN_AMPAR           = 76,

    // Сома-модификаторы (3)
    MOD_NB_SOMA_ATP            = 77,
    MOD_NB_SOMA_THERMAL        = 78,
    MOD_NB_CREB_TRANSCRIPTION  = 79,

    // Generic типы (2) — удалены (Ohm-суррогат), импорт NeuroML → GHK-каналы
    MOD_RESERVED_80           = 80,   // бывш. MOD_GENERIC_VOLTAGE_GATED (Ohm-суррогат) — удалён
    MOD_RESERVED_81           = 81,   // бывш. MOD_GENERIC_LIGAND_GATED (Ohm-суррогат) — удалён

    // STDP molecular cascade
    MOD_CAMKII                 = 82,
    MOD_CALCINEURIN            = 83,
    MOD_CA_L_TYPE              = 84,
    MOD_KV42                   = 85,
    MOD_ECB_SYNTHESIS          = 86,

    // Консолидация/реконсолидация (6)
    MOD_MAPK_ERK               = 87,
    MOD_IKK_NFKB               = 88,
    MOD_MTORC1                 = 89,
    MOD_PROTEIN_SYNTH          = 90,
    MOD_COFILIN                = 91,
    MOD_MMP9                   = 92,

    // Сенсоры и CPG (3)
    MOD_RESERVED_93             = 93,   // бывш. MOD_POST_INHIBITORY_REBOUND (PIR) — удалён
    MOD_HUNGER_SENSOR            = 94,
    MOD_LIGHT_SENSOR             = 95,

    // PIR-подтипы (2)
    MOD_PIR_TTYPE_CALCIUM         = 96,
    MOD_NICOTINIC_ALPHA7          = 97,   // α7 nAChR: быстрый, высокий Ca²⁺ (P_Ca/P_Na≈6-10). Бывш. PIR_HCN (deprecated)

    // Ca²⁺/K⁺/Cl⁻ гомеостаз (5)
    MOD_PMCA                      = 98,
    MOD_NCX                       = 99,
    MOD_KCC2                     = 100,
    MOD_CA_LEAK                  = 101,
    MOD_CA_BUFFER                = 102,

    // Ионные каналы ритмогенеза (4)
    MOD_SK_CHANNEL               = 103,
    MOD_BK_CHANNEL               = 104,
    MOD_NAP_CHANNEL              = 105,
    MOD_KIR_CHANNEL              = 106,
    MOD_K2P_LEAK                 = 107,
    MOD_OLFACTORY_RECEPTOR       = 108,
    MOD_GLIAL_KIR41              = 109,
    MOD_GLIAL_NAK_PUMP           = 110,
    MOD_THERMAL_NOISE            = 111,
    MOD_KV7_MCURRENT             = 112,
    MOD_PP1_INHIBITOR_DARPP32     = 113,
    MOD_CONNEXIN_CX36              = 114,
    MOD_VIBRATION_SENSOR          = 115,
    MOD_OTOLITH_HAIR_CELL          = 116,
    MOD_SEMICIRCULAR_CUPULA        = 117,
    MOD_ELECTRORECEPTOR_AMPULLARY   = 118,
    MOD_MAGNETITE_MECHANORECEPTOR   = 119,
    MOD_CRYPTOCHROME_MAGNETIC       = 120,
    MOD_KNA_CHANNEL                 = 121,
    MOD_NKCC1                       = 122,
    MOD_KV_DELAYED_RECTIFIER         = 123,
    MOD_RESERVED_124                = 124,   // зарезервированный слот (никогда не использовался — пропуск 123→125)
    MOD_RESERVED_125                = 125,   // бывш. MOD_DIN_NAK (Sautois-суррогат) — удалён (Фаза 4)
    MOD_SERCA                       = 126,
    MOD_IP3R                        = 127,
    MOD_RYR                         = 128,
    MOD_HCN1                        = 129,
    MOD_HCN2                        = 130,
    MOD_HCN3                        = 131,
    MOD_HCN4                        = 132,
    MOD_NALCN                       = 133,
    MOD_P2X2                        = 134,   // P2X2: ATP-зависимый катионный (медленная десенситизация ~5с)
    MOD_CAMP_PKA                    = 135,   // cAMP/PKA каскад: Gs/Gi→AC→cAMP→PKA (общий пул на сегмент)
    MOD_PLC_IP3_DAG                 = 136,   // Gq→PLC→IP3+DAG: общий пул IP3/DAG на сегмент
    MOD_PKC                         = 137,   // PKC киназа: DAG+Ca²⁺ → активность → фосфорилирует мишени
    MOD_RESERVED_138                = 138,   // бывш. MOD_CIN_NAK (Sautois-суррогат) — удалён (Фаза 4)
    MOD_RESERVED_139                = 139,   // бывш. MOD_MN_NAK (Sautois-суррогат) — удалён (Фаза 4)
    MOD_CAV21                       = 140,   // Cav2.1 (P/Q-type): пресинаптический Ca²⁺-канал, триггер выброса
    MOD_AXON_NAV16                  = 141,   // Nav1.6 (SCN8A) transient Na⁺: аксональный Na m³h
    MOD_AXON_NAV12                  = 142,   // Nav1.2 (SCN2A) transient Na⁺: аксональный Na m³h
    MOD_RESERVED_143                = 143,   // бывш. MOD_RB_NAK (Sautois-суррогат) — удалён (Фаза 4)
    MOD_CAV14                       = 144,   // Cav1.4 (CACNA1F) L-type Ca²⁺: γ=4 пС, без CDI — градуальный sustained-выброс фоторецептора
    MOD_CABP4                       = 145,   // CaBP4 (calcium-binding protein 4): модулятор Cav1.4 — снимает ингибицию ICDI/CTM, ΔV½=−10 мВ
    MOD_CACC                        = 146,   // CaCC/ANO2 (TMEM16B): Ca²⁺-активируемый Cl⁻-канал, Hill n=2 EC50=4µM
    MOD_GLAST                       = 147,   // GLAST/GLT-1 (EAAT1/2): глиальный глутаматный транспортер, 3Na⁺+Glu/1K⁺
    MOD_GLYT1                       = 148,   // GlyT1 (SLC6A9): глиальный транспортер глицина, 2Na⁺+1Cl⁻+Gly
    MOD_GAT3                        = 149,   // GAT3 (SLC6A11): глиальный транспортер GABA, 2Na⁺+1Cl⁻+GABA
    MOD_KV31                        = 150,   // Kv3.1 (KCNC1) fast-spiking K⁺: γ=27 пС, активация >−10 мВ, БЕЗ инактивации
    MOD_TASK                        = 151,   // TASK (K2P3.1/9.1) фоновая K⁺-утечка: γ≈14–38 пС, voltage-independent
    MOD_CAN                         = 152,   // CAN (TRPM4/5) Ca²⁺-активируемый неселективный Na⁺/K⁺ (не Ca-проводящий)
    MOD_PKD2L1                      = 153,   // PKD2L1 (TRPP3) Ca²⁺-предпочитающий механосенсор CSF: PCa/PNa≈4–6
    MOD_KV13                        = 154,   // Kv1.3 (KCNA3) delayed-rectifier K⁺: γ=14–24 пС, V½≈−30 мВ (типовое)
    MOD_CNG                         = 155,   // CNG (CNGA2/A4/B1b) циклический нуклеотид-зависимый: лиганд cAMP
    MOD_KV11                        = 156,   // Kv1.1 (KCNA1) delayed-rectifier K⁺: γ=9–14 пС, V½ −30 мВ
    MOD_KV12                        = 157,   // Kv1.2 (KCNA2) delayed-rectifier K⁺: γ=14–18 пС, V½ −27 мВ, PKC-ингибиция
    MOD_CAV23                       = 158,   // Cav2.3 (CACNA1E) R-type Ca²⁺: γ=14 пС, HVA
    MOD_KV34                        = 159,   // Kv3.4 (KCNC4) A-type K⁺: V½_акт +19, N-ball
    MOD_GIRK                        = 160,   // GIRK (Kir3.x) Gβγ-активируемый inward-rectifier K⁺: γ=30–40 пС
    MOD_KATP                        = 161,   // KATP (Kir6.2/SUR1) ATP-чувствительный K⁺: γ=70–80 пС
    MOD_TRPC4                       = 162,   // TRPC4 неселективный катионный: γ=30–42 пС
    MOD_TRPC5                       = 163,   // TRPC5 неселективный катионный: γ=41–66 пС
    MOD_TRPM4                       = 164,   // TRPM4 Ca²⁺-активируемый неселективный: γ=25 пС
    MOD_TRPM5                       = 165,   // TRPM5 Ca²⁺-активируемый неселективный: γ=25 пС
    MOD_THIK1                       = 166,   // THIK-1 (K2P13.1) фоновая K⁺-утечка: γ≈5 пС
    MOD_THIK2                       = 167,   // THIK-2 (K2P12.1): гомомерно нефункционален
    MOD_CAV22                       = 168,   // Cav2.2 (CACNA1B) N-type Ca²⁺: γ=2.76 пС
    MOD_NAV17                       = 169,   // Nav1.7 (SCN9A) TTX-S ноцицепторный Na⁺
    MOD_NAV18                       = 170,   // Nav1.8 (SCN10A) TTX-R ноцицепторный Na⁺
    MOD_NAV19                       = 171,   // Nav1.9 (SCN11A) персистентный TTX-R Na⁺
    MOD_TRPV1_CHANNEL               = 172,   // TRPV1 тепло/капсаицин канал
    MOD_TRPM8                       = 173,   // TRPM8 холод/ментол канал
    MOD_TRPA1                       = 174,   // TRPA1 ирритант канал
    MOD_TRPV3                       = 175,   // TRPV3 тепло канал
    MOD_KCNQ4                       = 176,   // KCNQ4 (Kv7.4) покойный K⁺ волосковых клеток
    MOD_NAV13                       = 177,   // Nav1.3 (SCN3A) TTX-S Na⁺
    MOD_KIR71                       = 178,   // Kir7.1 (KCNJ13) фоновый K⁺
    MOD_TRPC67                      = 179,   // TRPC6/7 фотопроводимость ipRGC
    MOD_CALHM13                     = 180,   // CALHM1/3 АТФ-пора вкусовых
    MOD_OTOP1                       = 181,   // OTOP1 протонный канал
    MOD_ENAC                        = 182,   // ENaC эпителиальный Na⁺
    MOD_EAAT3                       = 183,   // EAAT3/EAAC1 (SLC1A1): нейрональный глутаматный транспортер, 3Na⁺+Glu/1K⁺
    MOD_GLYT2                       = 184,   // GlyT2 (SLC6A5): нейрональный транспортер глицина, 3Na⁺+1Cl⁻+Gly
    MOD_GAT1                        = 185,   // GAT1 (SLC6A1): нейрональный транспортер GABA, 3Na⁺+1Cl⁻+GABA
    MOD_AQP4                        = 186,   // AQP4 аквапорин-4: водный канал (осмотический транспорт)
    MOD_CILIA                       = 187,   // Cilia: цилиарный генератор CSF-потока (скалярный поток 0..1)
    MOD_MRGPR                       = 188,   // Mrgpr: метаботропный GPCR зуда, Gαq/Gβγ → Ca²⁺ → TRPA1
    MOD_PIEZO2                      = 189,   // PIEZO2 механочувствительный катионный (проприоцепция/касание)
    MOD_TMC1                        = 190,   // TMC1/TMC2 MET канал стереоцилий (волосковые клетки)
    MOD_CAV33                       = 191,   // Cav3.3 (CACNA1I) T-type Ca²⁺: γ 11 пС, самая медленная кинетика
    MOD_ROD_PHOTOTRANSDUCTION       = 192,   // Родопсин фотокаскад (палочка): свет→R*→Gt→PDE→cGMP↓→CNG (гиперполяр.)
    MOD_NAV12DEV                    = 193,   // Nav1.2 developmental (Scn2a) — тадпольный аксональный Na⁺: V½_акт −23/инакт −35, m³h
    MOD_RESERVED_194                = 194,   // бывш. MOD_AXON_NAK (Sautois-суррогат) — удалён (Фаза 4)
    MOD_NAP_TADPOLE                 = 195,   // NaP-tadpole (Nav1.2-persistent): персистентный Na⁺ dIN, активация V½=−25 (Svensson 2017)
    MOD_KV21                        = 196,   // Kv2.1 (KCNB1) медленный delayed rectifier K⁺ (I_Ks): V½_акт=0, U-type инактивация, γ=8 пС
    MOD_PUMP_NAK_A3                 = 197,   // Na/K-АТФаза α3 (динамический насос): низкое сродство к Na⁺_i (K_m≈25 мМ), usAHP при залпе
    MOD_CONNEXIN_CX43               = 198,   // Коннексин-43 (GJA1): глиальный gap junction, γ=100 пС — синцитий K-буферинга
    MOD_NAV11                       = 199,   // Nav1.1 (SCN1A) transient Na⁺: γ=17 пС, V½_акт −30/инакт −65, m³h
    MOD_CAV31                       = 200,   // Cav3.1 (CACNA1G) T-type Ca²⁺: γ=7.5 пС, V½_акт −45/инакт −77, Ni²⁺ 250 µM
    MOD_CAV32                       = 201,   // Cav3.2 (CACNA1H) T-type Ca²⁺: γ=9 пС, V½_акт −46/инакт −72, Ni²⁺ 13 µM
    MOD_KV43                        = 202,   // Kv4.3 (KCND3) A-type K⁺: γ=4.4 пС, V½_акт −31.7/инакт −47.4, N-type
    MOD_KV32                        = 203,   // Kv3.2 (KCNC2) high-threshold K⁺: γ=15 пС, V½_акт +10, non-inactivating
    MOD_KV33                        = 204,   // Kv3.3 (KCNC3) high-threshold K⁺: γ=35 пС, V½_акт +1.5/инакт −27.9, A-type
    MOD_KV22                        = 205,   // Kv2.2 (KCNB2) медленный delayed rectifier K⁺: γ=14.5 пС, V½_акт +13.2/инакт −16.6
    MOD_KV14                        = 206,   // Kv1.4 (KCNA4) A-type K⁺: γ=9.3 пС, V½_акт −21.7/инакт −51.8, N-type N-ball
    MOD_KV16                        = 207,   // Kv1.6 (KCNA6) delayed rectifier K⁺: γ=8.2 пС, V½_акт −8.1, non-inactivating (NIP)
    MOD_KIR22                       = 208,   // Kir2.2 (KCNJ12) inward rectifier K⁺: γ=36 пС, Ba²⁺ 2.8 µM
    MOD_KCA31                       = 209,   // KCa3.1 (KCNN4/SK4) Ca²⁺-активируемый K⁺: γ=25 пС, EC50 188 нМ, TRAM-34
    MOD_TRPC3                       = 210,   // TRPC3 неселективный катионный: γ=60 пС, P_Ca:P_Na=1.62, DAG, Pyr3
    MOD_TRPM7                       = 211,   // TRPM7 chanzyme: γ=40 пС, P_Ca/P_Na=0.34, Mg²⁺-ингибируемый
    MOD_PARA_NA                     = 217,   // para (DmNav) transient Na⁺ дрозофилы: m³h, O'Dowd & Aldrich 1988, γ=18 пС (VGSC-аналог)
    MOD_SHAB                        = 218,   // Shab (Kv2) delayed-rectifier K⁺ (I_Ks): m⁴, Tsunoda & Salkoff 1995, γ=11 пС
    MOD_PARA_NAP                    = 219,   // para persistent Na⁺ (DmNav10): m¹, O'Dowd & Aldrich 1988, γ=18 пС
    MOD_GLURIIA                     = 220,   // GluRIIA (NMJ постсинаптический дрозофилы): катионный Ca²⁺-проницаемый, γ=150 пС
    MOD_GLUCL                       = 221,   // GluClα: глутамат-управляемый Cl⁻ (тормозный глутамат)
    MOD_HISCL                       = 222,   // HisCl2/Ort: гистамин-управляемый Cl⁻ (быстрый тормозной)
    MOD_EAG                         = 223,   // eag (KCNH): K⁺-канал, V½=−34, γ=2 пС
    MOD_OCTB1R                      = 224,   // Octβ1R: октопамин β1-рецептор (Gs→cAMP)
    MOD_TYRR                        = 225,   // TyrR: тирамин-рецептор (Gi→cAMP↓)
    MOD_RHODOPSIN                   = 226,   // Rh1: свет-гейт Gq-рецептор (фототрансдукция)
    MOD_TRP                         = 227,   // TRP: DAG-гейт Ca²⁺-селективный (P_Ca:P_Na≈40:1)
    MOD_TRPL                        = 228,   // TRPL: DAG-гейт неселективный (P_Ca:P_Na≈5:1)
    MOD_ORCO                        = 229,   // Orco (Or83b): одорант-гейт неселективный катионный канал
    MOD_NOMPC                       = 230,   // NOMPC (TRPN1): механочувствительный катионный канал
    MOD_GR                          = 231,   // Gr (gustatory receptor): вкус-гейт катионный канал
    // Нейропептидные GPCR личинки дрозофилы (#153)
    MOD_NPFR                        = 232,   // NPFR: neuropeptide F-рецептор (Gi/o → GIRK)
    MOD_DMSR1                       = 233,   // DmsR-1: миосупрессин-рецептор (Gi/o → GIRK)
    MOD_DMSR2                       = 234,   // DmsR-2: миосупрессин-рецептор (Gi/o → GIRK)
    MOD_CRZR                        = 235,   // CrzR: corazonin-рецептор (Gq → IP3/DAG)
    MOD_PK2R1                       = 236,   // PK2-R1: pyrokinin-2-рецептор (Gq)
    MOD_PK2R2                       = 237,   // PK2-R2: pyrokinin-2-рецептор (Gq)
    MOD_CAPAR                        = 238,   // CapaR: CAPA-рецептор (Gq → IP3/DAG)
    MOD_DH44R1                       = 239,   // DH44-R1: diuretic hormone 44 рецептор (Gs → cAMP)
    MOD_DH44R2                       = 240,   // DH44-R2 (Gs → cAMP)
    MOD_DH31R                        = 241,   // DH31-R (Gs → cAMP)
    MOD_CGMP_PKG                     = 242,   // пул cGMP/PKG (рецепторная GC → cGMP)
    MOD_EHR                          = 243,   // EHR: eclosion hormone-рецептор (GC → cGMP)
    MOD_ITPR                         = 244,   // ITP-рецептор (Gyc76C, GC → cGMP)
    MOD_INR                          = 245,   // InR: инсулиновый рецептор (RTK → фосфо-Akt)
    MOD_TORSO                        = 246,   // Torso: RTK → Ras/MAPK → фосфо-ERK
    MOD_NAVB4                        = 247,   // NaVβ4 (β4-субъединица Nav1.6): углубляет инактивацию (аксон/AIS)
    MOD_ANKG                         = 248,   // Ankyrin-G (ANK3): якорит Nav1.6 в AIS/узлы
    MOD_P38_MAPK                     = 249    // p38 MAPK: Ser553→Nedd4-2→эндоцитоз Nav1.6
};
constexpr int MOD_TYPE_COUNT = 250;  // синхронизировано с Core types.h (типы 0..249)

inline const char* ModifierName(ModifierType t) {
    // Единый источник — Core (.info + плагины), с учётом языка
    uint8_t id = (uint8_t)t;
    const char* core_name = nullptr;
    switch (i18n_language()) {
        case Language::EN: core_name = core_modifier_name_en_by_id(id); break;
        case Language::ZH: core_name = core_modifier_name_zh_by_id(id); break;
        default:           core_name = core_modifier_name_by_id(id); break;
    }
    if (core_name && core_name[0]) return core_name;

    // Fallback: статические i18n-ключи (пока .info не полностью покрыты)
    static const char* keys[] = {
        /*  0 */ "data.modifier.ionotropic_nak",
        /*  1 */ "data.modifier.cav13",
        /*  2 */ "data.modifier.ionotropic_cl",
        /*  3 */ "data.modifier.metabotropic",
        /*  4 */ "data.modifier.myelin",
        /*  5 */ "data.modifier.synaptic_release",
        /*  6 */ "data.modifier.physical_sensor",
        /*  7 */ "data.modifier.pump_nak",
        /*  8 */ "data.modifier.nt_receptor_ampa",
        /*  9 */ "data.modifier.nt_receptor_nmda",
        /* 10 */ "data.modifier.nt_receptor_kainate",
        /* 11 */ "data.modifier.nt_receptor_gabaa",
        /* 12 */ "data.modifier.nt_receptor_glycine",
        /* 13 */ "data.modifier.nt_receptor_nicotinic",
        /* 14 */ "data.modifier.nt_receptor_5ht3",
        /* 15 */ "data.modifier.nt_receptor_p2x",
        /* 16 */ "data.modifier.nt_receptor_trpv1",
        /* 17 */ "data.modifier.nt_receptor_gabab",
        /* 18 */ "data.modifier.nt_receptor_5ht1a",
        /* 19 */ "data.modifier.nt_receptor_5ht1b",
        /* 20 */ "data.modifier.nt_receptor_5ht1d",
        /* 21 */ "data.modifier.nt_receptor_5ht1f",
        /* 22 */ "data.modifier.nt_receptor_d2",
        /* 23 */ "data.modifier.nt_receptor_d3",
        /* 24 */ "data.modifier.nt_receptor_d4",
        /* 25 */ "data.modifier.nt_receptor_m2",
        /* 26 */ "data.modifier.nt_receptor_m4",
        /* 27 */ "data.modifier.nt_receptor_a1",
        /* 28 */ "data.modifier.nt_receptor_a3",
        /* 29 */ "data.modifier.nt_receptor_mglur2",
        /* 30 */ "data.modifier.nt_receptor_mglur3",
        /* 31 */ "data.modifier.nt_receptor_mglur4",
        /* 32 */ "data.modifier.nt_receptor_mglur6",
        /* 33 */ "data.modifier.nt_receptor_mglur7",
        /* 34 */ "data.modifier.nt_receptor_mglur8",
        /* 35 */ "data.modifier.nt_receptor_alpha2",
        /* 36 */ "data.modifier.nt_receptor_cb1",
        /* 37 */ "data.modifier.nt_receptor_cb2",
        /* 38 */ "data.modifier.nt_receptor_h3",
        /* 39 */ "data.modifier.nt_receptor_mt1",
        /* 40 */ "data.modifier.nt_receptor_mt2",
        /* 41 */ "data.modifier.nt_receptor_5ht4",
        /* 42 */ "data.modifier.nt_receptor_5ht6",
        /* 43 */ "data.modifier.nt_receptor_5ht7",
        /* 44 */ "data.modifier.nt_receptor_d1",
        /* 45 */ "data.modifier.nt_receptor_d5",
        /* 46 */ "data.modifier.nt_receptor_a2a",
        /* 47 */ "data.modifier.nt_receptor_a2b",
        /* 48 */ "data.modifier.nt_receptor_beta1",
        /* 49 */ "data.modifier.nt_receptor_beta2",
        /* 50 */ "data.modifier.nt_receptor_h2",
        /* 51 */ "data.modifier.nt_receptor_taar1",
        /* 52 */ "data.modifier.nt_receptor_5ht2a",
        /* 53 */ "data.modifier.nt_receptor_5ht2b",
        /* 54 */ "data.modifier.nt_receptor_5ht2c",
        /* 55 */ "data.modifier.nt_receptor_alpha1a",
        /* 56 */ "data.modifier.nt_receptor_alpha1b",
        /* 57 */ "data.modifier.nt_receptor_m1",
        /* 58 */ "data.modifier.nt_receptor_m3",
        /* 59 */ "data.modifier.nt_receptor_m5",
        /* 60 */ "data.modifier.nt_receptor_mglur1",
        /* 61 */ "data.modifier.nt_receptor_mglur5",
        /* 62 */ "data.modifier.nt_receptor_h1",
        /* 63 */ "data.modifier.nb_nmda_moradi_full",
        /* 64 */ "data.modifier.nb_ampa_sta",
        /* 65 */ "data.modifier.nb_d1_modulator",
        /* 66 */ "data.modifier.nb_d2_modulator",
        /* 67 */ "data.modifier.nb_alpha7er_nachr",
        /* 68 */ "data.modifier.nb_beta2_nachr",
        /* 69 */ "data.modifier.nb_ca_trpm4r",
        /* 70 */ "data.modifier.nb_muscarinic_r",
        /* 71 */ "data.modifier.nb_ampa_destexhe",
        /* 72 */ "data.modifier.nb_nmda_destexhe",
        /* 73 */ "data.modifier.nb_gabaa_destexhe",
        /* 74 */ "data.modifier.nb_gabab_destexhe",
        /* 75 */ "data.modifier.nb_msn_nmdar",
        /* 76 */ "data.modifier.nb_msn_ampar",
        /* 77 */ "data.modifier.nb_soma_atp",
        /* 78 */ "data.modifier.nb_soma_thermal",
        /* 79 */ "data.modifier.nb_creb_transcription",
        /* 80 */ nullptr,  // удалён (MOD_RESERVED_80 — Ohm-суррогат)
        /* 81 */ nullptr,  // удалён (MOD_RESERVED_81 — Ohm-суррогат)
        /* 82 */ "data.modifier.camkii",
        /* 83 */ "data.modifier.calcineurin",
        /* 84 */ "data.modifier.ca_l_type",
        /* 85 */ "data.modifier.kv42",
        /* 86 */ "data.modifier.ecb_synthesis",
        /* 87 */ "data.modifier.mapk_erk",
        /* 88 */ "data.modifier.ikk_nfkb",
        /* 89 */ "data.modifier.mtorc1",
        /* 90 */ "data.modifier.protein_synth",
        /* 91 */ "data.modifier.cofilin",
        /* 92 */ "data.modifier.mmp9",
        /* 93 */ nullptr,                                // удалён (MOD_RESERVED_93 — PIR → HCN + T-Ca²⁺)
        /* 94 */ "data.modifier.hunger_sensor",
        /* 95 */ "data.modifier.light_sensor",
        /* 96 */ "data.modifier.pir_ttype_calcium",
        /* 97 */ "data.modifier.nicotinic_alpha7",
        /* 98 */ "data.modifier.pmca",
        /* 99 */ "data.modifier.ncx",
        /*100 */ "data.modifier.kcc2",
        /*101 */ "data.modifier.ca_leak",
        /*102 */ "data.modifier.ca_buffer",
        /*103 */ "data.modifier.sk_channel",
        /*104 */ "data.modifier.bk_channel",
        /*105 */ "data.modifier.nap_channel",
        /*106 */ "data.modifier.kir_channel",
        /*107 */ "data.modifier.k2p_leak",
        /*108 */ "data.modifier.olfactory_receptor",
        /*109 */ "data.modifier.glial_kir41",            // Kir4.1 глиальный
        /*110 */ "data.modifier.glial_nak_pump",         // Глиальная Na/K-АТФаза α2
        /*111 */ "data.modifier.thermal_noise",          // Тепловой шум (Johnson-Nyquist)
        /*112 */ "data.modifier.kv7_mcurrent",           // Kv7 M-ток
        /*113 */ "data.modifier.pp1_inhibitor_darpp32",  // PP1/DARPP-32
        /*114 */ "data.modifier.connexin_cx36",          // Коннексин-36 gap junction
        /*115 */ "data.modifier.vibration_sensor",       // Вибрационный сенсор
        /*116 */ "data.modifier.otolith_hair_cell",      // Отолитовый MET
        /*117 */ "data.modifier.semicircular_cupula",    // Купула полукружного канала
        /*118 */ "data.modifier.electroreceptor_ampullary", // Электрорецептор
        /*119 */ "data.modifier.magnetite_mechanoreceptor", // Магниторецептор
        /*120 */ "data.modifier.cryptochrome_magnetic",     // Криптохромный сенсор
        /*121 */ "data.modifier.kna_channel",             // KNa канал
        /*122 */ "data.modifier.nkcc1",                   // Na-K-2Cl котранспортёр
        /*123 */ "data.modifier.kv_dr",                   // Delayed rectifier K⁺
        /*124 */ nullptr,                                // удалён (MOD_RESERVED_124 — слот никогда не использовался)
        /*125 */ nullptr,                                // удалён (MOD_RESERVED_125)
        /*126 */ "data.modifier.serca",                   // SERCA Ca²⁺-АТФаза ЭПР
        /*127 */ "data.modifier.ip3r",                    // IP3R Ca²⁺-канал ЭПР
        /*128 */ "data.modifier.ryanodine",               // RyR CICR
        /*129 */ "data.modifier.hcn1",                    // HCN1 быстрый Ih
        /*130 */ "data.modifier.hcn2",                    // HCN2 средний Ih
        /*131 */ "data.modifier.hcn3",                    // HCN3 промежуточный Ih
        /*132 */ "data.modifier.hcn4",                    // HCN4 медленный Ih
        /*133 */ "data.modifier.nalcn",                   // NALCN Na⁺-leak канал
        /*134 */ "data.modifier.p2x2",                    // P2X2 ATP-катионный
        /*135 */ "data.modifier.camp_pka",                // cAMP/PKA каскад
        /*136 */ "data.modifier.plc_ip3_dag",             // PLC→IP3+DAG
        /*137 */ "data.modifier.pkc",                     // PKC киназа
        /*138 */ nullptr,                                // удалён (MOD_RESERVED_138)
        /*139 */ nullptr,                                // удалён (MOD_RESERVED_139)
        /*140 */ "data.modifier.cav21",                   // Cav2.1 пресинаптический Ca²⁺
        /*141 */ "data.modifier.axon_nav16",              // Nav1.6 аксональный
        /*142 */ "data.modifier.axon_nav12",              // Nav1.2 аксональный
        /*143 */ nullptr,                                // удалён (MOD_RESERVED_143)
        /*144 */ "data.modifier.cav14",                    // Cav1.4 фоторецепторный Ca²⁺
        /*145 */ "data.modifier.cabp4",                    // CaBP4 модулятор Cav1.4
        /*146 */ "data.modifier.cacc",                     // CaCC/ANO2 Cl⁻-канал
        /*147 */ "data.modifier.glast",                    // GLAST/GLT-1 глутаматный транспортер
        /*148 */ "data.modifier.glyt1",                    // GlyT1 глициновый транспортер
        /*149 */ "data.modifier.gat3",                     // GAT3 GABA транспортер
    };
    int idx = static_cast<int>(t);
    if (idx >= 0 && idx < (int)(sizeof(keys)/sizeof(keys[0]))) {
        const char* key = keys[idx];
        if (key) return i18n_tr(key);
    }
    return "???";
}

// ── Описатель параметра модификатора ──────────────────────────────────────
struct ModifierParamInfo {
    const char* name;
    const char* unit;
    float def;
    float min;
    float max;
};

// ── Дескриптор параметров типа модификатора ──────────────────────────────
struct ModifierParamDesc {
    uint8_t active_vars;        // сколько state[] занято гейтингом
    uint8_t param_count;        // количество настраиваемых параметров
    ModifierParamInfo params[6]; // до 6 параметров (state[active_vars+0..5])
};

// Таблица параметров для системных типов (индекс = type_id)
const ModifierParamDesc* GetModifierParamDesc(uint8_t type_id);

// ── Структуры данных ─────────────────────────────────────────────────────
#pragma pack(push, 1)
struct Modifier {
    uint8_t  type = 0;             // ModifierType cast → uint8_t (совместимо с Core)
    uint8_t  _pad[3] = {};         // выравнивание density до offset 4
    float    density = 0.0f;       // 0..1
    float    state[8] = {};        // [0..av-1]=gating, [av..6]=params, [7]=scratchpad
    uint8_t  active_vars = 0;      // сколько state[] занято гейтингом
    uint8_t  flags = 0;            // битовые флаги модификатора
    uint8_t  _reserved[2] = {};    // зарезервировано (как в Core)

    ModifierType mod_type() const { return static_cast<ModifierType>(type); }
};
#pragma pack(pop)
static_assert(sizeof(Modifier) == 44, "Modifier must be 44 bytes (binary-compatible with Core types.h)");

struct SegmentSnapshot {
    uint32_t id = 0;
    uint32_t neuron_id = 0;
    SegmentType type = SegmentType::DENDRITE;
    Vec3 position;
    Vec3 direction = {0, 1, 0};
    float length = 10.0f;
    float radius = 1.0f;
    float V_m = -70.0f;
    float prev_V_m = -70.0f;             // для вычисления dV/dt
    float intra_ions[ION_MAX] = {};      // Na, K, Ca, Cl, Mg, A-
    float extra_ions[ION_MAX] = {};      // Na, K, Ca, Cl, Mg (внеклеточные)
    std::vector<float> intra_nt;         // внутриклеточные нейромедиаторы (динамически)
    std::vector<float> neurotransmitters; // внеклеточные NT (динамически)
    float temperature = 37.0f;           // локальная температура (°C)
    float ATP_level = 1.0f;              // уровень ATP (mM) — согласовано с cpg_config.h (build_cpg), иначе NaK-насос выключен
    float I_buffer = 0.0f;               // буфер тока (из Core)
    float transcription_signal = 0.0f;   // транскрипционный сигнал (0..1)
    float ER_Ca2 = 0.5f;                 // v10: [Ca²⁺] в ЭПР (mM)
    uint8_t modifier_count = 0;
    std::vector<Modifier> modifiers;   // динамически (SoA, без потолка)

    void add_modifier(ModifierType t, float density) {
        Modifier m{};
        m.type = static_cast<uint8_t>(t);
        m.density = density;
        modifiers.push_back(m);
        modifier_count = (uint8_t)modifiers.size();
    }

    void remove_modifier(int idx) {
        if (idx >= 0 && idx < (int)modifiers.size()) {
            modifiers.erase(modifiers.begin() + idx);
            modifier_count = (uint8_t)modifiers.size();
        }
    }
};

struct IntraConnection {
    uint32_t id = 0;
    uint32_t segment_a = 0;
    uint32_t segment_b = 0;
    uint8_t  is_intracellular = 1;  // 1 = внутриклеточная (сома↔аксон↔дендрит), 0 = EXTRA_ONLY (глия)
};

enum class SynapseType : uint8_t {
    CHEMICAL    = 0,
    ELECTRICAL  = 1,
    BRIDGE      = 2
};

struct SynapseSnapshot {
    uint32_t id = 0;
    uint32_t pre_id = 0;
    uint32_t post_id = 0;
    Vec3 pre_pos;
    Vec3 post_pos;
    SynapseType type = SynapseType::CHEMICAL;
    float weight = 1.0f;
    float delay = 1.0f;
    float pre_area = 0.1f;   // μm² — active zone ~0.05-0.2
    float post_area = 0.1f;  // μm² — PSD ~0.05-0.5
    std::vector<float> cleft_nt;   // NT в синаптической щели (динамически)

    // Пресинаптические ауторецепторы (модуляторы выброса)
    Modifier pre_autoreceptors[MAX_PRE_AUTORECEPTORS] = {};
    uint8_t pre_autoreceptor_count = 0;

    // Постсинаптические рецепторы
    Modifier post_receptors[MAX_POST_RECEPTORS] = {};
    uint8_t post_receptor_count = 0;

    float release_probability = 0.5f;
    float release_amount = 1.0f;
    float facilitation = 0.0f;
    float depression = 0.0f;
    float tau_clearance = 100.0f;
    uint8_t refractory = 0;
    // ── Vesicle dynamics (BION v7) ──────────────────────────────────
    float RRP = 10.0f;          // readily-releasable pool (везикулы)
    float RRP_max = 10.0f;      // максимальный RRP
    float RRP_recovery = 0.02f; // priming rate (ms⁻¹)
};

// ── Информация о популяции нейронов ──────────────────────────────────────────
struct PopulationInfo {
    std::string name;               // id атрибут <population> (напр. "PYR")
    std::string component;          // component атрибут (напр. "CELL_HH_PYR")
    uint32_t size = 0;              // Заявленный размер популяции
    uint32_t neuron_start = 0;      // Индекс первого NeuronInfo в глобальном массиве
    uint32_t neuron_count = 0;      // Количество нейронов в популяции
};

// ── Информация об инстансе (конкретном нейроне в популяции) ──────────────────
struct InstanceInfo {
    uint32_t instance_id = 0;       // id атрибут <instance> (внутри популяции)
    uint32_t neuron_idx = 0;        // Индекс в model.neurons
    Vec3     location = {0, 0, 0};  // <location> x,y,z — смещение клетки
};

// ── Гены (полный набор, соответствует Core GENE_COUNT=57) ───────────────────
static constexpr int GENE_COUNT_STUDIO = 57;  // matches Core GENE_COUNT
// Пластичность (0-19)
#define GENE_STUDIO_CREB        0
#define GENE_STUDIO_CFOS        1
#define GENE_STUDIO_ZIF268      2
#define GENE_STUDIO_ARC         3
#define GENE_STUDIO_BDNF        4
#define GENE_STUDIO_COFILIN     5
#define GENE_STUDIO_MMP9        6
#define GENE_STUDIO_TIMP        7
#define GENE_STUDIO_GLUR1       8
#define GENE_STUDIO_GLUR2       9
#define GENE_STUDIO_PSD95       10
#define GENE_STUDIO_NEUREXIN    11
#define GENE_STUDIO_NEUROLIGIN  12
#define GENE_STUDIO_DYNAMIN     13
#define GENE_STUDIO_CLATHRIN    14
#define GENE_STUDIO_INTEGRINB3  15
#define GENE_STUDIO_TRKB        16
#define GENE_STUDIO_MTOR        17
#define GENE_STUDIO_S6K1        18
#define GENE_STUDIO_4EBP        19
// Транскрипционные факторы (20-25)
#define GENE_STUDIO_LHX3       20
#define GENE_STUDIO_ISLET1     21
#define GENE_STUDIO_PAX2       22
#define GENE_STUDIO_BRN3A      23
#define GENE_STUDIO_MNX1       24
#define GENE_STUDIO_LMX1B      25
// Ионные каналы (26-35)
#define GENE_STUDIO_SCN1A      26
#define GENE_STUDIO_KCND2      27
#define GENE_STUDIO_KCNQ2      28
#define GENE_STUDIO_KCNQ3      29
#define GENE_STUDIO_CACNA1G    30
#define GENE_STUDIO_HCN1       31
#define GENE_STUDIO_HCN2       32
#define GENE_STUDIO_KCNJ2      33
#define GENE_STUDIO_KCNK2      34
#define GENE_STUDIO_KCNMA1     35
// Везикулярные/KNa (36-45)
#define GENE_STUDIO_SYN1       36
#define GENE_STUDIO_VAMP2      37
#define GENE_STUDIO_SNAP25     38
#define GENE_STUDIO_STX1A      39
#define GENE_STUDIO_SYT1       40
#define GENE_STUDIO_SYT7       41
#define GENE_STUDIO_UNC13A     42
#define GENE_STUDIO_RIMS1      43
#define GENE_STUDIO_CPLX1      44
#define GENE_STUDIO_KCNT1      45
// Изоформы #8 (46-56)
#define GENE_STUDIO_CACNA1H   46
#define GENE_STUDIO_KCND3     47
#define GENE_STUDIO_KCNC2     48
#define GENE_STUDIO_KCNC3     49
#define GENE_STUDIO_KCNB2     50
#define GENE_STUDIO_KCNA4     51
#define GENE_STUDIO_KCNA6     52
#define GENE_STUDIO_KCNJ12    53
#define GENE_STUDIO_KCNN4     54
#define GENE_STUDIO_TRPC3     55
#define GENE_STUDIO_TRPM7     56

inline const char* GeneName(int idx) {
    static const char* names[GENE_COUNT_STUDIO] = {
        "CREB", "c-Fos", "Zif268", "Arc", "BDNF",
        "Cofilin", "MMP-9", "TIMP", "GluR1", "GluR2",
        "PSD-95", "Neurexin", "Neuroligin", "Dynamin", "Clathrin",
        "IntegrinB3", "TrkB", "mTOR", "S6K1", "4E-BP",
        "LHX3", "ISLET1", "PAX2", "BRN3A", "MNX1", "LMX1B",
        "SCN1A", "KCND2", "KCNQ2", "KCNQ3", "CACNA1G",
        "HCN1", "HCN2", "KCNJ2", "KCNK2", "KCNMA1",
        "SYN1", "VAMP2", "SNAP25", "STX1A", "SYT1",
        "SYT7", "UNC13A", "RIMS1", "CPLX1", "KCNT1",
        "CACNA1H", "KCND3", "KCNC2", "KCNC3", "KCNB2",
        "KCNA4", "KCNA6", "KCNJ12", "KCNN4", "TRPC3", "TRPM7"
    };
    return (idx >= 0 && idx < GENE_COUNT_STUDIO) ? names[idx] : "???";
}

// ── Снимок ядра (для GUI) ──────────────────────────────────────────────────
struct NucleusSnapshot {
    uint32_t neuron_id = 0;
    bool enabled = true;
    uint8_t consolidation_mode = 3;  // 0=OFF,1=consol,2=reconsol,3=both
    uint32_t consolidation_interval = 0;  // 0=глобальный
    uint32_t last_consolidation_tick = 0;
    float gene_activity[GENE_COUNT_STUDIO] = {};
    float protein_level[GENE_COUNT_STUDIO] = {};
    float protein_synthesis_rate = 0.0f;
    float pcreb_level = 0.0f;
    float erk_level = 0.0f;
    float nfkb_level = 0.0f;
    float mtorc1_level = 0.0f;
    float amino_acid_level = 0.5f;
};

// ── Событие визуализации консолидации ──────────────────────────────────────
struct ConsolidationVisualEvent {
    enum Type { NEW_SYNAPSE, DELETE_SYNAPSE, DIAMETER_CHANGE };
    Type type;
    uint32_t pre_seg_id = 0;
    uint32_t post_seg_id = 0;
    uint32_t seg_id = 0;
    float param = 0.0f;
    double timestamp = 0.0;
};

// ── Информация о нейроне ────────────────────────────────────────────────────
struct NeuronInfo {
    uint32_t id = 0;
    uint32_t segment_start = 0;   // Индекс первого сегмента в глобальном массиве segments
    uint32_t segment_count = 0;
    uint32_t soma_index = 0;      // Индекс сомы внутри нейрона (относительно segment_start)
    float    threshold = -40.0f;  // Порог генерации спайка (мВ)
    std::string name;
    // Связь с популяцией (NeuroML population/instance)
    std::string population_name;   // К какой популяции принадлежит
    std::string component_id;      // Имя компонента-клетки (CELL_HH_PYR)
    uint32_t    instance_id = 0;   // Номер инстанса внутри популяции
    Vec3        instance_location; // Смещение из <location>
    uint8_t     cell_type = 0;     // 0=biological, 1=izhikevich, 2=IF, 3=abstract
};

// ── Канюли и электроды ─────────────────────────────────────────────────────
enum class ProbeType : uint8_t { CANNULE = 0, ELECTRODE = 1, ION_SELECTIVE = 2 };

// Размещение канюли: внутри клетки или снаружи
enum class CannulaPlacement : uint8_t { INTRACELLULAR = 0, EXTRACELLULAR = 1 };

// Тип вводимого вещества
enum class CannulaSubstance : uint8_t { ION = 0, LIGAND = 1 };

struct Probe {
    uint32_t id = 0;
    ProbeType type = ProbeType::ELECTRODE;
    uint32_t segment_id = 0;
    char label[32] = "Probe";

    // Запись
    bool record_vm = true;
    bool record_ions[ION_MAX] = {false, false, false, false, false, false, false, false};

    // Стимуляция (электрод)
    bool stim_enabled = false;
    float stim_amplitude_pA = 100.0f;   // пикоамперы
    float stim_duration_ms = 10.0f;     // мс
    float stim_delay_ms = 0.0f;         // мс

    // Инжекция/детекция веществ (канюля)
    bool inject_enabled = false;
    CannulaSubstance substance_type = CannulaSubstance::ION;
    int  inject_substance_idx = 0;      // ION: 0=Na,1=K,2=Ca,3=Cl | LIGAND: индекс нейромедиатора 0-13
    float inject_amount_mM = 1.0f;      // мМ/тик (или усл.ед./тик для лигандов)
    CannulaPlacement cannula_placement = CannulaPlacement::INTRACELLULAR;

    // Визуализация
    float color[3] = {1.0f, 0.5f, 0.2f};
};

// Кольцевой буфер записи для одного проба
struct ProbeRecording {
    static constexpr size_t kMaxSamples = 10000;
    float vm[kMaxSamples] = {};
    float ions[ION_MAX][kMaxSamples] = {};
    size_t head = 0;
    size_t count = 0;

    void push(float v, const float* ion_vals) {
        vm[head] = v;
        for (int i = 0; i < ION_COUNT; i++) ions[i][head] = ion_vals[i];
        head = (head + 1) % kMaxSamples;
        if (count < kMaxSamples) count++;
    }
    void clear() { head = 0; count = 0; }
};

struct NetworkModel {
    std::vector<SegmentSnapshot> segments;
    std::vector<SynapseSnapshot> synapses;
    std::vector<IntraConnection> connections;
    std::vector<NeuronInfo> neurons;            // Информация о нейронах
    std::vector<PopulationInfo> populations;     // Популяции нейронов
    std::vector<InstanceInfo> instances;         // Инстансы внутри популяций
    std::vector<Probe> probes;                  // Клампы и электроды
    uint32_t selected_id = 0;   // 0 = нет выделения
    uint32_t next_id = 1;

    VisualMode visual_mode = VisualMode::VIS_STRUCTURAL;
    bool show_vm_heatmap = false;
    bool show_ions[ION_MAX] = {false, false, false, false, false, false, false, false};
    bool show_nts[NT_COUNT] = {false};
    uint8_t heatmap_modifier_type = 0;  // для VIS_MODIFIER_DENSITY

    bool show_wireframe = false;
    bool show_grid = true;
    bool show_smooth_joints = false;
    bool show_debug_markers = false;   // отладка: gap-маркеры, сироты, стыки
    bool show_selection_halo = true;   // подсветка выделенного сегмента
    bool show_network        = true;   // показывать нейросеть в 3D-вьюпорте
    bool show_glial_connections = false; // показывать глиальные связи (coupling=0)

    HistologyMode histology_mode = HistologyMode::HISTO_ACTUAL;
    float activity_step_mv = 4.0f;   // шаг band-ов подсветки активности V_m
    ActivitySource activity_source = ActivitySource::Vm;  // источник сигнала активности

    // Режим из заголовка .bion
    uint8_t bion_mode = BION_MODE_BIOLOGICAL;
    bool has_arbitrary_formulas = false;  // true если заданы пользовательские формулы
    std::string bion_filename;

    // Флаг несохранённых изменений
    bool dirty = false;

    // Симуляция
    bool simulating = false;
    bool paused = false;
    uint32_t current_tick = 0;
    uint32_t max_ticks = 10000;
    float sim_speed = 1.0f;

    // Поиск сегмента/синапса по ID
    SegmentSnapshot* find_segment(uint32_t id) {
        for (auto& s : segments) if (s.id == id) return &s;
        return nullptr;
    }
    const SegmentSnapshot* find_segment(uint32_t id) const {
        for (const auto& s : segments) if (s.id == id) return &s;
        return nullptr;
    }
    SynapseSnapshot* find_synapse(uint32_t id) {
        for (auto& s : synapses) if (s.id == id) return &s;
        return nullptr;
    }
    const SynapseSnapshot* find_synapse(uint32_t id) const {
        for (const auto& s : synapses) if (s.id == id) return &s;
        return nullptr;
    }

    // Найти нейрон по population_name + instance_id
    int find_neuron_in_population(const std::string& pop, uint32_t inst_id) const {
        for (size_t i = 0; i < neurons.size(); ++i) {
            if (neurons[i].population_name == pop && neurons[i].instance_id == inst_id)
                return (int)i;
        }
        return -1;
    }

    // Найти нейрон, которому принадлежит сегмент
    const NeuronInfo* find_neuron_for_segment(uint32_t seg_id) const {
        for (auto& n : neurons)
            if (seg_id >= n.segment_start && seg_id < n.segment_start + n.segment_count)
                return &n;
        return nullptr;
    }

    // Создание элементов
    SegmentSnapshot* create_segment(Vec3 pos, SegmentType type = SegmentType::DENDRITE,
                                     Vec3 dir = {0, 1, 0}) {
        SegmentSnapshot s{};
        s.id = next_id++;
        s.position = pos;
        s.type = type;
        s.direction = dir;
        segments.push_back(s);
        return &segments.back();
    }

    SynapseSnapshot* create_synapse(uint32_t pre, uint32_t post, SynapseType type = SynapseType::CHEMICAL) {
        auto* pre_seg  = find_segment(pre);
        auto* post_seg = find_segment(post);
        if (!pre_seg || !post_seg) return nullptr;

        SynapseSnapshot s{};
        s.id = next_id++;
        s.pre_id = pre;
        s.post_id = post;
        s.pre_pos = pre_seg->position;
        s.post_pos = post_seg->position;
        s.type = type;
        synapses.push_back(s);
        return &synapses.back();
    }
};
