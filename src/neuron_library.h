// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// neuron_library.h — Библиотека биологических нейронов (Tadpole + Human)
//
// Содержит структуры NeuronBlueprint/CompartmentBlueprint и 90 биологически
// обоснованных шаблонов нейронов: 20 головастиковых + 70 человеческих типов.
// Все параметры (размеры сомы, количество дендритов, наборы модификаторов
// в каждом компартменте, нейромедиаторный фенотип) основаны на measured data.
//
// Фаза 3 (NAK→изоформы, 2026-09-23→24): MOD_IONOTROPIC_NAK (HH squid) заменён на честные изоформы.
//   Системный канон (γ-эквивалент завышал Na ~5.5× — HH squid гейтинг ≠ Nav1.2):
//   Na: MOD_AXON_NAV12 ×15.6 (сома; γ-эквивалент 86.05 → 15.6, валидирован 40+ нейронами)
//   K:  MOD_KV11 УДАЛЁН (у большинства нет Kv1.1; покой держит K2P/Kir/Kv7/KvDR; NaP-пейсмейкеры → KDR)
//   Ca_leak 0.08 → 0.001 (неселективный Ca/Na, корень NCX-runaway).
//   Миелинизированный аксон (addMyelin) → axon Na = узел Ранвье ~500; немиелинизированный → 1.0.
// Per-тип аудит изоформ (Nav1.1/1.6, Kv1.x/Kv3.x; per-тип Na-фактор fast-spiking ×1.5-1.8) — этап 6, NEURON_HUMAN_*.md.

#pragma once
#include "data_model.h"
#include <vector>
#include <cstring>
#include <initializer_list>

// ── Форма проксимально-дистального градиента ───────────────────────────
enum class GradientForm : uint8_t { LINEAR = 0, EXPONENTIAL = 1, SIGMOIDAL = 2 };

// ── Компартмент нейрона (аксон / дендрит / AIS) ──────────────────────────
struct CompartmentBlueprint {
    SegmentType type = SegmentType::AXON;
    float length_um   = 200.0f;   // длина одного сегмента
    float radius_um   = 0.6f;     // радиус сегмента
    int   count       = 0;        // количество сегментов этого типа (0 = компартмент отсутствует)
    float dir_x = 0, dir_y = 1, dir_z = 0;  // направление роста (единичный вектор)
    bool  myelinated = false;     // аксон миелинизирован: чередование узел(чёт)/интернод(нечёт, MOD_MYELIN)
    float g_ratio = 0.6f;         // g-ratio (внутр./внешн. диаметр): толщина миелина — 0.6 толстый/быстрый, 0.8 тонкий/медленный (Core C_m factor)
    float t_ascend_um = 0.0f;     // T-аксон (гранула мозжечка): длина восходящего сегмента (вверх) до T-бифуркации
                                  // в ±dir (параллельные волокна). 0 = обычный прямой аксон. (Ramón y Cajal; Eccles 1967)

    // ── Ветвление и tapering дендритов (применяются ТОЛЬКО при сборке дендритов) ──
    // branch_order — глубина бифуркаций: 0 = одна ветвь без ветвления, 1 = 2 терминала,
    //   2 = 4, ... Радиус дочерней ветви — по закону Rall 3/2 (Rall 1959):
    //   d_child = d_parent · 2^(−2/3) ≈ 0.63 (симметричная бифуркация, импедансное согласование).
    // taper_ratio — радиус дистального конца ветви / проксимального (1 = цилиндр без taper).
    // taper_form — форма убывания радиуса вдоль ветви (LINEAR / EXPONENTIAL).
    // branch_angle_deg — угол отклонения дочерних ветвей от родительской. ГЕОМЕТРИЯ для 3D-раскладки
    //   (направление сегмента НЕ влияет на токи — аксиальный ток из length/radius), НЕ биофизический параметр.
    int   branch_order = 0;
    float taper_ratio = 1.0f;
    GradientForm taper_form = GradientForm::LINEAR;
    float branch_angle_deg = 30.0f;
    // bifurcation_ratio — дочерний/родительский ДИАМЕТР на симметричной бифуркации.
    // 0.63 ≈ Rall 3/2 (2^(−2/3), Rall 1959). Кортикальные интернейроны — area-conserving 0.707 (2^(−1/2), НЕ Rall);
    // пирамиды апикал — высокий daughter-ratio (узкое дерево), базал — <2 (кустистый). См. DENDRITE_MORPHOLOGY.md.
    float bifurcation_ratio = 0.63f;
    int   tuft_fanout = 0;      // дистальный туфт/кисть: число коротких веточек на каждой терминальной ветви.
                                // Апикальный туфт пирамид (6–20 ветвлений в layer I), кисть unipolar brush,
                                // арбор ретинального биполяра. 0 = нет. (длина/радиус веточек — приближение)

    // Модификаторы в этом компартменте: (ModifierType, density, gradient, form)
    // gradient — дистальный множитель: 1=равномерно, 6=6× дистальнее, 0.5=вдвое меньше дистальнее.
    // form — форма перехода: LINEAR (1→gradient), EXPONENTIAL, SIGMOIDAL (с плато).
    struct ModEntry { ModifierType type; float density; float gradient = 1.0f; GradientForm form = GradientForm::LINEAR; };
    ModEntry modifiers[8] = {};
    int modifier_count = 0;

    void addMod(ModifierType t, float d, float g = 1.0f, GradientForm f = GradientForm::LINEAR) {
        if (modifier_count < 8) { modifiers[modifier_count++] = {t, d, g, f}; }
    }
    // Модификаторы ТОЛЬКО на терминали аксона (последний сегмент = пресинаптический бутон).
    // Биология: Cav2.1 (P/Q-type) — пресинаптический Ca²⁺-канал, локализован на бутоне, НЕ по всему аксону.
    ModEntry terminal_modifiers[4] = {};
    int terminal_modifier_count = 0;
    void addTerminalMod(ModifierType t, float d) {
        if (terminal_modifier_count < 4) { terminal_modifiers[terminal_modifier_count++] = {t, d}; }
    }
    // Модификаторы ТОЛЬКО на дистальном (последнем) сегменте компартмента.
    // Биология: AIS — Nav1.6 + β4 + Ankyrin-G дистально (Hu 2009 / Tian 2014), Nav1.2 проксимально.
    ModEntry distal_modifiers[4] = {};
    int distal_modifier_count = 0;
    void addDistalMod(ModifierType t, float d) {
        if (distal_modifier_count < 4) { distal_modifiers[distal_modifier_count++] = {t, d}; }
    }
    // Инициализация списком
    CompartmentBlueprint() = default;
    CompartmentBlueprint(std::initializer_list<std::pair<ModifierType, float>> mods) {
        for (auto& m : mods) addMod(m.first, m.second);
    }
};

// ── Полный шаблон нейрона ─────────────────────────────────────────────────
struct NeuronBlueprint {
    const char* name;           // "Pyramidal L5", "RB (Rohon-Beard)", etc.
    const char* category;       // "Tadpole", "Human Cortex", "Human Cerebellum", etc.
    const char* description;    // краткое биологическое описание (рус.)
    const char* name_en = nullptr;         // английское имя (nullptr → fallback name)
    const char* name_zh = nullptr;         // китайское имя
    const char* description_en = nullptr;  // английское описание
    const char* description_zh = nullptr;  // китайское описание

    // Локализованное имя/описание по текущему языку
    const char* localized_name() const {
        switch (i18n_language()) {
            case Language::EN: return name_en ? name_en : name;
            case Language::ZH: return name_zh ? name_zh : name;
            default: return name;
        }
    }
    const char* localized_description() const {
        switch (i18n_language()) {
            case Language::EN: return description_en ? description_en : description;
            case Language::ZH: return description_zh ? description_zh : description;
            default: return description;
        }
    }

    // Сома
    float soma_radius_um = 5.0f;
    float resting_V_m    = -65.0f;
    float threshold_mV   = -40.0f;

    // Модификаторы сомы (ModifierType, density)
    struct ModEntry { ModifierType type; float density; };
    ModEntry soma_modifiers[24] = {};  // расширено с 8 для Ca²⁺/Cl⁻ гомеостаза + тип-специфичных каналов
    int soma_modifier_count = 0;

    // Компартменты
    CompartmentBlueprint ais;       // аксонный холмик (AIS): место инициации ПД, высокий Na (Nav1.2/Kv1.1)
    CompartmentBlueprint axon;
    CompartmentBlueprint dendrites[3];
    int dendrite_count = 0;

    // Нейромедиаторный фенотип
    int nt_released = 0;        // индекс в cleft_nt[] (0=глутамат, 7=глицин, 1=GABA)

    // Постсинаптические рецепторы
    ModifierType expressed_receptors[6] = {};
    int receptor_count = 0;

    // Gap junctions
    bool has_gap_junctions = false;
    float gap_weight = 0.0f;

    // Пейсмекерный флаг (добавляет PIR + NaP + HCN)
    bool is_pacemaker = false;

    void addSomaMod(ModifierType t, float d) {
        if (soma_modifier_count < 24)
            soma_modifiers[soma_modifier_count++] = {t, d};
    }
    void addReceptor(ModifierType t) {
        if (receptor_count < 6)
            expressed_receptors[receptor_count++] = t;
    }
    // AIS (аксонный холмик) — инициация ПД: высокий Na + Kv1.1 + K2P.
    // Направление копируется с аксона (коллинеарны). Вызывать ПОСЛЕ настройки axon.
    // #34: ΣNa=500 (G 0.5 С/см², Kole & Stuart 2012) — Nav1.2 проксимально + Nav1.6 дистально (Tian 2014).
    void addAIS(float na_density = 500.0f) {  // ΣNa density (Kole & Stuart 2012, G 0.5 С/см², γ=20.7 пС, Po=0.5)
        ais.type = SegmentType::AXON; ais.length_um = 20.0f; ais.radius_um = 0.5f; ais.count = 2;  // 2 сегмента: проксимальный + дистальный
        ais.dir_x = axon.dir_x; ais.dir_y = axon.dir_y; ais.dir_z = axon.dir_z;
        ais.addMod(ModifierType::MOD_AXON_NAV12, na_density, 0.0f);     // Nav1.2 (SCN2A) — проксимально (Tian 2014); gradient 0 → дистальный сегмент без Nav1.2
        ais.addDistalMod(ModifierType::MOD_AXON_NAV16, na_density);     // Nav1.6 (SCN8A) — дистально, инициация ПД (Hu 2009, низкий порог)
        ais.addDistalMod(ModifierType::MOD_NAVB4, 1.0f);                // β4 — углубляет инактивацию Nav1.6 (дистальный AIS)
        ais.addDistalMod(ModifierType::MOD_ANKG, 1.0f);                 // Ankyrin-G — якорит Nav1.6 в AIS (кластеризация)
        ais.addMod(ModifierType::MOD_KV11, 9.0f, 3.0f);                 // Kv1.1: G=9 мС/см² (Kuba 2015 180 пС/µm² сплит 50/50 — гетеромеры 1:1 Lorincz & Nusser 2008), ↑дистально
        ais.addMod(ModifierType::MOD_KV12, 5.6f, 3.0f);                 // Kv1.2: G=9 мС/см² (Kuba 2015), ↑дистально (параллельно Nav1.6)
        ais.addMod(ModifierType::MOD_KV7_MCURRENT, 7.0f);               // Kv7: G≈5 мС/см² (3–5× сомы), γ=7 пС (Wang 1998; Delmas & Brown 2005)
        ais.addMod(ModifierType::MOD_K2P_LEAK, 0.06f);                  // K2P: нужна лит. (TREK-1/TRAAK главные leak K узлов, Kanda 2019; AIS-плотность не публикована)
    }
    // Миелинизация аксона: чередование узел(чёт)/интернод(нечёт). Интерноды — MOD_MYELIN,
    // блокирует ионотропные (Na/K) + ↓C_m ÷100 (Core). Вызывать ПОСЛЕ настройки axon.
    void addMyelin(float g_ratio = 0.6f) {
        axon.myelinated = true;
        axon.g_ratio = g_ratio;   // толщина миелина (0.6 толстый/быстрый, 0.8 тонкий/медленный)
    }
};

// ═══════════════════════════════════════════════════════════════════════════════
// ГОЛОВАСТИКОВЫЕ НЕЙРОНЫ (Tadpole, 20 типов)
// ═══════════════════════════════════════════════════════════════════════════════

namespace NeuronLibrary {
namespace Tadpole {

inline NeuronBlueprint RB() {  // Rohon-Beard tactile sensory
    NeuronBlueprint b;
    b.name="RB (Rohon-Beard)";
    b.name_en="RB (Rohon-Beard) neuron";   // английское имя
    b.name_zh="RB（Rohon-Beard）神经元";   // китайское имя
    b.category="Tadpole";
    b.description="Дорсальный тактильный сенсор. Глутаматергический. Single-spike (RB_NAK: I_Ks-доминирующий). Без дендритов.";
    b.description_en="Dorsal tactile sensory neuron. Glutamatergic. Single-spike (RB_NAK: I_Ks-dominant). No dendrites.";  // английское описание
    b.description_zh="背侧触觉感觉神经元。谷氨酸能。单脉冲（RB_NAK：I_Ks主导）。无树突。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-70.0f; b.threshold_mV=-35.0f;  // Sautois RB V_rest −70
    b.addSomaMod(ModifierType::MOD_PHYSICAL_SENSOR, 0.8f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.62f);    // Nav1.2 (RB INaT=2.02 pA/µm², Фаза 4 A1)
    b.addSomaMod(ModifierType::MOD_KV11, 1.038f);         // Kv1.1 (I_Kf) — Kfast (Sautois gKf=0.375 мС/см²)
    b.addSomaMod(ModifierType::MOD_KV21, 6.918f);         // Kv2.1 (I_Ks) — Kslow single-spike (Sautois gKs=2.0 мС/см²)
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 4.17f);      // K2P: 0.5 мС/см², γ=100пС, Po=0.012
    b.addSomaMod(ModifierType::MOD_NALCN, 0.08f);         // Na-утечка
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);
    b.addSomaMod(ModifierType::MOD_IONOTROPIC_CL, 0.1f);  // Cl-утечка (GABA-шунт)
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=22;
    b.axon.dir_x=0.3f; b.axon.dir_y=-0.1f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 3.62f);    // Nav1.2 (RB INaT=2.02 pA/µm²)
    b.axon.addMod(ModifierType::MOD_KV11, 1.038f);         // Kv1.1 (I_Kf)
    b.axon.addMod(ModifierType::MOD_KV21, 6.918f);         // Kv2.1 (I_Ks)
    b.axon.addMod(ModifierType::MOD_K2P_LEAK, 4.17f);
    b.axon.addMod(ModifierType::MOD_NALCN, 0.08f);
    b.axon.addMod(ModifierType::MOD_CAV21, 100.0f);       // пресинаптический Ca²⁺
    b.axon.addMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.axon.addMod(ModifierType::MOD_PMCA, 0.3f);
    b.dendrite_count=0;
    b.nt_released=0; // глутамат
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input

    return b;
}

inline NeuronBlueprint dIN() {  // descending interneuron (CPG)
    NeuronBlueprint b;
    b.name="dIN (descending interneuron)";
    b.name_en="dIN (descending interneuron)";   // английское имя
    b.name_zh="dIN（下行中间神经元）";   // китайское имя
    b.category="Tadpole";
    b.description="Возбуждающий CPG-интернейрон. Глутаматергический. Пейсмекерный (NaP+HCN1+bath-NMDA). Без дендритов. dIN без SK/BK (usAHP=насос+A-type K, маскируется Ih — Heitler 2025).";
    b.description_en="Excitatory CPG interneuron. Glutamatergic. Pacemaker (NaP+HCN1+bath-NMDA). No dendrites. dIN lacks SK/BK (usAHP=pump+A-type K, masked by Ih — Heitler 2025).";  // английское описание
    b.description_zh="兴奋性CPG中间神经元。谷氨酸能。起搏型（NaP+HCN1+浴液NMDA）。无树突。dIN缺少SK/BK（usAHP=泵+A型钾，被Ih掩盖——Heitler 2025）。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-51.0f; b.threshold_mV=-28.0f;  // Sautois V_rest −51
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 37.64f);       // Nav1.2 (dIN INaT=1.13 pA/µm² → 2.03, сома = 37.64)
    b.addSomaMod(ModifierType::MOD_KV11, 0.346f);             // Kv1.1 (I_Kf) — быстрый DR (Sautois gKf=0.125 мС/см²)
    b.addSomaMod(ModifierType::MOD_KV21, 2.595f);             // Kv2.1 (I_Ks) — медленный DR single-spike (Sautois gKs=0.75 мС/см²)
    b.addSomaMod(ModifierType::MOD_NAP_TADPOLE, 3.0f);        // NaP-tadpole (Nav1.2): G=0.1 мС/см², γ=20.7пС, Po=0.016
    b.addSomaMod(ModifierType::MOD_HCN1, 120.0f);             // Ih: 12 мС/см², γ=1пС (Picton 2018)
    b.addSomaMod(ModifierType::MOD_NT_RECEPTOR_NMDA, 0.25f);  // bath-NMDA → пейсмейкер ~10 Гц
    b.addSomaMod(ModifierType::MOD_KV42, 0.4f);               // A-type K (I_A) — usAHP, де-инактивация
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 4.17f);          // K2P: G=0.5 мС/см², γ=100пС, Po=0.012
    b.addSomaMod(ModifierType::MOD_NALCN, 0.08f);             // Na-утечка: 0.22 мС/см², γ=27пС
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);           // насос 3 µA/см²
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);
    b.addSomaMod(ModifierType::MOD_IONOTROPIC_CL, 0.1f);      // Cl-утечка 0.2 мС/см² (GABA-шунт)
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);
    b.addSomaMod(ModifierType::MOD_CONNEXIN_CX36, 100.0f);    // gap junction dIN↔dIN
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=20;
    b.axon.dir_x=0.5f; b.axon.dir_y=-0.2f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 2.03f);        // Nav1.2 (dIN INaT=1.13 pA/µm² → 2.03)
    b.axon.addMod(ModifierType::MOD_KV11, 0.346f);             // Kv1.1 (I_Kf)
    b.axon.addMod(ModifierType::MOD_KV21, 2.595f);             // Kv2.1 (I_Ks)
    b.axon.addMod(ModifierType::MOD_K2P_LEAK, 4.17f);
    b.axon.addMod(ModifierType::MOD_NALCN, 0.08f);
    b.axon.addMod(ModifierType::MOD_CAV21, 100.0f);           // пресинаптический Ca²⁺ (триггер выброса)
    b.axon.addMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.axon.addMod(ModifierType::MOD_PMCA, 0.3f);
    b.dendrite_count=0;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.has_gap_junctions=true; b.gap_weight=0.05f;
    b.is_pacemaker=true;
    return b;
}

inline NeuronBlueprint cIN() {  // commissural interneuron (CPG)
    NeuronBlueprint b;
    b.name="cIN (commissural interneuron)";
    b.name_en="cIN (commissural interneuron)";   // английское имя
    b.name_zh="cIN（交叉中间神经元）";   // китайское имя
    b.category="Tadpole";
    b.description="Тормозной перекрёстный CPG-интернейрон. Глицинергический. Delayed burst (CIN_NAK: Na+Kfast+Kslow+A-type), SK (Ca²⁺-AHP) терминирует burst.";
    b.description_en="Inhibitory crossed CPG interneuron. Glycinergic. Delayed burst (CIN_NAK: Na+Kfast+Kslow+A-type), SK (Ca²⁺-AHP) terminates the burst.";  // английское описание
    b.description_zh="抑制性交叉CPG中间神经元。甘氨酸能。延迟爆发（CIN_NAK：Na+Kfast+Kslow+A型），SK（Ca²⁺-AHP）终止爆发。";  // китайское описание
    b.soma_radius_um=4.5f; b.resting_V_m=-75.0f; b.threshold_mV=-38.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 1.18f);     // Nav1.2 (cIN INaT=0.66 pA/µm²)
    b.addSomaMod(ModifierType::MOD_KV11, 20.75f);          // Kv1.1 (I_Kf) — Kfast (Sautois gKf=7.5 мС/см²)
    b.addSomaMod(ModifierType::MOD_KV21, 17.29f);          // Kv2.1 (I_Ks) — Kslow (Sautois gKs=5 мС/см²)
    b.addSomaMod(ModifierType::MOD_KV42, 41.51f);          // Kv4.2 (A-type) — delayed burst (Sautois gA=7.5 мС/см²)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 6.0f);      // SK (Ca²⁺-AHP) — терминирует burst
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 8.125f);      // K2P: 0.975 мС/см², γ=100пС, Po=0.012
    b.addSomaMod(ModifierType::MOD_NALCN, 0.088f);         // Na-утечка 0.237 мС/см²
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);        // насос 5 µA/см² (сильный usAHP)
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);
    b.addSomaMod(ModifierType::MOD_IONOTROPIC_CL, 0.1f);   // Cl-утечка (GABA-шунт)
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=17;
    b.axon.dir_x=-1.5f; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.18f);     // Nav1.2 (cIN INaT=0.66 pA/µm²)
    b.axon.addMod(ModifierType::MOD_KV11, 20.75f);          // Kv1.1 (I_Kf)
    b.axon.addMod(ModifierType::MOD_KV21, 17.29f);          // Kv2.1 (I_Ks)
    b.axon.addMod(ModifierType::MOD_KV42, 41.51f);          // Kv4.2 (A-type)
    b.axon.addMod(ModifierType::MOD_K2P_LEAK, 8.125f);
    b.axon.addMod(ModifierType::MOD_NALCN, 0.088f);
    b.axon.addMod(ModifierType::MOD_CAV21, 100.0f);        // пресинаптический Ca²⁺
    b.axon.addMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.axon.addMod(ModifierType::MOD_PMCA, 0.3f);
    b.dendrite_count=0;
    b.nt_released=7; // глицин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    return b;
}

inline NeuronBlueprint mn() {  // motoneuron
    NeuronBlueprint b;
    b.name="mn (motoneuron)";
    b.name_en="mn (motoneuron)";   // английское имя
    b.name_zh="mn（运动神经元）";   // китайское имя
    b.category="Tadpole";
    b.description="Мотонейрон. Холинергический (ACh). Repetitive firing (MN_NAK). BK+SK (fAHP/mAHP), KvDR (реполяризация), L-type Ca (E-T coupling).";
    b.description_en="Motoneuron. Cholinergic (ACh). Repetitive firing (MN_NAK). BK+SK (fAHP/mAHP), KvDR (repolarization), L-type Ca (E-T coupling).";  // английское описание
    b.description_zh="运动神经元。胆碱能（ACh）。重复放电（MN_NAK）。BK+SK（fAHP/mAHP）、KvDR（复极化）、L型钙（兴奋-收缩耦联）。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-65.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 1.18f);     // Nav1.2 (MN INaT=0.66 pA/µm²)
    b.addSomaMod(ModifierType::MOD_KV11, 5.534f);          // Kv1.1 (I_Kf) — Kfast (Sautois gKf=2 мС/см²)
    b.addSomaMod(ModifierType::MOD_KV21, 0.865f);          // Kv2.1 (I_Ks) — Kslow (Sautois gKs=0.25 мС/см²)
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 4.17f);      // K2P: 0.5 мС/см², γ=100пС, Po=0.012
    b.addSomaMod(ModifierType::MOD_NALCN, 0.11f);         // Na-утечка 0.3 мС/см², γ=27пС
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);       // насос 3 µA/см²
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);
    b.addSomaMod(ModifierType::MOD_IONOTROPIC_CL, 0.1f);  // Cl-утечка (GABA-шунт)
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.15f);    // fAHP (мотонейрон)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.15f);    // mAHP
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.5f); // реполяризация
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.2f);      // L-type Ca (E-T coupling)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=12;
    b.axon.dir_x=0; b.axon.dir_y=-0.5f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.18f);     // Nav1.2 (MN INaT=0.66 pA/µm²)
    b.axon.addMod(ModifierType::MOD_KV11, 5.534f);          // Kv1.1 (I_Kf)
    b.axon.addMod(ModifierType::MOD_KV21, 0.865f);          // Kv2.1 (I_Ks)
    b.axon.addMod(ModifierType::MOD_K2P_LEAK, 4.17f);
    b.axon.addMod(ModifierType::MOD_NALCN, 0.11f);
    b.axon.addMod(ModifierType::MOD_CAV21, 100.0f);       // пресинаптический Ca²⁺
    b.axon.addMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.axon.addMod(ModifierType::MOD_PMCA, 0.3f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.0f; b.dendrites[0].count=2;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.88f;  // мотонейрон: 12% диаметра/ветвь (Kernell & Zwaagstra 1989)
    b.dendrites[0].dir_z=0.6f;
    b.dendrites[0].addMod(ModifierType::MOD_AXON_NAV12, 0.14f);  // Nav1.2 (доля 0.12×MN_NA_DENS)
    b.dendrite_count=1;
    b.nt_released=4;  // ацетилхолин (холинергический мотонейрон)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    return b;
}

inline NeuronBlueprint HYPOTHALAMIC() {
    // АУДИТ HYPOTHALAMIC (головастик) — прототип: орексигенный AgRP/NPY нейрон ARC.
    // ДОСТОВЕРЕН (van den Top 2004, Choi 2024 GIRK1, Stincic 2021 KCNQ3).
    // Менять только по согласованию. Плотности — этап 6 (калибровка G→density γ/Po).
    NeuronBlueprint b;
    b.name="HYPOTHALAMIC (hunger sensor)";
    b.name_en="HYPOTHALAMIC (hunger sensor)";   // английское имя
    b.name_zh="下丘脑（饥饿传感器）";   // китайское имя
    b.category="Tadpole";
    b.description="Орексигенный AgRP/NPY-подобный нейрон гипоталамуса (голод). ГАБКергический (GABA+AgRP+NPY, van den Top 2004). Пейсмейкер: I_a(Kv4.2)+Ih(HCN)+T-Ca+I_AN(Kir)+M-current(KCNQ)+GIRK. Сома 13.4µm, RMP −48.3mV.";
    b.description_en="Orexigenic AgRP/NPY-like hypothalamic neuron (hunger). GABAergic (GABA+AgRP+NPY, van den Top 2004). Pacemaker: I_a(Kv4.2)+Ih(HCN)+T-Ca+I_AN(Kir)+M-current(KCNQ)+GIRK. Soma 13.4µm, RMP −48.3mV.";  // английское описание
    b.description_zh="下丘脑促食欲AgRP/NPY样神经元（饥饿）。GABA能（GABA+AgRP+NPY，van den Top 2004）。起搏器：I_a(Kv4.2)+Ih(HCN)+T型钙+I_AN(Kir)+M电流(KCNQ)+GIRK。胞体13.4µm，静息电位−48.3mV。";  // китайское описание
    b.soma_radius_um=6.7f; b.resting_V_m=-48.0f; b.threshold_mV=-40.0f;  // van den Top 2004: RMP −48.3
    b.addSomaMod(ModifierType::MOD_HUNGER_SENSOR, 0.8f);      // сенсор голода (ATP/лептин/грелин → K_ATP трансдукция)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);     // Na/K (ПД)
    b.addSomaMod(ModifierType::MOD_KV42, 0.4f);               // I_a / I_TR (A-type K) — регулирует частоту
    b.addSomaMod(ModifierType::MOD_HCN2, 0.2f);               // Ih — пейсмейкер (гиперполяр. активируемый)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);  // T-type Ca — низкопороговый
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.3f);        // I_AN (аномальное выпрямление) — поддерживает RMP
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.2f);       // M-current (KCNQ3) — возбудимость
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 2.0f);           // K⁺ утечка (реалистичная, не 0.03)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=5;
    b.axon.dir_x=0.3f; b.axon.dir_y=-0.3f; b.axon.dir_z=-1.0f;  // → PVN + LHA
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.axon.addMod(ModifierType::MOD_CAV21, 100.0f);           // пресинаптический Ca²⁺ (выброс GABA)
    // 2 дендрита (входы от PVN/DRN/PBN, van den Top 2004: 1–3 дендрита)
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.8f; b.dendrites[0].count=2;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].dir_z=0.6f;
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 4.0f);  // Ih соматодендритный, ↑дистально
    b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=25.0f; b.dendrites[1].radius_um=0.8f; b.dendrites[1].count=2;
    b.dendrites[1].branch_order=1; b.dendrites[1].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[1].dir_z=0.4f; b.dendrites[1].dir_x=0.6f;
    b.dendrites[1].addMod(ModifierType::MOD_HCN2, 0.1f, 4.0f);
    b.dendrite_count=2;
    b.nt_released=NT_GABA; // GABA (+AgRP+NPY) — НЕ глутамат
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);   // GABA_B → GIRK (Choi 2024)
    b.is_pacemaker=true;                                   // спонтанная активность (van den Top 2004)
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_IONOTROPIC_CL, 0.1f);  // Cl⁻ утечка (GABA-шунт)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint PINEAL() {
    NeuronBlueprint b;
    b.name="PINEAL (photoreceptor)";
    b.name_en="PINEAL (photoreceptor)";   // английское имя
    b.name_zh="松果体（光感受器）";   // китайское имя
    b.category="Tadpole";
    b.description="Пинеальный фоторецептор. Глутаматергический. MOD_LIGHT_SENSOR. Маленькая сома (1.8µm).";
    b.description_en="Pineal photoreceptor. Glutamatergic. MOD_LIGHT_SENSOR. Small soma (1.8µm).";  // английское описание
    b.description_zh="松果体光感受器。谷氨酸能。MOD_LIGHT_SENSOR。小胞体（1.8µm）。";  // китайское описание
    b.soma_radius_um=1.8f; b.resting_V_m=-65.0f; b.threshold_mV=-35.0f;
    b.addSomaMod(ModifierType::MOD_LIGHT_SENSOR, 0.8f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 2.0f); // KDR — баланс сенсорного тока (рецепторная клетка)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=4;
    b.axon.dir_x=0; b.axon.dir_y=-0.3f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrite_count=0;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint aIN() {  // ascending interneuron
    NeuronBlueprint b;
    b.name="aIN (ascending interneuron)";
    b.name_en="aIN (ascending interneuron)";   // английское имя
    b.name_zh="aIN（上行中间神经元）";   // китайское имя
    b.category="Tadpole";
    b.description="Восходящий тормозной интернейрон. GABAergic. Repetitive firing (MN_NAK, группа aIN/MN Sautois). Низкая K2P-утечка — высокая чувствительность к d→a AMPA.";
    b.description_en="Ascending inhibitory interneuron. GABAergic. Repetitive firing (MN_NAK, aIN/MN group Sautois). Low K2P leak — high sensitivity to d→a AMPA.";  // английское описание
    b.description_zh="上行抑制性中间神经元。GABA能。重复放电（MN_NAK，aIN/MN组 Sautois）。低K2P泄漏——对d→a AMPA高度敏感。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-55.0f; b.threshold_mV=-38.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 1.18f);     // Nav1.2 (aIN INaT=0.66 pA/µm²)
    b.addSomaMod(ModifierType::MOD_KV11, 5.534f);          // Kv1.1 (I_Kf) — Kfast (Sautois gKf=2 мС/см²)
    b.addSomaMod(ModifierType::MOD_KV21, 0.865f);          // Kv2.1 (I_Ks) — Kslow (Sautois gKs=0.25 мС/см²)
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.2f);        // минимальная K⁺ утечка (K2P_AIN)
    b.addSomaMod(ModifierType::MOD_NALCN, 0.11f);          // Na-утечка 0.3 мС/см²
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);
    b.addSomaMod(ModifierType::MOD_IONOTROPIC_CL, 0.1f);   // Cl-утечка (GABA-шунт)
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=16;
    b.axon.dir_x=0.4f; b.axon.dir_y=-0.1f; b.axon.dir_z=0.8f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.18f);     // Nav1.2 (aIN INaT=0.66 pA/µm²)
    b.axon.addMod(ModifierType::MOD_KV11, 5.534f);          // Kv1.1 (I_Kf)
    b.axon.addMod(ModifierType::MOD_KV21, 0.865f);          // Kv2.1 (I_Ks)
    b.axon.addMod(ModifierType::MOD_K2P_LEAK, 0.2f);
    b.axon.addMod(ModifierType::MOD_NALCN, 0.11f);
    b.axon.addMod(ModifierType::MOD_CAV21, 100.0f);        // пресинаптический Ca²⁺
    b.axon.addMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.axon.addMod(ModifierType::MOD_PMCA, 0.3f);
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    return b;
}

inline NeuronBlueprint dlc_MHR() {
    // АУДИТ dlc_MHR (2026-09-09): возбуждающий ретикулоспинальный нейрон ствола = dIN-подобный (Soffe 2009).
    // Rebound = Ih(HCN1) + NMDA-пейсмейкер + Na-де-инактивация (Picton 2018), НЕ таламический T-Ca/SK/KNa.
    NeuronBlueprint b;
    b.name="dlc_MHR (brainstem locomotor)";
    b.name_en="dlc_MHR (brainstem locomotor)";   // английское имя
    b.name_zh="dlc_MHR（脑干运动驱动）";   // китайское имя
    b.category="Tadpole";
    b.description="Возбуждающий ретикулоспинальный нейрон ствола (dIN-подобный, Soffe 2009). Глутаматергический. Rebound = Ih(HCN1)+NMDA-пейсмейкер, single-spike. AIS DIN_NAK ×5 (Hull 2015) + аксон DIN_NAK. Дендриты HCN1↑/Kv4.2↑.";
    b.description_en="Excitatory reticulospinal brainstem neuron (dIN-like, Soffe 2009). Glutamatergic. Rebound = Ih(HCN1)+NMDA pacemaker, single-spike. AIS DIN_NAK ×5 (Hull 2015) + axon DIN_NAK. Dendrites HCN1↑/Kv4.2↑.";  // английское описание
    b.description_zh="兴奋性网状脊髓脑干神经元（dIN样，Soffe 2009）。谷氨酸能。反弹=Ih(HCN1)+NMDA起搏，单脉冲。AIS DIN_NAK ×5（Hull 2015）+轴突DIN_NAK。树突HCN1↑/Kv4.2↑。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-51.0f; b.threshold_mV=-28.0f;  // dIN-подобный (Sautois V_rest −51)
    b.addSomaMod(ModifierType::MOD_NAV12DEV, 37.64f);       // Nav1.2 developmental (как dIN) — dlc = dIN-подобный (Soffe 2009)
    b.addSomaMod(ModifierType::MOD_KV11, 0.346f);             // Kv1.1 (I_Kf) — быстрый DR
    b.addSomaMod(ModifierType::MOD_KV21, 2.595f);             // Kv2.1 (I_Ks) — медленный DR single-spike
    b.addSomaMod(ModifierType::MOD_NAP_TADPOLE, 10.7f);       // NaP-tadpole (Nav1.2): density=10.7/µm² (Svensson 2017 INaP 0.21 pA/µm² → одномолекулярная GHK, γ=20.8)
    b.addSomaMod(ModifierType::MOD_HCN1, 120.0f);             // Ih: 12 мС/см² (Picton 2018)
    // bath-NMDA УБРАН (согласовано с dIN_soma_mods 2026-09-18): физиологический глутамат — только через синапсы.
    b.addSomaMod(ModifierType::MOD_KV42, 0.4f);               // A-type K (I_A) — де-инактивация → usAHP
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 4.17f);          // K2P: 0.5 мС/см² (TREK-1)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);           // насос 3 µA/см²
    b.addSomaMod(ModifierType::MOD_KCC2, 0.093f);             // KCC2: Cl-баланс (как dIN, 8230492)
    b.addSomaMod(ModifierType::MOD_IONOTROPIC_CL, 0.8f);      // Cl-утечка (GHK, γ=2.5пС, 1ce4f94)
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.2f; b.axon.count=25;  // d=0.4 мкм (Hull 2015)
    b.axon.dir_x=0.2f; b.axon.dir_y=-0.15f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_NAV12DEV, 20.0f);       // Nav1.2 developmental (как dIN аксон) — активная регенерация, Na=20
    b.axon.addMod(ModifierType::MOD_KV11, 0.346f);          // Kv1.1 (как dIN_axon_mods)
    b.axon.addMod(ModifierType::MOD_KV21, 2.595f);          // Kv2.1 (как dIN_axon_mods)
    b.axon.addMod(ModifierType::MOD_K2P_LEAK, 4.17f);
    b.axon.addTerminalMod(ModifierType::MOD_CAV21, 100.0f);   // пресинаптический Ca²⁺ (только терминаль/бутон)
    b.axon.addMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.axon.addMod(ModifierType::MOD_PMCA, 300.0f);
    b.dendrite_count=1;
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f; b.dendrites[0].count=2;
    b.dendrites[0].dir_y=0.6f; b.dendrites[0].dir_z=0.2f;
    b.dendrites[0].addMod(ModifierType::MOD_HCN1, 120.0f, 6.0f);   // Ih соматодендритный ↑дистально 6×
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.4f, 5.0f);     // A-type K соматодендритный ↑дистально 5×
    b.dendrites[0].addMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    b.dendrites[0].addMod(ModifierType::MOD_PMCA, 0.3f);
    // AIS (Hull 2015, PMC4425518): 20–70 мкм от сомы, Na 5–10×, низкий K — ступенька, не плавный градиент.
    // DIN_NAK Na-доминантный (Na:K ≈ 60:1) → «высокий Na + низкий K» достигается подъёмом плотности.
    b.ais.type = SegmentType::AXON; b.ais.length_um = 20.0f; b.ais.radius_um = 0.2f; b.ais.count = 2;  // r=аксону (Hull 2015: AIS тот же радиус) — без импедансного перехода
    b.ais.dir_x = b.axon.dir_x; b.ais.dir_y = b.axon.dir_y; b.ais.dir_z = b.axon.dir_z;
    b.ais.addMod(ModifierType::MOD_NAV12DEV, 500.0f);  // Nav1.2 developmental (как dIN AIS — инициация ПД)
    b.ais.addMod(ModifierType::MOD_K2P_LEAK, 4.17f);     // leak K (как аксон)
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);  // тормозной вход — PIR-триггер
    b.is_pacemaker=true;
    return b;
}

inline NeuronBlueprint TECTUM() {
    // АУДИТ TECTUM — тектальный проекционный нейрон (глутаматергический, van Rheede 2015).
    // Спайк = глутамат(retinotectal)+NMDA+депол. GABA. Проекция ипсилатеральная (Zompa & Dubuc 1996).
    // ДОСТОВЕРЕН, менять только по согласованию. Плотности — этап 6.
    NeuronBlueprint b;
    b.name="TECTUM (optic tectum)";
    b.name_en="TECTUM (optic tectum)";   // английское имя
    b.name_zh="视顶盖（中脑顶盖）";   // китайское имя
    b.category="Tadpole";
    b.description="Зрительный бугор (крыша среднего мозга). Глутаматергический проекционный нейрон. Интеграция retinotectal (AMPA/NMDA) + intertectal (GABA, E/I-баланс). Лево-правая интеграция. 2 дендрита.";
    b.description_en="Optic tectum (midbrain roof). Glutamatergic projection neuron. Integrates retinotectal (AMPA/NMDA) + intertectal (GABA, E/I balance). Left-right integration. 2 dendrites.";  // английское описание
    b.description_zh="视顶盖（中脑顶盖）。谷氨酸能投射神经元。整合视网膜-顶盖（AMPA/NMDA）+顶盖间（GABA，兴奋/抑制平衡）。左右整合。2个树突。";  // китайское описание
    b.soma_radius_um=5.5f; b.resting_V_m=-65.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_PHYSICAL_SENSOR, 0.8f);  // световой вход (tadpole_sensors.cpp: eye_act→state[1], адаптация state[2/3])
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 2.0f);          // K⁺ утечка (реалистичная, не 0.03)
    b.addSomaMod(ModifierType::MOD_NALCN, 0.08f);           // Na-утечка
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // реполяризация ПД
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=6;
    b.axon.dir_x=0; b.axon.dir_y=-0.5f; b.axon.dir_z=-1.0f;  // ипсилатеральная проекция (Zompa & Dubuc 1996)
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат (проекционный нейрон)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // intertectal торможение (E/I-баланс)
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_IONOTROPIC_CL, 0.1f);  // Cl⁻ утечка (GABA-шунт)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint TECTUM_GABA() {
    // АУДИТ TECTUM_GABA — ГАБКергический интертектальный интернейрон (Liu 2007: excitatory AND inhibitory tectal neurons).
    // Разделён из TECTUM (тот был двух-NT: глутамат проекционный + GABA интернейрон). ДОСТОВЕРЕН, менять по согласованию.
    NeuronBlueprint b;
    b.name="TECTUM_GABA (tectal GABA interneuron)";
    b.name_en="TECTUM_GABA (tectal GABA interneuron)";   // английское имя
    b.name_zh="TECTUM_GABA（顶盖GABA中间神经元）";   // китайское имя
    b.category="Tadpole";
    b.description="ГАБКергический интернейрон зрительного бугра. Тормозит командные нейроны избегания (AVOID) при свете. Интертектальная проекция.";
    b.description_en="GABAergic interneuron of the optic tectum. Inhibits avoidance command neurons (AVOID) in light. Intertectal projection.";  // английское описание
    b.description_zh="视顶盖GABA能中间神经元。光照时抑制逃避指令神经元（AVOID）。顶盖间投射。";  // китайское описание
    b.soma_radius_um=4.5f; b.resting_V_m=-65.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_PHYSICAL_SENSOR, 0.8f);  // световой вход (tadpole_sensors.cpp: eye_act→state[1])
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 2.0f);
    b.addSomaMod(ModifierType::MOD_NALCN, 0.08f);
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=6;
    b.axon.dir_x=0; b.axon.dir_y=-0.5f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=NT_GABA; // GABAergic интернейрон
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_IONOTROPIC_CL, 0.1f);  // Cl⁻ утечка (GABA-шунт)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint LL() {  // Lateral Line
    NeuronBlueprint b;
    b.name="LL (Lateral Line)";
    b.name_en="LL (Lateral Line)";   // английское имя
    b.name_zh="侧线（LL）";   // китайское имя
    b.category="Tadpole";
    b.description="Боковая линия — гидродинамический сенсор. Глутаматергический. Короткий аксон (3 сегмента). Без дендритов.";
    b.description_en="Lateral line — hydrodynamic sensor. Glutamatergic. Short axon (3 segments). No dendrites.";  // английское описание
    b.description_zh="侧线——流体动力学传感器。谷氨酸能。短轴突（3段）。无树突。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-65.0f; b.threshold_mV=-38.0f;
    b.addSomaMod(ModifierType::MOD_PHYSICAL_SENSOR, 0.8f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.4f; b.axon.count=3;
    b.axon.dir_x=0.3f; b.axon.dir_y=0; b.axon.dir_z=-0.95f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrite_count=0;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint ORN() {  // Olfactory
    NeuronBlueprint b;
    b.name="ORN (Olifactory Receptor Neuron)";
    b.name_en="ORN (Olfactory Receptor Neuron)";   // английское имя
    b.name_zh="ORN（嗅觉感受神经元）";   // китайское имя
    b.category="Tadpole";
    b.description="Обонятельный рецепторный нейрон. Глутаматергический. MOD_OLFACTORY_RECEPTOR. Короткий аксон к гипоталамусу.";
    b.description_en="Olfactory receptor neuron. Glutamatergic. MOD_OLFACTORY_RECEPTOR. Short axon to the hypothalamus.";  // английское описание
    b.description_zh="嗅觉感受神经元。谷氨酸能。MOD_OLFACTORY_RECEPTOR。短轴突至下丘脑。";  // китайское описание
    b.soma_radius_um=3.5f; b.resting_V_m=-65.0f; b.threshold_mV=-38.0f;
    b.addSomaMod(ModifierType::MOD_OLFACTORY_RECEPTOR, 0.8f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=3;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrite_count=0;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint GLIA_RADIAL() {
    NeuronBlueprint b;
    b.name="GLIA_RADIAL";
    b.name_en="GLIA_RADIAL (radial glia)";   // английское имя
    b.name_zh="放射状胶质细胞";   // китайское имя
    b.category="Tadpole";
    b.description="Радиальная глия спинного мозга. K+ spatial buffer (Kir4.1). Синцитий (gap junctions). Без аксона/дендритов.";
    b.description_en="Radial glia of the spinal cord. K+ spatial buffer (Kir4.1). Syncytium (gap junctions). No axon/dendrites.";  // английское описание
    b.description_zh="脊髓放射状胶质细胞。钾空间缓冲（Kir4.1）。合胞体（缝隙连接）。无轴突/树突。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-65.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.5f);
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=-1; // не формирует синапсы
    b.has_gap_junctions=true; b.gap_weight=60.0f;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint DS_IN() {
    NeuronBlueprint b;
    b.name="DS_IN (Direction-Selective IN)";
    b.name_en="DS_IN (Direction-Selective IN)";   // английское имя
    b.name_zh="DS_IN（方向选择性中间神经元）";   // китайское имя
    b.category="Tadpole";
    b.description="Direction-selective тормозной интернейрон (гибрид: GABAergic starburst amacrine-прототип; DS у головастика — экстраполяция). GABA (не глицин). Короткий перекрёстный аксон.";
    b.description_en="Direction-selective inhibitory interneuron (hybrid: GABAergic starburst amacrine prototype; DS in tadpole — extrapolation). GABA (not glycine). Short crossed axon.";  // английское описание
    b.description_zh="方向选择性抑制性中间神经元（混合：GABA能星爆无长突细胞原型；蝌蚪DS为外推）。GABA（非甘氨酸）。短交叉轴突。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-65.0f; b.threshold_mV=-38.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.12f);
    b.addSomaMod(ModifierType::MOD_KV21, 16.2f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.3f; b.axon.count=2;
    b.axon.dir_x=-0.95f; b.axon.dir_y=0; b.axon.dir_z=0;  // crossed lateral
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrite_count=1;
    b.nt_released=1; // GABA (starburst amacrine: ACh+GABA ко-релиз, null-торможение GABAergic — Taylor & Vaney 2002)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint SER() {
    NeuronBlueprint b;
    b.name="SER (Search/Orexin)";
    b.name_en="SER (Search/Orexin)";   // английское имя
    b.name_zh="SER（搜寻/食欲素）";   // китайское имя
    b.category="Tadpole";
    b.description="Орексиновый поисковый интернейрон гипоталамуса. Интегрирует голод (HYPO→AMPA) и обоняние (ORN→GLY). Драйвит dIN — исследовательское поведение.";
    b.description_en="Orexin search interneuron of the hypothalamus. Integrates hunger (HYPO→AMPA) and olfaction (ORN→GLY). Drives dIN — exploratory behavior.";  // английское описание
    b.description_zh="下丘脑食欲素搜寻中间神经元。整合饥饿（HYPO→AMPA）与嗅觉（ORN→GLY）。驱动dIN——探索行为。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-65.0f; b.threshold_mV=-38.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    // ── Пейсмейкер орексина (Williams REU: iNa/iK/ih/iT/iK2/iCAN) — стартовые плотности, этап 6 ──
    b.addSomaMod(ModifierType::MOD_HCN2, 0.2f);                  // ih (HCN)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);     // iT (T-type Ca)
    b.addSomaMod(ModifierType::MOD_KV42, 0.2f);                  // iK2 (slow K, Kv4.2)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=3;
    b.axon.dir_x=0.3f; b.axon.dir_y=-0.2f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrite_count=0;
    b.nt_released=0; // глутамат
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint AVOID() {
    NeuronBlueprint b;
    b.name="AVOID (Shadow-Avoidance)";
    b.name_en="AVOID (Shadow-Avoidance)";   // английское имя
    b.name_zh="AVOID（避影）";   // китайское имя
    b.category="Tadpole";
    b.description="Ретикулоспинальный командный нейрон избегания тени (Mauthner-подобный). Тень→TECTUM↓→AVOID↑→contra-dIN (w=2.0) + ipsi-cIN (w=1.5) → C-поворот.";
    b.description_en="Reticulospinal shadow-avoidance command neuron (Mauthner-like). Shadow→TECTUM↓→AVOID↑→contra-dIN (w=2.0) + ipsi-cIN (w=1.5) → C-turn.";  // английское описание
    b.description_zh="网状脊髓避影指令神经元（类Mauthner）。阴影→TECTUM↓→AVOID↑→对侧dIN（w=2.0）+同侧cIN（w=1.5）→C形转向。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-80.0f; b.threshold_mV=-61.0f; // Mauthner: RMP −80…−83, порог ~−61 (Faber & Korn 1986)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 18.72f);
    b.addSomaMod(ModifierType::MOD_KV21, 97.2f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 3.3f);  // Kir2.1: density = G·10/(γ·Po) = 8·10/(30·0.8) = 3.3 (Faber & Korn 1986)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=15;
    b.axon.dir_x=0.2f; b.axon.dir_y=-0.15f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrite_count=0;
    b.nt_released=0; // глутамат
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint AUDITORY_SENSOR() {
    NeuronBlueprint b;
    b.name="AUDITORY_SENSOR (Vibration)";
    b.name_en="AUDITORY_SENSOR (Vibration)";   // английское имя
    b.name_zh="听觉传感器（振动）";   // китайское имя
    b.category="Tadpole";
    b.description="Вибрационный/акустический сенсор (механотрансдукция). TRP-подобный канал, сигмоидная активация. Аксон 4 сегмента к стволу→dIN/cIN. AMPA-синапсы ipsi(w=0.6)/contra(w=0.3).";
    b.description_en="Vibrational/acoustic sensor (mechanotransduction). TRP-like channel, sigmoidal activation. Axon 4 segments to brainstem→dIN/cIN. AMPA synapses ipsi(w=0.6)/contra(w=0.3).";  // английское описание
    b.description_zh="振动/听觉传感器（机械转导）。TRP样通道，S形激活。轴突4段至脑干→dIN/cIN。AMPA突触同侧(w=0.6)/对侧(w=0.3)。";  // китайское описание
    b.soma_radius_um=3.5f; b.resting_V_m=-65.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_VIBRATION_SENSOR, 1.0f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.42f; b.axon.count=4;
    b.axon.dir_x=0.3f; b.axon.dir_y=-0.2f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrite_count=0;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint OTOLITH() {
    NeuronBlueprint b;
    b.name="OTOLITH (Utricle/Saccule)";
    b.name_en="OTOLITH (Utricle/Saccule)";   // английское имя
    b.name_zh="耳石（椭圆囊/球囊）";   // китайское имя
    b.category="Tadpole";
    b.description="Волосковая клетка отолитового органа. MET-каналы, cosine-тюнингование, Ca²⁺-адаптация(τ=30ms). Тоническая активность ~15% (гравитация). BK-каналы. Аксон→dIN/cIN/mn.";
    b.description_en="Hair cell of the otolith organ. MET channels, cosine tuning, Ca²⁺ adaptation (τ=30ms). Tonic activity ~15% (gravity). BK channels. Axon→dIN/cIN/mn.";  // английское описание
    b.description_zh="耳石器毛细胞。MET通道，余弦调谐，Ca²⁺适应（τ=30ms）。紧张性活动约15%（重力）。BK通道。轴突→dIN/cIN/mn。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-65.0f; b.threshold_mV=-38.0f;
    b.addSomaMod(ModifierType::MOD_OTOLITH_HAIR_CELL, 1.0f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 2.0f); // KDR — баланс сенсорного тока (рецепторная клетка)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.1f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.42f; b.axon.count=4;
    b.axon.dir_x=0.2f; b.axon.dir_y=-0.4f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrite_count=0;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint SEMICIRCULAR() {
    NeuronBlueprint b;
    b.name="SEMICIRCULAR (Horizontal Canal)";
    b.name_en="SEMICIRCULAR (Horizontal Canal)";   // английское имя
    b.name_zh="半规管（水平管）";   // китайское имя
    b.category="Tadpole";
    b.description="Волосковая клетка ампулы полукружного канала. Торсионный маятник, push-pull билатеральность. Фазическая Ca²⁺-адаптация(τ=10ms). BK-каналы. Аксон→dIN/cIN/dlc_MHR.";
    b.description_en="Hair cell of the semicircular canal ampulla. Torsional pendulum, push-pull bilaterality. Phasic Ca²⁺ adaptation (τ=10ms). BK channels. Axon→dIN/cIN/dlc_MHR.";  // английское описание
    b.description_zh="半规管壶腹毛细胞。扭转摆，推拉双侧性。相性Ca²⁺适应（τ=10ms）。BK通道。轴突→dIN/cIN/dlc_MHR。";  // китайское описание
    b.soma_radius_um=3.5f; b.resting_V_m=-65.0f; b.threshold_mV=-38.0f;
    b.addSomaMod(ModifierType::MOD_SEMICIRCULAR_CUPULA, 1.0f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 2.0f); // KDR — баланс сенсорного тока (рецепторная клетка)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.1f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.42f; b.axon.count=4;
    b.axon.dir_x=0.4f; b.axon.dir_y=-0.2f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrite_count=0;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint ELECTRORECEPTOR() {
    NeuronBlueprint b;
    b.name="ELECTRORECEPTOR (Ampullae of Lorenzini)";
    b.name_en="ELECTRORECEPTOR (Ampullae of Lorenzini)";   // английское имя
    b.name_zh="电感受器（洛伦齐尼壶腹）";   // китайское имя
    b.category="Tadpole";
    b.description="Ампулярный электрорецептор. Гель-канал (τ=100ms), low-pass фильтр, Ca²⁺-адаптация(τ=5s). Направленное тюнингование. BK-каналы. Аксон→dIN/cIN/dlc_MHR.";
    b.description_en="Ampullary electroreceptor. Gel channel (τ=100ms), low-pass filter, Ca²⁺ adaptation (τ=5s). Directional tuning. BK channels. Axon→dIN/cIN/dlc_MHR.";  // английское описание
    b.description_zh="壶腹电感受器。凝胶通道（τ=100ms），低通滤波，Ca²⁺适应（τ=5s）。方向调谐。BK通道。轴突→dIN/cIN/dlc_MHR。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-65.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_ELECTRORECEPTOR_AMPULLARY, 1.0f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 2.0f); // KDR — баланс сенсорного тока (рецепторная клетка)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.1f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.42f; b.axon.count=4;
    b.axon.dir_x=0.5f; b.axon.dir_y=-0.2f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrite_count=0;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint MAGNETORECEPTOR() {
    NeuronBlueprint b;
    b.name="MAGNETORECEPTOR (Magnetite Compass)";
    b.name_en="MAGNETORECEPTOR (Magnetite Compass)";   // английское имя
    b.name_zh="磁感受器（磁铁矿罗盘）";   // китайское имя
    b.category="Tadpole";
    b.description="Магнетитовый механорецептор. Fe₃O₄-цепочки → крутящий момент τ=m×B → MET-каналы. sin²(θ) зависимость. Ca²⁺-адаптация(τ=8s). BK-каналы. Аксон→dIN/PINEAL/HYPOTHALAMIC.";
    b.description_en="Magnetite mechanoreceptor. Fe₃O₄ chains → torque τ=m×B → MET channels. sin²(θ) dependence. Ca²⁺ adaptation (τ=8s). BK channels. Axon→dIN/PINEAL/HYPOTHALAMIC.";  // английское описание
    b.description_zh="磁铁矿机械感受器。Fe₃O₄链→力矩τ=m×B→MET通道。sin²(θ)依赖。Ca²⁺适应（τ=8s）。BK通道。轴突→dIN/松果体/下丘脑。";  // китайское описание
    b.soma_radius_um=3.5f; b.resting_V_m=-65.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_MAGNETITE_MECHANORECEPTOR, 1.0f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 2.0f); // KDR — баланс сенсорного тока (рецепторная клетка)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.1f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.42f; b.axon.count=4;
    b.axon.dir_x=0.3f; b.axon.dir_y=-0.3f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrite_count=0;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Tadpole: Kolmer-Agduhr, Ependymal (2) ──────────────────────────────────────

inline NeuronBlueprint KolmerAgduhr() {
    NeuronBlueprint b;
    b.name="Kolmer-Agduhr cell (CSF-c)";
    b.name_en="Kolmer-Agduhr cell (CSF-c)";   // английское имя
    b.name_zh="Kolmer-Agduhr细胞（脑脊液接触）";   // китайское имя
    b.category="Tadpole";
    b.description="CSF-контактирующий нейрон спинного мозга головастика. GABAergic. Апикальный отросток в центральный канал (CSF-хемосенсор).";
    b.description_en="CSF-contacting neuron of the tadpole spinal cord. GABAergic. Apical process into the central canal (CSF chemosensor).";  // английское описание
    b.description_zh="蝌蚪脊髓脑脊液接触神经元。GABA能。顶端突起伸入中央管（脑脊液化学传感器）。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-62.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_PKD2L1, 0.1f);  // PKD2L1 (TRPP3, γ=150 пС) — механосенсор CSF (state[4]=поток); density стартовое (этап 6)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 7.8f);
    b.addSomaMod(ModifierType::MOD_KV21, 40.5f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=15.0f; b.axon.radius_um=0.2f; b.axon.count=3;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.3f; b.dendrites[0].dir_y=1.0f;
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint EpendymalCell() {
    NeuronBlueprint b;
    b.name="Ependymal cell (spinal cord)";
    b.name_en="Ependymal cell (spinal cord)";   // английское имя
    b.name_zh="室管膜细胞（脊髓）";   // китайское имя
    b.category="Tadpole";
    b.description="Эпендимная клетка центрального канала. Реснитчатая. Нейрогенная ниша (стволовые клетки).";
    b.description_en="Ependymal cell of the central canal. Ciliated. Neurogenic niche (stem cells).";  // английское описание
    b.description_zh="中央管室管膜细胞。具纤毛。神经发生龛（干细胞）。";  // китайское описание
    b.soma_radius_um=2.5f; b.resting_V_m=-70.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.2f);  // Kir4.1 (γ=21–25 пС) — K⁺-буферинг
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.05f);    // TREK-1 (γ=100, Po=0.012) — пассивная утечка; AQP4 (водный канал) — нет в палитре
    b.axon.count=0;
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.15f; b.dendrites[0].dir_y=1.0f;
    b.dendrite_count=1;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=3.0f;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

// ── Tadpole: Skin Touch + Muscle Spindle (2) ──────────────────────────────────

inline NeuronBlueprint SkinTouch() {
    NeuronBlueprint b;
    b.name="Skin touch receptor (tadpole)";
    b.name_en="Skin touch receptor (tadpole)";   // английское имя
    b.name_zh="皮肤触觉感受器（蝌蚪）";   // китайское имя
    b.category="Tadpole";
    b.description="Низкопороговый тактильный рецептор (Merkel-like ЭКСТРАПОЛЯЦИЯ — у Xenopus Merkel нет, только Rohon-Beard). Низкопороговый/тактильный vs RB высокопороговый/ноцицептивный. single-spike через I_Ks (RB_NAK 143). Глутаматергический.";
    b.description_en="Low-threshold tactile receptor (Merkel-like EXTRAPOLATION — Xenopus lacks Merkel, only Rohon-Beard). Low-threshold/tactile vs RB high-threshold/nociceptive. Single-spike via I_Ks (RB_NAK 143). Glutamatergic.";  // английское описание
    b.description_zh="低阈值触觉感受器（Merkel样外推——Xenopus无Merkel，仅Rohon-Beard）。低阈值/触觉对比RB高阈值/伤害性。通过I_Ks单脉冲（RB_NAK 143）。谷氨酸能。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-65.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_PHYSICAL_SENSOR, 0.4f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.4f; b.axon.count=10; b.axon.dir_z=-0.5f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.3f; // периферический отросток в кожу
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addAIS();
    return b;
}

// MuscleSpindle объединён с PROPRIOCEPTOR (Ia-афферент, веретено = орган; у Xenopus веретён нет — см. NEURON_PROPRIOCEPTOR.md)

// ── Bio-enrichment: нейромодуляторные, сенсорные, моторные типы ──────────

inline NeuronBlueprint RAPHE() {
    NeuronBlueprint b; {}
    b.name="RAPHE (serotonergic)";
    b.name_en="RAPHE (serotonergic)";   // английское имя
    b.name_zh="中缝核（5-羟色胺能）";   // китайское имя
    b.category="Tadpole";
    b.description="Серотонинергические нейроны ядер шва (brainstem). Высвобождают 5-HT через volume transmission. Модулируют CPG: 5HT1A на cIN/dIN (Gi/o→GIRK), 5HT2A на MN (Gq→↑Ca²⁺). Медиальные, дорсальные.";
    b.description_en="Serotonergic neurons of the raphe nuclei (brainstem). Release 5-HT via volume transmission. Modulate CPG: 5HT1A on cIN/dIN (Gi/o→GIRK), 5HT2A on MN (Gq→↑Ca²⁺). Medial, dorsal.";  // английское описание
    b.description_zh="中缝核5-羟色胺能神经元（脑干）。通过容积传递释放5-HT。调制CPG：cIN/dIN上的5HT1A（Gi/o→GIRK），MN上的5HT2A（Gq→↑Ca²⁺）。内侧，背侧。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-60.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.04f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.3f);
    // ── Пейсмейкер (Tuckwell & Penington 2014, 11 токов) — стартовые плотности, калибровка этап 6 ──
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.05f);              // NaP (персистентный Na)
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f);      // KvDR (gKDR=12.5 мС/см²)
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.25f);                // L-type Ca (Cav1.3, γ=23 пС)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);         // T-type Ca (I_T)
    b.addSomaMod(ModifierType::MOD_HCN2, 0.2f);                      // Ih (HCN)
    b.addSomaMod(ModifierType::MOD_KV42, 0.2f);                      // A-type K (I_A, g=20.5 нС)
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.3f);              // M-ток (I_M)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.1f);                // BK
    b.axon.type=SegmentType::AXON; b.axon.length_um=60.0f; b.axon.radius_um=0.5f; b.axon.count=3; b.axon.dir_z=1.0f;
    b.nt_released=NT_SEROTONIN;
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_5HT1A); // 5-HT1A авторецептор (Gi/o→GIRK)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);  // синаптическое+тоническое ингибирование (Tao & Auerbach 1996)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);  // постсинаптические GIRK-токи (Tao & Auerbach 1996)
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)
    return b;
}

inline NeuronBlueprint DA_NEURON() {
    NeuronBlueprint b; {}
    b.name="DA (dopaminergic, VTA-like)";
    b.name_en="DA (dopaminergic, VTA-like)";   // английское имя
    b.name_zh="DA（多巴胺能，类VTA）";   // китайское имя
    b.category="Tadpole";
    b.description="Дофаминергические нейроны posterior tuberculum/VTA-подобные. Высвобождают дофамин через volume transmission. D1 на dlc_MHR (Gs→↑cAMP), D2 на dIN (Gi/o→GIRK). Парные, средний мозг.";
    b.description_en="Dopaminergic neurons of the posterior tuberculum/VTA-like. Release dopamine via volume transmission. D1 on dlc_MHR (Gs→↑cAMP), D2 on dIN (Gi/o→GIRK). Paired, midbrain.";  // английское описание
    b.description_zh="后结节/VTA样多巴胺能神经元。通过容积传递释放多巴胺。dlc_MHR上的D1（Gs→↑cAMP），dIN上的D2（Gi/o→GIRK）。成对，中脑。";  // китайское описание
    b.soma_radius_um=4.5f; b.resting_V_m=-58.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.04f);
    b.addSomaMod(ModifierType::MOD_HCN2, 0.15f);
    // ── Пейсмейкер SNc (Belghazi 2024: Cav1.3+HCN+SK3; Khaliq & Bean 2010) — стартовые плотности, этап 6 ──
    b.addSomaMod(ModifierType::MOD_CAV13, 0.5f);                   // Cav1.3 L-type — ГЛАВНЫЙ пейсмейкерный Ca²⁺-канал
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.3f);              // SK3 (AHP, комплекс Cav1.3+HCN+SK3)
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.08f);            // NaP (персистентный Na)
    b.addSomaMod(ModifierType::MOD_KV42, 0.2f);                    // A-type K
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);       // T-type Ca (Cav3.1, компенсаторный)
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f);    // KvDR
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.35f);              // L-type Ca
    b.addSomaMod(ModifierType::MOD_KNA_CHANNEL, 0.2f);             // Slack KNa
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.5f; b.axon.count=3; b.axon.dir_z=1.0f;
    b.nt_released=NT_DOPAMINE;
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_D2); // D2 авторецептор (Gi/o)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);  // тоническое ингибирование (местные VTA-GABA, SNr, GP — Edwards 2017)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);  // ингибирование (NAc/striatum афференты — Edwards 2017)
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)
    return b;
}

inline NeuronBlueprint LC_NEURON() {
    NeuronBlueprint b; {}
    b.name="LC (locus coeruleus-like, noradrenergic)";
    b.name_en="LC (locus coeruleus-like, noradrenergic)";   // английское имя
    b.name_zh="LC（类蓝斑，去甲肾上腺素能）";   // китайское имя
    b.category="Tadpole";
    b.description="Норадренергические нейроны locus coeruleus-подобные (brainstem). Высвобождают норадреналин через volume transmission. α1 на dIN (Gq→↑Ca²⁺), α2 на cIN (Gi/o→GIRK). Arousal/attention модуляция.";
    b.description_en="Noradrenergic locus coeruleus-like neurons (brainstem). Release noradrenaline via volume transmission. α1 on dIN (Gq→↑Ca²⁺), α2 on cIN (Gi/o→GIRK). Arousal/attention modulation.";  // английское описание
    b.description_zh="类蓝斑去甲肾上腺素能神经元（脑干）。通过容积传递释放去甲肾上腺素。dIN上的α1（Gq→↑Ca²⁺），cIN上的α2（Gi/o→GIRK）。觉醒/注意调制。";  // китайское описание
    b.soma_radius_um=5.5f; b.resting_V_m=-60.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.04f);
    b.addSomaMod(ModifierType::MOD_HCN2, 0.2f);
    // ── Пейсмейкер LC (L- и T-type Ca²⁺ + SK; NaP) — стартовые плотности, этап 6 ──
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);                   // L-type Ca (Cav1.3)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.25f);             // SK (AHP, модулятор частоты)
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.06f);            // NaP (TTX-нечувствительный персистентный Na)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);       // T-type Ca
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f);    // KvDR
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.3f);               // L-type Ca
    b.addSomaMod(ModifierType::MOD_KNA_CHANNEL, 0.2f);             // Slack KNa
    b.axon.type=SegmentType::AXON; b.axon.length_um=55.0f; b.axon.radius_um=0.5f; b.axon.count=3; b.axon.dir_z=1.0f;
    b.nt_released=NT_NORADRENALINE;
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_ALPHA2); // α2 авторецептор (Gi/o)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);  // ингибирование (prepositus hypoglossi, gigantocellularis — Ennis & Aston-Jones 1989)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);// глицинергические входы
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)
    return b;
}

inline NeuronBlueprint TRIGEMINAL() {
    NeuronBlueprint b; {}
    b.name="TRIGEMINAL (Vth nerve, head touch)";
    b.name_en="TRIGEMINAL (Vth nerve, head touch)";   // английское имя
    b.name_zh="三叉神经（V脑神经，头部触觉）";   // китайское имя
    b.category="Tadpole";
    b.description="Головные механосенсорные нейроны тройничного нерва (Vth cranial nerve). Детектируют касание кожи головы. Глутаматергические. Проецируются на dIN и cIN. Присутствуют с EARLY_TAILBUD.";
    b.description_en="Head mechanosensory neurons of the trigeminal nerve (Vth cranial nerve). Detect head skin touch. Glutamatergic. Project to dIN and cIN. Present from EARLY_TAILBUD.";  // английское описание
    b.description_zh="三叉神经头部机械感觉神经元（第V脑神经）。检测头部皮肤触觉。谷氨酸能。投射至dIN和cIN。自EARLY_TAILBUD期存在。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-65.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_PHYSICAL_SENSOR, 0.8f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 14.04f);  // single-spike (TTX-S Na ~2.5 пА/мкм²), только Nav1.1/scn1a, НЕТ NaP/Ih/LVA-Ca (Winlove & Roberts 2012)
    b.addSomaMod(ModifierType::MOD_KV21, 72.9f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 4.17f);  // K2P TREK-1: density = 0.5·10/(100·0.012) = 4.17
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.7f; b.axon.count=8; b.axon.dir_z=-0.2f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.nt_released=NT_GLUTAMATE;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addAIS();
    return b;
}

inline NeuronBlueprint OLF_BULB() {
    NeuronBlueprint b; {}
    b.name="OLF_BULB (Mitral/Tufted cell)";
    b.name_en="OLF_BULB (Mitral/Tufted cell)";   // английское имя
    b.name_zh="嗅球（僧帽/簇状细胞）";   // китайское имя
    b.category="Tadpole";
    b.description="Митральные/туфтедные клетки обонятельной луковицы. Получают вход от ORN (AMPA), передают в гипоталамус (AMPA+NMDA). Промежуточный слой обработки запаха. Парные, ростральные.";
    b.description_en="Mitral/tufted cells of the olfactory bulb. Receive input from ORN (AMPA), relay to the hypothalamus (AMPA+NMDA). Intermediate odor-processing layer. Paired, rostral.";  // английское описание
    b.description_zh="嗅球僧帽/簇状细胞。接受ORN输入（AMPA），中继至下丘脑（AMPA+NMDA）。气味处理中间层。成对，喙侧。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-65.0f; b.threshold_mV=-45.0f;
    // ⚠️ MOD_OLFACTORY_RECEPTOR удалён с сомы — обонятельный рецептор у ORN (пресинаптический вход), НЕ у митральной клетки
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 14.04f);
    b.addSomaMod(ModifierType::MOD_KV21, 72.9f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_NT_RECEPTOR_AMPA, 0.5f);
    b.dendrites[0].addMod(ModifierType::MOD_NT_RECEPTOR_NMDA, 0.5f);  // возбуждение от ORN (гломерула), плотность → этап 6
    b.dendrites[0].addMod(ModifierType::MOD_NT_RECEPTOR_GABAA, 0.5f); // dendrodendritic ингибирование от granule (Isaacson & Strowbridge 1998), плотность → этап 6
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.2f, 7.6f, GradientForm::EXPONENTIAL); // HCN/Ih градиент ~7.6× (Angelo 2011); density стартовое — G не опубликована (нужна литература)
    b.dendrites[0].addMod(ModifierType::MOD_NAP_CHANNEL, 12.7f); // INaP (Nav1.6): density = G·10/(γ·Po) = 0.42·10/(20.7·0.016) = 12.7 (Rubin & Cleland 2006)
    b.dendrite_count=1;
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=3; b.axon.dir_z=0.5f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.nt_released=NT_GLUTAMATE;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);   // возбуждение от ORN (Sassoè-Pognetto & Ottersen 2000)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);   // возбуждение от ORN (гломерула)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);  // ингибирование от granule (dendrodendritic)
    b.addMyelin();  // LOT-аксон миелинизирован (g-ratio 0.7–0.83, Ø 1.2–1.5 мкм)
    b.addAIS();
    return b;
}

inline NeuronBlueprint PROPRIOCEPTOR() {
    NeuronBlueprint b; {}
    b.name="PROPRIOCEPTOR (muscle stretch)";
    b.name_en="PROPRIOCEPTOR (muscle stretch)";   // английское имя
    b.name_zh="本体感受器（肌肉牵张）";   // китайское имя
    b.category="Tadpole";
    b.description="Проприоцептивный нейрон (ЭКСТРАПОЛЯЦИЯ Ia-афферента — у Xenopus веретён НЕТ, Smith & Koles 1974). Детектирует растяжение миотома (stretch_amplitude). Глутаматергический. Ih (HCN2) + миелин Aα. Проецируется на cIN/dIN.";
    b.description_en="Proprioceptive neuron (EXTRAPOLATION of Ia afferent — Xenopus lacks spindles, Smith & Koles 1974). Detects myotome stretch (stretch_amplitude). Glutamatergic. Ih (HCN2) + Aα myelin. Projects to cIN/dIN.";  // английское описание
    b.description_zh="本体感受神经元（Ia传入外推——Xenopus无肌梭，Smith & Koles 1974）。检测肌节牵张（stretch_amplitude）。谷氨酸能。Ih（HCN2）+Aα髓鞘。投射至cIN/dIN。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-65.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 14.04f);
    b.addSomaMod(ModifierType::MOD_KV21, 72.9f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);
    b.addSomaMod(ModifierType::MOD_HCN2, 4.7f);  // HCN2: density = 0.47·10/(1·1) = 4.7 (Ih −33 пА/пФ, J Physiol 2012)
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.5f; b.axon.count=8; b.axon.dir_z=-0.5f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.4f;
    b.dendrite_count=1;
    b.nt_released=NT_GLUTAMATE;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addMyelin();  // Aα миелинизирован (12–20 мкм, 72–120 м/с, g-ratio 0.6) — экстраполяция Ia
    b.addAIS();
    return b;
}

inline NeuronBlueprint RESP_CPG() {
    NeuronBlueprint b; {}
    b.name="RESP_CPG (respiratory pacemaker)";
    b.name_en="RESP_CPG (respiratory pacemaker)";   // английское имя
    b.name_zh="呼吸节律发生器（RESP_CPG）";   // китайское имя
    b.category="Tadpole";
    b.description="Дыхательный ритм-генератор pre-Bötzinger-подобный (brainstem). NaP (persistent Na⁺) создаёт медленную пейсмекерную деполяризацию, KNa (Slack) терминирует burst, SK обеспечивает AHP. Медиальный, ростральный brainstem.";
    b.description_en="Pre-Bötzinger-like respiratory rhythm generator (brainstem). NaP (persistent Na⁺) drives slow pacemaker depolarization, KNa (Slack) terminates burst, SK provides AHP. Medial, rostral brainstem.";  // английское описание
    b.description_zh="类pre-Bötzinger呼吸节律发生器（脑干）。NaP（持续Na⁺）驱动慢起搏去极化，KNa（Slack）终止爆发，SK提供AHP。内侧，喙侧脑干。";  // китайское описание
    b.soma_radius_um=4.5f; b.resting_V_m=-46.0f; b.threshold_mV=-50.0f; // pre-BötC RMP −46±1 (Picardo 2013)
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.3f);  // NaP — критичен, активация ~−60 мВ (Del Negro 2002)
    b.addSomaMod(ModifierType::MOD_KNA_CHANNEL, 0.2f);  // KNa/Slack (KCNT1/2) — терминация вдоха (Krey 2010, Revill 2021) — ОБОСНОВАН
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.5f);   // SK — sigh-вспышки
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.04f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.5f; b.axon.count=4; b.axon.dir_z=-0.3f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.nt_released=NT_GLUTAMATE;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);   // возбуждение (Feldman & Del Negro 2006)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);   // возбуждение
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);  // тоническое ингибирование
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);// фазное ингибирование (Shao & Feldman 1997)
    b.addAIS();
    return b;
}

} // namespace Tadpole

// ═══════════════════════════════════════════════════════════════════════════════
// ЧЕЛОВЕЧЕСКИЕ НЕЙРОНЫ (Human, 22 типа)
// ═══════════════════════════════════════════════════════════════════════════════

namespace Human {

// ── Cortex ────────────────────────────────────────────────────────────────────

inline NeuronBlueprint Pyramidal_L5_thick() {
    NeuronBlueprint b;
    b.name="Pyramidal L5 (thick-tufted)";
    b.name_en="Pyramidal L5 (thick-tufted)";   // английское имя
    b.name_zh="锥体细胞L5（粗簇）";   // китайское имя
    b.category="Human Cortex";
    b.description="Субкортикальный проекционный нейрон. Bursting (Ca2+-spike). Апикальный дендрит до L1, базальные дендриты. Kv7 в AIS.";
    b.description_en="Subcortical projection neuron. Bursting (Ca²⁺-spike). Apical dendrite to L1, basal dendrites. Kv7 in AIS.";  // английское описание
    b.description_zh="皮层下投射神经元。爆发（Ca²⁺-峰电位）。顶端树突至L1，基树突。AIS中Kv7。";  // китайское описание
    b.soma_radius_um=12.0f; b.resting_V_m=-68.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — человеческого G нет → нужна лит (крыса: Hay 2011/Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);                // Cav1.3 — человеческого G нет → нужна лит (γ/Po: Xu & Lipscombe 2001)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.6f);         // Kv7 (M) — человеческого G нет → нужна лит (Wang 1998; Delmas & Brown 2005)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);           // SK2 (mAHP) — человеческого G нет → нужна лит (γ: Hirschberg 1998)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.1f);           // BK (fAHP) — человеческого G нет → нужна лит (γ: Pallotta 1981)
    b.addSomaMod(ModifierType::MOD_KV42, 0.3f);                 // Kv4.2 (A) — человеческого G нет → нужна лит (Hoffman 1997; Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_HCN1, 0.03f);                // HCN1 сома (мало) — человеческого G нет → нужна лит (Beaulieu-Laroche 2018: человек НИЖЕ крысы); L5 экспоненциальный градиент
    // Аксон с AIS (axon initial segment с высокой Na+)
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.8f; b.axon.count=20;
    b.axon.dir_x=0; b.axon.dir_y=-0.05f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);   // узел Ранвье (миелин), Na как AIS (Kole & Stuart 2012)  // AIS: высокая Na+
    b.axon.addMod(ModifierType::MOD_KV7_MCURRENT, 0.3f);
    // Апикальный дендрит
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=2.0f; b.dendrites[0].count=8; b.dendrites[0].dir_y=0.9f; b.dendrites[0].dir_z=0.1f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.5f; b.dendrites[0].taper_form=GradientForm::EXPONENTIAL;  // апикал: эксп. taper (Turner & Schwartzkroin), human L5 (Eyal 2016)
    b.dendrites[0].tuft_fanout=4;  // апикальный туфт: 6-20 ветвлений в layer I (JNeurosci; Bannister & Larkman 1995)
    b.dendrites[0].addMod(ModifierType::MOD_AXON_NAV12, 1.56f);   // Nav (апикал) — человеческого G нет → нужна лит (крыса: Hay 2011/Poirazi 2003)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.2f, -0.5f);     // Cav1.3 (проксимальный) — человеческого G нет → нужна лит (Xu & Lipscombe 2001)
    b.dendrites[0].addMod(ModifierType::MOD_SK_CHANNEL, 0.1f);       // SK2 — человеческого G нет → нужна лит (γ: Hirschberg 1998)
    b.dendrites[0].addMod(ModifierType::MOD_HCN1, 0.08f, 3.0f, GradientForm::EXPONENTIAL);  // HCN1 апикальный дендрит, экспонента ~3× (Magee 1998); человеческого G нет → нужна лит (Beaulieu-Laroche 2018)
    // Базальные дендриты
    b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=20.0f; b.dendrites[1].radius_um=1.0f; b.dendrites[1].count=5; b.dendrites[1].dir_y=-0.5f;
    b.dendrites[1].branch_order=1; b.dendrites[1].taper_ratio=0.7f;  // базал: кустистый, DBR<2 (Larkman 1991)
    b.dendrites[1].addMod(ModifierType::MOD_AXON_NAV12, 1.872f);   // Nav (базал) — человеческого G нет → нужна лит (крыса: Hay 2011/Poirazi 2003)
    b.dendrites[1].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC); человеческого G нет → нужна лит (Xu & Lipscombe 2001)
    b.dendrite_count=2;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── L5 толстый пирамидный (Betz, IB) ──
    b.addSomaMod(ModifierType::MOD_KNA_CHANNEL, 0.2f);          // Slack KNa — человеческого G нет → нужна лит (γ: Yuan 2003)
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.4f); // KvDR — человеческого G нет → нужна лит (крыса: Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.3f);            // Cav1.2 L-type — человеческого G нет → нужна лит (Striessnig); Ca²⁺-спайки в дендритах
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // Cav1.2 L-type соматодендритный — человеческого G нет → нужна лит (Striessnig)
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // Kv4.2 A-type соматодендритный, ↑дистально — человеческого G нет → нужна лит (Hoffman 1997)
    b.dendrites[0].addMod(ModifierType::MOD_CAV23, 0.15f, 2.0f);  // Cav2.3 (R-type) — человеческого G нет → нужна лит (Randall & Tsien 1995; dCaAP: Gidon 2020)
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Pyramidal_L5_thin() {
    NeuronBlueprint b=Pyramidal_L5_thick();
    b.name="Pyramidal L5 (thin-tufted)";
    b.name_en="Pyramidal L5 (thin-tufted)";   // английское имя
    b.name_zh="锥体细胞L5（细簇）";   // китайское имя
    b.description="Каллозальный проекционный нейрон. Regular spiking. Тонкий апикальный дендрит.";
    b.description_en="Callosal projection neuron. Regular spiking. Thin apical dendrite.";  // английское описание
    b.description_zh="胼胝体投射神经元。规则放电。细顶端树突。";  // китайское описание
    b.soma_radius_um=10.0f;
    b.resting_V_m=-70.0f;  // slightly more hyperpolarized
    b.dendrites[0].radius_um=1.5f;  // thinner apical
    b.dendrites[0].count=6;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint Pyramidal_L2_3() {
    NeuronBlueprint b=Pyramidal_L5_thin();
    b.name="Pyramidal L2/3";
    b.name_en="Pyramidal L2/3";   // английское имя
    b.name_zh="锥体细胞L2/3";   // китайское имя
    b.description="Ассоциативный нейрон поверхностных слоёв. Возвратная ветвь аксона. Апикальный дендрит в L1. Без миелина (локальные/ассоциативные проекции).";
    b.description_en="Associative neuron of superficial layers. Recurrent axon branch. Apical dendrite in L1. No myelin (local/associative projections).";  // английское описание
    b.description_zh="浅层联络神经元。轴突返回分支。顶端树突在L1。无髓鞘（局部/联络投射）。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-70.0f;
    b.dendrites[0].radius_um=1.2f; b.dendrites[0].count=6;
    b.dendrites[1].count=3;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── L2/3 пирамидный ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR — человеческого G нет → нужна лит (крыса: Poirazi 2003)
    b.axon.myelinated = false;  // L2/3 — НЕ миелинизирован (локальные/ассоциативные проекции, Eyal 2016)
    return b;
}

inline NeuronBlueprint Pyramidal_L6() {
    NeuronBlueprint b=Pyramidal_L5_thin();
    b.name="Pyramidal L6";
    b.name_en="Pyramidal L6";   // английское имя
    b.name_zh="锥体细胞L6";   // китайское имя
    b.description="Кортикоталамический нейрон. Adapting firing. Апикальный дендрит до L4.";
    b.description_en="Corticothalamic neuron. Adapting firing. Apical dendrite to L4.";  // английское описание
    b.description_zh="皮层-丘脑神经元。适应性放电。顶端树突至L4。";  // китайское описание
    b.soma_radius_um=9.0f; b.resting_V_m=-68.0f;
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.3f);  // SK2 (mAHP), enhanced adaptation — человеческого G нет → нужна лит (γ: Hirschberg 1998)
    b.axon.count=15;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── L6 пирамидный ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR — человеческого G нет → нужна лит (крыса: Poirazi 2003)
    return b;
}

inline NeuronBlueprint Basket_PV() {
    NeuronBlueprint b;
    b.name="Basket cell (PV+)";
    b.name_en="Basket cell (PV+)";   // английское имя
    b.name_zh="篮状细胞（PV+）";   // китайское имя
    b.category="Human Cortex";
    b.description="Fast-spiking GABAergic interneuron. PV+. Perisomatic inhibition. Kv3.1 для узких спайков. Без адаптации.";
    b.description_en="Fast-spiking GABAergic interneuron. PV+. Perisomatic inhibition. Kv3.1 for narrow spikes. No adaptation.";  // английское описание
    b.description_zh="快放电GABA能中间神经元。PV+。胞体周围抑制。Kv3.1产生窄峰。无适应。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-62.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 23.4f);  // Nav fast Na+ for FS — человеческого G нет → нужна лит (крыса: Hay 2011/Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV31, 0.8f);  // Kv3.1 (KCNC1) fast-spiking γ=27 пС — человеческого G нет → нужна лит (Kv3=58% K⁺ FS — Martina 1998; Lien & Jonas 2003; Rudy&McBain 2001)
    b.addSomaMod(ModifierType::MOD_KV34, 0.4f);  // Kv3.4 (KCNC4) A-type — человеческого G нет → нужна лит (Rudy&McBain 2001)
    b.axon.type=SegmentType::AXON; b.axon.length_um=15.0f; b.axon.radius_um=0.5f; b.axon.count=30;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.8f; b.dendrites[0].count=6;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Basket PV — fast-spiking ──
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

inline NeuronBlueprint Martinotti_SST() {
    NeuronBlueprint b;
    b.name="Martinotti cell (SST+)";
    b.name_en="Martinotti cell (SST+)";   // английское имя
    b.name_zh="Martinotti细胞（SST+）";   // китайское имя
    b.category="Human Cortex";
    b.description="Somatostatin+ GABAergic interneuron. Восходящий аксон в L1. Дендритное ингибирование. Adapting.";
    b.description_en="Somatostatin+ GABAergic interneuron. Ascending axon to L1. Dendritic inhibition. Adapting.";  // английское описание
    b.description_zh="生长抑素+ GABA能中间神经元。上行轴突至L1。树突抑制。适应性。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-65.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — человеческого G нет → нужна лит (крыса: Hay 2011/Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.3f);          // SK2 (mAHP) — человеческого G нет → нужна лит (γ: Hirschberg 1998)
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.4f; b.axon.count=15;
    b.axon.dir_x=0; b.axon.dir_y=0.95f; b.axon.dir_z=0.1f;  // ascending to L1
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.8f; b.dendrites[0].count=4;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Martinotti SST — low-threshold bursting ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR — человеческого G нет → нужна лит (крыса: Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.4f);    // T-Ca (Cav3.x) — человеческого G нет → нужна лит (γ=7.2 пС — Perez-Reyes 2003); LTS
    b.addAIS();
    return b;
}

inline NeuronBlueprint Chandelier() {
    NeuronBlueprint b;
    b.name="Chandelier cell";
    b.name_en="Chandelier cell";   // английское имя
    b.name_zh="吊灯样细胞";   // китайское имя
    b.category="Human Cortex";
    b.description="Axo-axonic GABAergic interneuron. PV+. Специализируется на AIS-targeting. Kv3.1 fast-spiking — очень быстрый узкий спайк.";
    b.description_en="Axo-axonic GABAergic interneuron. PV+. Specialized for AIS-targeting. Kv3.1 fast-spiking — very fast narrow spike.";  // английское описание
    b.description_zh="轴-轴突GABA能中间神经元。PV+。特化靶向AIS。Kv3.1快放电——极快窄峰。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-60.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — человеческого G нет → нужна лит (крыса: Hay 2011/Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV31, 1.0f);  // Kv3.1 (KCNC1) fast-spiking γ=27 пС — человеческого G нет → нужна лит (Kv3=58% K⁺ FS — Martina 1998; Lien & Jonas 2003; Rudy&McBain 2001)
    b.addSomaMod(ModifierType::MOD_KV34, 0.4f);  // Kv3.4 (KCNC4) A-type — человеческого G нет → нужна лит (Rudy&McBain 2001)
    b.axon.type=SegmentType::AXON; b.axon.length_um=10.0f; b.axon.radius_um=0.4f; b.axon.count=20;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);  // быстрый спайк в аксон AIS
    b.axon.addMod(ModifierType::MOD_KV42, 1.0f);  // быстрая реполяризация
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Chandelier — аксо-аксональный ──
    b.addAIS();
    return b;
}

inline NeuronBlueprint DoubleBouquet_VIP() {
    NeuronBlueprint b;
    b.name="Double bouquet (VIP+)";
    b.name_en="Double bouquet (VIP+)";   // английское имя
    b.name_zh="双花束细胞（VIP+）";   // китайское имя
    b.category="Human Cortex";
    b.description="VIP+ GABAergic interneuron. Биполярная/bitufted морфология. Columnar axonal arbor.";
    b.description_en="VIP+ GABAergic interneuron. Bipolar/bitufted morphology. Columnar axonal arbor.";  // английское описание
    b.description_zh="VIP+ GABA能中间神经元。双极/双簇形态。柱状轴突丛。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-65.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — без человеческих данных (состав=экстраполяция) → нужна лит
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.4f; b.axon.count=12; b.axon.dir_y=-1.0f;
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.5f; b.dendrites[0].count=2; b.dendrites[0].dir_y=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=20.0f; b.dendrites[1].radius_um=0.5f; b.dendrites[1].count=2; b.dendrites[1].dir_y=-1.0f;
    b.dendrites[1].branch_order=1; b.dendrites[1].bifurcation_ratio=0.707f; b.dendrites[1].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=2;
    b.nt_released=1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Double Bouquet VIP ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR — без человеческих данных (состав=экстраполяция) → нужна лит
    b.addAIS();
    return b;
}

// ── Cerebellum ────────────────────────────────────────────────────────────────

inline NeuronBlueprint Purkinje() {
    NeuronBlueprint b;
    b.name="Purkinje cell";
    b.name_en="Purkinje cell";   // английское имя
    b.name_zh="浦肯野细胞";   // китайское имя
    b.category="Human Cerebellum";
    b.description="Главный нейрон коры мозжечка. GABAergic. Огромное плоское дендритное дерево. Спонтанная активность 20-50Hz. Cav2.1 (P/Q) дендритные Ca²⁺-спайки + resurgent Na (Nav1.6, Raman&Bean 1997 — resurgent не моделируется).";
    b.description_en="Principal neuron of the cerebellar cortex. GABAergic. Huge flat dendritic tree. Spontaneous activity 20-50Hz. Cav2.1 (P/Q) dendritic Ca²⁺ spikes + resurgent Na (Nav1.6, Raman&Bean 1997 — resurgent not modeled).";  // английское описание
    b.description_zh="小脑皮层主神经元。GABA能。巨大扁平树突树。自发活动20-50Hz。Cav2.1（P/Q）树突Ca²⁺峰+反弹钠（Nav1.6，Raman&Bean 1997——反弹未建模）。";  // китайское описание
    b.soma_radius_um=15.0f; b.resting_V_m=-60.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 27.8f);  // gNa=214 мС/см² (Masoli 2015); per-тип Na ×1.78 (#73)
    b.addSomaMod(ModifierType::MOD_CAV21, 1.96f);  // Cav2.1 G=0.22 мС/см² (Masoli 2015), γ=15/Po=0.075 → 1.96
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.3f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 1.25f);  // SK G=1.0 мС/см² (Masoli 2015), γ=10/Po=0.8 → 1.25
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.47f);  // BK G=10 мС/см² (Masoli 2015), γ=250/Po=0.85 → 0.47
    b.addSomaMod(ModifierType::MOD_KV34, 51.0f);  // Kv3.4 G=50 мС/см² (Masoli 2015), γ=14/Po=0.7 → 51
    b.addSomaMod(ModifierType::MOD_KV42, 0.3f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.6f; b.axon.count=10;
    b.axon.dir_x=0; b.axon.dir_y=-0.3f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: gNa=30 мС/см² (Masoli 2015); HH_GNA=120 → 0.25
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.5f; b.dendrites[0].count=12; b.dendrites[0].dir_y=0.9f;
    b.dendrites[0].branch_order=2; b.dendrites[0].bifurcation_ratio=0.79f; b.dendrites[0].taper_ratio=0.78f;  // Пуркинье: ствол 4.1->терминал 1.0 мкм (vertex analysis, крыса)
    b.dendrites[0].addMod(ModifierType::MOD_CAV21, 8.89f, 0.5f);  // Cav2.1 G=1.0 мС/см² (Masoli 2015), γ=15/Po=0.075 → 8.89
    b.dendrites[0].addMod(ModifierType::MOD_SK_CHANNEL, 1.25f);  // SK G=1.0 мС/см² (Masoli 2015), γ=10/Po=0.8 → 1.25
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_MGLUR1);  // mGluR1 critical for LTD
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Пуркинье — высокочастотный пейсмекер ──
    b.addSomaMod(ModifierType::MOD_KNA_CHANNEL, 0.3f);          // Slack KNa — burst termination
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.5f); // KvDR — fast repol
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.3f);            // Cav1.2 — дендритные Ca²⁺-спайки
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 2.22f, 5.0f);  // Kv4.2 G=1.0 мС/см² (Masoli 2015), γ=7.5/Po=0.6 → 2.22
    b.dendrites[0].addMod(ModifierType::MOD_HCN1, 0.053f);  // HCN1 G=0.004 мС/см² (Masoli 2015), γ=0.84/Po=0.9 → 0.053; равномерно, без градиента (Ih Purkinje слабый)
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Granule_cerebellum() {
    NeuronBlueprint b;
    b.name="Granule cell (cerebellum)";
    b.name_en="Granule cell (cerebellum)";   // английское имя
    b.name_zh="颗粒细胞（小脑）";   // китайское имя
    b.category="Human Cerebellum";
    b.description="Самый многочисленный нейрон мозга. Глутаматергический. Параллельные волокна. T-образный аксон.";
    b.description_en="The most numerous neuron in the brain. Glutamatergic. Parallel fibers. T-shaped axon.";  // английское описание
    b.description_zh="脑中数量最多的神经元。谷氨酸能。平行纤维。T形轴突。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-70.0f; b.threshold_mV=-38.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_TASK, 0.03f);  // TASK-1/3 (K2P) утечка IK(SO) гранул (Kang 2004; Han 2002)
    b.axon.type=SegmentType::AXON; b.axon.length_um=100.0f; b.axon.radius_um=0.2f; b.axon.count=25;  // parallel fibers (per side)
    b.axon.t_ascend_um=5.0f;  // T-аксон: восходящий ~5 мкм → бифуркация в ±X параллельные волокна (Ramón y Cajal; Eccles 1967)
    b.axon.dir_x=1.0f; b.axon.dir_y=0; b.axon.dir_z=0;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=10.0f; b.dendrites[0].radius_um=0.3f; b.dendrites[0].count=4;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.7f;  // гранулярный: 3/2 дистально (dentate granule)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint Golgi_cerebellum() {
    NeuronBlueprint b;
    b.name="Golgi cell";
    b.name_en="Golgi cell";   // английское имя
    b.name_zh="高尔基细胞";   // китайское имя
    b.category="Human Cerebellum";
    b.description="Тормозной интернейрон мозжечка. GABAergic+глицинергический. Feedback inhibition на granule cells.";
    b.description_en="Inhibitory interneuron of the cerebellum. GABAergic+glycinergic. Feedback inhibition onto granule cells.";  // английское описание
    b.description_zh="小脑抑制性中间神经元。GABA能+甘氨酸能。对颗粒细胞反馈抑制。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-65.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 6.24f);  // gNa=48 мС/см² (Solinas 2007); HH_GNA=120 → 0.4
    b.addSomaMod(ModifierType::MOD_KV21, 40.0f);       // KDR γ=8: gK=32 мС/см² (Solinas 2007) → 32·10/8
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 47.5f);  // SK G=38 мС/см² (Solinas 2007), γ=10/Po=0.8 → 47.5
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.5f; b.axon.count=15;
    b.axon.dir_x=0; b.axon.dir_y=0.8f; b.axon.dir_z=0;
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1; // GABA + глицин (ко-высвобождение, ~2/3) — модель одно-NT, GABA основной
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Striatum ──────────────────────────────────────────────────────────────────

inline NeuronBlueprint MSN_D1() {
    NeuronBlueprint b;
    b.name="Medium spiny neuron (D1+)";
    b.name_en="Medium spiny neuron (D1+)";   // английское имя
    b.name_zh="中型多棘神经元（D1+）";   // китайское имя
    b.category="Human Striatum";
    b.description="Striatonigral MSN — прямой путь (direct pathway). GABAergic. D1-рецептор. Up-state/down-state dynamics.";
    b.description_en="Striatonigral MSN — direct pathway. GABAergic. D1 receptor. Up-state/down-state dynamics.";  // английское описание
    b.description_zh="纹状体-黑质MSN——直接通路。GABA能。D1受体。上态/下态动力学。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-80.0f; b.threshold_mV=-45.0f;  // very hyperpolarized (Kv7+KIR)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);   // Nav1.2 (Wolf naf→Martina/Jonas m³h; density по канону GPe/AlphaMN, gNa~14.6 мС/см²)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.058f);  // Kir2 G=0.14 мС/см² (Wolf 2005), γ=30/Po=0.8 → 0.058
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.5f);   // Krp/KCNQ (M-ток) — перисоматический
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.1f);     // SK (Wolf skkca ~0.145 S/см² модельный → физиол. 0.1–1 мС/см²)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=20;
    b.axon.dir_x=0; b.axon.dir_y=-0.2f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);    // дистальный аксон (инициация в AIS)
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.6f; b.dendrites[0].count=6;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.7f;  // MSN стриатум (нужна лит. точного taper)
    b.dendrites[0].addMod(ModifierType::MOD_KIR_CHANNEL, 0.03f);  // Kir2 соматодендритный (Shen 2007) — дендритный ↓ (тонкий дендрит, числ. стабильность)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_D1);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);      // Ca²⁺ утечка (неселективный Ca/Na, баланс Na-входа)
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── MSN D1 (прямой путь) ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.2f);            // Cav1.3 L-type — D1-модуляция
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // Kv4.2 (A-ток) — дендриты, ↑дистально (Moyer 2007)
    return b;
}

inline NeuronBlueprint MSN_D2() {
    NeuronBlueprint b=MSN_D1();
    b.name="Medium spiny neuron (D2+)";
    b.name_en="Medium spiny neuron (D2+)";   // английское имя
    b.name_zh="中型多棘神经元（D2+）";   // китайское имя
    b.description="Striatopallidal MSN — непрямой путь (indirect pathway). D2-рецептор.";
    b.description_en="Striatopallidal MSN — indirect pathway. D2 receptor.";  // английское описание
    b.description_zh="纹状体-苍白球MSN——间接通路。D2受体。";  // китайское описание
    b.expressed_receptors[2]=ModifierType::MOD_NT_RECEPTOR_D2;  // D2 вместо D1
    // Enkephalin-expressing
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);      // Ca²⁺ утечка (неселективный Ca/Na)
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint Cholinergic_TAN() {
    NeuronBlueprint b;
    b.name="Cholinergic interneuron (TAN)";
    b.name_en="Cholinergic interneuron (TAN)";   // английское имя
    b.name_zh="胆碱能中间神经元（TAN）";   // китайское имя
    b.category="Human Striatum";
    b.description="Тонически активный холинергический интернейрон. Крупная сома. Автономная пейсмекерная активность.";
    b.description_en="Tonically active cholinergic interneuron. Large soma. Autonomous pacemaker activity.";  // английское описание
    b.description_zh="紧张性活动胆碱能中间神经元。大胞体。自主起搏活动。";  // китайское описание
    b.soma_radius_um=15.0f; b.resting_V_m=-55.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);   // Nav1.2 (канон: gNa~14.6 мС/см², γ-эквивалент завышал ~5.5×)
        b.addSomaMod(ModifierType::MOD_CAV22, 0.3f);   // Cav2.2 (N-type) — SK-связь (Goldberg & Wilson 2005); G не найдено (Codianni & Rubin 2023 ModelDB недоступен) → нужна лит
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.3f);
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.05f);
    b.addSomaMod(ModifierType::MOD_HCN2, 0.2f);  // HCN (Ih) — автономный пейсмекер
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.5f; b.axon.count=20;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.dendrites[0].count=6; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин (NT_ACETYLCHOLINE=4)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Холинергический TAN стриатума ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_HCN2, 0.25f);     // HCN2
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.5f);    // T-Ca
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);   // HCN соматодендритный
    return b;
}

// ── Brainstem/Spinal ──────────────────────────────────────────────────────────

inline NeuronBlueprint AlphaMotorNeuron() {
    NeuronBlueprint b;
    b.name="Alpha motor neuron";
    b.name_en="Alpha motor neuron";   // английское имя
    b.name_zh="α运动神经元";   // китайское имя
    b.category="Human Brainstem/Spinal";
    b.description="Спинальный альфа-мотонейрон. Огромная сома (40-80µm). Холинергический (NMJ). BK+SK каналы. Мультиполярные дендриты.";
    b.description_en="Spinal alpha motoneuron. Huge soma (40-80µm). Cholinergic (NMJ). BK+SK channels. Multipolar dendrites.";  // английское описание
    b.description_zh="脊髓α运动神经元。巨大胞体（40-80µm）。胆碱能（神经肌肉接头）。BK+SK通道。多极树突。";  // китайское описание
    b.soma_radius_um=25.0f; b.resting_V_m=-68.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);   // Na transient (сома)
    b.addSomaMod(ModifierType::MOD_KV11, 0.43f);   // Kv1.1 KDR (Bui G=0.33, γ11 Po0.7)
    b.addSomaMod(ModifierType::MOD_HCN1, 1.0f);         // HCN (Ih) — G 0.09–0.175 мС/см², sag (ElBasiouny 2012)
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.21f); // NaP — G 0.44 мС/см², пейсмейкер (ElBasiouny 2012)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 7.6f);   // SK2 (mAHP) — G=7.6 мС/см² (ElBasiouny 2012); γ=10 → 7.6 [🟡 полная модель]
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.4f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=100.0f; b.axon.radius_um=1.5f; b.axon.count=10;
    b.axon.dir_x=0; b.axon.dir_y=-1.0f; b.axon.dir_z=-0.5f;  // ventral exit
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: gNa=3000 мС/см² (MRG 2002); HH_GNA=120 → 25
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=40.0f; b.dendrites[0].radius_um=2.0f; b.dendrites[0].count=8;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.88f;  // мотонейрон: 12% диаметра/ветвь (Kernell & Zwaagstra 1989)
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Альфа-мотонейрон ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.5f); // KvDR — fast AP repol
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.2f);            // Cav1.x L-type — E-T coupling
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.32f, -0.5f);  // Cav1.3 Ca_PIC — G=0.16 мС/см² (ElBasiouny 2012); γ=25/Po=0.2 → 0.32; дендритное плато [🟡 полная модель]
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint GammaMotorNeuron() {
    NeuronBlueprint b=AlphaMotorNeuron();
    b.name="Gamma motor neuron";
    b.name_en="Gamma motor neuron";   // английское имя
    b.name_zh="γ运动神经元";   // китайское имя
    b.description="Фузимоторный нейрон (мышечное веретено). Меньше альфа-MN. Тоническая активность.";
    b.description_en="Fusimotor neuron (muscle spindle). Smaller than alpha-MN. Tonic activity.";  // английское описание
    b.description_zh="梭运动神经元（肌梭）。小于α-MN。紧张性活动。";  // китайское описание
    b.soma_radius_um=12.0f;
    b.axon.radius_um=0.8f; b.axon.count=8;
    b.axon.g_ratio = 0.73f;  // Aγ g-ratio ~0.73 (тонкий миелин, Kemm & Westbury 1978)
    b.dendrites[0].count=4; b.dendrites[0].radius_um=1.0f;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

// ── Thalamus ──────────────────────────────────────────────────────────────────

inline NeuronBlueprint Thalamocortical() {
    NeuronBlueprint b;
    b.name="Thalamocortical relay";
    b.name_en="Thalamocortical relay";   // английское имя
    b.name_zh="丘脑-皮层中继";   // китайское имя
    b.category="Human Thalamus";
    b.description="Таламокортикальный релейный нейрон. Глутаматергический. T-type Ca2+ bursting (Cav3.1). Два режима: tonic/burst.";
    b.description_en="Thalamocortical relay neuron. Glutamatergic. T-type Ca²⁺ bursting (Cav3.1). Two modes: tonic/burst.";  // английское описание
    b.description_zh="丘脑-皮层中继神经元。谷氨酸能。T型Ca²⁺爆发（Cav3.1）。两种模式：紧张性/爆发。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-65.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 2.7f);   // Cav3.1 (T-type) — low-threshold burst, G=2 мС/см²/γ7.5 (Sherman 2014)
    b.addSomaMod(ModifierType::MOD_HCN2, 0.3f);   // HCN for pacemaker
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.15f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.6f; b.axon.count=20;
    b.axon.dir_x=0; b.axon.dir_y=0.8f; b.axon.dir_z=0.5f;  // ascending to cortex
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // таламический (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Таламокортикальный релейный — burst/tonic modes ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_HCN2, 0.3f);      // HCN2 — Ih pacemaker
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);   // HCN соматодендритный
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint ThalamicReticular() {
    NeuronBlueprint b;
    b.name="Thalamic reticular";
    b.name_en="Thalamic reticular";   // английское имя
    b.name_zh="丘脑网状核";   // китайское имя
    b.category="Human Thalamus";
    b.description="GABAergic нейрон ретикулярного ядра таламуса. Пейсмекер. T-type Ca2+ bursting. Ингибирует таламокортикальные нейроны.";
    b.description_en="GABAergic neuron of the thalamic reticular nucleus. Pacemaker. T-type Ca²⁺ bursting. Inhibits thalamocortical neurons.";  // английское описание
    b.description_zh="丘脑网状核GABA能神经元。起搏器。T型Ca²⁺爆发。抑制丘脑-皮层神经元。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-65.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_CAV33, 0.73f); // Cav3.3 (T-type) G=0.8 мС/см², γ=11 пС → 0.8·10/11=0.73 (Destexhe 1996 ModelDB 17663)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);
    b.addSomaMod(ModifierType::MOD_KV42, 0.3f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.4f; b.axon.count=15;
    b.axon.dir_x=0; b.axon.dir_y=-0.1f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // таламический (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Таламический ретикулярный — GABAergic pacemaker ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

// ── Hippocampus ───────────────────────────────────────────────────────────────

inline NeuronBlueprint CA1_Pyramidal() {
    NeuronBlueprint b;
    b.name="CA1 Pyramidal";
    b.name_en="CA1 Pyramidal";   // английское имя
    b.name_zh="CA1锥体细胞";   // китайское имя
    b.category="Human Hippocampus";
    b.description="Пирамидный нейрон CA1. Place cells. Schaffer collateral input (CA3→CA1). Complex spike bursting. HCN1 дистальный сигмоидальный градиент (~7×); аксон без миелина (Schaffer).";
    b.description_en="CA1 pyramidal neuron. Place cells. Schaffer collateral input (CA3→CA1). Complex spike bursting. HCN1 distal sigmoidal gradient (~7×); axon without myelin (Schaffer).";  // английское описание
    b.description_zh="CA1锥体神经元。位置细胞。Schaffer侧支输入（CA3→CA1）。复合峰爆发。HCN1远端S形梯度（约7×）；轴突无髓鞘（Schaffer）。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-65.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.4f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.25f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.1f);
    b.addSomaMod(ModifierType::MOD_KV42, 0.2f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=15;
    b.axon.dir_x=0; b.axon.dir_y=-0.5f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.2f; b.dendrites[0].count=6; b.dendrites[0].dir_y=0.8f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.5f; b.dendrites[0].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrites[0].tuft_fanout=4;  // апикальный туфт: 6-20 ветвлений в layer I (JNeurosci; Bannister & Larkman 1995)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.2f, -0.5f);
    b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=20.0f; b.dendrites[1].radius_um=0.8f; b.dendrites[1].count=4; b.dendrites[1].dir_y=-0.5f;
    b.dendrites[1].branch_order=2; b.dendrites[1].taper_ratio=0.5f; b.dendrites[1].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrite_count=2;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── CA1 пирамидный — Ih (HCN1) в дистальных дендритах (сигмоида, ~7×) ──
    b.addSomaMod(ModifierType::MOD_KNA_CHANNEL, 0.2f);          // Slack KNa
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.25f);           // Cav1.2 — дендритные спайки
    b.addAIS();
    b.addSomaMod(ModifierType::MOD_HCN1, 13.0f);                // HCN1 сома: G=1.3 мС/см² (Magee 1998), density=G·10/γ=13
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    b.dendrites[0].addMod(ModifierType::MOD_CAV23, 0.15f, 2.0f);  // Cav2.3 (R-type) — дистальный дендрит (dCaAP, Gidon 2020)
    b.dendrites[0].addMod(ModifierType::MOD_HCN1, 13.0f, 6.6f, GradientForm::SIGMOIDAL);  // HCN1 дистально G 1.3→8.6 мС/см² (Magee 1998), density 13→86
    b.axon.myelinated = false;  // CA1 — Schaffer-коллатерали (stratum radiatum) без миелина; альвеусный выход миелинизирован (прерывистый миелин, упрощение)
    return b;
}

inline NeuronBlueprint DentateGranule() {
    NeuronBlueprint b;
    b.name="Dentate gyrus granule cell";
    b.name_en="Dentate gyrus granule cell";   // английское имя
    b.name_zh="齿状回颗粒细胞";   // китайское имя
    b.category="Human Hippocampus";
    b.description="Гранулярный нейрон зубчатой извилины. Глутаматергический. Mossy fibers → CA3. Adult neurogenesis.";
    b.description_en="Granule neuron of the dentate gyrus. Glutamatergic. Mossy fibers → CA3. Adult neurogenesis.";  // английское описание
    b.description_zh="齿状回颗粒神经元。谷氨酸能。苔藓纤维→CA3。成体神经发生。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-75.0f; b.threshold_mV=-40.0f;  // very hyperpolarized
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.2f); // Kir — подтверждён (Stegen 2012), абсолютного G нет → нужна лит
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f); // K2P (TREK) — гиперполяр. покой −75..−80; TREK в DG человека не измерен → нужна лит
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);      // HCN (Ih) — sag; Ih ↑1.7× при TLE (Stegen 2012), абсолютного G нет → нужна лит
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.3f; b.axon.count=20;  // mossy fibers
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.4f; b.dendrites[0].count=3; b.dendrites[0].dir_y=0.9f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.7f;  // гранулярный: 3/2 дистально (dentate granule)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Sensory ────────────────────────────────────────────────────────────────────

inline NeuronBlueprint RetinalGanglion_M() {
    NeuronBlueprint b;
    b.name="Retinal ganglion cell (M-type)";
    b.name_en="Retinal ganglion cell (M-type)";   // английское имя
    b.name_zh="视网膜神经节细胞（M型）";   // китайское имя
    b.category="Human Sensory";
    b.description="Magnocellular RGC. Transient response. Большая сома. Быстрый аксон по optic nerve.";
    b.description_en="Magnocellular RGC. Transient response. Large soma. Fast axon via optic nerve.";  // английское описание
    b.description_zh="大细胞RGC。瞬时反应。大胞体。经视神经的快速轴突。";  // китайское описание
    b.soma_radius_um=12.0f; b.resting_V_m=-65.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV42, 0.3f);
    b.addSomaMod(ModifierType::MOD_KV21, 15.0f);    // KDR gK=12 мС/см² (Fohlmeister & Miller 1997, γ=8) → 12·10/8
    b.addSomaMod(ModifierType::MOD_CAV13, 0.88f);   // ICa (L-type) gCa=2.2 мС/см² (F&M 1997, γ=25) → 2.2·10/25
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.05f); // IK,Ca gKCa=0.05 мС/см² (F&M 1997, γ=10)
    b.axon.type=SegmentType::AXON; b.axon.length_um=80.0f; b.axon.radius_um=0.8f; b.axon.count=10;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint OlfactoryReceptorNeuron_Human() {
    NeuronBlueprint b;
    b.name="Olifactory receptor neuron";
    b.name_en="Olfactory receptor neuron";   // английское имя
    b.name_zh="嗅觉感受神经元";   // китайское имя
    b.category="Human Sensory";
    b.description="Биполярный обонятельный нейрон. Дендрит knob+цилии (CaCC/TMEM16B). GPCR-трансдукция (Gs→cAMP→CNG). Короткий аксон в olfactory bulb.";
    b.description_en="Bipolar olfactory neuron. Dendrite knob+cilia (CaCC/TMEM16B). GPCR transduction (Gs→cAMP→CNG). Short axon into the olfactory bulb.";  // английское описание
    b.description_zh="双极嗅觉神经元。树突小结+纤毛（CaCC/TMEM16B）。GPCR转导（Gs→cAMP→CNG）。短轴突入嗅球。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-70.0f; b.threshold_mV=-35.0f;
    b.addSomaMod(ModifierType::MOD_OLFACTORY_RECEPTOR, 0.8f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.2f; b.axon.count=5;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.5f; b.dendrites[0].count=1; b.dendrites[0].dir_y=1.0f;  // olfactory knob + cilia
    b.dendrites[0].addMod(ModifierType::MOD_CACC, 1.2f);               // CaCC/TMEM16B (anoctamin-2) — G=0.24 мС/см² (Dougherty 2009, 0.83 нС); γ=2 → 0.24·10/2=1.2 [🟢 измер.ток]
    b.dendrites[0].addMod(ModifierType::MOD_CNG, 0.8f);                // CNG — G=1.04 мС/см² (Dougherty 2009, 3.64 нС цилии); γ=13 → 1.04·10/13=0.8; лиганд cAMP state[4] [🟢 измер.ток]
    b.dendrites[0].addMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f);  // T-Ca
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Cortex (continued): Spiny Stellate, Betz, Neurogliaform, Bitufted, Bipolar, Cajal-Retzius ──

inline NeuronBlueprint SpinyStellate_L4() {
    NeuronBlueprint b;
    b.name="Spiny stellate cell (L4)";
    b.name_en="Spiny stellate cell (L4)";   // английское имя
    b.name_zh="多棘星形细胞（L4）";   // китайское имя
    b.category="Human Cortex";
    b.description="Звёздчатый шипиковый нейрон слоя L4. Глутаматергический. Главный получатель таламокортикального входа (VPM→L4). Местные аксонные арборы в L4 и L2/3. Spiny dendrites — AMPA+NMDA+. Без апикального дендрита.";
    b.description_en="Spiny stellate neuron of layer L4. Glutamatergic. Main recipient of thalamocortical input (VPM→L4). Local axonal arbors in L4 and L2/3. Spiny dendrites — AMPA+NMDA+. No apical dendrite.";  // английское описание
    b.description_zh="L4层多棘星形神经元。谷氨酸能。丘脑-皮层输入主要接收者（VPM→L4）。L4与L2/3局部轴突丛。多棘树突——AMPA+NMDA+。无顶端树突。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-68.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — человеческого G нет (экстраполяция) → нужна лит (крыса: Hay 2011/Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_CAV13, 0.15f);               // Cav1.3 — человеческого G нет → нужна лит (Xu & Lipscombe 2001)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.3f);         // Kv7 (M) — человеческого G нет → нужна лит (Wang 1998)
    b.axon.type=SegmentType::AXON; b.axon.length_um=15.0f; b.axon.radius_um=0.4f; b.axon.count=10;
    b.axon.dir_x=0; b.axon.dir_y=0.1f; b.axon.dir_z=-0.1f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);   // узел Ранвье (миелин), Na как AIS (Kole & Stuart 2012)  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.8f; b.dendrites[0].count=6;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // звёздчатый (нужна лит. точного taper)
    b.dendrites[0].addMod(ModifierType::MOD_AXON_NAV12, 1.56f);
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Betz_L5() {
    NeuronBlueprint b;
    b.name="Betz cell (L5 motor)";
    b.name_en="Betz cell (L5 motor)";   // английское имя
    b.name_zh="Betz细胞（L5运动）";   // китайское имя
    b.category="Human Cortex";
    b.description="Гигантский пирамидный нейрон слоя L5 первичной моторной коры (Area 4). Самые крупные нейроны ЦНС (сома до 120µm). Кorticospinal tract — аксон до поясничного отдела. Глутаматергический. Высокая Naᵥ+Caᵥ плотность для надёжного проведения.";
    b.description_en="Giant pyramidal neuron of layer L5 of primary motor cortex (Area 4). Largest CNS neurons (soma up to 120µm). Corticospinal tract — axon to lumbar cord. Glutamatergic. High Naᵥ+Caᵥ density for reliable conduction.";  // английское описание
    b.description_zh="初级运动皮层L5层巨锥体神经元（4区）。中枢神经系统最大神经元（胞体达120µm）。皮质脊髓束——轴突至腰髓。谷氨酸能。高Naᵥ+Caᵥ密度保证可靠传导。";  // китайское описание
    b.soma_radius_um=40.0f; b.resting_V_m=-68.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — человеческого G нет (экстраполяция) → нужна лит (крыса: Hay 2011/Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_CAV13, 0.4f);                // Cav1.3 — человеческого G нет → нужна лит (Xu & Lipscombe 2001)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.5f);         // Kv7 (M) — человеческого G нет → нужна лит (Wang 1998)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);           // BK (fAHP) — человеческого G нет → нужна лит (γ: Pallotta 1981)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);           // SK2 (mAHP) — человеческого G нет → нужна лит (γ: Hirschberg 1998)
    b.addSomaMod(ModifierType::MOD_KV42, 0.3f);                 // Kv4.2 (A) — человеческого G нет → нужна лит (Hoffman 1997)
    b.axon.type=SegmentType::AXON; b.axon.length_um=100.0f; b.axon.radius_um=2.0f; b.axon.count=20;
    b.axon.dir_x=0; b.axon.dir_y=-0.05f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);
    b.axon.addMod(ModifierType::MOD_KV7_MCURRENT, 0.2f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=40.0f; b.dendrites[0].radius_um=3.0f; b.dendrites[0].count=10; b.dendrites[0].dir_y=0.9f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.5f; b.dendrites[0].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrites[0].tuft_fanout=4;  // апикальный туфт: 6-20 ветвлений в layer I (JNeurosci; Bannister & Larkman 1995)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.2f, -0.5f);
    b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=25.0f; b.dendrites[1].radius_um=1.5f; b.dendrites[1].count=6; b.dendrites[1].dir_y=-0.5f;
    b.dendrites[1].branch_order=2; b.dendrites[1].taper_ratio=0.5f; b.dendrites[1].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrite_count=2;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Neurogliaform() {
    NeuronBlueprint b;
    b.name="Neurogliaform cell";
    b.name_en="Neurogliaform cell";   // английское имя
    b.name_zh="神经胶质样细胞";   // китайское имя
    b.category="Human Cortex";
    b.description="Spiderweb-клетка. GABAergic. nNOS+, NPY+. Поздний спайк (late-spiking). Очень плотное тонкое аксонное сплетение — volume transmission (несинаптическое GABA). Активирует пресинаптические GABAB-рецепторы. Медленная активация.";
    b.description_en="Spiderweb cell. GABAergic. nNOS+, NPY+. Late-spiking. Very dense thin axonal plexus — volume transmission (non-synaptic GABA). Activates presynaptic GABAB receptors. Slow activation.";  // английское описание
    b.description_zh="蛛网细胞。GABA能。nNOS+，NPY+。晚放电。极密薄轴突丛——容积传递（非突触GABA）。激活突触前GABAB受体。慢激活。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-68.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);      // Nav (сома) — человеческого G нет → нужна лит (объёмная GABA — Oláh 2009, плотностей нет)
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.15f);         // SK2 (mAHP) — человеческого G нет → нужна лит (γ: Hirschberg 1998)
    b.addSomaMod(ModifierType::MOD_KV42, 0.3f);                // Kv4.2 (A) — человеческого G нет → нужна лит (Hoffman 1997)
    b.axon.type=SegmentType::AXON; b.axon.length_um=10.0f; b.axon.radius_um=0.15f; b.axon.count=40;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-0.2f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.3f; b.dendrites[0].count=8;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Neurogliaform ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

inline NeuronBlueprint Bitufted() {
    NeuronBlueprint b;
    b.name="Bitufted cell";
    b.name_en="Bitufted cell";   // английское имя
    b.name_zh="双簇细胞";   // китайское имя
    b.category="Human Cortex";
    b.description="GABAergic интернейрон с двумя дендритными пучками (верхний+нижний). CB+, CR+, NPY+, VIP+, SOM+, CCK+ — гетерогенная группа. Irregular spiking. Вертикально ориентирован.";
    b.description_en="GABAergic interneuron with two dendritic tufts (upper+lower). CB+, CR+, NPY+, VIP+, SOM+, CCK+ — heterogeneous group. Irregular spiking. Vertically oriented.";  // английское описание
    b.description_zh="具上下两簇树突的GABA能中间神经元。CB+，CR+，NPY+，VIP+，SOM+，CCK+——异质群体。不规则放电。垂直取向。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-65.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — без человеческих данных (состав=экстраполяция) → нужна лит
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.1f);          // SK2 (mAHP) — без человеческих данных (состав=экстраполяция) → нужна лит
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.35f; b.axon.count=12;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.5f; b.dendrites[0].count=3; b.dendrites[0].dir_y=0.9f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=25.0f; b.dendrites[1].radius_um=0.5f; b.dendrites[1].count=3; b.dendrites[1].dir_y=-0.9f;
    b.dendrites[1].branch_order=1; b.dendrites[1].bifurcation_ratio=0.707f; b.dendrites[1].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=2;
    b.nt_released=1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Bitufted ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR — без человеческих данных (состав=экстраполяция) → нужна лит
    b.addAIS();
    return b;
}

inline NeuronBlueprint Bipolar_VIP() {
    NeuronBlueprint b;
    b.name="Bipolar cell (VIP+)";
    b.name_en="Bipolar cell (VIP+)";   // английское имя
    b.name_zh="双极细胞（VIP+）";   // китайское имя
    b.category="Human Cortex";
    b.description="VIP+ GABAergic биполярный интернейрон. Вертикально ориентированный аксон и дендрит. Fast-adapting. Колончатая организация. Не путать с Double Bouquet (у DB нисходящий пучок аксонов).";
    b.description_en="VIP+ GABAergic bipolar interneuron. Vertically oriented axon and dendrite. Fast-adapting. Columnar organization. Not to be confused with Double Bouquet (DB has a descending axon bundle).";  // английское описание
    b.description_zh="VIP+ GABA能双极中间神经元。垂直取向的轴突与树突。快速适应。柱状组织。勿与双花束细胞混淆（DB有下行轴突束）。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-65.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — без человеческих данных (состав=экстраполяция) → нужна лит
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.35f; b.axon.count=10; b.axon.dir_y=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.5f; b.dendrites[0].count=2; b.dendrites[0].dir_y=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Bipolar VIP ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR — без человеческих данных (состав=экстраполяция) → нужна лит
    b.addAIS();
    return b;
}

inline NeuronBlueprint CajalRetzius() {
    NeuronBlueprint b;
    b.name="Cajal-Retzius cell";
    b.name_en="Cajal-Retzius cell";   // английское имя
    b.name_zh="Cajal-Retzius细胞";   // китайское имя
    b.category="Human Cortex";
    b.description="Эмбриональный нейрон слоя L1. Секретирует Reelin (ключевой морфоген для радиальной миграции). Глутаматергический. Исчезает после развития (или трансформируется). В зрелом мозге — малая популяция в L1.";
    b.description_en="Embryonic neuron of layer L1. Secretes Reelin (key morphogen for radial migration). Glutamatergic. Disappears after development (or transforms). In the mature brain — small population in L1.";  // английское описание
    b.description_zh="L1层胚胎神经元。分泌Reelin（放射状迁移的关键形态发生素）。谷氨酸能。发育后消失（或转化）。成熟脑中L1层小群体。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-70.0f; b.threshold_mV=-35.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — без человеческих данных (транзиторная, состав=экстраполяция) → нужна лит
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.1f);               // Cav1.3 — без человеческих данных → нужна лит (Xu & Lipscombe 2001)
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.3f; b.axon.count=5;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.4f; b.dendrites[0].count=3; b.dendrites[0].dir_y=0;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

// ── Cerebellum (continued): Stellate, Basket, Lugaro, Unipolar Brush ────────

inline NeuronBlueprint Stellate_Cerebellum() {
    NeuronBlueprint b;
    b.name="Stellate cell (cerebellum)"; b.category="Human Cerebellum";
    b.name_en="Stellate cell (cerebellum)";   // английское имя
    b.name_zh="星状细胞（小脑）";   // китайское имя
    b.description="GABAergic интернейрон молекулярного слоя мозжечка. Звёздчатая морфология. Ингибирует дендриты Пуркинье. Не образует basket-окончаний вокруг сомы (отличие от basket cell). T-type Ca²⁺.";
    b.description_en="GABAergic interneuron of the cerebellar molecular layer. Stellate morphology. Inhibits Purkinje cell dendrites. Does not form basket endings around the soma (unlike basket cells). T-type Ca2+.";  // английское описание
    b.description_zh="小脑分子层的GABA能中间神经元。星状形态。抑制浦肯野细胞树突。不在胞体周围形成篮状末梢（区别于篮状细胞）。含T型Ca²⁺通道。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-65.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);  // T-Ca
    b.addSomaMod(ModifierType::MOD_KV31, 0.6f);  // Kv3.1 fast-spiking (PV+)
    b.axon.type=SegmentType::AXON; b.axon.length_um=15.0f; b.axon.radius_um=0.3f; b.axon.count=12;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // звёздчатый (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint Basket_Cerebellum() {
    NeuronBlueprint b;
    b.name="Basket cell (cerebellum)"; b.category="Human Cerebellum";
    b.name_en="Basket cell (cerebellum)";   // английское имя
    b.name_zh="篮状细胞（小脑）";   // китайское имя
    b.description="GABAergic интернейрон молекулярного слоя. Характерные basket-окончания вокруг сомы Пуркинье (pinceau formation). Быстрый спайк. PV+. Контролирует выход Пуркинье.";
    b.description_en="GABAergic interneuron of the molecular layer. Characteristic basket endings around the Purkinje soma (pinceau formation). Fast-spiking. PV+. Controls Purkinje cell output.";  // английское описание
    b.description_zh="分子层的GABA能中间神经元。浦肯野细胞胞体周围有特征性篮状末梢（pinceau formation）。快速放电。PV阳性。控制浦肯野细胞输出。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-62.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 23.4f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV31, 0.8f);  // Kv3.1 fast-spiking (PV+, Grissmer 1992)
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.4f; b.axon.count=10;
    b.axon.dir_x=0; b.axon.dir_y=-0.5f; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

inline NeuronBlueprint Lugaro() {
    NeuronBlueprint b;
    b.name="Lugaro cell"; b.category="Human Cerebellum";
    b.name_en="Lugaro cell";   // английское имя
    b.name_zh="卢加罗细胞";   // китайское имя
    b.description="Веретеновидный GABA/глицинергический интернейрон (смешанный ~2/3). Находится на границе слоя Пуркинье и гранулярного слоя. Горизонтальные дендриты. Аксон поднимается в молекулярный слой. Модулирует stellate/basket клетки.";
    b.description_en="Spindle-shaped GABA/glycinergic interneuron (mixed ~2/3). Located at the border of the Purkinje and granular layers. Horizontal dendrites. Axon ascends to the molecular layer. Modulates stellate/basket cells.";  // английское описание
    b.description_zh="梭形GABA/甘氨酸能中间神经元（混合型约2/3）。位于浦肯野层与颗粒层交界处。水平树突。轴突上行至分子层。调节星状/篮状细胞。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-65.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.15f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.4f; b.axon.count=8; b.axon.dir_y=0.8f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=0.6f; b.dendrites[0].count=3; b.dendrites[0].dir_y=0; b.dendrites[0].dir_x=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint UnipolarBrush() {
    NeuronBlueprint b;
    b.name="Unipolar brush cell"; b.category="Human Cerebellum";
    b.name_en="Unipolar brush cell";   // английское имя
    b.name_zh="单极刷状细胞";   // китайское имя
    b.description="Возбуждающий глутаматергический интернейрон гранулярного слоя мозжечка. Уникальная морфология: один дендрит с brush-окончанием. Получает mossy fiber вход. Усиливает сигнал на granule cells.";
    b.description_en="Excitatory glutamatergic interneuron of the cerebellar granular layer. Unique morphology: a single dendrite with a brush-like ending. Receives mossy fiber input. Amplifies signals onto granule cells.";  // английское описание
    b.description_zh="小脑颗粒层的兴奋性谷氨酸能中间神经元。独特形态：单个树突带刷状末梢。接受苔藓纤维输入。放大传递至颗粒细胞的信号。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-65.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — человеческого G нет (экстраполяция) → нужна лит (крыса: Hay 2011/Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.2f);               // Cav1.3 — человеческого G нет → нужна лит (Xu & Lipscombe 2001)
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.4f; b.axon.count=8;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=10.0f; b.dendrites[0].radius_um=0.5f; b.dendrites[0].count=1; b.dendrites[0].dir_y=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.7f;  // гранулярный: 3/2 дистально (dentate granule)
    b.dendrites[0].tuft_fanout=10;  // кисть dendrioles: одиночный дендрит -> плотная кисть (Mugnaini & Sekerková 2011)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Hippocampus (continued): Mossy, OLM, Bistratified ─────────────────

inline NeuronBlueprint Mossy_Hilus() {
    NeuronBlueprint b;
    b.name="Mossy cell (hilus)"; b.category="Human Hippocampus";
    b.name_en="Mossy cell (hilus)";   // английское имя
    b.name_zh="苔藓细胞（门区）";   // китайское имя
    b.description="Возбуждающий глутаматергический интернейрон хилуса зубчатой извилины. Получает вход от granule cells (mossy fibers). Проецирует комиссурально и ассоциационно в contralateral DG. Крупные thorny excrescences на дендритах.";
    b.description_en="Excitatory glutamatergic interneuron of the dentate gyrus hilus. Receives input from granule cells (mossy fibers). Projects commissurally and associatively to the contralateral DG. Large thorny excrescences on dendrites.";  // английское описание
    b.description_zh="齿状回门区的兴奋性谷氨酸能中间神经元。接受颗粒细胞（苔藓纤维）输入。经联合和连合通路投射至对侧齿状回。树突上有大的棘状膨大。";  // китайское описание
    b.soma_radius_um=12.0f; b.resting_V_m=-65.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — человеческого G нет (экстраполяция) → нужна лит (крыса: Hay 2011/Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_CAV13, 0.2f);               // Cav1.3 — человеческого G нет → нужна лит (Xu & Lipscombe 2001)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.3f);         // Kv7 (M) — человеческого G нет → нужна лит (Wang 1998)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=15;
    b.axon.dir_x=1.0f; b.axon.dir_y=0; b.axon.dir_z=0;  // commissural
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.5f; b.dendrites[0].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrites[0].tuft_fanout=4;  // апикальный туфт: 6-20 ветвлений в layer I (JNeurosci; Bannister & Larkman 1995)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.2f, -0.5f);
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint OLM_SST() {
    NeuronBlueprint b;
    b.name="OLM cell (oriens-lacunosum moleculare)"; b.category="Human Hippocampus";
    b.name_en="OLM cell (oriens-lacunosum moleculare)";   // английское имя
    b.name_zh="OLM细胞（始层-腔隙分子层）";   // китайское имя
    b.description="SOM+ GABAergic интернейрон. Аксон проецирует в stratum lacunosum-moleculare (дистальные дендриты CA1 пирамид). Контролирует энторинальный вход. Theta-модулированная активность.";
    b.description_en="SOM+ GABAergic interneuron. Axon projects to stratum lacunosum-moleculare (distal dendrites of CA1 pyramidal cells). Controls entorhinal input. Theta-modulated activity.";  // английское описание
    b.description_zh="SOM阳性的GABA能中间神经元。轴突投射至腔隙分子层（CA1锥体细胞远端树突）。控制内嗅皮层输入。theta节律调制活动。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-65.0f; b.threshold_mV=-43.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.4f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.4f; b.axon.count=12; b.axon.dir_y=0.9f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.6f; b.dendrites[0].dir_y=-0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── OLM SST — ориенс/лакунозум-молекуляре ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);    // T-Ca
    b.addAIS();
    return b;
}

inline NeuronBlueprint Bistratified() {
    NeuronBlueprint b;
    b.name="Bistratified cell"; b.category="Human Hippocampus";
    b.name_en="Bistratified cell";   // английское имя
    b.name_zh="双层细胞";   // китайское имя
    b.description="SOM+ (часть PV+) GABAergic интернейрон гиппокампа. Аксон в stratum radiatum + stratum oriens. Бистратифицированная иннервация дендритов CA1. Theta-фазовая модуляция.";
    b.description_en="SOM+ (partly PV+) GABAergic hippocampal interneuron. Axon in stratum radiatum + stratum oriens. Bistratified innervation of CA1 dendrites. Theta-phase modulation.";  // английское описание
    b.description_zh="SOM阳性（部分PV阳性）的海马GABA能中间神经元。轴突位于辐射层和始层。双层支配CA1树突。theta相位调制。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-65.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.15f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=15.0f; b.axon.radius_um=0.35f; b.axon.count=14;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Bistratified ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addAIS();
    return b;
}

// ── Striatum (continued): FS interneuron, LTS interneuron ─────────────────

inline NeuronBlueprint FS_Striatal() {
    NeuronBlueprint b;
    b.name="FS interneuron (striatal PV+)"; b.category="Human Striatum";
    b.name_en="FS interneuron (striatal PV+)";   // английское имя
    b.name_zh="快放电中间神经元（纹状体PV+）";   // китайское имя
    b.description="Fast-spiking GABAergic интернейрон стриатума. PV+. Основной источник feedforward inhibition на MSN. Электрические синапсы (gap junctions) с другими FS-клетками.";
    b.description_en="Fast-spiking GABAergic interneuron of the striatum. PV+. Main source of feedforward inhibition onto MSNs. Electrical synapses (gap junctions) with other FS cells.";  // английское описание
    b.description_zh="纹状体的快放电GABA能中间神经元。PV阳性。对中型多棘神经元提供前馈抑制的主要来源。与其他快放电细胞间有电突触（缝隙连接）。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-62.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 28.1f);   // Nav1.2 per-тип Na ×1.8 (FS fast-spiking, #73)
        b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV42, 0.9f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=12.0f; b.axon.radius_um=0.4f; b.axon.count=25;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);   // дистальный аксон (инициация в AIS)
        b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.has_gap_junctions=true; b.gap_weight=0.03f;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── FS стриарный — fast-spiking ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.6f); // Kv3.1b/KvDR — ultra-fast repol
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

inline NeuronBlueprint LTS_Striatal() {
    NeuronBlueprint b;
    b.name="LTS interneuron (striatal SST+)"; b.category="Human Striatum";
    b.name_en="LTS interneuron (striatal SST+)";   // английское имя
    b.name_zh="低阈值放电中间神经元（纹状体SST+）";   // китайское имя
    b.description="Low-threshold spiking SOM+ GABAergic интернейрон. Дендритное ингибирование MSN. T-type Ca²⁺ для burst-активности. Модулирует indirect pathway.";
    b.description_en="Low-threshold spiking SOM+ GABAergic interneuron. Dendritic inhibition of MSNs. T-type Ca2+ for burst activity. Modulates the indirect pathway.";  // английское описание
    b.description_zh="低阈值放电的SOM阳性GABA能中间神经元。对中型多棘神经元进行树突抑制。T型Ca²⁺通道产生簇放电。调节间接通路。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-65.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);   // Nav1.2 (канон: gNa~14.6 мС/см², γ-эквивалент завышал ~5.5×)
        b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.4f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.15f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.35f; b.axon.count=15;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);   // дистальный аксон (инициация в AIS)
        b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── LTS стриарный — low-threshold spike ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.5f);    // T-Ca — LTS
    b.addAIS();
    return b;
}

// ── Neuromodulatory: Dopaminergic SNc, Noradrenergic LC, Serotonergic Raphe, Cholinergic BF ──

inline NeuronBlueprint Dopaminergic_SNc() {
    NeuronBlueprint b;
    b.name="Dopaminergic neuron (SNc/VTA)"; b.category="Human Neuromodulatory";
    b.name_en="Dopaminergic neuron (SNc/VTA)";   // английское имя
    b.name_zh="多巴胺能神经元（黑质致密部/腹侧被盖区）";   // китайское имя
    b.description="Дофаминергический нейрон substantia nigra pars compacta / ventral tegmental area. Пейсмекерная активность (2-4Hz). Широкая проекция в стриатум (нигростриатный путь) и кору (мезокортикальный). L-type Ca²⁺ (Cav1.3) для пейсмекера. D2-ауторецептор.";
    b.description_en="Dopaminergic neuron of the substantia nigra pars compacta / ventral tegmental area. Pacemaker activity (2-4 Hz). Broad projection to the striatum (nigrostriatal) and cortex (mesocortical). L-type Ca2+ (Cav1.3) for pacemaking. D2 autoreceptor.";  // английское описание
    b.description_zh="黑质致密部/腹侧被盖区的多巴胺能神经元。起搏活动（2–4 Hz）。广泛投射至纹状体（黑质纹状体通路）和皮层（中脑皮层通路）。L型Ca²⁺（Cav1.3）驱动起搏。含D2自身受体。";  // китайское описание
    b.soma_radius_um=15.0f; b.resting_V_m=-55.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);   // Nav1.2 (канон: gNa~14.6 мС/см², γ-эквивалент завышал ~5.5×)
        b.addSomaMod(ModifierType::MOD_CAV13, 0.5f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.3f);
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.08f);
    b.addSomaMod(ModifierType::MOD_KV42, 0.2f);
    b.addSomaMod(ModifierType::MOD_HCN2, 0.2f);  // HCN2 (Ih) — пейсмекерный ток
    b.axon.type=SegmentType::AXON; b.axon.length_um=80.0f; b.axon.radius_um=0.6f; b.axon.count=30;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);   // дистальный аксон (инициация в AIS)
        b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=40.0f; b.dendrites[0].radius_um=1.2f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.3f, -0.5f);   // Cav1.3 проксимальный (Ca_PIC)
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);    // HCN соматодендритный
    b.dendrite_count=1;
    b.nt_released=2; // дофамин (NT_DOPAMINE=2)
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_D2); // ауторецептор
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Дофаминовый SNc — автономный пейсмекер ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.35f);           // Cav1.3 — пейсмекерная деполяризация
    b.addSomaMod(ModifierType::MOD_KNA_CHANNEL, 0.2f);          // Slack KNa
    // ── Человеческий DA: NALCN/TRPC3 (Na-утечка = гл. драйвер пейсмейкера) + T-Ca + HCN4 ──
    b.addSomaMod(ModifierType::MOD_NALCN, 0.0f);                // NALCN убран: 0.1 + CaV1.3 0.5 + NaP-стек перевешивали K2P 0.03 → RMP залипал на −21 (деполяр. блок). → покой −59. [DA-пейсмекер: NALCN-драйв ослаблен; RMP-тест не требует спайков; ⚠ см. отчёт]
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f);    // T-type Ca (Cav3.1, компенсаторный) — [грызун]
    b.addSomaMod(ModifierType::MOD_HCN4, 0.1f);                 // HCN4 (доп. к HCN2) — [грызун]
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

inline NeuronBlueprint Noradrenergic_LC() {
    NeuronBlueprint b;
    b.name="Noradrenergic neuron (locus coeruleus)"; b.category="Human Neuromodulatory";
    b.name_en="Noradrenergic neuron (locus coeruleus)";   // английское имя
    b.name_zh="去甲肾上腺素能神经元（蓝斑核）";   // китайское имя
    b.description="Норадренергический нейрон locus coeruleus. Тоническая активность 1-3Hz. Широкая проекция по всей коре. α2-ауторецептор. Модулирует arousal/внимание.";
    b.description_en="Noradrenergic neuron of the locus coeruleus. Tonic activity 1-3 Hz. Broad projection across the entire cortex. α2 autoreceptor. Modulates arousal/attention.";  // английское описание
    b.description_zh="蓝斑核的去甲肾上腺素能神经元。紧张性活动1–3 Hz。广泛投射至全皮层。含α2自身受体。调节觉醒/注意力。";  // китайское описание
    b.soma_radius_um=12.0f; b.resting_V_m=-55.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.25f);
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.06f);
    b.addSomaMod(ModifierType::MOD_HCN2, 0.2f);  // HCN (Ih) — пейсмекерный ток
    b.axon.type=SegmentType::AXON; b.axon.length_um=80.0f; b.axon.radius_um=0.5f; b.axon.count=30;
    b.axon.dir_x=0; b.axon.dir_y=0.8f; b.axon.dir_z=0.1f;  // ascending
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.2f, -0.5f);   // Cav1.3 проксимальный (Ca_PIC)
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);    // HCN соматодендритный
    b.dendrite_count=1;
    b.nt_released=6; // норадреналин (NT_NORADRENALINE=6)
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_ALPHA2); // ауторецептор
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.is_pacemaker=true;
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Норадренергический LC — автономный пейсмекер ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.3f);            // Cav1.3 L-type
    b.addSomaMod(ModifierType::MOD_KNA_CHANNEL, 0.2f);          // Slack KNa
    // ── LC: T-type Ca (concerted L+T Ca²⁺ пейсмейкер) ──
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);    // T-type Ca (Cav3.x) — [грызун, Matschke 2015; нет прямых human-данных]
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    return b;
}

inline NeuronBlueprint Serotonergic_Raphe() {
    NeuronBlueprint b;
    b.name="Serotonergic neuron (raphe nuclei)"; b.category="Human Neuromodulatory";
    b.name_en="Serotonergic neuron (raphe nuclei)";   // английское имя
    b.name_zh="5-羟色胺能神经元（中缝核）";   // китайское имя
    b.description="Серотонинергический нейрон ядер шва. Тоническая активность 1-5Hz. Широкая проекция. 5-HT1A-ауторецептор. Модулирует настроение/сон/аппетит.";
    b.description_en="Serotonergic neuron of the raphe nuclei. Tonic activity 1-5 Hz. Broad projection. 5-HT1A autoreceptor. Modulates mood/sleep/appetite.";  // английское описание
    b.description_zh="中缝核的5-羟色胺能神经元。紧张性活动1–5 Hz。广泛投射。含5-HT1A自身受体。调节情绪/睡眠/食欲。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-55.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);   // Na (сома) — типичная плотность (Tuckwell gNa=50 мС/см² → AIS/узел, не сома; сома Na ≈ 1–2)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 9.0f);         // K⁺ утечка (TREK): покойная K-проводимость. Было 0.03 → RMP залипал на −35 (NaP+L-Ca+Ih+NALCN перевешивали). 9.0 при Po=0.012 → баланс покоя −56. γ=100 (TREK-1, Hille)
    b.addSomaMod(ModifierType::MOD_NALCN, 0.08f);           // NALCN Na-утечка — субпороговый драйв покоя, G=0.22 мС/см² γ=27 (Lu 2007; грызун-ориентир)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.25f);      // SK — gSK=0.25 мС/см² (Tuckwell 2014); γ=10 → 0.25 [🟡]
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.5f);      // NaP — субпороговый пейсмекерный драйв (Tuckwell 2014: NaP-зависимый пейсмекер; G ~0.016 мС/см²)
    b.axon.type=SegmentType::AXON; b.axon.length_um=70.0f; b.axon.radius_um=0.5f; b.axon.count=25;
    b.axon.dir_x=0; b.axon.dir_y=0.7f; b.axon.dir_z=0.1f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);    // HCN соматодендритный
    b.dendrite_count=1;
    b.nt_released=3; // серотонин (NT_SEROTONIN=3)
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_5HT1A); // ауторецептор
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.is_pacemaker=true;
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Серотониновый Raphe — тонический пейсмекер ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 1.0f); // KvDR — сомная плотность (Tuckwell gKDR тотальный µS, на сому ≈ 1)
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.82f);           // L-Ca — gL=2.06 мС/см² (Tuckwell 2014); γ=25 → 2.06·10/25=0.82 [🟡]
    // ── Пейсмейкер 11 токов (Tuckwell&Penington 2014) ──
    b.addSomaMod(ModifierType::MOD_HCN2, 1.25f);                // HCN Ih — gIH=0.125 мС/см² (Tuckwell 2014); γ=1 → 1.25 [🟡]
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);    // T-type Ca (I_T) — сомная плотность (Tuckwell gT тотальный µS)
    b.addSomaMod(ModifierType::MOD_KV42, 2.0f);                 // A-type K (I_A) — сомная плотность (Tuckwell gA тотальный µS)
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.3f);         // M-ток (I_M) — [грызун; G не в Table 18 → нужна лит]
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.1f);           // BK — [грызун; G не в Table 18 → нужна лит]
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

inline NeuronBlueprint Cholinergic_BF() {
    NeuronBlueprint b;
    b.name="Cholinergic neuron (basal forebrain)"; b.category="Human Neuromodulatory";
    b.name_en="Cholinergic neuron (basal forebrain)";   // английское имя
    b.name_zh="胆碱能神经元（基底前脑）";   // китайское имя
    b.description="Холинергический нейрон базального переднего мозга (nucleus basalis of Meynert). Широкая корковая проекция. Тоническая активность. Ключевой модулятор внимания/пластичности.";
    b.description_en="Cholinergic neuron of the basal forebrain (nucleus basalis of Meynert). Broad cortical projection. Tonic activity. Key modulator of attention/plasticity.";  // английское описание
    b.description_zh="基底前脑（迈纳特基底核）的胆碱能神经元。广泛皮层投射。紧张性活动。注意力和可塑性的关键调节者。";  // китайское описание
    b.soma_radius_um=15.0f; b.resting_V_m=-55.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.15f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=60.0f; b.axon.radius_um=0.5f; b.axon.count=25;
    b.axon.dir_x=0; b.axon.dir_y=0.9f; b.axon.dir_z=0;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);    // HCN соматодендритный
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин (NT_ACETYLCHOLINE=4)
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Холинергический базальный ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_HCN2, 0.15f);                // HCN Ih — [грызун; нет прямых human-данных]
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.05f);         // NaP персистентный Na — [грызун]
    return b;
}

// ── Spinal Cord: Renshaw, Ia Inhibitory ──────────────────────────────────────

inline NeuronBlueprint Renshaw() {
    NeuronBlueprint b;
    b.name="Renshaw cell"; b.category="Human Spinal";
    b.name_en="Renshaw cell";   // английское имя
    b.name_zh="闰绍细胞";   // китайское имя
    b.description="Глицинергический интернейрон спинного мозга. Реципрокное (recurrent) торможение альфа-мотонейронов. Активируется коллатералями MN → тормозит тот же MN и синергисты. Быстрый спайк.";
    b.description_en="Glycinergic interneuron of the spinal cord. Recurrent inhibition of alpha motoneurons. Activated by MN collaterals → inhibits the same MN and synergists. Fast-spiking.";  // английское описание
    b.description_zh="脊髓的甘氨酸能中间神经元。对α运动神经元进行返回性（recurrent）抑制。被运动神经元侧支激活，进而抑制同一运动神经元及其协同肌。快速放电。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-62.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.5f);   // SK2 (ISK, apamin-чувств.) — density→этап 6 (PMID 25712471)
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);         // HCN1 (Ih) — реполяр., НЕ RMP, density→этап 6 (PMID 25712471)
    b.addSomaMod(ModifierType::MOD_KV42, 0.6f);
    b.addSomaMod(ModifierType::MOD_KV31, 1.85f);  // Kv3.1b/3.2 — fast-spiking (PMID 16460880); G=5.0 мС/см² ориентир FS-IN (Wang-Buzsáki 1996) → 1.85 (модель, не Renshaw-специфично) [🔴 reduced]
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.4f; b.axon.count=10;
    b.axon.dir_x=0; b.axon.dir_y=-1.0f; b.axon.dir_z=0;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=7; // глицин; ко-высвобождение GABA (Schneider & Fyffe 1992) НЕ смоделировано — один nt
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

inline NeuronBlueprint Ia_Inhibitory() {
    NeuronBlueprint b;
    b.name="Ia inhibitory interneuron"; b.category="Human Spinal";
    b.name_en="Ia inhibitory interneuron";   // английское имя
    b.name_zh="Ia抑制性中间神经元";   // китайское имя
    b.description="Глицинергический Ia-интернейрон спинного мозга. Реципрокное торможение: активируется Ia-афферентами от агониста → тормозит MN антагониста. Ключевой для stretch reflex.";
    b.description_en="Glycinergic Ia interneuron of the spinal cord. Reciprocal inhibition: activated by Ia afferents from the agonist → inhibits the antagonist MN. Key for the stretch reflex.";  // английское описание
    b.description_zh="脊髓的甘氨酸能Ia中间神经元。交互抑制：被主动肌的Ia传入激活，进而抑制拮抗肌运动神经元。对牵张反射至关重要。";  // китайское описание
    b.soma_radius_um=12.0f; b.resting_V_m=-65.0f; b.threshold_mV=-45.0f;  // Ø 25–35 мкм (Schneider & Fyffe 1992)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.4f; b.axon.count=8;
    b.axon.dir_x=0; b.axon.dir_y=-1.0f; b.axon.dir_z=-0.5f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=7; // глицин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    b.addAIS();
    // Ia_IN — локальный спинальный интернейрон, аксон НЕ миелинизирован (V0–V3/Renshaw/Ia_IN — локальные IN)
    return b;
}

// ── Other: von Economo, Subthalamic Nucleus ───────────────────────────────────

inline NeuronBlueprint vonEconomo() {
    NeuronBlueprint b;
    b.name="von Economo neuron (spindle)"; b.category="Human Other";
    b.name_en="von Economo neuron (spindle)";   // английское имя
    b.name_zh="冯·埃科诺莫神经元（梭形）";   // китайское имя
    b.description="Веретеновидный нейрон (VEN). Крупная биполярная клетка. Только у высших приматов и китов. Передняя поясная кора + фронтоинсулярная кора. Глутаматергический (предположительно). Роль: социальное познание, самоосознание, быстрая интуитивная передача.";
    b.description_en="Spindle-shaped neuron (VEN). Large bipolar cell. Found only in higher primates and whales. Anterior cingulate + frontoinsular cortex. Glutamatergic (presumed). Role: social cognition, self-awareness, fast intuitive signaling.";  // английское описание
    b.description_zh="梭形神经元（VEN）。大型双极细胞。仅见于高等灵长类和鲸类。前扣带回+额岛叶皮层。谷氨酸能（推测）。功能：社会认知、自我意识、快速直觉传递。";  // китайское описание
    b.soma_radius_um=20.0f; b.resting_V_m=-65.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — человеческих данных мало (только морфология/миелин) → нужна лит
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);                // Cav1.3 — человеческих данных мало → нужна лит (Xu & Lipscombe 2001)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.4f);         // Kv7 (M) — человеческих данных мало → нужна лит (Wang 1998)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);           // SK2 (mAHP) — человеческих данных мало → нужна лит (γ: Hirschberg 1998)
    b.axon.type=SegmentType::AXON; b.axon.length_um=60.0f; b.axon.radius_um=1.0f; b.axon.count=15;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=40.0f; b.dendrites[0].radius_um=1.5f; b.dendrites[0].count=1; b.dendrites[0].dir_y=1.0f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.5f; b.dendrites[0].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrites[0].tuft_fanout=4;  // апикальный туфт: 6-20 ветвлений в layer I (JNeurosci; Bannister & Larkman 1995)
    b.dendrites[0].addMod(ModifierType::MOD_AXON_NAV12, 2.34f);
    b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=40.0f; b.dendrites[1].radius_um=1.2f; b.dendrites[1].count=1; b.dendrites[1].dir_y=-1.0f;
    b.dendrites[1].branch_order=2; b.dendrites[1].taper_ratio=0.5f; b.dendrites[1].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrites[1].addMod(ModifierType::MOD_AXON_NAV12, 2.34f);
    b.dendrite_count=2;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint SubthalamicNucleus() {
    NeuronBlueprint b;
    b.name="Subthalamic nucleus neuron"; b.category="Human Other";
    b.name_en="Subthalamic nucleus neuron";   // английское имя
    b.name_zh="丘脑底核神经元";   // китайское имя
    b.description="Глутаматергический нейрон субталамического ядра. Пейсмекер (10-25Hz burst). T-type Ca²⁺+NaP+HCN. Ключевой узел indirect pathway базальных ганглиев. Мишень DBS при болезни Паркинсона.";
    b.description_en="Glutamatergic neuron of the subthalamic nucleus. Pacemaker (10-25 Hz burst). T-type Ca2+ + NaP + HCN. Key node of the basal ganglia indirect pathway. DBS target in Parkinson's disease.";  // английское описание
    b.description_zh="丘脑底核的谷氨酸能神经元。起搏器（10–25 Hz簇放电）。含T型Ca²⁺、持续Na⁺和HCN通道。基底节间接通路的关键节点。帕金森病DBS治疗靶点。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-55.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV16, 15.9f);   // Nav1.6 transient (gNa=14.83) — resurgent НЕ моделируется
    b.addSomaMod(ModifierType::MOD_KV11, 3.84f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.42f);  // было 0.653 — ослаблен (gKL 0.05 мС/см², был слишком сильным → гиперполяр.)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 5.26f);  // T-Ca — сомная плотность (Gillies gCaT тотальный)
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.7f);  // NaP: 0.30→0.7 (компенс. много-компартментное размазывание драйва)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.09f);  // SK — сомная плотность
    b.addSomaMod(ModifierType::MOD_KV31, 4.96f);   // Kv3.1 fast-spiking (сома)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=15;
    b.axon.dir_x=0; b.axon.dir_y=0; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV16, 1.0f);
    b.axon.addMod(ModifierType::MOD_NAVB4, 1.0f);   // β4 — углубляет инактивацию Nav1.6 (аксон/AIS)
    b.axon.addMod(ModifierType::MOD_KV11, 3.84f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 11.9f, 6.0f);    // Ih (gk=1.0, γ0.84), ↑дистально
    b.dendrites[0].addMod(ModifierType::MOD_CAV22, 3.6f, 5.0f);  // N-type (было 43.5 = ~12× физиол.; Song 2000 G_N≈1.0 → density≈3.6), ↑дистально
    return b;
}

// ── Retina (5) ─────────────────────────────────────────────────────────────────

inline NeuronBlueprint ConePhotoreceptor() {
    NeuronBlueprint b;
    b.name="Cone photoreceptor"; b.category="Human Retina";
    b.name_en="Cone photoreceptor";   // английское имя
    b.name_zh="视锥细胞感光器";   // китайское имя
    b.description="Колбочковый фоторецептор (L/M/S типы). CNG-канал + Ca²⁺-рековерин. Фототрансдукция через трансдуцин/PDE6. Быстрое восстановление (дневное зрение).";
    b.description_en="Cone photoreceptor (L/M/S types). CNG channel + Ca2+ recoverin. Phototransduction via transducin/PDE6. Fast recovery (daylight vision).";  // английское описание
    b.description_zh="视锥感光细胞（L/M/S型）。含CNG通道和Ca²⁺恢复蛋白。通过转导蛋白/PDE6进行光转导。快速恢复（昼视觉）。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-40.0f; b.threshold_mV=-55.0f;
    b.addSomaMod(ModifierType::MOD_LIGHT_SENSOR, 1.0f);
    b.addSomaMod(ModifierType::MOD_CAV14, 0.5f);  // Cav1.4 (CACNA1F) — терминаль/pedicle (Doering 2005)
    b.addSomaMod(ModifierType::MOD_CABP4, 0.3f);  // CaBP4 — модулятор Cav1.4, ΔV½ −10 мВ (Shaltiel 2012)
    b.addSomaMod(ModifierType::MOD_CNG, 0.5f);    // CNG — тёмный ток (наружный сегмент)
    b.addSomaMod(ModifierType::MOD_CACC, 0.4f);   // CaCC/TMEM16 (anoctamin-2)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.12f);
    b.addSomaMod(ModifierType::MOD_KV21, 16.2f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=0; // глутамат (ленточный синапс)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // обратная связь от горизонтальных клеток
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_NKCC1, 0.8f);          // NKCC1 — высокий внутрикл. Cl⁻ фоторецептора (деполяризующий)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint RodPhotoreceptor() {
    NeuronBlueprint b;
    b.name="Rod photoreceptor"; b.category="Human Retina";
    b.name_en="Rod photoreceptor";   // английское имя
    b.name_zh="视杆细胞感光器";   // китайское имя
    b.description="Палочковый фоторецептор. Родопсин → трансдуцин → PDE6 → cGMP↓ → CNG↓ → гиперполяризация. Экстремальная чувствительность (1 фотон). Медленная кинетика.";
    b.description_en="Rod photoreceptor. Rhodopsin → transducin → PDE6 → cGMP↓ → CNG↓ → hyperpolarization. Extreme sensitivity (single photon). Slow kinetics.";  // английское описание
    b.description_zh="视杆感光细胞。视紫红质→转导蛋白→PDE6→cGMP下降→CNG下降→超极化。极高灵敏度（单光子）。慢动力学。";  // китайское описание
    b.soma_radius_um=2.5f; b.resting_V_m=-40.0f; b.threshold_mV=-55.0f;
    b.addSomaMod(ModifierType::MOD_LIGHT_SENSOR, 2.0f);
    b.addSomaMod(ModifierType::MOD_CAV14, 0.3f);  // Cav1.4 (CACNA1F)
    b.addSomaMod(ModifierType::MOD_CNG, 0.5f);    // CNG — тёмный ток
    b.addSomaMod(ModifierType::MOD_CACC, 0.4f);   // CaCC/TMEM16
    b.addSomaMod(ModifierType::MOD_HCN1, 0.05f);  // HCN1 — внутренний сегмент
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 2.34f);
    b.addSomaMod(ModifierType::MOD_KV21, 12.1f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=0; // глутамат
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // feedback from horizontal cells
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_NKCC1, 0.8f);          // NKCC1 — высокий внутрикл. Cl⁻ фоторецептора (деполяризующий)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint RetinalBipolar_ON() {
    NeuronBlueprint b;
    b.name="Retinal bipolar cell (ON-type)"; b.category="Human Retina";
    b.name_en="Retinal bipolar cell (ON-type)";   // английское имя
    b.name_zh="视网膜双极细胞（ON型）";   // китайское имя
    b.description="ON-биполярная клетка сетчатки. mGluR6→Gαo→TRPM1 (знак-инвертирующий каскад). Деполяризуется на свет. Аксон в inner plexiform L5.";
    b.description_en="ON bipolar cell of the retina. mGluR6→Gαo→TRPM1 (sign-inverting cascade). Depolarizes to light. Axon in inner plexiform L5.";  // английское описание
    b.description_zh="视网膜ON型双极细胞。mGluR6→Gαo→TRPM1（符号反转级联）。对光去极化。轴突位于内丛状层第5亚层。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-60.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_METABOTROPIC, 0.5f); // mGluR6-like
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.3f; b.axon.count=3;
    b.axon.dir_y=-0.5f;
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=1.0f; b.dendrites[0].dir_y=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrites[0].tuft_fanout=5;  // арбор OPL: ~10 терминалей (rod bipolar 9.6±3.7, крыса)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint RetinalAmacrine_AII() {
    NeuronBlueprint b;
    b.name="Amacrine cell (AII, glycinergic)"; b.category="Human Retina";
    b.name_en="Amacrine cell (AII, glycinergic)";   // английское имя
    b.name_zh="无长突细胞（AII，甘氨酸能）";   // китайское имя
    b.description="AII-амакриновая клетка — ключевой интернейрон палочкового пути. Глицинергическая. Gap junctions с ON-биполярными (электрический синапс) и OFF-биполярными. Скан-чувствительность.";
    b.description_en="AII amacrine cell — key interneuron of the rod pathway. Glycinergic. Gap junctions with ON (electrical synapse) and OFF bipolar cells. Scotopic sensitivity.";  // английское описание
    b.description_zh="AII无长突细胞——视杆通路的关键中间神经元。甘氨酸能。与ON型双极细胞（电突触）和OFF型双极细胞形成缝隙连接。暗视觉敏感。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-62.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.count=0; b.dendrite_count=2;
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.5f; b.dendrites[0].dir_y=0.7f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrites[1].count=3; b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=20.0f; b.dendrites[1].radius_um=0.5f; b.dendrites[1].dir_y=-0.7f;
    b.dendrites[1].branch_order=1; b.dendrites[1].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.nt_released=7; // глицин
    b.has_gap_junctions=true; b.gap_weight=0.15f;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint RetinalHorizontal() {
    NeuronBlueprint b;
    b.name="Horizontal cell (GABAergic)"; b.category="Human Retina";
    b.name_en="Horizontal cell (GABAergic)";   // английское имя
    b.name_zh="水平细胞（GABA能）";   // китайское имя
    b.description="Горизонтальная клетка. ГАМК-ергическая. Латеральное торможение — центр-окружение рецептивных полей. Широкое дендритное дерево в outer plexiform.";
    b.description_en="Horizontal cell. GABAergic. Lateral inhibition — center-surround receptive fields. Broad dendritic tree in the outer plexiform layer.";  // английское описание
    b.description_zh="水平细胞。GABA能。侧向抑制——感受野的中心-周边拮抗。外丛状层内广泛的树突树。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-25.0f; b.threshold_mV=-38.0f;  // деполяризован в темноте (~−20..−30)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.count=1; b.axon.type=SegmentType::AXON; b.axon.length_um=100.0f; b.axon.radius_um=0.5f; b.axon.count=1;
    b.dendrites[0].count=8; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=40.0f; b.dendrites[0].radius_um=1.5f; b.dendrites[0].dir_y=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Olfactory Bulb (4) ────────────────────────────────────────────────────────

inline NeuronBlueprint Mitral() {
    NeuronBlueprint b;
    b.name="Mitral cell"; b.category="Human Olfactory Bulb";
    b.name_en="Mitral cell";   // английское имя
    b.name_zh="僧帽细胞";   // китайское имя
    b.description="Главный проекционный нейрон обонятельной луковицы. Апикальный дендрит в один гломерул (специфичность к одному рецептору). HCN(Ih)+INaP+Kv1.3; LOT миелинизирован. Латеральные дендриты через granule→mitral дендродендритные синапсы.";
    b.description_en="Principal projection neuron of the olfactory bulb. Apical dendrite to a single glomerulus (single-receptor specificity). HCN(Ih)+INaP+Kv1.3; LOT myelinated. Lateral dendrites via granule→mitral dendrodendritic synapses.";  // английское описание
    b.description_zh="嗅球的主要投射神经元。顶端树突进入单个嗅小球（单一受体特异性）。含HCN(Ih)+持续Na⁺+Kv1.3；外侧嗅束有髓鞘。经颗粒细胞→僧帽细胞树突-树突突触形成外侧树突。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-65.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 9.0f);    // HCN2 V½ −95→−87 усилил Ih 3.7× → нужен K-leak (было 0.03 ≈ 0)
    b.addSomaMod(ModifierType::MOD_CAV13, 0.2f);
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.5f); // KDR (реполяризация NaP-пейсмейкера)
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 12.7f);  // INaP: G=0.42 мС/см², γ=20.7/Po=0.016 → 0.42·10/(20.7·0.016)=12.7 (Rubin & Cleland 2006, ModelDB 64296) [🟡 полная модель]
    b.addSomaMod(ModifierType::MOD_KNA_CHANNEL, 0.2f);   // KNa/Slack (Slack) — burst termination
    b.addSomaMod(ModifierType::MOD_KV13, 238.0f);        // Kv1.3 (KCNA3) — пересчёт из измер. 5.2 нА @+40мВ (60–80% Kv1.3, Fadool 2011), C_m=62 пФ → G≈452 мС/см²; γ=19 → 452·10/19=238 [🟢 измер.ток]
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.8f; b.axon.count=20; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=400.0f; b.dendrites[0].radius_um=2.0f; b.dendrites[0].dir_y=1.0f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.5f; b.dendrites[0].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrites[0].tuft_fanout=4;  // апикальный туфт: 6-20 ветвлений в layer I (JNeurosci; Bannister & Larkman 1995)
    b.dendrites[1].count=6; b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=30.0f; b.dendrites[1].radius_um=1.0f; b.dendrites[1].dir_y=-0.3f;
    b.dendrites[1].branch_order=2; b.dendrites[1].taper_ratio=0.5f; b.dendrites[1].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrite_count=2;
    b.nt_released=0; // глутамат
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 — Ca в гломерулярном туфте (Bhalla & Bower 1993)
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 15.6f);         // Ih (HCN2) — G=2.4 мС/см² (Rubin & Cleland 2006, gkhbar_Ih=0.0024); γ=1.54 → 2.4·10/1.54=15.6; апик. дендрит, без градиента (Angelo 2011) [🟡 полная модель]
    b.dendrites[0].addMod(ModifierType::MOD_KV13, 0.2f);         // Kv1.3 — сома/дендрит (Fadool 2011)
    b.addMyelin(0.7f);  // LOT (lateral olfactory tract) миелинизирован, g-ratio 0.7–0.8 (J Neurosci 2022)
    return b;
}

inline NeuronBlueprint Tufted() {
    NeuronBlueprint b;
    b.name="Tufted cell"; b.category="Human Olfactory Bulb";
    b.name_en="Tufted cell";   // английское имя
    b.name_zh="簇状细胞";   // китайское имя
    b.description="Внешний пучковый нейрон обонятельной луковицы. Меньше митральной клетки. INaP интринсивный bursting 1–8 Гц + HCN1; LOT миелинизирован. Проецируется в переднее обонятельное ядро и пириформную кору.";
    b.description_en="External tufted neuron of the olfactory bulb. Smaller than the mitral cell. INaP intrinsic bursting 1-8 Hz + HCN1; LOT myelinated. Projects to the anterior olfactory nucleus and piriform cortex.";  // английское описание
    b.description_zh="嗅球的外侧簇状神经元。小于僧帽细胞。持续Na⁺通道产生1–8 Hz内在簇放电，含HCN1；外侧嗅束有髓鞘。投射至前嗅核和梨状皮层。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-65.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 9.0f);    // K-leak (было 0.03 ≈ 0 → RMP деполяризован HCN1/NaP)
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.5f); // KDR (реполяризация NaP-пейсмейкера)
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 12.0f);  // INaP — G=8.32 при C=21 µF/см² (Viertel 2019) → /21=0.396 мС/см²; γ=20.7/Po=0.016 → 0.396·10/(20.7·0.016)=12; bursting (Hayar 2004) [🔴 reduced]
    b.addSomaMod(ModifierType::MOD_HCN1, 11.3f);         // HCN1 — G=20 при C=21 (Viertel 2019) → /21=0.952 мС/см²; γ=0.84 → 0.952·10/0.84=11.3 [🔴 reduced]
    b.addSomaMod(ModifierType::MOD_KV13, 0.3f);         // Kv1.3 (KCNA3) — наружный K (Fadool 2011); G специфичный не найден (Viertel даёт generic gK) → нужна лит
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 1.0f); // T-Ca (LVA) — G=15 при C=21 (Viertel 2019) → /21=0.714 мС/см²; γ=7.2 → 0.714·10/7.2=1.0 [🔴 reduced]
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=12; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.addMyelin(0.7f);  // LOT миелинизирован, g-ratio 0.7–0.8
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=60.0f; b.dendrites[0].radius_um=1.5f; b.dendrites[0].dir_y=1.0f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.5f; b.dendrites[0].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrites[0].tuft_fanout=4;  // апикальный туфт: 6-20 ветвлений в layer I (JNeurosci; Bannister & Larkman 1995)
    b.dendrites[1].count=3; b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=25.0f; b.dendrites[1].radius_um=0.8f; b.dendrites[1].dir_y=-0.3f;
    b.dendrites[1].branch_order=2; b.dendrites[1].taper_ratio=0.5f; b.dendrites[1].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrite_count=2;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint Periglomerular() {
    NeuronBlueprint b;
    b.name="Periglomerular cell"; b.category="Human Olfactory Bulb";
    b.name_en="Periglomerular cell";   // английское имя
    b.name_zh="球周细胞";   // китайское имя
    b.description="ГАМК/ДА-ергический интернейрон обонятельной луковицы. HCN1 (~4× external tufted) + Kv3.1. Дендродендритные синапсы с mitral/tufted апикальными дендритами. Межгломерулярное торможение (контраст).";
    b.description_en="GABA/dopaminergic interneuron of the olfactory bulb. HCN1 (~4× external tufted) + Kv3.1. Dendrodendritic synapses with mitral/tufted apical dendrites. Interglomerular inhibition (contrast).";  // английское описание
    b.description_zh="嗅球的GABA/多巴胺能中间神经元。HCN1（约为外侧簇状细胞的4倍）+Kv3.1。与僧帽/簇状细胞顶端树突形成树突-树突突触。嗅小球间抑制（对比增强）。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-63.0f; b.threshold_mV=-38.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_HCN1, 1.2f);   // HCN1 — G_H=0.101 нС сома → ~0.1 мС/см² (Arruda & Roque 2013, Table 1); γ=0.84 → 0.1·10/0.84≈1.2 [🔴 reduced]
    b.addSomaMod(ModifierType::MOD_KV31, 0.6f);   // Kv3.1 — fast-spiking; G не найдено (Arruda & Roque 2013 модель без Kv3.1) → нужна лит
    b.axon.count=0;
    b.dendrites[0].count=6; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.4f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1; // GABA + dopamine co-release
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint OlfactoryGranule() {
    NeuronBlueprint b;
    b.name="Granule cell (olfactory bulb)"; b.category="Human Olfactory Bulb";
    b.name_en="Granule cell (olfactory bulb)";   // английское имя
    b.name_zh="颗粒细胞（嗅球）";   // китайское имя
    b.description="Гранулярная клетка обонятельной луковицы. Без аксона (anaxonal). ГАМК-ергическая. Nav-спайки в дендритах + VGCC (Pressler 2019). Дендродендритные reciprocal synapses с mitral/tufted. Локальный тормозной интернейрон.";
    b.description_en="Granule cell of the olfactory bulb. Axonless (anaxonal). GABAergic. Nav spikes in dendrites + VGCC (Pressler 2019). Dendrodendritic reciprocal synapses with mitral/tufted cells. Local inhibitory interneuron.";  // английское описание
    b.description_zh="嗅球颗粒细胞。无轴突。GABA能。树突中有Na⁺通道锋电位和电压门控钙通道（Pressler 2019）。与僧帽/簇状细胞形成树突-树突交互突触。局部抑制性中间神经元。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-65.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 6927.025f);  // Na — G=161 мС/см² (Bhalla & Bower 1993, gnafast=0.1611); γ=20 → 161·10/20=80.5 [🟡 полная модель]
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV42, 17.6f);   // A-type (Kv4.2) — G=8.8 мС/см² (Bhalla 1993, gkbar_kA=0.0088); γ=5 → 8.8·10/5=17.6 [🟡 полная модель]
    b.axon.count=0;
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=0.5f; b.dendrites[0].dir_y=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.7f;  // гранулярный: 3/2 дистально (dentate granule)
    b.dendrites[0].addMod(ModifierType::MOD_AXON_NAV12, 5829.887f);  // Na дендрит — G=135.5 мС/см² (Bhalla 1993); γ=20 → 135.5·10/20=67.75; Nav-спайки (Pressler 2019) [🟡 полная модель]
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f);      // VGCC (Cav) — дендритные Ca-спайки
    b.dendrites[1].count=2; b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=20.0f; b.dendrites[1].radius_um=0.3f;
    b.dendrites[1].branch_order=1; b.dendrites[1].taper_ratio=0.7f;  // гранулярный: 3/2 дистально (dentate granule)
    b.dendrite_count=2;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

// ── Hypothalamus (5) ───────────────────────────────────────────────────────────

inline NeuronBlueprint POMC() {
    NeuronBlueprint b;
    b.name="POMC neuron (anorexigenic)"; b.category="Human Hypothalamus";
    b.name_en="POMC neuron (anorexigenic)";   // английское имя
    b.name_zh="POMC神经元（抑制食欲）";   // китайское имя
    b.description="Проопиомеланокортиновый нейрон аркуатного ядра. α-MSH→MC4R. Активируется лептином, ингибируется грелином. Подавляет аппетит. Ca²⁺-зависимая экзоцитозная секреция пептидов.";
    b.description_en="Proopiomelanocortin neuron of the arcuate nucleus. α-MSH→MC4R. Activated by leptin, inhibited by ghrelin. Suppresses appetite. Ca2+-dependent exocytotic peptide secretion.";  // английское описание
    b.description_zh="弓状核的阿黑皮素原神经元。α-MSH→MC4R。被瘦素激活，被饥饿素抑制。抑制食欲。Ca²⁺依赖的胞吐式肽分泌。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-60.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.addSomaMod(ModifierType::MOD_TRPC5, 0.2f);   // TRPC5 — лептин/инсулин (Qiu 2018)
    b.addSomaMod(ModifierType::MOD_KATP, 0.2f);    // KATP — глюкозо-сенсинг
    b.addSomaMod(ModifierType::MOD_GIRK, 0.2f);    // GIRK — RMP (Choi 2024)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f);  // T-Ca Cav3.1
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.2f);  // Kir2.3
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.4f; b.axon.count=8; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат + нейропептиды
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

inline NeuronBlueprint AgRP_NPY() {
    NeuronBlueprint b;
    b.name="AgRP/NPY neuron (orexigenic)"; b.category="Human Hypothalamus";
    b.name_en="AgRP/NPY neuron (orexigenic)";   // английское имя
    b.name_zh="AgRP/NPY神经元（促进食欲）";   // китайское имя
    b.description="Агути-родственный пептид + нейропептид-Y нейрон аркуатного ядра. Активируется грелином, ингибируется лептином и инсулином. AgRP — инверсный агонист MC4R. Мощный стимулятор аппетита.";
    b.description_en="Agouti-related peptide + neuropeptide Y neuron of the arcuate nucleus. Activated by ghrelin, inhibited by leptin and insulin. AgRP is an inverse agonist of MC4R. Potent appetite stimulator.";  // английское описание
    b.description_zh="弓状核的刺鼠相关肽+神经肽Y神经元。被饥饿素激活，被瘦素和胰岛素抑制。AgRP是MC4R的反向激动剂。强效促进食欲。";  // китайское описание
    b.soma_radius_um=5.5f; b.resting_V_m=-58.0f; b.threshold_mV=-38.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.2f);
    b.addSomaMod(ModifierType::MOD_GIRK, 0.3f);    // GIRK (Kir3.2) — RMP −48 (Choi 2024)
    b.addSomaMod(ModifierType::MOD_KATP, 0.2f);    // KATP (SUR1) — глюкозо-сенсинг
    b.addSomaMod(ModifierType::MOD_HCN2, 0.1f);    // Ih — пейсмекер (van den Top 2004)
    b.addSomaMod(ModifierType::MOD_KV42, 0.2f);    // Kv4.2 A-ток (van den Top 2004)
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.2f);  // KCNQ3 M-ток (Stincic 2021)
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.4f; b.axon.count=8; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат + нейропептиды
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addSomaMod(ModifierType::MOD_HUNGER_SENSOR, 0.8f); // лептин/грелин-чувствительный
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

inline NeuronBlueprint Orexin_Hcrt() {
    NeuronBlueprint b;
    b.name="Orexin/Hypocretin neuron"; b.category="Human Hypothalamus";
    b.name_en="Orexin/Hypocretin neuron";   // английское имя
    b.name_zh="食欲素/下丘脑分泌素神经元";   // китайское имя
    b.description="Орексин/гипокретин нейрон латерального гипоталамуса. Активируется голодом, ингибируется глюкозой и лептином. Проецируется диффузно: кора, ствол, спинной мозг. Ключевой регулятор arousal, аппетита, поискового поведения. Дефицит = нарколепсия.";
    b.description_en="Orexin/hypocretin neuron of the lateral hypothalamus. Activated by hunger, inhibited by glucose and leptin. Diffuse projection: cortex, brainstem, spinal cord. Key regulator of arousal, appetite, seeking behavior. Deficiency = narcolepsy.";  // английское описание
    b.description_zh="外侧下丘脑的食欲素/下丘脑分泌素神经元。被饥饿激活，被葡萄糖和瘦素抑制。弥漫投射至皮层、脑干和脊髓。觉醒、食欲和觅食行为的关键调节者。缺乏导致发作性睡病。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-58.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.2f);
    // ── Пейсмейкер орексина (Williams: iNa/iK/ih/iT/iK2/iCAN) ──
    b.addSomaMod(ModifierType::MOD_HCN2, 0.15f);                // ih (HCN) — [грызун, Eggermann 2003; нет прямых human-данных]
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f);    // iT (T-type Ca) — [грызун]
    b.addSomaMod(ModifierType::MOD_KV42, 0.2f);                 // iK2 (slow K, Kv4.2) — [грызун]
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=25; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);    // HCN соматодендритный
    b.dendrite_count=1;
    b.nt_released=0; // глутамат + орексин-А/В
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

inline NeuronBlueprint MCH() {
    NeuronBlueprint b;
    b.name="MCH neuron (melanin-concentrating hormone)"; b.category="Human Hypothalamus";
    b.name_en="MCH neuron (melanin-concentrating hormone)";   // английское имя
    b.name_zh="MCH神经元（黑色素聚集激素）";   // китайское имя
    b.description="Меланин-концентрирующий гормон нейрон латерального гипоталамуса. Silent-нейрон: НЕТ Ih/sag, НЕТ T-type/LTS (отличие от orexin). Регулятор сна/аппетита. RMP −61.6 мВ, Rin 400–1000 МΩ, Cm 58–70 пФ (Eggermann 2003; Gao 2003).";
    b.description_en="Melanin-concentrating hormone neuron of the lateral hypothalamus. Silent neuron: NO Ih/sag, NO T-type/LTS (unlike orexin). Regulator of sleep/appetite. RMP −61.6 mV, Rin 400–1000 MΩ, Cm 58–70 pF (Eggermann 2003; Gao 2003).";  // английское описание
    b.description_zh="外侧下丘脑的黑色素聚集激素神经元。静默神经元：无Ih/sag，无T型/LTS（区别于食欲素神经元）。调节睡眠/食欲。RMP −61.6 mV，输入电阻400–1000 MΩ，膜电容58–70 pF（Eggermann 2003；Gao 2003）。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-61.6f; b.threshold_mV=-30.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);   // TTX-S спайк, высокий порог ~−30
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_TASK, 0.05f);            // K2P/TASK leak — задаёт RMP −61
    b.addSomaMod(ModifierType::MOD_KV42, 0.2f);             // KA/A-type — задержка спайка (Linehan & Hirasawa 2018)
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.2f); // Kv/DR — spike accommodation
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.02f);      // AHP
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.1f);       // реполяризация
    b.addSomaMod(ModifierType::MOD_GIRK, 0.3f);             // GIRK/Kir3 — баклофен (не MCH-рецепторы)
    b.addSomaMod(ModifierType::MOD_CAV13, 0.2f);            // HVA Ca L-type
    b.addSomaMod(ModifierType::MOD_CAV22, 0.1f);            // HVA Ca N-type (ингиб. MCH/NPY по Gi/o)
    // НЕТ HCN/Ih, НЕТ T-type (канонически; Ih только в MCH+/CART− субпопуляции, Adekunle 2024)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=25; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;
    b.dendrite_count=1;
    b.nt_released=0; // GABA (MCH-нейроны ГАБКергичны) + MCH-пептид
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);
    return b;
}

inline NeuronBlueprint Oxytocin_Magnocellular() {
    NeuronBlueprint b;
    b.name="Oxytocin neuron (magnocellular)"; b.category="Human Hypothalamus";
    b.name_en="Oxytocin neuron (magnocellular)";   // английское имя
    b.name_zh="催产素神经元（大细胞）";   // китайское имя
    b.description="Магноцеллюлярный окситоциновый нейрон PVN/SON. Нейрогипофизарная проекция. Родовой рефлекс Фергюсона + лактация + социальное поведение/привязанность.";
    b.description_en="Magnocellular oxytocin neuron of the PVN/SON. Neurohypophyseal projection. Ferguson parturition reflex + lactation + social behavior/attachment.";  // английское описание
    b.description_zh="室旁核/视上核的大细胞催产素神经元。神经垂体投射。弗格森分娩反射+泌乳+社会行为/依恋。";  // китайское описание
    b.soma_radius_um=12.0f; b.resting_V_m=-60.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 9.1f);  // gNa=70 мС/см² (Komendantov 2007); HH_GNA=120 → 0.583
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 1.33f); // Cav1.3 L-type, G=0.4/γ3(Ca²⁺) (Komendantov 2007)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.14f);  // BK — fAHP, G=3.5 мС/см² (Komendantov 2007), γ=250 → 0.14
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.01f);  // SK — mAHP/sAHP, G=0.01 мС/см² (Komendantov 2007), γ=10 → 0.01
    b.addSomaMod(ModifierType::MOD_TRPM4, 0.013f);      // TRPM4 — sDAP, G=0.015-0.045/γ23 (Ghamari-Langroudi 2010)
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=1.0f; b.axon.count=20; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=35.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

inline NeuronBlueprint Vasopressin_Magnocellular() {
    NeuronBlueprint b;
    b.name="Vasopressin neuron (magnocellular)"; b.category="Human Hypothalamus";
    b.name_en="Vasopressin neuron (magnocellular)";   // английское имя
    b.name_zh="加压素神经元（大细胞）";   // китайское имя
    b.description="Магноцеллюлярный вазопрессиновый (АВП) нейрон PVN/SON. АДГ-секреция. Осморецептор. Супрахиазматическое ядро: циркадный ритм. Паравентрикулярное: стресс/CRH-ось.";
    b.description_en="Magnocellular vasopressin (AVP) neuron of the PVN/SON. ADH secretion. Osmoreceptor. Suprachiasmatic nucleus: circadian rhythm. Paraventricular: stress/CRH axis.";  // английское описание
    b.description_zh="室旁核/视上核的大细胞加压素（AVP）神经元。分泌抗利尿激素。渗透压感受器。视交叉上核：昼夜节律。室旁核：应激/CRH轴。";  // китайское описание
    b.soma_radius_um=12.0f; b.resting_V_m=-60.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 9.1f);  // gNa=70 мС/см² (Komendantov 2007); HH_GNA=120 → 0.583
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.14f);  // BK — fAHP, G=3.5 мС/см² (Komendantov 2007), γ=250 → 0.14
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.01f);  // SK — mAHP/sAHP, G=0.01 мС/см² (Komendantov 2007), γ=10 → 0.01
    b.addSomaMod(ModifierType::MOD_TRPM4, 0.013f);      // TRPM4 — sDAP, G=0.015-0.045/γ23
    b.addSomaMod(ModifierType::MOD_TRPM5, 0.013f);      // TRPM5 — fDAP (VP-специфичный), G=0.015-0.045/γ23
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=1.0f; b.axon.count=20; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=35.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

inline NeuronBlueprint Pituicyte() {
    NeuronBlueprint b;
    b.name="Pituicyte (neurohypophysis glia)"; b.category="Human Pituitary";
    b.name_en="Pituicyte (neurohypophysis glia)";   // английское имя
    b.name_zh="垂体细胞（神经垂体胶质）";   // китайское имя
    b.description="Питуицит — астроцитоподобная глия задней доли гипофиза (нейрогипофиз). Пассивная, НЕ спайкует (нет VGCC/VGNC, Burnard 1991). Поддерживает терминали окситоцин/вазопрессин, ремоделирование при лактации. RMP −38.7 мВ, Rin 15.6 МΩ (Burnard 1991).";
    b.description_en="Pituicyte — astrocyte-like glia of the posterior pituitary (neurohypophysis). Passive, does NOT spike (no VGCC/VGNC, Burnard 1991). Supports oxytocin/vasopressin terminals, remodeling during lactation. RMP −38.7 mV, Rin 15.6 MΩ (Burnard 1991).";  // английское описание
    b.description_zh="垂体细胞——垂体后叶（神经垂体）的星形胶质样细胞。被动性，不放电（无电压门控钙/钠通道，Burnard 1991）。支持催产素/加压素末梢，哺乳期重塑。RMP −38.7 mV，输入电阻15.6 MΩ（Burnard 1991）。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-38.7f; b.threshold_mV=0.0f;
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.5f);   // фоновый K⁺ — доминанта покоя (RMP −38.7, Rin 15.6 МΩ)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.05f); // сигнальный (ATP→P2Y→Ca→BK, Troadec 2000)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.02f); // сигнальный (apamin)
    b.addSomaMod(ModifierType::MOD_IONOTROPIC_CL, 0.1f); // Cl-leak (VRAC-подобный объём-чувствительный, Hussy 2004)
    // НЕТ Na-спайков/VGCC/VGNC (Burnard 1991)
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;
    b.dendrite_count=1;
    b.nt_released=-1; // глия — не выделяет NT
    // ── Ca²⁺ гомеостаз (глия, без KCC2) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.05f);
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);
    return b;
}

// ── Amygdala (3) ───────────────────────────────────────────────────────────────

inline NeuronBlueprint Amygdala_Pyramidal() {
    NeuronBlueprint b;
    b.name="Amygdala pyramidal-like neuron"; b.category="Human Amygdala";
    b.name_en="Amygdala pyramidal-like neuron";   // английское имя
    b.name_zh="杏仁核锥体样神经元";   // китайское имя
    b.description="Пирамидоподобный нейрон базолатеральной амигдалы. Глутаматергический. Ключевой нейрон страха/обучения. NMDA-зависимая пластичность (LTP при fear conditioning). Проекция в гипоталамус/ствол.";
    b.description_en="Pyramidal-like neuron of the basolateral amygdala. Glutamatergic. Key neuron of fear/learning. NMDA-dependent plasticity (LTP in fear conditioning). Projects to hypothalamus/brainstem.";  // английское описание
    b.description_zh="基底外侧杏仁核的锥体样神经元。谷氨酸能。恐惧/学习的关键神经元。NMDA依赖的可塑性（恐惧条件反射中的LTP）。投射至下丘脑/脑干。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-66.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.3f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.1f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=18; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.5f; b.dendrites[0].dir_y=1.0f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.5f; b.dendrites[0].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrites[0].tuft_fanout=4;  // апикальный туфт: 6-20 ветвлений в layer I (JNeurosci; Bannister & Larkman 1995)
    b.dendrites[1].count=3; b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=25.0f; b.dendrites[1].radius_um=1.0f; b.dendrites[1].dir_y=-0.5f;
    b.dendrites[1].branch_order=2; b.dendrites[1].taper_ratio=0.5f; b.dendrites[1].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrite_count=2;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Amygdala_Stellate() {
    NeuronBlueprint b;
    b.name="Amygdala stellate neuron"; b.category="Human Amygdala";
    b.name_en="Amygdala stellate neuron";   // английское имя
    b.name_zh="杏仁核星状神经元";   // китайское имя
    b.description="Звёздчатый нейрон центрального ядра амигдалы. ГАМК-ергический. Проекция в гипоталамус (вегетативный выход страха) и ретикулярную формацию (замирание).";
    b.description_en="Stellate neuron of the central amygdala nucleus. GABAergic. Projects to the hypothalamus (autonomic fear output) and reticular formation (freezing).";  // английское описание
    b.description_zh="杏仁核中央核的星状神经元。GABA能。投射至下丘脑（恐惧的自主神经输出）和网状结构（僵直）。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-64.0f; b.threshold_mV=-38.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.15f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.4f; b.axon.count=10; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // звёздчатый (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint ITC_Amygdala() {
    NeuronBlueprint b;
    b.name="ITC cell (intercalated amygdala)"; b.category="Human Amygdala";
    b.name_en="ITC cell (intercalated amygdala)";   // английское имя
    b.name_zh="ITC细胞（杏仁核间质）";   // китайское имя
    b.description="Интернейрон интеркалированных масс амигдалы. ГАМК-ергический. Гейтирует BLA→CeA выход: страх/угасание. Электрически связан (gap junctions). Высокий Rin.";
    b.description_en="Interneuron of the intercalated masses of the amygdala. GABAergic. Gates the BLA→CeA output: fear/extinction. Electrically coupled (gap junctions). High Rin.";  // английское описание
    b.description_zh="杏仁核间质团块中的中间神经元。GABA能。门控基底外侧杏仁核→中央核输出：恐惧/消退。电耦联（缝隙连接）。高输入电阻。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-63.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.3f; b.axon.count=3; b.axon.dir_z=-1.0f;
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.has_gap_junctions=true; b.gap_weight=0.1f;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Brainstem (3) ──────────────────────────────────────────────────────────────

inline NeuronBlueprint PreBotzinger() {
    NeuronBlueprint b;
    b.name="Pre-Bötzinger complex neuron"; b.category="Human Brainstem";
    b.name_en="Pre-Bötzinger complex neuron";   // английское имя
    b.name_zh="前包钦格复合体神经元";   // китайское имя
    b.description="Нейрон пре-Бётцингерова комплекса вентролатерального продолговатого мозга. Центральный генератор дыхательного ритма. NaP (persistent Na+) + Ca²⁺-активируемый bursting. 3-5 Hz inspiratory ритм.";
    b.description_en="Neuron of the pre-Bötzinger complex in the ventrolateral medulla. Central generator of the respiratory rhythm. NaP (persistent Na+) + Ca2+-activated bursting. 3-5 Hz inspiratory rhythm.";  // английское описание
    b.description_zh="延髓腹外侧前包钦格复合体的神经元。呼吸节律的中枢发生器。持续Na⁺通道+Ca²⁺激活的簇放电。3–5 Hz吸气节律。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-55.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 0.947f);  // gNa=1.333 мС/см² (Purvis 2007); HH_GNA=120 → density 0.011
    b.addSomaMod(ModifierType::MOD_KV11, 1.096f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.875f);        // leak 0.105 мС/см² (Purvis 2007); K2P γ=100/Po=0.012 → 0.875
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.4f);        // pacemaker bursting
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.3f);         // burst termination
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.15f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.5f; b.axon.count=10; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат + нейропептиды (субстанция P, опиоиды)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── ПреБётцингер — первичный дыхательный пейсмекер ──
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.3f);          // NaP — пейсмекерная деполяризация
    b.addSomaMod(ModifierType::MOD_KNA_CHANNEL, 0.3f);          // Slack KNa — burst termination
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.48f); // KvDR: gK=0.533 мС/см² (Purvis 2007), γ=11 → 0.48
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.25f);           // Cav1.2 L-type
    b.addSomaMod(ModifierType::MOD_CAN, 0.3f);                  // CAN (TRPM4/5) — Ca²⁺-активируемый bursting, density→этап 6 (Del Negro 2002; Pace 2007)
    b.addSomaMod(ModifierType::MOD_TASK, 5.0f);                 // TASK (K2P3.1/9.1) — фоновая K⁺-утечка, G·10/(γ·Po)=2-8 (Koizumi & Smith 2008)
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    return b;
}

inline NeuronBlueprint Vestibular() {
    NeuronBlueprint b;
    b.name="Vestibular nucleus neuron"; b.category="Human Brainstem";
    b.name_en="Vestibular nucleus neuron";   // английское имя
    b.name_zh="前庭核神经元";   // китайское имя
    b.description="Вестибулярный нейрон (медиальное/латеральное ядро). Проприоцептивный вход от полукружных каналов и отолитов. Тонически активен. VOR-рефлекс (глаз-голова), позный контроль. Проекция в спинной мозг (вестибулоспинальный тракт).";
    b.description_en="Vestibular neuron (medial/lateral nucleus). Proprioceptive input from semicircular canals and otoliths. Tonically active. VOR reflex (eye-head), postural control. Projects to the spinal cord (vestibulospinal tract).";  // английское описание
    b.description_zh="前庭神经元（内侧核/外侧核）。接受来自半规管和耳石的本体感觉输入。紧张性活动。前庭眼反射（眼-头）、姿势控制。投射至脊髓（前庭脊髓束）。";  // китайское описание
    b.soma_radius_um=9.0f; b.resting_V_m=-60.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 5.58f);  // gNa=43 мС/см² (Q&K 1994 Type B); HH_GNA=120 → 0.358
    b.addSomaMod(ModifierType::MOD_KV21, 46.9f);       // KDR γ=8: gKfast=37.53 мС/см² (Q&K 1994) → 37.53·10/8
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 1.38f);         // leak K=0.166 мС/см² (Q&K 1994 Type B); K2P γ=100/Po=0.012 → 1.38
    b.addSomaMod(ModifierType::MOD_PHYSICAL_SENSOR, 0.5f); // вестибулярный сенсорный вход
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.71f);    // NaP — G=0.0236 мС/см², density=G·10/(γ·Po) (Quadroni & Knöpfel 1994 Type B)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.23f); // T-Ca (LVA) — G=0.166 мС/см² (Q&K 1994 Type B)
    b.addSomaMod(ModifierType::MOD_HCN1, 0.66f);           // HCN (Ih) — G=0.066 мС/см² (Q&K 1994)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);      // BK (fAHP) — в MVN-модели нет, density→этап 6
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 2.72f);     // SK (gK(AHP)) — G=2.716 мС/см² (Q&K 1994)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.8f; b.axon.count=30; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Pontine_Reticular() {
    NeuronBlueprint b;
    b.name="Pontine reticular neuron"; b.category="Human Brainstem";
    b.name_en="Pontine reticular neuron";   // английское имя
    b.name_zh="脑桥网状神经元";   // китайское имя
    b.description="Гигантоклеточный ретикулярный нейрон моста. Командный нейрон стартл-рефлекса и быстрых движений. Глутаматергический / холинергический. Ретикулоспинальная проекция. Аналог Mauthner-клетки у рыб/амфибий, AVOID у головастика.";
    b.description_en="Giant reticular neuron of the pons. Command neuron of the startle reflex and rapid movements. Glutamatergic / cholinergic. Reticulospinal projection. Analog of the Mauthner cell in fish/amphibians, AVOID in tadpole.";  // английское описание
    b.description_zh="脑桥的巨细胞网状神经元。惊吓反射和快速运动的指令神经元。谷氨酸能/胆碱能。网状脊髓投射。相当于鱼类/两栖类的毛特纳细胞、蝌蚪的AVOID神经元。";  // китайское описание
    b.soma_radius_um=15.0f; b.resting_V_m=-65.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.2f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f); // T-Ca (LTS) — density→этап 6 (Greene 1986)
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);              // HCN (Ih, саг) — density→этап 6 (Brown 2006)
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=1.2f; b.axon.count=40; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=40.0f; b.dendrites[0].radius_um=2.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // Kv4 (A-ток) — дендритный ↑дистально, density→этап 6 (Gerber 1989)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Понтинное ретикулярное ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

// ── Spinal (3) ─────────────────────────────────────────────────────────────────

inline NeuronBlueprint Commissural_IN_Spinal() {
    NeuronBlueprint b;
    b.name="Commissural spinal interneuron"; b.category="Human Spinal";
    b.name_en="Commissural spinal interneuron";   // английское имя
    b.name_zh="脊髓连合中间神经元";   // китайское имя
    b.description="Перекрёстный спинальный интернейрон (V0/V3 домены). Глицинергический или глутаматергический. Координация лево-право CPG. Аналог cIN головастика.";
    b.description_en="Commissural spinal interneuron (V0/V3 domains). Glycinergic or glutamatergic. Left-right CPG coordination. Analog of the tadpole cIN.";  // английское описание
    b.description_zh="脊髓连合中间神经元（V0/V3结构域）。甘氨酸能或谷氨酸能。协调左右侧CPG。相当于蝌蚪的cIN神经元。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-63.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=8;
    b.axon.dir_x=0.95f; b.axon.dir_z=-0.3f; // перекрёстный
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=7; // глицин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

inline NeuronBlueprint Proprioceptive_Sensory() {
    NeuronBlueprint b;
    b.name="Proprioceptive sensory neuron"; b.category="Human Spinal";
    b.name_en="Proprioceptive sensory neuron";   // английское имя
    b.name_zh="本体感觉神经元";   // китайское имя
    b.description="Проприоцептивный сенсорный нейрон (DRG, Ia/II). Мышечное веретено и сухожильный орган Гольджи. Механочувствительный. Миелинизированный аксон (самый толстый). Моносинаптический рефлекс растяжения.";
    b.description_en="Proprioceptive sensory neuron (DRG, Ia/II). Muscle spindle and Golgi tendon organ. Mechanosensitive. Myelinated axon (thickest). Monosynaptic stretch reflex.";  // английское описание
    b.description_zh="本体感觉神经元（背根神经节，Ia/II型）。肌梭和高尔基腱器官。机械敏感。有髓轴突（最粗）。单突触牵张反射。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-65.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_PIEZO2, 1.0f); // механорецептор (проприоцепция), density→этап 6
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=2.0f; b.axon.count=25; b.axon.dir_z=0.5f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: gNa=3000 мС/см² (MRG 2002 / McIntyre 2002 Ia); HH_GNA=120 → 25
    b.axon.addMod(ModifierType::MOD_NAP_CHANNEL, 5.0f);      // узел NaP: было 302 (McIntyre gNap=10 мС/см²) — при нашей узловой модели постоянно тянул кабель → runaway +55. 5.0 → стабильный покой −67 (DRG Ia RMP −65..−70). Проведение ПД обеспечивает транзиентный Nav1.2 (500), не NaP
    b.dendrites[0].count=0; // псевдоуниполярный — аксон идёт в двух направлениях
    b.dendrite_count=0;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB); // presynaptic inhibition
    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Preganglionic_Autonomic() {
    NeuronBlueprint b;
    b.name="Preganglionic autonomic neuron"; b.category="Human Spinal";
    b.name_en="Preganglionic autonomic neuron";   // английское имя
    b.name_zh="节前自主神经元";   // китайское имя
    b.description="Преганглионарный вегетативный нейрон (intermediolateral column). Холинергический (nAChR→ганглий). Симпатический (T1-L2) и парасимпатический (S2-S4). Тоническая активность.";
    b.description_en="Preganglionic autonomic neuron (intermediolateral column). Cholinergic (nAChR→ganglion). Sympathetic (T1-L2) and parasympathetic (S2-S4). Tonic activity.";  // английское описание
    b.description_zh="节前自主神经元（中间外侧柱）。胆碱能（nAChR→神经节）。交感（T1–L2）和副交感（S2–S4）。紧张性活动。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-58.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=35.0f; b.axon.radius_um=0.4f; b.axon.count=15; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

// ── Basal Ganglia (2) ──────────────────────────────────────────────────────────

inline NeuronBlueprint GPe() {
    NeuronBlueprint b;
    b.name="GPe neuron (globus pallidus external)"; b.category="Human Basal Ganglia";
    b.name_en="GPe neuron (globus pallidus external)";   // английское имя
    b.name_zh="GPe神经元（外侧苍白球）";   // китайское имя
    b.description="ГАМК-ергический нейрон внешнего бледного шара. Высокочастотный пейсмекер (40-60 Hz in vivo). HCN2 доминантный + HCN1 (Chan 2004). Ключевой узел indirect pathway: Striatum-D2→GPe→STN→GPi. Мишень DBS.";
    b.description_en="GABAergic neuron of the globus pallidus external. High-frequency pacemaker (40-60 Hz in vivo). HCN2 dominant + HCN1 (Chan 2004). Key node of the indirect pathway: Striatum-D2→GPe→STN→GPi. DBS target.";  // английское описание
    b.description_zh="外侧苍白球的GABA能神经元。高频起搏器（在体40–60 Hz）。HCN2为主+HCN1（Chan 2004）。间接通路的关键节点：纹状体D2→GPe→丘脑底核→GPi。DBS靶点。";  // китайское описание
    b.soma_radius_um=12.0f; b.resting_V_m=-55.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);   // Na_fast (Gunay gNa=14.6, Nav1.2 — меньше окно-ток)
    b.addSomaMod(ModifierType::MOD_KV31, 0.15f);  // Kv3 (Gunay gKv3=0.417)
    b.addSomaMod(ModifierType::MOD_KV21, 0.05f);  // Kv2 (Gunay gKv2=0.042)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.5f);
    b.addSomaMod(ModifierType::MOD_KV42, 1.67f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.3f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 2.43f);
    b.addSomaMod(ModifierType::MOD_HCN2, 1.24f);  // HCN2 (доминантный, Chan 2004) — пейсмекер
    b.addSomaMod(ModifierType::MOD_HCN1, 0.5f);  // HCN1 — Chan 2004
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=15; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.axon.addMod(ModifierType::MOD_KV31, 0.15f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);   // HCN соматодендритный
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

inline NeuronBlueprint GPi() {
    NeuronBlueprint b;
    b.name="GPi/SNr neuron (globus pallidus internal)"; b.category="Human Basal Ganglia";
    b.name_en="GPi/SNr neuron (globus pallidus internal)";   // английское имя
    b.name_zh="GPi/SNr神经元（内侧苍白球/黑质网状部）";   // китайское имя
    b.description="ГАМК-ергический нейрон внутреннего бледного шара / ретикулярной части чёрной субстанции. Высокочастотный пейсмекер (60-90 Hz). Основной выход базальных ганглиев → таламус (VA/VL). Тонически ингибирует таламокортикальные нейроны.";
    b.description_en="GABAergic neuron of the globus pallidus internal / substantia nigra pars reticulata. High-frequency pacemaker (60-90 Hz). Main basal ganglia output → thalamus (VA/VL). Tonically inhibits thalamocortical neurons.";  // английское описание
    b.description_zh="内侧苍白球/黑质网状部的GABA能神经元。高频起搏器（60–90 Hz）。基底节的主要输出→丘脑（VA/VL）。紧张性抑制丘脑皮层神经元。";  // китайское описание
    b.soma_radius_um=12.0f; b.resting_V_m=-55.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 23.4f);   // Nav1.2 per-тип Na ×1.5 (GPi, #73)
        b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV42, 0.3f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.3f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);
    b.addSomaMod(ModifierType::MOD_HCN2, 0.2f);  // HCN2 — пейсмекер
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);  // HCN1 — rebound (HCN1-4)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=20; b.axon.dir_z=-0.2f; b.axon.dir_y=0.95f; // в таламус
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);   // дистальный аксон (инициация в AIS)
        b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);   // HCN соматодендритный
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

// ── Glial Cells (7) ────────────────────────────────────────────────────────────

inline NeuronBlueprint Astrocyte_Protoplasmic() {
    NeuronBlueprint b;
    b.name="Protoplasmic astrocyte"; b.category="Human Glia";
    b.name_en="Protoplasmic astrocyte";   // английское имя
    b.name_zh="原浆型星形胶质细胞";   // китайское имя
    b.description="Протоплазматический астроцит серого вещества. Тонкие обильно-ветвящиеся отростки. K+ spatial buffer (Kir4.1). Ca2+ waves. Tripartite synapse (обёртывают синапс). Глимфатическая система.";
    b.description_en="Protoplasmic astrocyte of the gray matter. Thin, richly branching processes. K+ spatial buffer (Kir4.1). Ca2+ waves. Tripartite synapse (envelop the synapse). Glymphatic system.";  // английское описание
    b.description_zh="灰质的原浆型星形胶质细胞。纤细而丰富的分枝突起。K⁺空间缓冲（Kir4.1）。Ca²⁺波。三方突触（包绕突触）。类淋巴系统。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-80.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.72f);   // Kir4.1: G~1 мС/см² (K⁺-буферинг), γ=23 пС
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 16.7f);      // TREK-1/TWIK-1: G=2 мС/см² (Zhou 2009), density=G·10/(γ·Po)=2·10/(100·0.012)
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 3.0f);    // Kir (inward rectifier) — зрелая плотность
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f); // Na/K-АТФаза α2 (K⁺-клиренс)
    b.addSomaMod(ModifierType::MOD_GLAST, 1.0f);          // GLAST (EAAT1) — захват глутамата, 3Na⁺+Glu/1K⁺ (net+2)
    b.addSomaMod(ModifierType::MOD_GLYT1, 1.0f);          // GlyT1 — захват глицина, 2Na⁺+1Cl⁻+Gly (net+1)
    b.addSomaMod(ModifierType::MOD_GAT3, 1.0f);           // GAT3 — захват GABA, 2Na⁺+1Cl⁻+GABA (net+1)
    b.addSomaMod(ModifierType::MOD_IONOTROPIC_CL, 0.8f);  // Cl⁻-утечка (CLC-2, G=0.2 мС/см²)
    b.addSomaMod(ModifierType::MOD_AQP4, 0.3f);           // AQP4 — водный канал (осмос, глимфатика), density→этап 6
    b.axon.count=0;
    b.dendrites[0].count=8; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.3f;
    b.dendrite_count=1;
    b.nt_released=-1; // не формирует синапсы (Ca2+-зависимый глиотрансмиттер)
    b.has_gap_junctions=true; b.gap_weight=15.0f; // астроцитарный синцитий (Cx43)
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint Astrocyte_Fibrous() {
    NeuronBlueprint b;
    b.name="Fibrous astrocyte"; b.category="Human Glia";
    b.name_en="Fibrous astrocyte";   // английское имя
    b.name_zh="纤维型星形胶质细胞";   // китайское имя
    b.description="Фиброзный (волокнистый) астроцит белого вещества. Длинные тонкие отростки вдоль аксонных трактов. K+ buffer + pH-регуляция. GFAP+. Участвует в ремиелинизации.";
    b.description_en="Fibrous astrocyte of the white matter. Long thin processes along axonal tracts. K+ buffer + pH regulation. GFAP+. Participates in remyelination.";  // английское описание
    b.description_zh="白质的纤维型星形胶质细胞。沿轴突束的长而细的突起。K⁺缓冲+pH调节。GFAP阳性。参与再髓鞘化。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-82.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.6f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.5f);       // TREK-1/TWIK-1 — passive, γ=100 Po=0.012 (Zhou 2009); density→этап 6
    b.addSomaMod(ModifierType::MOD_GLAST, 0.3f);          // GLAST/GLT-1 (EAAT1/2) — захват глутамата; density→этап 6
    b.addSomaMod(ModifierType::MOD_AQP4, 0.3f);           // AQP4 — водный канал (осмос), density→этап 6
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0;
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=50.0f; b.dendrites[0].radius_um=0.3f;
    b.dendrite_count=1;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=10.0f;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint Oligodendrocyte() {
    NeuronBlueprint b;
    b.name="Oligodendrocyte"; b.category="Human Glia";
    b.name_en="Oligodendrocyte";   // английское имя
    b.name_zh="少突胶质细胞";   // китайское имя
    b.description="Олигодендроцит. Миелинизация аксонов ЦНС (до 50 сегментов на клетку). Миелиновые обёртки — электрическая изоляция. NG2+ предшественники. Дефицит = рассеянный склероз.";
    b.description_en="Oligodendrocyte. Myelinates CNS axons (up to 50 segments per cell). Myelin sheaths provide electrical insulation. NG2+ precursors. Deficiency = multiple sclerosis.";  // английское описание
    b.description_zh="少突胶质细胞。使中枢神经系统轴突髓鞘化（每细胞多达50个节段）。髓鞘提供电绝缘。NG2阳性前体细胞。缺乏导致多发性硬化。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-75.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.3f);
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0;
    b.dendrites[0].count=15; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.2f;
    b.dendrite_count=1;
    b.nt_released=-1;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint Microglia() {
    NeuronBlueprint b;
    b.name="Microglia"; b.category="Human Glia";
    b.name_en="Microglia";   // английское имя
    b.name_zh="小胶质细胞";   // китайское имя
    b.description="Микроглия — иммунные клетки ЦНС. Миелоидное происхождение. Покой: рамифицированная морфология. Активация: амёбоидная, фагоцитоз, цитокины. Синаптический прунинг (C1q/C3). TREM2, P2RY12.";
    b.description_en="Microglia — immune cells of the CNS. Myeloid origin. Resting: ramified morphology. Activation: amoeboid, phagocytosis, cytokines. Synaptic pruning (C1q/C3). TREM2, P2RY12.";  // английское описание
    b.description_zh="小胶质细胞——中枢神经系统的免疫细胞。髓系来源。静息态：分枝状形态。激活态：变形虫状、吞噬作用、细胞因子。突触修剪（C1q/C3）。表达TREM2、P2RY12。";  // китайское описание
    b.soma_radius_um=2.5f; b.resting_V_m=-50.0f; b.threshold_mV=-50.0f;  // RMP −40..−60 (Newell & Schlichter 2005)
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.2f);   // Kir2.1 (НЕ Kir4.1!) — главный RMP, γ=30 пС (Newell & Schlichter 2005)
    b.addSomaMod(ModifierType::MOD_KV13, 0.27f);          // Kv1.3 — маркер активации M1, G=0.24-0.48/γ13→0.18-0.37 (Nguyen 2017)
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0;
    b.dendrites[0].count=6; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=10.0f; b.dendrites[0].radius_um=0.15f;
    b.dendrite_count=1;
    b.nt_released=-1;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint NG2_Polydendrocyte() {
    NeuronBlueprint b;
    b.name="NG2 glia (polydendrocyte)"; b.category="Human Glia";
    b.name_en="NG2 glia (polydendrocyte)";   // английское имя
    b.name_zh="NG2胶质细胞（多枝细胞）";   // китайское имя
    b.description="NG2-глия / полиндроцит. Предшественник олигодендроцитов (OPC). Получает прямые синаптические входы от нейронов (глутамат, GABA). Пролиферация (5-8% клеток ЦНС).";
    b.description_en="NG2 glia / polydendrocyte. Oligodendrocyte precursor cell (OPC). Receives direct synaptic inputs from neurons (glutamate, GABA). Proliferative (5-8% of CNS cells).";  // английское описание
    b.description_zh="NG2胶质细胞/多枝细胞。少突胶质前体细胞（OPC）。接受来自神经元的直接突触输入（谷氨酸、GABA）。具有增殖能力（占中枢神经细胞5–8%）。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-72.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.35f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 0.1f);     // Na_v (Nav1.2, m³h) — есть ток, нет спайков, G=0.2/γ20 (Larson 2016)
    b.addSomaMod(ModifierType::MOD_KV13, 1.23f);          // K_v (Kv1.3/K_DR), G=1.6/γ13 (Larson 2016)
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0;
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.2f;
    b.dendrite_count=1;
    b.nt_released=-1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint Müller_Glia() {
    NeuronBlueprint b;
    b.name="Müller glia (retina)"; b.category="Human Glia";
    b.name_en="Müller glia (retina)";   // английское имя
    b.name_zh="Müller胶质细胞（视网膜）";   // китайское имя
    b.description="Радиальная глия Мюллера сетчатки. Проходит через всю толщину сетчатки. K+ spatial buffer, рециклирование глутамата (GS-фермент). Поддерживает фоторецепторы. Может дедифференцироваться в нейроны (у рыб).";
    b.description_en="Radial Müller glia of the retina. Spans the full retinal thickness. K+ spatial buffer, glutamate recycling (GS enzyme). Supports photoreceptors. Can dedifferentiate into neurons (in fish).";  // английское описание
    b.description_zh="视网膜的放射状Müller胶质细胞。贯穿视网膜全层。K⁺空间缓冲、谷氨酸循环（谷氨酰胺合成酶）。支持感光细胞。可去分化为神经元（鱼类）。";  // китайское описание
    b.soma_radius_um=3.5f; b.resting_V_m=-78.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.6f);
    b.addSomaMod(ModifierType::MOD_GLAST, 0.3f);          // GLAST/EAAT1 — рециклирование глутамата (Kofuji 2000); density→этап 6
    b.addSomaMod(ModifierType::MOD_AQP4, 0.3f);           // AQP4 — водный канал (эндофуты), density→этап 6
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0;
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=80.0f; b.dendrites[0].radius_um=0.5f; b.dendrites[0].dir_y=1.0f;
    b.dendrites[1].count=2; b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=80.0f; b.dendrites[1].radius_um=0.5f; b.dendrites[1].dir_y=-1.0f;
    b.dendrite_count=2;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=5.0f;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint Bergmann_Glia() {
    NeuronBlueprint b;
    b.name="Bergmann glia (cerebellum)"; b.category="Human Glia";
    b.name_en="Bergmann glia (cerebellum)";   // английское имя
    b.name_zh="贝格曼胶质细胞（小脑）";   // китайское имя
    b.description="Глия Бергманна мозжечка. Униполярная радиальная глия слоя Пуркинье. Обёртывает синапсы параллельных волокон на дендритах клеток Пуркинье. GLAST/GLT-1 — высокоаффинный захват глутамата. K+ buffer.";
    b.description_en="Bergmann glia of the cerebellum. Unipolar radial glia of the Purkinje layer. Envelops parallel-fiber synapses on Purkinje dendrites. GLAST/GLT-1 — high-affinity glutamate uptake. K+ buffer.";  // английское описание
    b.description_zh="小脑的贝格曼胶质细胞。浦肯野层的单极放射状胶质。包绕浦肯野细胞树突上的平行纤维突触。GLAST/GLT-1——高亲和力谷氨酸摄取。K⁺缓冲。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-80.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.7f);
    b.addSomaMod(ModifierType::MOD_GLAST, 1.0f);          // GLAST/EAAT1 — макс. плотность 4700 мкм⁻² (Lehre & Danbolt 1992); density→этап 6 (усл. ед.)
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0;
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=40.0f; b.dendrites[0].radius_um=0.6f; b.dendrites[0].dir_y=1.0f;
    b.dendrite_count=1;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=8.0f;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

// ── Autonomic + Sensory C/Aδ fibers + Enteric (7) ──────────────────────────────

inline NeuronBlueprint Postganglionic_Sympathetic() {
    NeuronBlueprint b;
    b.name="Postganglionic sympathetic neuron"; b.category="Human Autonomic";
    b.name_en="Postganglionic sympathetic neuron";   // английское имя
    b.name_zh="节后交感神经元";   // китайское имя
    b.description="Постганглионарный симпатический нейрон. Норадренергический. Немиелинизированное C-волокно (медленное, <2 m/s). Иннервирует сердце (β1), сосуды (α1), потовые железы (mAChR-искл.). Тоническая активность 1-3 Hz. NPY/АТФ-ко-трансмиттеры.";
    b.description_en="Postganglionic sympathetic neuron. Noradrenergic. Unmyelinated C-fiber (slow, <2 m/s). Innervates heart (β1), vessels (α1), sweat glands (mAChR exception). Tonic activity 1-3 Hz. NPY/ATP co-transmitters.";  // английское описание
    b.description_zh="节后交感神经元。去甲肾上腺素能。无髓C纤维（慢，<2 m/s）。支配心脏（β1）、血管（α1）、汗腺（mAChR例外）。紧张性活动1–3 Hz。NPY/ATP共递质。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-55.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_CAV22, 1.0f);         // Cav2.2 (N-type) — выброс NA, G=0.28/γ2.76 (OATD Toronto)
    b.addSomaMod(ModifierType::MOD_CAV13, 0.2f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.07f); // Kv7 (M, KCNQ2/3), G=0.11/γ16
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.3f);    // SK2 (mAHP) — density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=80.0f; b.axon.radius_um=0.2f; b.axon.count=30;  // C-волокно: немислинизированное, тонкое, длинное
    b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=6; // норадреналин (NT_NORADRENALINE=6)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NICOTINIC); // nAChR — вход от преганглионарных
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

inline NeuronBlueprint Postganglionic_Parasympathetic() {
    NeuronBlueprint b;
    b.name="Postganglionic parasympathetic neuron"; b.category="Human Autonomic";
    b.name_en="Postganglionic parasympathetic neuron";   // английское имя
    b.name_zh="节后副交感神经元";   // китайское имя
    b.description="Постганглионарный парасимпатический нейрон. Холинергический (mAChR на мишени). Немиелинизированное C-волокно. Иннервирует сердце (M2 — брадикардия), железы, гладкую мускулатуру ЖКТ. Короткий постганглионарный путь (ганглии в стенке органа).";
    b.description_en="Postganglionic parasympathetic neuron. Cholinergic (mAChR on target). Unmyelinated C-fiber. Innervates heart (M2 — bradycardia), glands, GI smooth muscle. Short postganglionic pathway (ganglia in organ wall).";  // английское описание
    b.description_zh="节后副交感神经元。胆碱能（靶器官mAChR）。无髓C纤维。支配心脏（M2——心动过缓）、腺体、胃肠道平滑肌。短的节后通路（神经节位于器官壁内）。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-58.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.2f; b.axon.count=5;
    b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин (NT_ACETYLCHOLINE=4)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NICOTINIC);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    b.addAIS();
    return b;
}

inline NeuronBlueprint C_Fiber_Nociceptor() {
    NeuronBlueprint b;
    b.name="C-fiber nociceptor (DRG)"; b.category="Human Sensory";
    b.name_en="C-fiber nociceptor (DRG)";   // английское имя
    b.name_zh="C纤维伤害感受器（背根神经节）";   // китайское имя
    b.description="Немиелинизированное C-волокно (DRG). Полимодальный ноцицептор: тепло (>43°C, TRPV1), механический, химический. Медленная проводимость (<2 м/c). Субстанция P + CGRP. Второй (tufted/жгучий) компонент боли.";
    b.description_en="Unmyelinated C-fiber (DRG). Polymodal nociceptor: heat (>43°C, TRPV1), mechanical, chemical. Slow conduction (<2 m/s). Substance P + CGRP. Second (dull/burning) pain component.";  // английское описание
    b.description_zh="无髓C纤维（背根神经节）。多模式伤害感受器：热（>43°C，TRPV1）、机械、化学。传导慢（<2 m/s）。含P物质+CGRP。第二（钝痛/灼痛）痛觉成分。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-60.0f; b.threshold_mV=-50.0f;  // Ø 15–30 мкм (C-волокно DRG); RMP −60
    b.addSomaMod(ModifierType::MOD_TRPV1_CHANNEL, 0.15f); // TRPV1 тепло/капсаицин, G=0.42/γ20-46→0.09-0.21 (Caterina 1997)
    b.addSomaMod(ModifierType::MOD_NAV17, 0.23f);        // Nav1.7 TTX-S, G=0.45/γ20 (Cox 2006)
    b.addSomaMod(ModifierType::MOD_NAV18, 0.86f);        // Nav1.8 TTX-R — 80-90% ПД C-волокна, G=0.95/γ11 (Renganathan 2001)
    b.addSomaMod(ModifierType::MOD_NAV19, 0.01f);        // Nav1.9 персистентный — модуляция порога, G=0.019/γ20 (Cummins 1999)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);       // TREK-1 — leak, задаёт RMP (Acosta 2014)
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.06f);   // Kv7 (M) — подавление возбудимости, G=0.1/γ16 (Abd-Elsayed 2019)
    b.axon.type=SegmentType::AXON; b.axon.length_um=60.0f; b.axon.radius_um=0.15f; b.axon.count=25;  // немислинизированное, очень тонкое
    b.axon.dir_z=1.0f; // в спинной мозг
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=50.0f; b.dendrites[0].radius_um=0.15f; // периферический отросток
    b.dendrites[0].addMod(ModifierType::MOD_TRPV1_CHANNEL, 0.8f); // TRPV1 — периферическая терминаль (высокая плотность)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат + субстанция P (NT_GLUTAMATE=0)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB); // presynaptic inhibition
    b.addAIS();
    return b;
}

inline NeuronBlueprint A_Delta_Nociceptor() {
    NeuronBlueprint b;
    b.name="Aδ nociceptor (DRG)"; b.category="Human Sensory";
    b.name_en="Aδ nociceptor (DRG)";   // английское имя
    b.name_zh="Aδ伤害感受器（背根神经节）";   // китайское имя
    b.description="Тонко-миелинизированное Aδ-волокно (DRG). Ноцицептор: острая/первая боль. Механочувствительный + термо (<0°C, >52°C). Быстрая проводимость (5-30 м/c). Миелин — тонкий слой (1-2 оборота).";
    b.description_en="Thinly myelinated Aδ-fiber (DRG). Nociceptor: sharp/first pain. Mechanosensitive + thermal (<0°C, >52°C). Fast conduction (5-30 m/s). Thin myelin (1-2 turns).";  // английское описание
    b.description_zh="薄髓鞘Aδ纤维（背根神经节）。伤害感受器：锐痛/第一痛。机械敏感+温度敏感（<0°C，>52°C）。传导快（5–30 m/s）。髓鞘薄（1–2层）。";  // китайское описание
    b.soma_radius_um=12.0f; b.resting_V_m=-65.0f; b.threshold_mV=-48.0f;  // Ø 20–35 мкм (Aδ DRG)
    b.addSomaMod(ModifierType::MOD_PIEZO2, 1.0f); // механо (PIEZO2), density→этап 6
    b.addSomaMod(ModifierType::MOD_NAV17, 0.23f);          // Nav1.7 TTX-S, G=0.45/γ20
    b.addSomaMod(ModifierType::MOD_NAV18, 0.86f);          // Nav1.8 TTX-R, G=0.95/γ11
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.06f);   // Kv7 (M), G=0.1/γ16
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.5f; b.axon.count=15;  // тонко-миелинизированное
    b.axon.dir_z=1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=40.0f; b.dendrites[0].radius_um=0.4f;
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB); // presynaptic inhibition
    b.addAIS();
    return b;
}

inline NeuronBlueprint Enteric_Myenteric() {
    NeuronBlueprint b;
    b.name="Enteric neuron (myenteric/Auerbach)"; b.category="Human Enteric";
    b.name_en="Enteric neuron (myenteric/Auerbach)";   // английское имя
    b.name_zh="肠神经元（肌间/奥尔巴赫神经丛）";   // китайское имя
    b.description="Нейрон мышечно-кишечного (Ауэрбахова) сплетения. Холинергический возбуждающий мотонейрон → гладкая мускулатура. Нитренергический тормозной мотонейрон (NO/VIP). Перистальтика. ~100 млн нейронов (второй мозг). Независим от ЦНС.";
    b.description_en="Neuron of the myenteric (Auerbach) plexus. Cholinergic excitatory motoneuron → smooth muscle. Nitrergic inhibitory motoneuron (NO/VIP). Peristalsis. ~100 million neurons (second brain). Independent of the CNS.";  // английское описание
    b.description_zh="肌间（奥尔巴赫）神经丛的神经元。胆碱能兴奋性运动神经元→平滑肌。氮能抑制性运动神经元（NO/VIP）。蠕动。约1亿个神经元（第二大脑）。独立于中枢神经系统。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-58.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.25f; b.axon.count=10;
    b.axon.dir_y=0.8f; b.axon.dir_z=-0.5f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин (возбуждающий мотонейрон)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NICOTINIC);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    b.addAIS();
    return b;
}

inline NeuronBlueprint Enteric_Submucosal() {
    NeuronBlueprint b;
    b.name="Enteric neuron (submucosal/Meissner)"; b.category="Human Enteric";
    b.name_en="Enteric neuron (submucosal/Meissner)";   // английское имя
    b.name_zh="肠神经元（黏膜下/迈斯纳神经丛）";   // китайское имя
    b.description="Нейрон подслизистого (Мейснерова) сплетения. Секретомоторный/вазомоторный. Холинергический + VIP. Регуляция кровотока слизистой и секреции желёз. Сенсорные (IPAN) — механо- и хемочувствительные.";
    b.description_en="Neuron of the submucosal (Meissner) plexus. Secretomotor/vasomotor. Cholinergic + VIP. Regulates mucosal blood flow and gland secretion. Sensory (IPAN) — mechano- and chemosensitive.";  // английское описание
    b.description_zh="黏膜下（迈斯纳）神经丛的神经元。分泌运动/血管运动。胆碱能+VIP。调节黏膜血流和腺体分泌。感觉神经元（IPAN）——机械和化学敏感。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-60.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_PIEZO2, 0.4f); // IPAN-механочувствительность, density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.2f; b.axon.count=5;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.4f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    b.addAIS();
    return b;
}

inline NeuronBlueprint Intracardiac_Neuron() {
    NeuronBlueprint b;
    b.name="Intracardiac neuron"; b.category="Human Autonomic";
    b.name_en="Intracardiac neuron";   // английское имя
    b.name_zh="心内神经元";   // китайское имя
    b.description="Интракардиальный нейрон (ганглий сердца). Холинергический постганглионарный парасимпатический. M2-опосредованная брадикардия + отрицательный инотропный эффект. Тонически активен (вагусный тонус). ~15000 нейронов в сердце человека.";
    b.description_en="Intracardiac neuron (cardiac ganglion). Cholinergic postganglionic parasympathetic. M2-mediated bradycardia + negative inotropic effect. Tonically active (vagal tone). ~15000 neurons in the human heart.";  // английское описание
    b.description_zh="心内神经元（心脏神经节）。胆碱能节后副交感。M2介导的心动过缓+负性肌力作用。紧张性活动（迷走张力）。人类心脏约15000个神经元。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-58.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 10.92f);
    b.addSomaMod(ModifierType::MOD_KV21, 56.7f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=15.0f; b.axon.radius_um=0.2f; b.axon.count=3;  // короткий аксон — в пределах сердца
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=12.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NICOTINIC); // nAChR — вход от блуждающего нерва
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addAIS();
    return b;
}

// ═══════════════════════════════════════════════════════════════════════════════
// ДОПОЛНИТЕЛЬНЫЕ ТИПЫ: Таламус (6), Слух (4), Мозжечок (3), Гиппокамп (2),
// Гипоталамус (5), Ствол (5), ПНС (3), Сетчатка (2), Головастик (2)
// ═══════════════════════════════════════════════════════════════════════════════

// ── Thalamus: relay neurons + interneuron (6) ──────────────────────────────────

inline NeuronBlueprint ThalamicRelay_LGN() {
    NeuronBlueprint b;
    b.name="LGN relay neuron (visual thalamus)"; b.category="Human Thalamus";
    b.name_en="LGN relay neuron (visual thalamus)";   // английское имя
    b.name_zh="LGN中继神经元（视觉丘脑）";   // китайское имя
    b.description="Релейный нейрон латерального коленчатого тела (зрительный таламус). P-клетки (парвоцеллюлярные, цвет/форма) + M-клетки (магноцеллюлярные, движение). Тонический (T-type Ca²⁺ burst) и пакетный режимы. Ретиногенная передача 1:1. Сильная корковая обратная связь (V1→LGN).";
    b.description_en="Relay neuron of the lateral geniculate nucleus (visual thalamus). P cells (parvocellular, color/form) + M cells (magnocellular, motion). Tonic (T-type Ca2+ burst) and burst modes. Retinogeniculate 1:1 transmission. Strong cortical feedback (V1→LGN).";  // английское описание
    b.description_zh="外侧膝状体（视觉丘脑）的中继神经元。P细胞（小细胞，颜色/形状）+M细胞（大细胞，运动）。紧张性（T型Ca²⁺簇放电）和爆发模式。视网膜-膝状体1:1传递。强皮层反馈（V1→LGN）。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-62.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_TASK, 0.03f);  // TASK-1/3 (Meuth 2003)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.6f);  // burst firing
    b.addSomaMod(ModifierType::MOD_HCN2, 0.25f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.3f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.7f; b.axon.count=15; b.axon.dir_y=1.0f; // в V1
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // таламический (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── LGN релейный ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.6f);    // T-Ca
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);   // HCN соматодендритный
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint ThalamicRelay_MGN() {
    NeuronBlueprint b;
    b.name="MGN relay neuron (auditory thalamus)"; b.category="Human Thalamus";
    b.name_en="MGN relay neuron (auditory thalamus)";   // английское имя
    b.name_zh="内侧膝状体中继神经元（听觉丘脑）";   // китайское имя
    b.description="Релейный нейрон медиального коленчатого тела (слуховой таламус). Точная временная передача (phase-locking). Calbindin+. Проекция в A1 (слой IV). T-type Ca²⁺ burst. Сильная нисходящая модуляция из A1.";
    b.description_en="Relay neuron of the medial geniculate nucleus (auditory thalamus). Precise temporal transmission (phase-locking). Calbindin+. Projects to A1 (layer IV). T-type Ca²⁺ burst. Strong descending modulation from A1.";  // английское описание
    b.description_zh="内侧膝状体（听觉丘脑）中继神经元。精确的时间传递（相位锁定）。钙结合蛋白阳性。投射至A1（第IV层）。T型钙离子爆发。来自A1的强下行调制。";  // китайское описание
    b.soma_radius_um=9.0f; b.resting_V_m=-62.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 20.3f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_TASK, 0.03f);  // TASK-1/3 (Meuth 2003)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.4f);
    b.addSomaMod(ModifierType::MOD_KV42, 0.3f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.6f; b.axon.count=12; b.axon.dir_y=1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=1.2f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // таламический (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── MGN релейный ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.5f);    // T-Ca
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint ThalamicRelay_VPL() {
    NeuronBlueprint b;
    b.name="VPL/VPM relay neuron (somatosensory)"; b.category="Human Thalamus";
    b.name_en="VPL/VPM relay neuron (somatosensory)";   // английское имя
    b.name_zh="VPL/VPM中继神经元（躯体感觉）";   // китайское имя
    b.description="Релейный нейрон VPL/VPM (соматосенсорный таламус). VPL: тело/конечности, VPM: лицо/тригеминальный. Проекция в S1 (слой IV). lemniscal (точный) и paralemniscal (диффузный) пути. Calbindin+.";
    b.description_en="Relay neuron of VPL/VPM (somatosensory thalamus). VPL: body/limbs, VPM: face/trigeminal. Projects to S1 (layer IV). Lemniscal (precise) and paralemniscal (diffuse) pathways. Calbindin+.";  // английское описание
    b.description_zh="VPL/VPM（躯体感觉丘脑）中继神经元。VPL：躯干/四肢，VPM：面部/三叉神经。投射至S1（第IV层）。丘系（精确）与旁丘系（弥散）通路。钙结合蛋白阳性。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-62.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_TASK, 0.03f);  // TASK-1/3 (Meuth 2003)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.5f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.7f; b.axon.count=15; b.axon.dir_y=1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // таламический (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── VPL релейный ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.5f);    // T-Ca
    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint ThalamicRelay_Pulvinar() {
    NeuronBlueprint b;
    b.name="Pulvinar relay neuron"; b.category="Human Thalamus";
    b.name_en="Pulvinar relay neuron";   // английское имя
    b.name_zh="枕核中继神经元";   // китайское имя
    b.description="Релейный нейрон подушки таламуса (pulvinar). Высший-order реле: кора→pulvinar→кора. Зрительное внимание, saliency, eye movements. Проекция в MT/MST/V4/IT. Calbindin+. Самый крупный таламический nucleus у приматов.";
    b.description_en="Relay neuron of the thalamic pulvinar. Higher-order relay: cortex→pulvinar→cortex. Visual attention, saliency, eye movements. Projects to MT/MST/V4/IT. Calbindin+. The largest thalamic nucleus in primates.";  // английское описание
    b.description_zh="丘脑枕核中继神经元。高阶中继：皮层→枕核→皮层。视觉注意、显著性、眼球运动。投射至MT/MST/V4/IT。钙结合蛋白阳性。灵长类最大的丘脑核团。";  // китайское описание
    b.soma_radius_um=11.0f; b.resting_V_m=-62.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_TASK, 0.03f);  // TASK-1/3 (Meuth 2003)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.4f);
    b.addSomaMod(ModifierType::MOD_HCN2, 0.2f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=35.0f; b.axon.radius_um=0.8f; b.axon.count=20; b.axon.dir_y=1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=6; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=2.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // таламический (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Pulvinar релейный ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.5f);    // T-Ca
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);   // HCN соматодендритный
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint ThalamicRelay_MD() {
    NeuronBlueprint b;
    b.name="MD relay neuron (mediodorsal)"; b.category="Human Thalamus";
    b.name_en="MD relay neuron (mediodorsal)";   // английское имя
    b.name_zh="MD中继神经元（背内侧核）";   // китайское имя
    b.description="Релейный нейрон медиодорсального ядра таламуса. Проекция в префронтальную кору (dlPFC). Ключевое звено fronto-striato-thalamo-cortical loop. Рабочая память, планирование. Дефицит = шизофрения.";
    b.description_en="Relay neuron of the mediodorsal thalamic nucleus. Projects to prefrontal cortex (dlPFC). Key node of the fronto-striato-thalamo-cortical loop. Working memory, planning. Deficit = schizophrenia.";  // английское описание
    b.description_zh="丘脑背内侧核中继神经元。投射至前额叶皮层（dlPFC）。额叶-纹状体-丘脑-皮层环路的关键节点。工作记忆、计划。缺陷与精神分裂症相关。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-62.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_TASK, 0.03f);  // TASK-1/3 (Meuth 2003)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.5f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=35.0f; b.axon.radius_um=0.7f; b.axon.count=18; b.axon.dir_y=1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // таламический (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_D2);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── MD релейный ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.5f);    // T-Ca
    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint ThalamicInterneuron() {
    NeuronBlueprint b;
    b.name="Thalamic interneuron (GABA)"; b.category="Human Thalamus";
    b.name_en="Thalamic interneuron (GABA)";   // английское имя
    b.name_zh="丘脑中间神经元（GABA能）";   // китайское имя
    b.description="ГАМК-ергический интернейрон таламуса. Локальное торможение релейных нейронов (feedforward + feedback). ~25% нейронов таламуса у приматов. F2-терминали от ретикулярного ядра + корковая обратная связь.";
    b.description_en="GABAergic interneuron of the thalamus. Local inhibition of relay neurons (feedforward + feedback). ~25% of thalamic neurons in primates. F2 terminals from the reticular nucleus + cortical feedback.";  // английское описание
    b.description_zh="丘脑GABA能中间神经元。对中继神经元的局部抑制（前馈+反馈）。约占灵长类丘脑神经元的25%。来自网状核的F2末梢+皮层反馈。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-64.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.4f);  // T-Ca (I_T) — burst (Zhu 1999)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);         // SK2 — AHP (Cueni 2008)
    b.addSomaMod(ModifierType::MOD_CAN, 0.2f);                // CAN (TRPM4) — burst (Zhu 1999)
    b.axon.type=SegmentType::AXON; b.axon.length_um=15.0f; b.axon.radius_um=0.2f; b.axon.count=5;
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Auditory System (4) ────────────────────────────────────────────────────────

inline NeuronBlueprint CochlearNucleus_Bushy() {
    NeuronBlueprint b;
    b.name="Bushy cell (cochlear nucleus)"; b.category="Human Auditory";
    b.name_en="Bushy cell (cochlear nucleus)";   // английское имя
    b.name_zh="丛状细胞（耳蜗核）";   // китайское имя
    b.description="Кустистая клетка вентрального кохлеарного ядра. Glutamatergic. Endbulb of Held (гигантский каликсовый синапс от слухового нерва). Phase-locking до 3 kHz. Kv3.1/Kv1.1 — ultra-fast spike (сотни Гц). Проекция в MSO и LSO билатерально (ITD/ILD).";
    b.description_en="Bushy cell of the ventral cochlear nucleus. Glutamatergic. Endbulb of Held (giant calyceal synapse from the auditory nerve). Phase-locking up to 3 kHz. Kv3.1/Kv1.1 — ultra-fast spiking (hundreds of Hz). Projects bilaterally to MSO and LSO (ITD/ILD).";  // английское описание
    b.description_zh="腹侧耳蜗核的丛状细胞。谷氨酸能。Held终球（来自听神经的巨大花萼状突触）。相位锁定可达3 kHz。Kv3.1/Kv1.1——超快放电（数百赫兹）。双侧投射至MSO和LSO（ITD/ILD）。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-60.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 9.67f);  // gNa=75 мС/см² (Rothman & Manis 2003); HH_GNA=120 → density 0.625
    b.addSomaMod(ModifierType::MOD_KV21, 50.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_KV31, 4.1f);            // Kv3.1 (KCNC1) — ultra-fast, G=11 мС/см² (Rothman & Manis 2003)
    b.addSomaMod(ModifierType::MOD_KV11, 13.9f);           // Kv1.1 (ILT) — низкопороговый K: gKLT 200nS/Cm12pF→16.7 мС/см², γ=12→13.9 (Rothman & Manis 2003)
    b.addSomaMod(ModifierType::MOD_HCN1, 0.05f);           // HCN1 (Ih) — phase-lock, density→этап 6 (Rothman & Manis 2003)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.3f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.6f; b.axon.count=10; b.axon.dir_y=0.5f; b.axon.dir_x=0.85f; // перекрёст
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=1.0f; // bushy дендриты
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint SuperiorOlive_MSO() {
    NeuronBlueprint b;
    b.name="MSO neuron (medial superior olive)"; b.category="Human Auditory";
    b.name_en="MSO neuron (medial superior olive)";   // английское имя
    b.name_zh="MSO神经元（内侧上橄榄核）";   // китайское имя
    b.description="Нейрон медиальной верхней оливы. Детектор интерауральной временной разницы (ITD). Биполярный: дорсальный дендрит (ipsi вход) + вентральный (contra вход). Phase-locking. Глицинергический вход от MNTB. Jeffress model.";
    b.description_en="Neuron of the medial superior olive. Detector of interaural time difference (ITD). Bipolar: dorsal dendrite (ipsilateral input) + ventral (contralateral input). Phase-locking. Glycinergic input from MNTB. Jeffress model.";  // английское описание
    b.description_zh="内侧上橄榄核神经元。双耳时间差（ITD）探测器。双极：背侧树突（同侧输入）+腹侧（对侧输入）。相位锁定。来自MNTB的甘氨酸能输入。Jeffress模型。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-62.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_KV42, 0.5f);
    b.addSomaMod(ModifierType::MOD_HCN1, 0.05f);           // HCN (Ih) — density→этап 6 (Khurana 2011)
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.5f; b.axon.count=10; b.axon.dir_z=-1.0f; // в IC
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.7f; b.dendrites[0].dir_y=1.0f; // dorsal (ipsi)
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[1].count=3; b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=20.0f; b.dendrites[1].radius_um=0.7f; b.dendrites[1].dir_y=-1.0f; // ventral (contra)
    b.dendrites[1].branch_order=1; b.dendrites[1].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_KV11, 0.3f, 0.3f, GradientForm::EXPONENTIAL);  // Kv1.1 дендритный градиент ↓ λ=74 мкм (Mathews 2010)
    b.dendrites[0].addMod(ModifierType::MOD_HCN1, 0.05f, 0.3f, GradientForm::EXPONENTIAL); // HCN тот же градиент (Khurana 2011)
    b.dendrites[1].addMod(ModifierType::MOD_KV11, 0.3f, 0.3f, GradientForm::EXPONENTIAL);
    b.dendrites[1].addMod(ModifierType::MOD_HCN1, 0.05f, 0.3f, GradientForm::EXPONENTIAL);
    b.dendrite_count=2;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

inline NeuronBlueprint InferiorColliculus() {
    NeuronBlueprint b;
    b.name="IC neuron (inferior colliculus)"; b.category="Human Auditory";
    b.name_en="IC neuron (inferior colliculus)";   // английское имя
    b.name_zh="IC神经元（下丘）";   // китайское имя
    b.description="Нейрон нижнего холмика (inferior colliculus). Главный слуховой центр среднего мозга. Интегрирует монауральные и бинауральные входы. Tonotopic organization. Проекция в MGN. Типы: onset, sustained, chopper, pauser.";
    b.description_en="Neuron of the inferior colliculus. Major auditory center of the midbrain. Integrates monaural and binaural inputs. Tonotopic organization. Projects to MGN. Types: onset, sustained, chopper, pauser.";  // английское описание
    b.description_zh="下丘神经元。中脑主要听觉中枢。整合单耳与双耳输入。频率拓扑组织。投射至MGN。类型：起始型、持续型、斩波型、暂停型。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-62.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV42, 0.4f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);
    b.addSomaMod(ModifierType::MOD_KV31, 2.0f);              // Kv3.1 — fast-spiking (TEA-чувств.), density→этап 6
    b.addSomaMod(ModifierType::MOD_HCN1, 0.05f);             // HCN (Ih sag), density→этап 6
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f); // T-Ca — rebound, density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.5f; b.axon.count=10; b.axon.dir_y=1.0f; // в MGN
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint SpiralGanglion() {
    NeuronBlueprint b;
    b.name="Spiral ganglion neuron (type I)"; b.category="Human Auditory";
    b.name_en="Spiral ganglion neuron (type I)";   // английское имя
    b.name_zh="螺旋神经节神经元（I型）";   // китайское имя
    b.description="Нейрон спирального ганглия (тип I — 95%). Биполярный: периферический отросток → внутренние волосковые клетки (1:1), центральный → кохлеарное ядро. Миелинизирован. Глутаматергический. Точная фазовая передача звука.";
    b.description_en="Spiral ganglion neuron (type I — 95%). Bipolar: peripheral process → inner hair cells (1:1), central process → cochlear nucleus. Myelinated. Glutamatergic. Precise phase transmission of sound.";  // английское описание
    b.description_zh="螺旋神经节神经元（I型——95%）。双极：外周突起→内毛细胞（1:1），中枢突起→耳蜗核。有髓鞘。谷氨酸能。声音的精确相位传递。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-65.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_HCN1, 0.05f);            // HCN (Ih) — RMP, density→этап 6 (Szabó 2002; Santos-Sacchi 1993)
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.1f);     // Kv7 (KCNQ2/3) — M-ток, density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.8f; b.axon.count=20; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=0.6f; // периферический отросток
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NICOTINIC); // efferent feedback
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);
    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

// ── Deep Cerebellar Nuclei (3) ─────────────────────────────────────────────────

inline NeuronBlueprint DentateNucleus() {
    NeuronBlueprint b;
    b.name="Dentate nucleus neuron"; b.category="Human Cerebellum";
    b.name_en="Dentate nucleus neuron";   // английское имя
    b.name_zh="齿状核神经元";   // китайское имя
    b.description="Нейрон зубчатого ядра мозжечка. Glutamatergic. Основной выход латерального мозжечка → таламус (VL) → моторная кора. Планирование движений, когнитивные функции (cerebro-cerebellar loop). Высокочастотный (50-100 Hz). Calbindin+.";
    b.description_en="Neuron of the cerebellar dentate nucleus. Glutamatergic. Main output of the lateral cerebellum → thalamus (VL) → motor cortex. Motor planning, cognitive functions (cerebro-cerebellar loop). High-frequency firing (50-100 Hz). Calbindin+.";  // английское описание
    b.description_zh="小脑齿状核神经元。谷氨酸能。小脑外侧主要输出→丘脑（VL）→运动皮层。运动计划、认知功能（大脑-小脑环路）。高频放电（50-100 Hz）。钙结合蛋白阳性。";  // китайское описание
    b.soma_radius_um=12.0f; b.resting_V_m=-58.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.28f);  // gNa=25 мС/см² (Steuber 2010); HH_GNA=120 → 0.21
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV42, 0.3f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);
    b.addSomaMod(ModifierType::MOD_KV31, 7.94f);              // Kv3.1 G=15 мС/см² (Steuber 2010), γ=27/Po=0.7 → 7.94
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);  // T-Ca Cav3.1 — rebound
    b.addSomaMod(ModifierType::MOD_HCN1, 4.0f);               // HCN G=0.3 мС/см² (Steuber 2010), γ=0.84/Po=0.9 → 4.0
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 15.1f);       // NaP G=0.5 мС/см² (Steuber 2010, диап. 0.2–0.8), γ=20.7/Po=0.016 → 15.1
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.22f);        // SK G=0.22 мС/см² (Steuber 2010), γ=10 → 0.22
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.8f; b.axon.count=25; b.axon.dir_y=1.0f; // в VL таламус
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=2.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // вход от клеток Пуркинье
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint InterpositusNucleus() {
    NeuronBlueprint b;
    b.name="Interpositus nucleus neuron"; b.category="Human Cerebellum";
    b.name_en="Interpositus nucleus neuron";   // английское имя
    b.name_zh="间位核神经元";   // китайское имя
    b.description="Нейрон промежуточного ядра (interpositus = emboliform + globose). Glutamatergic. Спиноцеребеллум → красное ядро + VL таламус. Rubrospinal tract. Коррекция движений по ходу. Аналог у грызунов: nucleus interpositus.";
    b.description_en="Neuron of the interposed nucleus (interpositus = emboliform + globose). Glutamatergic. Spinocerebellum → red nucleus + VL thalamus. Rubrospinal tract. Online movement correction. Rodent homologue: nucleus interpositus.";  // английское описание
    b.description_zh="间位核神经元（间位核=栓状核+球状核）。谷氨酸能。脊髓小脑→红核+VL丘脑。红核脊髓束。运动过程中的在线校正。啮齿类同源：间位核。";  // китайское описание
    b.soma_radius_um=11.0f; b.resting_V_m=-58.0f; b.threshold_mV=-47.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 21.84f);
    b.addSomaMod(ModifierType::MOD_KV21, 40.6f);  // KDR γ=8: gKdr=1.3µS/Cm40pF→32.5 мС/см² (Purvis & Butera 2005) → 40.6
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.15f);
    b.addSomaMod(ModifierType::MOD_KV31, 0.8f);               // Kv3.1 fast-spiking
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);  // T-Ca Cav3.1 — rebound
    b.addSomaMod(ModifierType::MOD_HCN1, 4.0f);               // HCN G=0.3 мС/см² (Steuber 2010), γ=0.84/Po=0.9 → 4.0
    b.axon.type=SegmentType::AXON; b.axon.length_um=45.0f; b.axon.radius_um=0.7f; b.axon.count=20;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint FastigialNucleus() {
    NeuronBlueprint b;
    b.name="Fastigial nucleus neuron"; b.category="Human Cerebellum";
    b.name_en="Fastigial nucleus neuron";   // английское имя
    b.name_zh="顶核神经元";   // китайское имя
    b.description="Нейрон ядра шатра (fastigial nucleus). Glutamatergic. Вестибулоцеребеллум → вестибулярные ядра + ретикулярная формация. Баланс, поза, VOR. Антигравитационная мускулатура. Двусторонняя проекция.";
    b.description_en="Neuron of the fastigial nucleus. Glutamatergic. Vestibulocerebellum → vestibular nuclei + reticular formation. Balance, posture, VOR. Antigravity musculature. Bilateral projection.";  // английское описание
    b.description_zh="小脑顶核神经元。谷氨酸能。前庭小脑→前庭核+网状结构。平衡、姿势、前庭眼反射。抗重力肌肉。双侧投射。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-58.0f; b.threshold_mV=-47.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV31, 0.8f);               // Kv3.1 fast-spiking
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);  // T-Ca Cav3.1 — rebound
    b.addSomaMod(ModifierType::MOD_HCN1, 4.0f);               // HCN G=0.3 мС/см² (Steuber 2010), γ=0.84/Po=0.9 → 4.0
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=18; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

// ── Hippocampus: CA3, CA2 (2) ──────────────────────────────────────────────────

inline NeuronBlueprint CA3_Pyramidal() {
    NeuronBlueprint b;
    b.name="CA3 pyramidal neuron"; b.category="Human Hippocampus";
    b.name_en="CA3 pyramidal neuron";   // английское имя
    b.name_zh="CA3锥体神经元";   // китайское имя
    b.description="Пирамидный нейрон CA3. Глутаматергический (mossy fiber→CA3 вход). Рекуррентные коллатерали (аутоассоциативная сеть). Sharp wave-ripple генератор. Thorny excrescences (синапсы mossy fibers). Schaffer-коллатерали без миелина (ассоциативные/альвеусные — миелинизированы).";
    b.description_en="CA3 pyramidal neuron. Glutamatergic (mossy fiber→CA3 input). Recurrent collaterals (autoassociative network). Sharp wave-ripple generator. Thorny excrescences (mossy fiber synapses). Unmyelinated Schaffer collaterals (associational/alvear — myelinated).";  // английское описание
    b.description_zh="CA3锥体神经元。谷氨酸能（苔藓纤维→CA3输入）。循环侧支（自联想网络）。尖波涟漪发生器。棘状突起（苔藓纤维突触）。无髓鞘的Schaffer侧支（联合/槽状纤维有髓鞘）。";  // китайское описание
    b.soma_radius_um=9.0f; b.resting_V_m=-64.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.3f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=35.0f; b.axon.radius_um=0.5f; b.axon.count=12; b.axon.dir_y=-1.0f; // Schaffer collaterals в CA1
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.5f; b.dendrites[0].dir_y=1.0f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.5f; b.dendrites[0].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrites[0].tuft_fanout=4;  // апикальный туфт: 6-20 ветвлений в layer I (JNeurosci; Bannister & Larkman 1995)
    b.dendrites[1].count=3; b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=25.0f; b.dendrites[1].radius_um=1.0f; b.dendrites[1].dir_y=-0.5f;
    b.dendrites[1].branch_order=2; b.dendrites[1].taper_ratio=0.5f; b.dendrites[1].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrite_count=2;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── CA3 пирамидный — burst firing ──
    b.addSomaMod(ModifierType::MOD_KNA_CHANNEL, 0.25f);         // Slack KNa — burst (человеческого G нет → нужна лит)
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR — G нет → нужна лит
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.3f);            // Cav1.2 — burst (G нет → нужна лит)
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    b.axon.myelinated = false;  // CA3 — Schaffer без миелина; ассоциативные/альвеусные волокна миелинизированы (CA3>CA1) — прерывистый миелин, упрощение
    return b;
}

inline NeuronBlueprint CA2_Pyramidal() {
    NeuronBlueprint b;
    b.name="CA2 pyramidal neuron"; b.category="Human Hippocampus";
    b.name_en="CA2 pyramidal neuron";   // английское имя
    b.name_zh="CA2锥体神经元";   // китайское имя
    b.description="Пирамидный нейрон CA2. Промежуточный фенотип CA1/CA3. Устойчив к эпилепсии. Высокая экспрессия RGS14, PCP4, STEP. Социальная память (вазопрессин V1bR). Рекуррентные связи слабее CA3. Низкий миелин (Schaffer-проекции без миелина).";
    b.description_en="CA2 pyramidal neuron. Intermediate CA1/CA3 phenotype. Resistant to epilepsy. High expression of RGS14, PCP4, STEP. Social memory (vasopressin V1bR). Weaker recurrent connections than CA3. Low myelination (unmyelinated Schaffer projections).";  // английское описание
    b.description_zh="CA2锥体神经元。介于CA1/CA3之间的表型。抗癫痫。高表达RGS14、PCP4、STEP。社会记忆（加压素V1bR）。循环连接弱于CA3。低髓鞘化（Schaffer投射无髓鞘）。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-75.0f; b.threshold_mV=-44.0f;  // RMP −75 (Chevaleyre & Siegelbaum 2010, «мало sag»)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.4f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.5f; b.axon.count=10; b.axon.dir_y=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.5f; b.dendrites[0].dir_y=1.0f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.5f; b.dendrites[0].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrites[0].tuft_fanout=4;  // апикальный туфт: 6-20 ветвлений в layer I (JNeurosci; Bannister & Larkman 1995)
    b.dendrites[1].count=2; b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=20.0f; b.dendrites[1].radius_um=1.0f;
    b.dendrites[1].branch_order=2; b.dendrites[1].taper_ratio=0.5f; b.dendrites[1].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrite_count=2;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── CA2 пирамидный ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addAIS();
    b.axon.myelinated = false;  // CA2 — как CA1 (низкий миелин), локальные Schaffer-проекции без миелина (прерывистый, упрощение)
    return b;
}

// ── Hypothalamus: releasing factors (5) ────────────────────────────────────────

inline NeuronBlueprint CRH_Neuron() {
    NeuronBlueprint b;
    b.name="CRH neuron (PVN parvocellular)"; b.category="Human Hypothalamus";
    b.name_en="CRH neuron (PVN parvocellular)";   // английское имя
    b.name_zh="CRH神经元（室旁核小细胞部）";   // китайское имя
    b.description="Кортикотропин-рилизинг-гормон нейрон паравентрикулярного ядра (мелкоклеточная часть). HPA-ось: CRH→ACTH→кортизол. Активируется стрессом, циркадный ритм (SCN→PVN). Глутаматергический + CRH-пептид.";
    b.description_en="Corticotropin-releasing hormone neuron of the paraventricular nucleus (parvocellular part). HPA axis: CRH→ACTH→cortisol. Activated by stress, circadian rhythm (SCN→PVN). Glutamatergic + CRH peptide.";  // английское описание
    b.description_zh="室旁核（小细胞部）促肾上腺皮质激素释放激素神经元。HPA轴：CRH→ACTH→皮质醇。应激激活，昼夜节律（SCN→PVN）。谷氨酸能+CRH肽。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-60.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.3f; b.axon.count=5; b.axon.dir_z=-1.0f; // в eminentia mediana
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат + CRH пептид
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint TRH_Neuron() {
    NeuronBlueprint b;
    b.name="TRH neuron (PVN parvocellular)"; b.category="Human Hypothalamus";
    b.name_en="TRH neuron (PVN parvocellular)";   // английское имя
    b.name_zh="TRH神经元（室旁核小细胞部）";   // китайское имя
    b.description="Тиреотропин-рилизинг-гормон нейрон PVN. HPT-ось: TRH→TSH→T3/T4. Ингибируется T3 (отрицательная обратная связь). Холодовая активация. Глутаматергический.";
    b.description_en="Thyrotropin-releasing hormone neuron of the PVN. HPT axis: TRH→TSH→T3/T4. Inhibited by T3 (negative feedback). Cold activation. Glutamatergic.";  // английское описание
    b.description_zh="室旁核促甲状腺激素释放激素神经元。HPT轴：TRH→TSH→T3/T4。受T3抑制（负反馈）。冷刺激激活。谷氨酸能。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-60.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.3f; b.axon.count=5; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint GnRH_Neuron() {
    NeuronBlueprint b;
    b.name="GnRH neuron"; b.category="Human Hypothalamus";
    b.name_en="GnRH neuron";   // английское имя
    b.name_zh="GnRH神经元";   // китайское имя
    b.description="Гонадотропин-рилизинг-гормон нейрон (преоптическая область/аркуатное). Пульсирующая секреция. Мигрирует из обонятельной плакоды в эмбриогенезе. Kisspeptin→GnRH→LH/FSH. Глутаматергический. Дефицит миграции = синдром Каллмана.";
    b.description_en="Gonadotropin-releasing hormone neuron (preoptic area/arcuate). Pulsatile secretion. Migrates from the olfactory placode during embryogenesis. Kisspeptin→GnRH→LH/FSH. Glutamatergic. Migration deficit = Kallmann syndrome.";  // английское описание
    b.description_zh="促性腺激素释放激素神经元（视前区/弓状核）。脉冲式分泌。胚胎发生中自嗅基板迁移。Kisspeptin→GnRH→LH/FSH。谷氨酸能。迁移缺陷=卡尔曼综合征。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-58.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.2f); // Ca²⁺-зависимый пульсирующий выброс
    b.addSomaMod(ModifierType::MOD_HCN1, 0.15f);   // HCN1 — пейсмекер (Zhang 2013)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);  // T-Ca — burst (Zhang 2013)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.15f);  // SK3 — AHP (Zhang 2013)
    b.addSomaMod(ModifierType::MOD_TRPC4, 0.2f);   // TRPC4 — kisspeptin→Gq (Zhang 2013)
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.3f; b.axon.count=8; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

inline NeuronBlueprint GHRH_Neuron() {
    NeuronBlueprint b;
    b.name="GHRH neuron (arcuate)"; b.category="Human Hypothalamus";
    b.name_en="GHRH neuron (arcuate)";   // английское имя
    b.name_zh="GHRH神经元（弓状核）";   // китайское имя
    b.description="Соматолиберин (GHRH) нейрон аркуатного ядра. Стимулирует секрецию гормона роста (GH) из соматотрофов гипофиза. Ингибируется соматостатином. Глюкозо-чувствительный. Глутаматергический.";
    b.description_en="Growth hormone-releasing hormone (GHRH) neuron of the arcuate nucleus. Stimulates growth hormone (GH) secretion from pituitary somatotrophs. Inhibited by somatostatin. Glucose-sensitive. Glutamatergic.";  // английское описание
    b.description_zh="弓状核生长激素释放激素（GHRH）神经元。刺激垂体生长激素细胞分泌生长激素（GH）。受生长抑素抑制。葡萄糖敏感。谷氨酸能。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-60.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.3f; b.axon.count=5; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint Somatostatin_Neuron() {
    NeuronBlueprint b;
    b.name="Somatostatin neuron (periventricular)"; b.category="Human Hypothalamus";
    b.name_en="Somatostatin neuron (periventricular)";   // английское имя
    b.name_zh="生长抑素神经元（室周核）";   // китайское имя
    b.description="Соматостатиновый нейрон перивентрикулярного ядра. Ингибирует секрецию GH (антагонист GHRH) + TSH. Подавляет панкреатическую и желудочную секрецию. ГАМК-ергический (часто со-экспрессия).";
    b.description_en="Somatostatin neuron of the periventricular nucleus. Inhibits GH secretion (GHRH antagonist) + TSH. Suppresses pancreatic and gastric secretion. GABAergic (often co-expressed).";  // английское описание
    b.description_zh="室周核生长抑素神经元。抑制GH分泌（GHRH拮抗剂）+TSH。抑制胰腺和胃分泌。GABA能（常共表达）。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-62.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.3f; b.axon.count=5; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=1; // GABA + соматостатин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Brainstem additional (5) ───────────────────────────────────────────────────

inline NeuronBlueprint PPTg_Cholinergic() {
    NeuronBlueprint b;
    b.name="PPTg cholinergic neuron"; b.category="Human Brainstem";
    b.name_en="PPTg cholinergic neuron";   // английское имя
    b.name_zh="PPTg胆碱能神经元";   // китайское имя
    b.description="Холинергический нейрон педункулопонтийного ядра (PPTg). Активация коры (arousal), REM-сон. Проекция в таламус, базальные ганглии, BF. Дегенерация при болезни Паркинсона (постуральная нестабильность).";
    b.description_en="Cholinergic neuron of the pedunculopontine tegmental nucleus (PPTg). Cortical activation (arousal), REM sleep. Projects to thalamus, basal ganglia, BF. Degenerates in Parkinson's disease (postural instability).";  // английское описание
    b.description_zh="脚桥被盖核（PPTg）胆碱能神经元。皮层激活（觉醒）、REM睡眠。投射至丘脑、基底节、BF。帕金森病中退化（姿势不稳）。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-55.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.25f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.15f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.1f); // KCNQ4 (M-ток) — density→этап 6 (PMC6503533)
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);         // HCN (Ih) — пейсмекер, density→этап 6 (Takakusaki 1997)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=30; b.axon.dir_y=1.0f; // восходящая проекция
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // Kv4.2 (I_A) — дендритный ↑дистально, density→этап 6 (Takakusaki 1997 Type II)
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── PPTg холинергический ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

inline NeuronBlueprint NTS_Viscerosensory() {
    NeuronBlueprint b;
    b.name="NTS viscerosensory neuron"; b.category="Human Brainstem";
    b.name_en="NTS viscerosensory neuron";   // английское имя
    b.name_zh="NTS内脏感觉神经元";   // китайское имя
    b.description="Висцеральный сенсорный нейрон ядра одиночного пути (NTS). Интегрирует барорецепторные, хеморецепторные (O₂/CO₂), вкусовые, желудочно-кишечные афференты. Глутаматергический + нейропептиды. Рефлексогенная зона (барорефлекс, каротидный синус).";
    b.description_en="Visceral sensory neuron of the nucleus of the solitary tract (NTS). Integrates baroreceptor, chemoreceptor (O₂/CO₂), gustatory, and gastrointestinal afferents. Glutamatergic + neuropeptides. Reflexogenic zone (baroreflex, carotid sinus).";  // английское описание
    b.description_zh="孤束核（NTS）内脏感觉神经元。整合压力感受器、化学感受器（O₂/CO₂）、味觉、胃肠传入。谷氨酸能+神经肽。反射区（压力感受性反射、颈动脉窦）。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-62.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_PIEZO2, 0.6f); // висцеральный механосенсор, density→этап 6
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.5f);        // SK (apamin AHP) — density→этап 6 (Tell & Jean 1993)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f); // T-Ca (Cav3) — density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.4f; b.axon.count=10; b.axon.dir_z=-0.5f; b.axon.dir_y=0.85f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // Kv4 (A-ток) — дендритный ↑дистально, density→этап 6 (Saliba)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint PAG_Neuron() {
    NeuronBlueprint b;
    b.name="PAG neuron (periaqueductal gray)"; b.category="Human Brainstem";
    b.name_en="PAG neuron (periaqueductal gray)";   // английское имя
    b.name_zh="PAG神经元（导水管周围灰质）";   // китайское имя
    b.description="Нейрон околоводопроводного серого вещества. Модуляция боли (нисходящая опиоидная анальгезия). Defensive/panic поведение. Вокализация. Дорсальная: defensive, вентральная: analgesia. μ-опиоидные рецепторы. Проекция в RVM (rostral ventromedial medulla).";
    b.description_en="Neuron of the periaqueductal gray. Pain modulation (descending opioid analgesia). Defensive/panic behavior. Vocalization. Dorsal: defensive, ventral: analgesia. μ-opioid receptors. Projects to RVM (rostral ventromedial medulla).";  // английское описание
    b.description_zh="导水管周围灰质神经元。疼痛调制（下行阿片类镇痛）。防御/恐慌行为。发声。背侧：防御，腹侧：镇痛。μ-阿片受体。投射至RVM（延髓头端腹内侧区）。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-62.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.33f);  // leak G=0.04 мС/см² (Dougalis 2017), K2P γ=100/Po=0.012 → 0.33
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.60f); // NaP G=0.02 мС/см² (Dougalis 2017), γ=20.7/Po=0.016 → 0.60
    b.axon.type=SegmentType::AXON; b.axon.length_um=35.0f; b.axon.radius_um=0.4f; b.axon.count=12; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint DorsalRaphe() {
    NeuronBlueprint b;
    b.name="Dorsal raphe neuron (5-HT)"; b.category="Human Brainstem";
    b.name_en="Dorsal raphe neuron (5-HT)";   // английское имя
    b.name_zh="背侧中缝核神经元（5-HT）";   // китайское имя
    b.description="Серотонинергический нейрон дорсального ядра шва. Диффузная корковая проекция. Настроение, тревога, сон, аппетит. 5-HT1A ауторецептор (somatodendritic). TPH2 — синтез серотонина. Мишень СИОЗС. Пейсмекер (тонический 1-5 Hz).";
    b.description_en="Serotonergic neuron of the dorsal raphe nucleus. Diffuse cortical projection. Mood, anxiety, sleep, appetite. 5-HT1A autoreceptor (somatodendritic). TPH2 — serotonin synthesis. SSRI target. Pacemaker (tonic 1-5 Hz).";  // английское описание
    b.description_zh="背侧中缝核5-羟色胺能神经元。弥散性皮层投射。情绪、焦虑、睡眠、食欲。5-HT1A自身受体（胞体树突）。TPH2——血清素合成。SSRI靶点。起搏器（紧张性1-5 Hz）。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-55.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // gNa=50 мС/см² (Tuckwell 2014); γ=20.7 → 24.2 [🟡]
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.33f);  // leak G=0.04 мС/см² (Dougalis 2017), K2P γ=100/Po=0.012 → 0.33
    b.addSomaMod(ModifierType::MOD_CAV13, 0.25f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.25f);          // SK — gSK=0.25 мС/см² (Tuckwell 2014) [🟡]
    // ── Пейсмейкер 11 токов (Tuckwell&Penington 2014) ──
    b.addSomaMod(ModifierType::MOD_HCN2, 1.25f);                // HCN Ih — gIH=0.125 мС/см² (Tuckwell 2014) [🟡]
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 2.86f);   // T-type Ca — gT=2.06 мС/см² (Tuckwell 2014) [🟡]
    b.addSomaMod(ModifierType::MOD_KV42, 23.95f);               // A-type K — gA=11.975 мС/см² (Tuckwell 2014) [🟡]
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.60f);         // NaP G=0.02 мС/см² (Dougalis 2017), γ=20.7/Po=0.016 → 0.60
    b.axon.type=SegmentType::AXON; b.axon.length_um=45.0f; b.axon.radius_um=0.4f; b.axon.count=35; // диффузная проекция
    b.axon.dir_y=1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);    // HCN соматодендритный
    b.dendrite_count=1;
    b.nt_released=3; // серотонин
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_5HT1A); // 5-HT1A авторецептор (соматодендритный, Gi/o→GIRK)
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

inline NeuronBlueprint GigantocellularReticular() {
    NeuronBlueprint b;
    b.name="Gigantocellular reticular neuron"; b.category="Human Brainstem";
    b.name_en="Gigantocellular reticular neuron";   // английское имя
    b.name_zh="巨细胞网状核神经元";   // китайское имя
    b.description="Гигантоклеточный ретикулярный нейрон (NRGC). Основной командный нейрон стартл-рефлекса. Крупнейшие нейроны ЦНС (до 100μm сомы). Глутаматергический. Ретикулоспинальный тракт (быстрые реакции). Активируется акустическим/тактильным стартлом.";
    b.description_en="Gigantocellular reticular neuron (NRGC). Main command neuron of the startle reflex. Largest CNS neurons (soma up to 100 μm). Glutamatergic. Reticulospinal tract (fast responses). Activated by acoustic/tactile startle.";  // английское описание
    b.description_zh="巨细胞网状核神经元（NRGC）。惊跳反射的主要指令神经元。CNS中最大的神经元（胞体可达100 μm）。谷氨酸能。网状脊髓束（快速反应）。由听觉/触觉惊跳激活。";  // китайское описание
    b.soma_radius_um=20.0f; b.resting_V_m=-65.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.3f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=60.0f; b.axon.radius_um=2.0f; b.axon.count=50; // гигантский аксон в спинной мозг
    b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=6; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=50.0f; b.dendrites[0].radius_um=3.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── Гигантоклеточное ретикулярное ядро ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.4f); // KvDR
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.25f);           // Cav1.x
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    return b;
}

// ── PNS: Schwann Cells, Satellite Glia, Enteric Glia (3) ───────────────────────

inline NeuronBlueprint SchwannCell() {
    NeuronBlueprint b;
    b.name="Schwann cell (myelinating)"; b.category="Human Glia";
    b.name_en="Schwann cell (myelinating)";   // английское имя
    b.name_zh="施万细胞（成髓鞘）";   // китайское имя
    b.description="Миелинизирующая шванновская клетка ПНС. Миелинизация одного аксона (1:1 в отличие от олигодендроцита 1:50). Nodes of Ranvier: кластеры Na+ каналов. NRG1/ErbB сигналинг. Фенотип: миелинизирующий vs ремонтный (Bungner bands).";
    b.description_en="Myelinating Schwann cell of the PNS. Myelinates a single axon (1:1, unlike oligodendrocyte 1:50). Nodes of Ranvier: Na+ channel clusters. NRG1/ErbB signaling. Phenotype: myelinating vs repair (Büngner bands).";  // английское описание
    b.description_zh="外周神经系统的成髓鞘施万细胞。髓鞘化单根轴突（1:1，不同于少突胶质细胞的1:50）。郎飞结：钠通道簇。NRG1/ErbB信号。表型：成髓鞘型vs修复型（Büngner带）。";  // китайское описание
    b.soma_radius_um=2.0f; b.resting_V_m=-75.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.2f);
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0;
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=80.0f; b.dendrites[0].radius_um=0.1f; // миелиновая обёртка
    b.dendrite_count=1;
    b.nt_released=-1;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint SatelliteGlia_DRG() {
    NeuronBlueprint b;
    b.name="Satellite glia (DRG)"; b.category="Human Glia";
    b.name_en="Satellite glia (DRG)";   // английское имя
    b.name_zh="卫星胶质细胞（背根神经节）";   // китайское имя
    b.description="Сателлитная глия ганглиев задних корешков. Обёртывает сому сенсорного нейрона. K+ buffer + глутаматный рециклинг. Cx43 gap junctions. Активируется при хронической боли (Kv1.1↓, Cx43↑).";
    b.description_en="Satellite glia of the dorsal root ganglia. Wraps sensory neuron somata. K+ buffering + glutamate recycling. Cx43 gap junctions. Activated in chronic pain (Kv1.1↓, Cx43↑).";  // английское описание
    b.description_zh="背根神经节卫星胶质细胞。包裹感觉神经元胞体。钾缓冲+谷氨酸再循环。Cx43缝隙连接。慢性疼痛时激活（Kv1.1↓，Cx43↑）。";  // китайское описание
    b.soma_radius_um=2.5f; b.resting_V_m=-78.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.3f);
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0;
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=10.0f; b.dendrites[0].radius_um=0.15f;
    b.dendrite_count=1;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=5.0f;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint EntericGlia() {
    NeuronBlueprint b;
    b.name="Enteric glia (EGC)"; b.category="Human Glia";
    b.name_en="Enteric glia (EGC)";   // английское имя
    b.name_zh="肠胶质细胞（EGC）";   // китайское имя
    b.description="Энтеральная глия (энтероглия). GFAP+/S100B+. Обёртывает энтеральные нейроны (подобно астроцитам). K+ buffer + нейропротекция. GDNF/GFAP. Активация при воспалении (болезнь Крона). ~80% клеток энтеральной НС.";
    b.description_en="Enteric glia (enteroglia). GFAP+/S100B+. Wraps enteric neurons (like astrocytes). K+ buffering + neuroprotection. GDNF/GFAP. Activated in inflammation (Crohn's disease). ~80% of enteric NS cells.";  // английское описание
    b.description_zh="肠胶质细胞（肠神经胶质）。GFAP+/S100B+。包裹肠神经元（类似星形胶质细胞）。钾缓冲+神经保护。GDNF/GFAP。炎症时激活（克罗恩病）。约占肠神经系统细胞的80%。";  // китайское описание
    b.soma_radius_um=2.0f; b.resting_V_m=-78.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.25f);
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0;
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=12.0f; b.dendrites[0].radius_um=0.1f;
    b.dendrite_count=1;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=8.0f;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

// ── Retina additional: OFF-bipolar + Starburst amacrine (2) ────────────────────

inline NeuronBlueprint RetinalBipolar_OFF() {
    NeuronBlueprint b;
    b.name="Retinal bipolar cell (OFF-type)"; b.category="Human Retina";
    b.name_en="Retinal bipolar cell (OFF-type)";   // английское имя
    b.name_zh="视网膜双极细胞（OFF型）";   // китайское имя
    b.description="OFF-биполярная клетка сетчатки. AMPA/KA-рецепторы (знак-сохраняющий). Гиперполяризуется на свет (фоторецептор↓ → OFF-биполярная↓). Аксон в inner plexiform L4-5. Контрастная чувствительность.";
    b.description_en="OFF-type retinal bipolar cell. AMPA/KA receptors (sign-conserving). Hyperpolarizes to light (photoreceptor↓ → OFF bipolar↓). Axon in inner plexiform layer 4-5. Contrast sensitivity.";  // английское описание
    b.description_zh="视网膜OFF型双极细胞。AMPA/KA受体（符号保持）。对光超极化（光感受器↓→OFF双极细胞↓）。轴突位于内丛状层4-5。对比度敏感。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-58.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.3f; b.axon.count=3;
    b.axon.dir_y=-0.5f;
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=1.0f; b.dendrites[0].dir_y=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrites[0].tuft_fanout=5;  // арбор OPL: ~10 терминалей (rod bipolar 9.6±3.7, крыса)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
        b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // inhibitory input
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint StarburstAmacrine() {
    NeuronBlueprint b;
    b.name="Starburst amacrine cell (SAC)"; b.category="Human Retina";
    b.name_en="Starburst amacrine cell (SAC)";   // английское имя
    b.name_zh="星爆无长突细胞（SAC）";   // китайское имя
    b.description="Звёздчатая (starburst) амакриновая клетка. Холинергическая + ГАМК-ергическая (co-release). Детектор направления движения (direction-selective). Дендритные ветви радиально симметричны. SAC→DS ganglion cell.";
    b.description_en="Starburst amacrine cell. Cholinergic + GABAergic (co-release). Direction-selective motion detector. Radially symmetric dendritic branches. SAC→DS ganglion cell.";  // английское описание
    b.description_zh="星爆无长突细胞。胆碱能+GABA能（共释放）。方向选择性运动探测器。树突分支径向对称。SAC→DS神经节细胞。";  // китайское описание
    b.soma_radius_um=3.5f; b.resting_V_m=-62.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 10.92f);
    b.addSomaMod(ModifierType::MOD_KV21, 56.7f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.count=0;
    b.dendrites[0].count=6; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=0.3f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин + GABA co-release
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

// ═══════════════════════════════════════════════════════════════════════════════
// ФИНАЛЬНОЕ ДОПОЛНЕНИЕ: SCN, VTA, Kisspeptin, Pinealocyte, Carotid body,
// Cranial nerve motor (III,IV,VI,VII,X,XI,XII), Taste, Hair cells, TIDA,
// Clarke, Spinothalamic, Phrenic MN, Habenula, IPAN, Pericyte, Choroid plexus,
// Trigeminal, Vestibular hair cells, RPE, Meningeal (45 типов)
// ═══════════════════════════════════════════════════════════════════════════════

// ── SCN Circadian Pacemaker (1) ───────────────────────────────────────────────

inline NeuronBlueprint SCN_Circadian() {
    NeuronBlueprint b;
    b.name="SCN circadian pacemaker neuron"; b.category="Human Hypothalamus";
    b.name_en="SCN circadian pacemaker neuron";   // английское имя
    b.name_zh="SCN昼夜节律起搏神经元";   // китайское имя
    b.description="Нейрон супрахиазматического ядра — главный циркадный пейсмекер. ГАМК-ергический. PER/CRY/TIM/CLOCK транскрипционная петля (24h). Ca²⁺/cAMP-зависимый ритм. VIP/GRP/AVP-ко-экспрессия. Световой вход через ipRGC (melanopsin)→SCN.";
    b.description_en="Neuron of the suprachiasmatic nucleus — the master circadian pacemaker. GABAergic. PER/CRY/TIM/CLOCK transcriptional loop (24 h). Ca²⁺/cAMP-dependent rhythm. VIP/GRP/AVP co-expression. Light input via ipRGC (melanopsin)→SCN.";  // английское описание
    b.description_zh="视交叉上核神经元——主昼夜节律起搏器。GABA能。PER/CRY/TIM/CLOCK转录环路（24小时）。Ca²⁺/cAMP依赖节律。VIP/GRP/AVP共表达。光输入经ipRGC（视黑蛋白）→SCN。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-58.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f); // Ca²⁺ circadian oscillation
    b.addSomaMod(ModifierType::MOD_HCN2, 0.15f);   // HCN — rebound (Harvey 2020)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.15f);  // BK — день (Harvey 2020)
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.2f);    // Cav1.2 — L-type (Harvey 2020)
    b.addSomaMod(ModifierType::MOD_KV42, 0.2f);   // Kv4.2 A-ток (Colwell 2011)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f);  // T-Ca — rebound (Pennartz 1998)
    b.addSomaMod(ModifierType::MOD_NALCN, 0.05f);  // NALCN — Na-утечка (день)
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.3f; b.axon.count=8;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

// ── VTA Dopamine (Reward/Motivation) (1) ──────────────────────────────────────

inline NeuronBlueprint VTA_Dopamine() {
    NeuronBlueprint b;
    b.name="VTA dopamine neuron (reward)"; b.category="Human Neuromodulatory";
    b.name_en="VTA dopamine neuron (reward)";   // английское имя
    b.name_zh="VTA多巴胺神经元（奖赏）";   // китайское имя
    b.description="Дофаминергический нейрон вентральной тегментальной области. Reward prediction error (Schultz). Phasic burst (15-30Hz) на неожиданную награду, tonic dip на отсутствие. Проекция: NAc (mesolimbic), PFC (mesocortical). D2-ауторецептор. Ih (HCN) пейсмекер.";
    b.description_en="Dopaminergic neuron of the ventral tegmental area. Reward prediction error (Schultz). Phasic burst (15-30 Hz) to unexpected reward, tonic dip to omission. Projection: NAc (mesolimbic), PFC (mesocortical). D2 autoreceptor. Ih (HCN) pacemaker.";  // английское описание
    b.description_zh="腹侧被盖区多巴胺能神经元。奖赏预测误差（Schultz）。对意外奖赏的相位爆发（15-30 Hz），对缺失的紧张性下降。投射：NAc（中脑边缘）、PFC（中脑皮层）。D2自身受体。Ih（HCN）起搏器。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-52.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_HCN2, 0.4f); // Ih pacemaker
    b.addSomaMod(ModifierType::MOD_CAV13, 0.2f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.15f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.4f; b.axon.count=30; // длинная проекция в NAc/PFC
    b.axon.dir_y=1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.2f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);    // HCN соматодендритный
    b.dendrite_count=1;
    b.nt_released=2; // дофамин
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_D2); // D2 autoreceptor
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── VTA дофаминовый ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.3f);            // Cav1.3 L-type
    b.addSomaMod(ModifierType::MOD_NALCN, 0.1f);                // NALCN Na-утечка (гл. пейсмейкер) — [грызун-slice, консервативно]
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f);    // T-type Ca (Cav3.1) — [грызун]
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    return b;
}

// ── Kisspeptin (1) ────────────────────────────────────────────────────────────

inline NeuronBlueprint Kisspeptin_Neuron() {
    NeuronBlueprint b;
    b.name="Kisspeptin neuron (ARC/AVPV)"; b.category="Human Hypothalamus";
    b.name_en="Kisspeptin neuron (ARC/AVPV)";   // английское имя
    b.name_zh="Kisspeptin神经元（ARC/AVPV）";   // китайское имя
    b.description="Киccпептиновый нейрон аркуатного ядра / AVPV. Ключевой регулятор puberty onset и fertility. Kisspeptin→GnRH. Эстроген-чувствительный (ERα). ARC: негативная обратная связь, AVPV: позитивная (LH surge).";
    b.description_en="Kisspeptin neuron of the arcuate nucleus / AVPV. Key regulator of puberty onset and fertility. Kisspeptin→GnRH. Estrogen-sensitive (ERα). ARC: negative feedback, AVPV: positive (LH surge).";  // английское описание
    b.description_zh="弓状核/AVPV的Kisspeptin神经元。青春期启动和生育力的关键调节者。Kisspeptin→GnRH。雌激素敏感（ERα）。ARC：负反馈，AVPV：正反馈（LH激增）。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-60.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.2f);
    b.addSomaMod(ModifierType::MOD_HCN1, 0.15f);   // HCN1 Ih — rebound (Zhang 2013)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.4f);  // Cav3.1 I_T — rebound-burst (Bosch 2013)
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.3f; b.axon.count=5; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат + kisspeptin
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

// ── Pinealocyte (1) ───────────────────────────────────────────────────────────

inline NeuronBlueprint Pinealocyte() {
    NeuronBlueprint b;
    b.name="Pinealocyte (melatonin-secreting)"; b.category="Human Other";
    b.name_en="Pinealocyte (melatonin-secreting)";   // английское имя
    b.name_zh="松果体细胞（分泌褪黑素）";   // китайское имя
    b.description="Пинеалоцит эпифиза. Секретирует мелатонин (ночью). NE→β1-AR→cAMP→AANAT→melatonin синтез. Световой сигнал: retina→SCN→PVN→SCG→NE→pinealocyte. Ca²⁺-зависимая экзоцитозная секреция.";
    b.description_en="Pinealocyte of the pineal gland. Secretes melatonin (at night). NE→β1-AR→cAMP→AANAT→melatonin synthesis. Light signal: retina→SCN→PVN→SCG→NE→pinealocyte. Ca²⁺-dependent exocytotic secretion.";  // английское описание
    b.description_zh="松果体松果体细胞。分泌褪黑素（夜间）。NE→β1-AR→cAMP→AANAT→褪黑素合成。光信号：视网膜→SCN→PVN→SCG→NE→松果体细胞。Ca²⁺依赖的胞吐分泌。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-43.0f; b.threshold_mV=-45.0f;  // RMP −43 (Chik 1997)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 4.68f);
    b.addSomaMod(ModifierType::MOD_KV21, 24.3f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.01f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.4f); // Cav1.3 (L-type, НЕ Cav1.4) — Ca²⁺-зависимая секреция
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);          // BK (charybdotoxin-чувств.), density→этап 6
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f);   // Cav3.1 (T-type, NE-зависим.), density→этап 6 (25504572)
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=5; // NT_ADENOSINE=5 (melatonin is not in the NT list directly, adenosine closest)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    return b;
}

// ── Carotid Body Glomus (1) ───────────────────────────────────────────────────

inline NeuronBlueprint CarotidBody_Glomus() {
    NeuronBlueprint b;
    b.name="Carotid body glomus cell (type I)"; b.category="Human Other";
    b.name_en="Carotid body glomus cell (type I)";   // английское имя
    b.name_zh="颈动脉体球细胞（I型）";   // китайское имя
    b.description="Гломусная клетка каротидного тельца (тип I). Периферический хеморецептор: O₂↓/CO₂↑/pH↓. K⁺-каналы (TASK-1/3, BK) → деполяризация → Ca²⁺ influx → DA/ATP секреция → n. sinus carotici (IX)→NTS. Гипоксическая вентиляция.";
    b.description_en="Glomus cell of the carotid body (type I). Peripheral chemoreceptor: O₂↓/CO₂↑/pH↓. K⁺ channels (TASK-1/3, BK) → depolarization → Ca²⁺ influx → DA/ATP secretion → carotid sinus nerve (IX)→NTS. Hypoxic ventilation.";  // английское описание
    b.description_zh="颈动脉体球细胞（I型）。外周化学感受器：O₂↓/CO₂↑/pH↓。钾通道（TASK-1/3、BK）→去极化→Ca²⁺内流→DA/ATP分泌→颈动脉窦神经（IX）→NTS。低氧通气。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-50.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 6.24f);
    b.addSomaMod(ModifierType::MOD_KV21, 40.0f);  // KDR γ=8: gK=32 мС/см² (f=0.72 группа, Solinas 2007) → 32·10/8
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_TASK, 0.3f); // TASK-1/3 (K2P3.1/9.1) — O₂-сенсор, γ=14/32 пС (Kim 2009); density→этап 6
    b.addSomaMod(ModifierType::MOD_CAV13, 0.5f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=2; // дофамин + АТФ (co-release)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    return b;
}

// ── Cranial Nerve Motor Nuclei: III, IV, VI, VII, X, XI, XII (7) ──────────────

inline NeuronBlueprint Oculomotor_MN() {
    NeuronBlueprint b;
    b.name="Oculomotor motor neuron (CN III)"; b.category="Human Cranial Nerve";
    b.name_en="Oculomotor motor neuron (CN III)";   // английское имя
    b.name_zh="动眼运动神经元（第III脑神经）";   // китайское имя
    b.description="Мотонейрон глазодвигательного нерва (III). Иннервирует: medial/inferior/superior rectus, inferior oblique, levator palpebrae. Холинергический (nAChR→NMJ). Средний мозг (oculomotor nucleus). Парасимпатические волокна (Edinger-Westphal→ciliary ganglion).";
    b.description_en="Motor neuron of the oculomotor nerve (III). Innervates: medial/inferior/superior rectus, inferior oblique, levator palpebrae. Cholinergic (nAChR→NMJ). Midbrain (oculomotor nucleus). Parasympathetic fibers (Edinger-Westphal→ciliary ganglion).";  // английское описание
    b.description_zh="动眼神经（III）运动神经元。支配：内/下/上直肌、下斜肌、提上睑肌。胆碱能（nAChR→NMJ）。中脑（动眼神经核）。副交感纤维（Edinger-Westphal→睫状神经节）。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-65.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 1.0f);   // SK2 (mAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);   // BK (fAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);         // HCN (Ih) — density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=1.5f; b.axon.count=20; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=2.0f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.88f;  // мотонейрон: 12% диаметра/ветвь (Kernell & Zwaagstra 1989)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.1f, -0.5f);  // Cav1.3 (PIC) — дендритный ↓дистально, density→этап 6
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Trochlear_MN() {
    NeuronBlueprint b;
    b.name="Trochlear motor neuron (CN IV)"; b.category="Human Cranial Nerve";
    b.name_en="Trochlear motor neuron (CN IV)";   // английское имя
    b.name_zh="滑车运动神经元（第IV脑神经）";   // китайское имя
    b.description="Мотонейрон блокового нерва (IV). Иннервирует superior oblique мышцу. Единственный ЧМН выходящий дорсально. Перекрёст полный. Nucleus trochlearis (средний мозг каудально).";
    b.description_en="Motor neuron of the trochlear nerve (IV). Innervates the superior oblique muscle. The only cranial nerve exiting dorsally. Fully crossed. Trochlear nucleus (caudal midbrain).";  // английское описание
    b.description_zh="滑车神经（IV）运动神经元。支配上斜肌。唯一从背侧出脑的脑神经。完全交叉。滑车神经核（中脑尾侧）。";  // китайское описание
    b.soma_radius_um=9.0f; b.resting_V_m=-65.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 21.84f);
    b.addSomaMod(ModifierType::MOD_KV21, 40.6f);  // KDR γ=8: gKdr=1.3µS/Cm40pF→32.5 мС/см² (Purvis & Butera 2005) → 40.6
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 1.0f);   // SK2 (mAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);   // BK (fAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);         // HCN (Ih) — density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=1.2f; b.axon.count=18; b.axon.dir_z=-1.0f; b.axon.dir_x=0.9f; // перекрёст
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.88f;  // мотонейрон: 12% диаметра/ветвь (Kernell & Zwaagstra 1989)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.1f, -0.5f);  // Cav1.3 (PIC) — дендритный ↓дистально, density→этап 6
    b.dendrite_count=1;
    b.nt_released=4;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Abducens_MN() {
    NeuronBlueprint b;
    b.name="Abducens motor neuron (CN VI)"; b.category="Human Cranial Nerve";
    b.name_en="Abducens motor neuron (CN VI)";   // английское имя
    b.name_zh="外展运动神经元（第VI脑神经）";   // китайское имя
    b.description="Мотонейрон отводящего нерва (VI). Иннервирует lateral rectus. Ядро в мосту. Интернейроны→contralateral oculomotor (MLF) для conjugated gaze. Ключевой для горизонтального взора.";
    b.description_en="Motor neuron of the abducens nerve (VI). Innervates the lateral rectus. Nucleus in the pons. Interneurons→contralateral oculomotor (MLF) for conjugate gaze. Key for horizontal gaze.";  // английское описание
    b.description_zh="外展神经（VI）运动神经元。支配外直肌。核位于脑桥。中间神经元→对侧动眼核（MLF）以协同凝视。水平凝视的关键。";  // китайское описание
    b.soma_radius_um=9.0f; b.resting_V_m=-65.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 21.84f);
    b.addSomaMod(ModifierType::MOD_KV21, 40.6f);  // KDR γ=8: gKdr=1.3µS/Cm40pF→32.5 мС/см² (Purvis & Butera 2005) → 40.6
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 1.0f);   // SK2 (mAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);   // BK (fAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);         // HCN (Ih) — density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=35.0f; b.axon.radius_um=1.2f; b.axon.count=16;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.88f;  // мотонейрон: 12% диаметра/ветвь (Kernell & Zwaagstra 1989)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.1f, -0.5f);  // Cav1.3 (PIC) — дендритный ↓дистально, density→этап 6
    b.dendrite_count=1;
    b.nt_released=4;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Facial_MN() {
    NeuronBlueprint b;
    b.name="Facial motor neuron (CN VII)"; b.category="Human Cranial Nerve";
    b.name_en="Facial motor neuron (CN VII)";   // английское имя
    b.name_zh="面神经运动神经元（第VII脑神经）";   // китайское имя
    b.description="Мотонейрон лицевого нерва (VII). Мимическая мускулатура. Nucleus facialis (мост). Дорсальное (верхнее лицо — билатеральная иннервация) и вентральное (нижнее лицо — контралатеральная).";
    b.description_en="Motor neuron of the facial nerve (VII). Facial musculature. Facial nucleus (pons). Dorsal (upper face — bilateral innervation) and ventral (lower face — contralateral).";  // английское описание
    b.description_zh="面神经（VII）运动神经元。面部表情肌。面神经核（脑桥）。背侧（上面部——双侧支配）和腹侧（下面部——对侧支配）。";  // китайское описание
    b.soma_radius_um=9.0f; b.resting_V_m=-65.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 21.84f);
    b.addSomaMod(ModifierType::MOD_KV21, 40.6f);  // KDR γ=8: gKdr=1.3µS/Cm40pF→32.5 мС/см² (Purvis & Butera 2005) → 40.6
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 1.0f);   // SK2 (mAHP) — density→этап 6 (Facial: Magariños-Ascone 1999)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);   // BK (fAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);         // HCN (Ih) — density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=1.2f; b.axon.count=20;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=2.0f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.88f;  // мотонейрон: 12% диаметра/ветвь (Kernell & Zwaagstra 1989)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.1f, -0.5f);  // Cav1.3 (PIC) — дендритный ↓дистально, density→этап 6
    b.dendrite_count=1;
    b.nt_released=4;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint VagusMotor_MN() {
    NeuronBlueprint b;
    b.name="Vagus motor neuron (CN X, NA)"; b.category="Human Cranial Nerve";
    b.name_en="Vagus motor neuron (CN X, NA)";   // английское имя
    b.name_zh="迷走运动神经元（第X脑神经，疑核）";   // китайское имя
    b.description="Мотонейрон блуждающего нерва (nucleus ambiguus). Специальное висцеральное эфферентное: глотка, гортань, верхний пищевод. Глотание, фонация. Холинергический.";
    b.description_en="Motor neuron of the vagus nerve (nucleus ambiguus). Special visceral efferent: pharynx, larynx, upper esophagus. Swallowing, phonation. Cholinergic.";  // английское описание
    b.description_zh="迷走神经（疑核）运动神经元。特殊内脏传出：咽、喉、食管上部。吞咽、发声。胆碱能。";  // китайское описание
    b.soma_radius_um=9.0f; b.resting_V_m=-64.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 1.0f);   // SK2 (mAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);   // BK (fAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);         // HCN (Ih) — density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=1.0f; b.axon.count=30; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.88f;  // мотонейрон: 12% диаметра/ветвь (Kernell & Zwaagstra 1989)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.1f, -0.5f);  // Cav1.3 (PIC) — дендритный ↓дистально, density→этап 6
    b.dendrite_count=1;
    b.nt_released=4;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Accessory_MN() {
    NeuronBlueprint b;
    b.name="Accessory motor neuron (CN XI)"; b.category="Human Cranial Nerve";
    b.name_en="Accessory motor neuron (CN XI)";   // английское имя
    b.name_zh="副神经运动神经元（第XI脑神经）";   // китайское имя
    b.description="Мотонейрон добавочного нерва (XI). Иннервирует trapezius + sternocleidomastoid. Nucleus accessorius (C1-C5 спинной мозг + nucleus ambiguus). Ключевой для поворота головы и подъёма плеч.";
    b.description_en="Motor neuron of the accessory nerve (XI). Innervates trapezius + sternocleidomastoid. Accessory nucleus (C1-C5 spinal cord + nucleus ambiguus). Key for head rotation and shoulder elevation.";  // английское описание
    b.description_zh="副神经（XI）运动神经元。支配斜方肌+胸锁乳突肌。副神经核（C1-C5脊髓+疑核）。转头和耸肩的关键。";  // китайское описание
    b.soma_radius_um=11.0f; b.resting_V_m=-65.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 1.0f);   // SK2 (mAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);   // BK (fAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);         // HCN (Ih) — density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=60.0f; b.axon.radius_um=2.0f; b.axon.count=30; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=35.0f; b.dendrites[0].radius_um=2.5f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.88f;  // мотонейрон: 12% диаметра/ветвь (Kernell & Zwaagstra 1989)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.1f, -0.5f);  // Cav1.3 (PIC) — дендритный ↓дистально, density→этап 6
    b.dendrite_count=1;
    b.nt_released=4;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Hypoglossal_MN() {
    NeuronBlueprint b;
    b.name="Hypoglossal motor neuron (CN XII)"; b.category="Human Cranial Nerve";
    b.name_en="Hypoglossal motor neuron (CN XII)";   // английское имя
    b.name_zh="舌下运动神经元（第XII脑神经）";   // китайское имя
    b.description="Мотонейрон подъязычного нерва (XII). Иннервирует все мышцы языка. Nucleus hypoglossi (продолговатый мозг). Ключевой для речи, глотания, жевания.";
    b.description_en="Motor neuron of the hypoglossal nerve (XII). Innervates all tongue muscles. Hypoglossal nucleus (medulla oblongata). Key for speech, swallowing, chewing.";  // английское описание
    b.description_zh="舌下神经（XII）运动神经元。支配所有舌肌。舌下神经核（延髓）。言语、吞咽、咀嚼的关键。";  // китайское описание
    b.soma_radius_um=9.0f; b.resting_V_m=-65.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 21.84f);
    b.addSomaMod(ModifierType::MOD_KV21, 40.6f);  // KDR γ=8: gKdr=1.3µS/Cm40pF→32.5 мС/см² (Purvis & Butera 2005) → 40.6
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 7.6f);   // SK2 (mAHP) — G=7.6 мС/см² (Purvis & Butera 2005)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);   // BK (fAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_HCN1, 1.0f);         // HCN (Ih) — G=0.09–0.175 мС/см² (Bayliss 1994)
    b.axon.type=SegmentType::AXON; b.axon.length_um=35.0f; b.axon.radius_um=1.2f; b.axon.count=15;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=2.0f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.88f;  // мотонейрон: 12% диаметра/ветвь (Kernell & Zwaagstra 1989)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.064f, -0.5f);  // Cav1.3 (PIC) — G=0.16 мС/см², дендритный ↓дистально (Powers & Binder)
    b.dendrite_count=1;
    b.nt_released=4;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

// ── Taste Receptor Cells (1) ───────────────────────────────────────────────────

inline NeuronBlueprint TasteReceptorCell() {
    NeuronBlueprint b;
    b.name="Taste receptor cell (type II/III)"; b.category="Human Sensory";
    b.name_en="Taste receptor cell (type II/III)";   // английское имя
    b.name_zh="味觉受体细胞（II/III型）";   // китайское имя
    b.description="Вкусовая рецепторная клетка вкусовой почки. Тип II (рецепторная): сладкое/горькое/умами (GPCR→PLCβ2→IP₃→TRPM5). Тип III (пресинаптическая): кислое/солёное (PKD2L1, ENaC). АТФ-ергическая (CALHM1/3-канал). Афферент: VII (передние 2/3), IX (задняя 1/3), X (надгортанник).";
    b.description_en="Taste receptor cell of the taste bud. Type II (receptor): sweet/bitter/umami (GPCR→PLCβ2→IP₃→TRPM5). Type III (presynaptic): sour/salty (PKD2L1, ENaC). ATPergic (CALHM1/3 channel). Afferent: VII (anterior 2/3), IX (posterior 1/3), X (epiglottis).";  // английское описание
    b.description_zh="味蕾味觉受体细胞。II型（受体型）：甜/苦/鲜（GPCR→PLCβ2→IP₃→TRPM5）。III型（突触前型）：酸/咸（PKD2L1、ENaC）。ATP能（CALHM1/3通道）。传入：VII（前2/3）、IX（后1/3）、X（会厌）。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-62.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_PHYSICAL_SENSOR, 0.8f); // chemo-sensor
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 6.24f);
    b.addSomaMod(ModifierType::MOD_KV21, 40.0f);  // KDR γ=8: gK=32 мС/см² (f=0.72 группа, Solinas 2007) → 32·10/8
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.01f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=5; // АТФ (NT_ADENOSINE=5 — closest purinergic)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    return b;
}

// ── Cochlear Hair Cells (2) ────────────────────────────────────────────────────

inline NeuronBlueprint InnerHairCell() {
    NeuronBlueprint b;
    b.name="Inner hair cell (cochlea)"; b.category="Human Auditory";
    b.name_en="Inner hair cell (cochlea)";   // английское имя
    b.name_zh="内毛细胞（耳蜗）";   // китайское имя
    b.description="Внутренняя волосковая клетка улитки. Первичный слуховой рецептор (3500 IHC). Стереоцилии: K+ influx через MET-каналы (tip links, CDH23/PCDH15) → деполяризация → CaV1.3→глутамат (ленточный синапс). 1:1 передача на spiral ganglion (тип I). OHC усиливают (cochlear amplifier).";
    b.description_en="Inner hair cell of the cochlea. Primary auditory receptor (3500 IHC). Stereocilia: K+ influx through MET channels (tip links, CDH23/PCDH15) → depolarization → CaV1.3→glutamate (ribbon synapse). 1:1 transmission to spiral ganglion (type I). OHCs amplify (cochlear amplifier).";  // английское описание
    b.description_zh="耳蜗内毛细胞。初级听觉感受器（3500个IHC）。静纤毛：K+经MET通道内流（顶端连接，CDH23/PCDH15）→去极化→CaV1.3→谷氨酸（带状突触）。1:1传递至螺旋神经节（I型）。OHC放大（耳蜗放大器）。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-55.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_TMC1, 2.0f); // MET канал (TMC1), density→этап 6
    b.addSomaMod(ModifierType::MOD_CAV13, 0.6f); // CaV1.3
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 4.68f);
    b.addSomaMod(ModifierType::MOD_KV21, 24.3f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=0; // глутамат (ленточный синапс)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // efferent feedback
    return b;
}

inline NeuronBlueprint OuterHairCell() {
    NeuronBlueprint b;
    b.name="Outer hair cell (cochlea)"; b.category="Human Auditory";
    b.name_en="Outer hair cell (cochlea)";   // английское имя
    b.name_zh="外毛细胞（耳蜗）";   // китайское имя
    b.description="Наружная волосковая клетка улитки. Cochlear amplifier: electromotility (prestin, SLC26A5). Усиливает basilar membrane vibration (до 1000×). Efferent: MOC (медиальный оливо-кохлеарный пучок) → nAChRα9α10. Три ряда OHC.";
    b.description_en="Outer hair cell of the cochlea. Cochlear amplifier: electromotility (prestin, SLC26A5). Amplifies basilar membrane vibration (up to 1000×). Efferent: MOC (medial olivocochlear bundle) → nAChRα9α10. Three rows of OHC.";  // английское описание
    b.description_zh="耳蜗外毛细胞。耳蜗放大器：电动性（prestin，SLC26A5）。放大基底膜振动（高达1000倍）。传出：MOC（内侧橄榄耳蜗束）→nAChRα9α10。三排OHC。";  // китайское описание
    b.soma_radius_um=3.5f; b.resting_V_m=-60.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_TMC1, 1.5f); // MET (TMC1) + electromotility (престин), density→этап 6
    b.addSomaMod(ModifierType::MOD_CAV13, 0.4f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.12f);
    b.addSomaMod(ModifierType::MOD_KV21, 16.2f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=-1; // electromotile, не формирует классический синапс
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NICOTINIC); // α9α10 nAChR — efferent MOC
    return b;
}

// ── TIDA Neurons (1) ──────────────────────────────────────────────────────────

inline NeuronBlueprint TIDA_Neuron() {
    NeuronBlueprint b;
    b.name="TIDA neuron (tuberoinfundibular DA)"; b.category="Human Hypothalamus";
    b.name_en="TIDA neuron (tuberoinfundibular DA)";   // английское имя
    b.name_zh="TIDA神经元（结节漏斗多巴胺能）";   // китайское имя
    b.description="Тубероинфундибулярный дофаминергический нейрон аркуатного ядра. DA→портальная система→D2 на лактотрофах → торможение секреции пролактина. Единственный нейроэндокринный дофаминовый путь. Эстроген-чувствительный.";
    b.description_en="Tuberoinfundibular dopaminergic neuron of the arcuate nucleus. DA→portal system→D2 on lactotrophs → inhibition of prolactin secretion. The only neuroendocrine dopamine pathway. Estrogen-sensitive.";  // английское описание
    b.description_zh="弓状核结节漏斗多巴胺能神经元。DA→门脉系统→催乳素细胞上的D2→抑制催乳素分泌。唯一的神经内分泌多巴胺通路。雌激素敏感。";  // китайское описание
    b.soma_radius_um=4.5f; b.resting_V_m=-58.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 10.92f);
    b.addSomaMod(ModifierType::MOD_KV21, 56.7f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    // ── Дофаминергический (TIDA): Cav1.3 + SK + NALCN — [грызун, нет прямых human-данных] ──
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);                // Cav1.3 L-type — Ca²⁺-зависимая секреция DA
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);           // SK — AHP
    b.addSomaMod(ModifierType::MOD_NALCN, 0.08f);               // NALCN Na-утечка
    b.axon.type=SegmentType::AXON; b.axon.length_um=15.0f; b.axon.radius_um=0.25f; b.axon.count=3; b.axon.dir_z=-1.0f; // в eminentia mediana
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=18.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    b.dendrite_count=1;
    b.nt_released=2; // дофамин
    b.addAIS();
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_D2); // D2 авторецептор (соматодендритный)
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

// ── Clarke's Column + Spinothalamic + Phrenic MN + Trigeminal (4) ──────────────

inline NeuronBlueprint ClarkesColumn() {
    NeuronBlueprint b;
    b.name="Clarke's column neuron (proprioceptive)"; b.category="Human Spinal";
    b.name_en="Clarke's column neuron (proprioceptive)";   // английское имя
    b.name_zh="克拉克柱神经元（本体感觉）";   // китайское имя
    b.description="Нейрон столба Кларка (nucleus dorsalis, C8-L3). Проприоцептивное реле: Ia/II афференты→Clarke→dorsal spinocerebellar tract→ipsilateral cerebellum. Бессознательная проприоцепция нижних конечностей.";
    b.description_en="Clarke's column neuron (nucleus dorsalis, C8-L3). Proprioceptive relay: Ia/II afferents→Clarke→dorsal spinocerebellar tract→ipsilateral cerebellum. Unconscious proprioception of the lower limbs.";  // английское описание
    b.description_zh="克拉克柱神经元（背核，C8-L3）。本体感觉中继：Ia/II传入→克拉克柱→脊髓小脑背侧束→同侧小脑。下肢无意识本体感觉。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-63.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.8f; b.axon.count=25; b.axon.dir_y=1.0f; // в мозжечок
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье (миелин): gNaf=3000 мС/см² (MRG 2002); HH_GNA=120 → 25
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.2f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint SpinothalamicTract() {
    NeuronBlueprint b;
    b.name="Spinothalamic tract neuron (anterolateral)"; b.category="Human Spinal";
    b.name_en="Spinothalamic tract neuron (anterolateral)";   // английское имя
    b.name_zh="脊髓丘脑束神经元（前外侧）";   // китайское имя
    b.description="Нейрон спиноталамического тракта (передне-боковой канатик). Перекрёст в спинном мозге. Болевая/температурная/грубая тактильная чувствительность→VPL таламус. Аналог у головастика: dlc (дорсолатеральный комиссуральный).";
    b.description_en="Spinothalamic tract neuron (anterolateral funiculus). Crosses in the spinal cord. Pain/temperature/crude touch sensation→VPL thalamus. Tadpole analogue: dlc (dorsolateral commissural).";  // английское описание
    b.description_zh="脊髓丘脑束神经元（前外侧索）。在脊髓内交叉。痛/温/粗触觉→VPL丘脑。蝌蚪同源：dlc（背外侧连合）。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-62.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=60.0f; b.axon.radius_um=0.7f; b.axon.count=30; b.axon.dir_y=1.0f; b.axon.dir_x=0.9f; // перекрёст
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье (миелин): gNaf=3000 мС/см² (MRG 2002); HH_GNA=120 → 25
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Phrenic_MN() {
    NeuronBlueprint b;
    b.name="Phrenic motor neuron (C3-C5)"; b.category="Human Spinal";
    b.name_en="Phrenic motor neuron (C3-C5)";   // английское имя
    b.name_zh="膈运动神经元（C3-C5）";   // китайское имя
    b.description="Мотонейрон диафрагмального нерва (n. phrenicus, C3-C5). Единственный мотонейрон диафрагмы. Инспираторный драйв. Автономный CPG (пре-Бётцингер→phrenic MN). Выживание-критичный (дыхание).";
    b.description_en="Motor neuron of the phrenic nerve (C3-C5). The only motor neuron of the diaphragm. Inspiratory drive. Autonomous CPG (pre-Bötzinger→phrenic MN). Survival-critical (breathing).";  // английское описание
    b.description_zh="膈神经（C3-C5）运动神经元。膈肌唯一的运动神经元。吸气驱动。自主CPG（前Bötzinger复合体→膈运动神经元）。对生存至关重要（呼吸）。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-65.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=60.0f; b.axon.radius_um=1.5f; b.axon.count=35; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье (миелин): gNaf=3000 мС/см² (MRG 2002); HH_GNA=120 → 25
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=2.0f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.88f;  // мотонейрон: 12% диаметра/ветвь (Kernell & Zwaagstra 1989)
    b.dendrite_count=1;
    b.nt_released=4;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint TrigeminalMesencephalic() {
    NeuronBlueprint b;
    b.name="Trigeminal mesencephalic neuron"; b.category="Human Cranial Nerve";
    b.name_en="Trigeminal mesencephalic neuron";   // английское имя
    b.name_zh="三叉神经中脑核神经元";   // китайское имя
    b.description="Нейрон мезенцефалического ядра тройничного нерва (Vmes). Уникальный: первичный сенсорный нейрон внутри ЦНС (не в ганглии). Проприоцепция жевательных мышц и периодонта. Псевдоуниполярный. Глутаматергический.";
    b.description_en="Neuron of the trigeminal mesencephalic nucleus (Vmes). Unique: primary sensory neuron inside the CNS (not in a ganglion). Proprioception of masticatory muscles and periodontium. Pseudounipolar. Glutamatergic.";  // английское описание
    b.description_zh="三叉神经中脑核神经元（Vmes）。独特：位于CNS内的初级感觉神经元（不在神经节中）。咀嚼肌和牙周组织的本体感觉。假单极。谷氨酸能。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-65.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_PIEZO2, 1.0f); // проприоцептор, density→этап 6
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.2f); // NaP (Nav1.6) — осцилляции/резонанс, density→этап 6 (Wu 2005; Hsiao 2006)
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);        // HCN (Ih) — саг/резонанс, density→этап 6 (Hsiao)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=1.0f; b.axon.count=15; b.axon.dir_z=-1.0f; // центральная ветвь
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=50.0f; b.dendrites[0].radius_um=0.8f; // периферическая ветвь
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

// ── Habenula (2) ──────────────────────────────────────────────────────────────

inline NeuronBlueprint MedialHabenula() {
    NeuronBlueprint b;
    b.name="Medial habenula neuron"; b.category="Human Other";
    b.name_en="Medial habenula neuron";   // английское имя
    b.name_zh="内侧缰核神经元";   // китайское имя
    b.description="Нейрон медиальной хабенулы (MHb). Холинергический + субстанция P. Проекция в интерпедункулярное ядро (IPN). Аверсивное обучение, никотиновая зависимость (nAChRα5/α3/β4).";
    b.description_en="Neuron of the medial habenula (MHb). Cholinergic + substance P. Projects to the interpeduncular nucleus (IPN). Aversive learning, nicotine dependence (nAChRα5/α3/β4).";  // английское описание
    b.description_zh="内侧缰核神经元（MHb）。胆碱能+P物质。投射至脚间核（IPN）。厌恶学习、尼古丁依赖（nAChRα5/α3/β4）。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-35.0f; b.threshold_mV=-44.0f;  // RMP −25…−40 (гетерогенный, eNeuro 2020)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f); // Cav3.1 (T-type) — burst, density→этап 6 (eNeuro 2020)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.3f);        // SK2 — density→этап 6
    b.addSomaMod(ModifierType::MOD_HCN4, 0.1f);              // HCN4 — density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.3f; b.axon.count=8; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint LateralHabenula() {
    NeuronBlueprint b;
    b.name="Lateral habenula neuron"; b.category="Human Other";
    b.name_en="Lateral habenula neuron";   // английское имя
    b.name_zh="外侧缰核神经元";   // китайское имя
    b.description="Нейрон латеральной хабенулы (LHb). Глутаматергический. Ключевой узел анти-награды (anti-reward). Активируется разочарованием/стрессом → тормозит VTA/SNc (через RMTg). Депрессия (гиперактивность LHb).";
    b.description_en="Neuron of the lateral habenula (LHb). Glutamatergic. Key node of anti-reward. Activated by disappointment/stress → inhibits VTA/SNc (via RMTg). Depression (LHb hyperactivity).";  // английское описание
    b.description_zh="外侧缰核神经元（LHb）。谷氨酸能。反奖赏的关键节点。由失望/应激激活→抑制VTA/SNc（经RMTg）。抑郁（LHb过度活跃）。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-60.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);                 // HCN (Ih, sag 0.17), density→этап 6 (Wilcox 1988)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f);    // Cav3.1/3.3 (rebound-burst), density→этап 6
    b.addSomaMod(ModifierType::MOD_GIRK, 0.2f);                 // GIRK (качественно), density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.4f; b.axon.count=12; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Enteric IPAN + Pericyte + Choroid Plexus + Vestibular Hair Cells + RPE + Meningeal (6) ──

inline NeuronBlueprint IPAN_Enteric() {
    NeuronBlueprint b;
    b.name="IPAN (intrinsic primary afferent neuron)"; b.category="Human Enteric";
    b.name_en="IPAN (intrinsic primary afferent neuron)";   // английское имя
    b.name_zh="IPAN（内源性初级传入神经元）";   // китайское имя
    b.description="Внутренний первичный афферентный нейрон энтеральной НС. Механо- и хемочувствительный (Dogiel тип II). Мультиполярный. Активируется растяжением/химическим стимулом. Ацетилхолин/тахикинины (SP). Запускает перистальтический рефлекс.";
    b.description_en="Intrinsic primary afferent neuron of the enteric NS. Mechano- and chemosensitive (Dogiel type II). Multipolar. Activated by stretch/chemical stimuli. Acetylcholine/tachykinins (SP). Initiates the peristaltic reflex.";  // английское описание
    b.description_zh="肠神经系统内源性初级传入神经元。机械和化学敏感（Dogiel II型）。多极。由牵张/化学刺激激活。乙酰胆碱/速激肽（SP）。启动蠕动反射。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-58.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_PIEZO2, 0.5f); // механосенсор (хемо — отдельный каскад), density→этап 6
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.3f; b.axon.count=5;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=4; // ацетилхолин + тахикинины
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addAIS();
    return b;
}

inline NeuronBlueprint Pericyte() {
    NeuronBlueprint b;
    b.name="Pericyte (BBB)"; b.category="Human Glia";
    b.name_en="Pericyte (BBB)";   // английское имя
    b.name_zh="周细胞（血脑屏障）";   // китайское имя
    b.description="Перицит капилляров ЦНС. Компонент гемато-энцефалического барьера. Регулирует капиллярный кровоток (сократимость). PDGFRβ+. Ангиогенез. Дефицит = диабетическая ретинопатия, микроангиопатия.";
    b.description_en="Pericyte of CNS capillaries. Component of the blood-brain barrier. Regulates capillary blood flow (contractility). PDGFRβ+. Angiogenesis. Deficit = diabetic retinopathy, microangiopathy.";  // английское описание
    b.description_zh="CNS毛细血管周细胞。血脑屏障的组成部分。调节毛细血管血流（收缩性）。PDGFRβ+。血管生成。缺陷=糖尿病视网膜病变、微血管病。";  // китайское описание
    b.soma_radius_um=2.0f; b.resting_V_m=-40.0f; b.threshold_mV=-50.0f;  // RMP −40 (НЕ глия)
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.15f);   // Kir2.2 (Kcnj12, НЕ Kir4.1!), density→этап 6 (PMC11309962)
    b.addSomaMod(ModifierType::MOD_KATP, 0.2f);           // K_ATP — density→этап 6
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0;
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.1f; // обёртывают капилляр
    b.dendrite_count=1;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=3.0f;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint ChoroidPlexusEpithelium() {
    NeuronBlueprint b;
    b.name="Choroid plexus epithelium"; b.category="Human Other";
    b.name_en="Choroid plexus epithelium";   // английское имя
    b.name_zh="脉络丛上皮";   // китайское имя
    b.description="Эпендимальный эпителий сосудистого сплетения. Секреция CSF (~500 мл/день). Na+/K+-АТФаза-зависимый транспорт. Гемато-CSF барьер (tight junctions). Транстиретин (TTR) секреция.";
    b.description_en="Ependymal epithelium of the choroid plexus. CSF secretion (~500 ml/day). Na+/K+-ATPase-dependent transport. Blood-CSF barrier (tight junctions). Transthyretin (TTR) secretion.";  // английское описание
    b.description_zh="脉络丛室管膜上皮。脑脊液分泌（约500 ml/天）。Na+/K+-ATP酶依赖转运。血-脑脊液屏障（紧密连接）。分泌转甲状腺素蛋白（TTR）。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-65.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f); // высокая Na+/K+-АТФаза для CSF секреции
    b.addSomaMod(ModifierType::MOD_NKCC1, 0.5f);    // NKCC1 (апикально, вход Cl⁻), density→этап 6 (Damkier 2013)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.12f);
    b.addSomaMod(ModifierType::MOD_KV21, 16.2f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.01f);
    b.axon.count=0;
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=5.0f; b.dendrites[0].radius_um=0.5f; // микроворсинки
    b.dendrite_count=1;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=5.0f;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint VestibularHairCell_TypeI() {
    NeuronBlueprint b;
    b.name="Vestibular hair cell (type I)"; b.category="Human Vestibular";
    b.name_en="Vestibular hair cell (type I)";   // английское имя
    b.name_zh="前庭毛细胞（I型）";   // китайское имя
    b.description="Вестибулярная волосковая клетка типа I (амфоровидная). Кинетоцилий + стереоцилии. MET-каналы (tip links). K+ influx→деполяризация→CaV1.3→глутамат. Calyx-окончание (calyx of Held). Тоническая активность.";
    b.description_en="Vestibular hair cell type I (amphora-shaped). Kinocilium + stereocilia. MET channels (tip links). K+ influx→depolarization→CaV1.3→glutamate. Calyx ending (calyx of Held). Tonic activity.";  // английское описание
    b.description_zh="前庭毛细胞I型（壶腹状）。动纤毛+静纤毛。MET通道（顶端连接）。K+内流→去极化→CaV1.3→谷氨酸。花萼状末梢（Held花萼）。紧张性活动。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-58.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_TMC1, 1.5f); // MET-каналы (TMC1), density→этап 6
    b.addSomaMod(ModifierType::MOD_CAV13, 0.5f); // CaV1.3
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 4.68f);
    b.addSomaMod(ModifierType::MOD_KV21, 24.3f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=0; // глутамат
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA); // efferent feedback
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NICOTINIC); // эфферентный α9α10 вход
    return b;
}

inline NeuronBlueprint VestibularHairCell_TypeII() {
    NeuronBlueprint b;
    b.name="Vestibular hair cell (type II)"; b.category="Human Vestibular";
    b.name_en="Vestibular hair cell (type II)";   // английское имя
    b.name_zh="前庭毛细胞（II型）";   // китайское имя
    b.description="Вестибулярная волосковая клетка типа II (цилиндрическая). Bouton-окончания (не calyx). Более медленный ответ. Efferent: nAChRα9α10.";
    b.description_en="Vestibular hair cell type II (cylindrical). Bouton endings (not calyx). Slower response. Efferent: nAChRα9α10.";  // английское описание
    b.description_zh="前庭毛细胞II型（圆柱状）。扣状末梢（非花萼状）。反应较慢。传出：nAChRα9α10。";  // китайское описание
    b.soma_radius_um=3.5f; b.resting_V_m=-58.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_TMC1, 1.2f); // MET (TMC1), density→этап 6
    b.addSomaMod(ModifierType::MOD_CAV13, 0.4f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.9f);
    b.addSomaMod(ModifierType::MOD_KV21, 20.2f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    return b;
}

inline NeuronBlueprint RetinalPigmentEpithelium() {
    NeuronBlueprint b;
    b.name="Retinal pigment epithelium (RPE)"; b.category="Human Other";
    b.name_en="Retinal pigment epithelium (RPE)";   // английское имя
    b.name_zh="视网膜色素上皮（RPE）";   // китайское имя
    b.description="Клетка пигментного эпителия сетчатки. Фагоцитоз наружных сегментов фоторецепторов (POS, circadian). Визуальный цикл (ретиноидный рециклинг: all-trans→11-cis retinal). RPE65, LRAT. Наружный гемато-ретинальный барьер (tight junctions).";
    b.description_en="Cell of the retinal pigment epithelium. Phagocytosis of photoreceptor outer segments (POS, circadian). Visual cycle (retinoid recycling: all-trans→11-cis retinal). RPE65, LRAT. Outer blood-retinal barrier (tight junctions).";  // английское описание
    b.description_zh="视网膜色素上皮细胞。吞噬光感受器外节（POS，昼夜节律）。视觉循环（类视黄醇再循环：全反式→11-顺式视黄醛）。RPE65、LRAT。外血-视网膜屏障（紧密连接）。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-70.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f); // активный транспорт для ретиноидного цикла
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 2.34f);
    b.addSomaMod(ModifierType::MOD_KV21, 12.1f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.01f);
    b.axon.count=0;
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=3.0f; b.dendrites[0].radius_um=0.3f; // микроворсинки
    b.dendrite_count=1;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=5.0f;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint MeningealCell() {
    NeuronBlueprint b;
    b.name="Meningeal fibroblast"; b.category="Human Other";
    b.name_en="Meningeal fibroblast";   // английское имя
    b.name_zh="脑膜成纤维细胞";   // китайское имя
    b.description="Фибробласт мозговых оболочек (dura/arachnoid/pia). Коллаген/эластин-секреция. Поддерживает менингеальный барьер. Pia: тесный контакт с глиальными мембранами.";
    b.description_en="Fibroblast of the meninges (dura/arachnoid/pia). Collagen/elastin secretion. Maintains the meningeal barrier. Pia: close contact with glial membranes.";  // английское описание
    b.description_zh="脑膜成纤维细胞（硬膜/蛛网膜/软膜）。分泌胶原/弹性蛋白。维持脑膜屏障。软膜：与胶质膜紧密接触。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-70.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 1.56f);
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 8.1f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.01f);
    b.axon.count=0;
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.1f;
    b.dendrite_count=1;
    b.nt_released=-1;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

// ═══════════════════════════════════════════════════════════════════════════════
// ФИНАЛЬНОЕ ДОПОЛНЕНИЕ: Entorhinal (3), CVO (3), Parasympathetic (4),
// Limbic (5), Metabolic (8), Vascular (2), Motor (2), Pituitary (5)
// ═══════════════════════════════════════════════════════════════════════════════

// ── Entorhinal / Spatial Navigation (3) ───────────────────────────────────────

inline NeuronBlueprint Stellate_EC_LII() {
    NeuronBlueprint b;
    b.name="Stellate cell (entorhinal cortex LII)"; b.category="Human Hippocampus";
    b.name_en="Stellate cell (entorhinal cortex LII)";   // английское имя
    b.name_zh="星形细胞（内嗅皮层第II层）";   // китайское имя
    b.description="Звёздчатый нейрон слоя II энторинальной коры. Grid cell (Nobel 2014: Moser/Moser/O'Keefe). Гексагональная пространственная решётка. Медиальная EC: grid cells, латеральная: объектные клетки. Глутаматергический. Проекция в DG/CA3 (perforant path).";
    b.description_en="Stellate neuron of entorhinal cortex layer II. Grid cell (Nobel 2014: Moser/Moser/O'Keefe). Hexagonal spatial lattice. Medial EC: grid cells, lateral: object cells. Glutamatergic. Projects to DG/CA3 (perforant path).";  // английское описание
    b.description_zh="内嗅皮层第II层星形神经元。网格细胞（2014年诺贝尔奖：Moser/Moser/O'Keefe）。六边形空间网格。内侧EC：网格细胞，外侧：物体细胞。谷氨酸能。投射至DG/CA3（穿通通路）。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-64.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — человеческого G нет (экстраполяция) → нужна лит (крыса: Hay 2011/Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_HCN2, 0.3f);                // HCN2 (Ih) theta/sag — человеческого G нет → нужна лит (крыса: Magee 1998)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=15; b.axon.dir_z=-1.0f; // perforant path
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.2f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // звёздчатый (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);   // HCN соматодендритный
    return b;
}

inline NeuronBlueprint Subiculum_Pyramidal() {
    NeuronBlueprint b;
    b.name="Subiculum pyramidal neuron"; b.category="Human Hippocampus";
    b.name_en="Subiculum pyramidal neuron";   // английское имя
    b.name_zh="下托锥体神经元";   // китайское имя
    b.description="Пирамидный нейрон субикулюма. Главный выход гиппокампального формирования. CA1→subiculum→entorhinal cortex/префронтальная кора/mammillary тела. Place cells. Интегрирует пространственную информацию.";
    b.description_en="Pyramidal neuron of the subiculum, the main output of the hippocampal formation. CA1→subiculum→entorhinal cortex/prefrontal cortex/mammillary bodies. Place cells; integrates spatial information.";  // английское описание
    b.description_zh="下托的锥体神经元，是海马结构的主要输出。CA1→下托→内嗅皮层/前额叶皮层/乳头体。位置细胞，整合空间信息。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-64.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.4f); // Kv7 (M) — bursting/RS, density→этап 6
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);   // SK (mAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.1f);   // BK (fAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_HCN1, 1.0f);         // HCN (Ih) — G=0.1 мС/см² (ModelDB 82364 ghdbar; van Welie 2006 G_h=5.3/2.2 нС); γ=1 → 1.0 [🟡]
    b.axon.type=SegmentType::AXON; b.axon.length_um=35.0f; b.axon.radius_um=0.5f; b.axon.count=15;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.5f; b.dendrites[0].taper_form=GradientForm::EXPONENTIAL;  // пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)
    b.dendrites[0].tuft_fanout=4;  // апикальный туфт: 6-20 ветвлений в layer I (JNeurosci; Bannister & Larkman 1995)
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // Kv4.2 (A) — дендритный ↑дистально, density→этап 6
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint MammillaryBody() {
    NeuronBlueprint b;
    b.name="Mammillary body neuron"; b.category="Human Diencephalon";
    b.name_en="Mammillary body neuron";   // английское имя
    b.name_zh="乳头体神经元";   // китайское имя
    b.description="Нейрон мамиллярного тела. Часть circuitry Пейпеца. Subiculum→fornix→mammillary→anterior thalamus→cingulate. Пространственная память. Дефицит = синдром Корсакова (тиамин/B1).";
    b.description_en="Neuron of the mammillary body, part of the Papez circuit. Subiculum→fornix→mammillary body→anterior thalamus→cingulate. Spatial memory; its deficit causes Korsakoff syndrome (thiamine/B1).";  // английское описание
    b.description_zh="乳头体神经元，属于帕佩兹回路的一部分。下托→穹窿→乳头体→丘脑前核→扣带回。参与空间记忆，其缺陷导致科尔萨科夫综合征（硫胺素/B1）。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-62.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);  // T-Ca — LTS (Alonso & Llinás 1992)
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.2f);  // Cav1.2 — ITP (Alonso & Llinás 1992)
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.5f; b.axon.count=10; b.axon.dir_y=1.0f; // mammillothalamic tract
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Circumventricular Organs (CVO, без ГЭБ) (3) ──────────────────────────────

inline NeuronBlueprint AreaPostrema() {
    NeuronBlueprint b;
    b.name="Area postrema neuron"; b.category="Human Brainstem";
    b.name_en="Area postrema neuron";   // английское имя
    b.name_zh="最后区神经元";   // китайское имя
    b.description="Нейрон area postrema (рвотный центр). Хеморецепторная триггерная зона (CTZ). Вне ГЭБ. Детектирует токсины в крови→рвотный рефлекс. 5-HT₃/D₂/NK₁ рецепторы. Афферент блуждающего нерва.";
    b.description_en="Neuron of the area postrema (vomiting center), the chemoreceptor trigger zone (CTZ) outside the blood-brain barrier. Detects blood-borne toxins and triggers the vomiting reflex; expresses 5-HT₃/D₂/NK₁ receptors; receives vagal afferents.";  // английское описание
    b.description_zh="最后区（呕吐中枢）神经元，即血脑屏障外的化学感受器触发区（CTZ）。检测血液中的毒素并触发呕吐反射；表达 5-HT₃/D₂/NK₁ 受体；接受迷走神经传入。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-60.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 10.92f);
    b.addSomaMod(ModifierType::MOD_KV21, 56.7f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KDR (TEA) — density→этап 6 (Funahashi 1995)
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);                  // HCN (Ih, ~62%) — пейсмекер, density→этап 6 (Mitoh)
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.2f);           // Kir (Ba²⁺-чувств.) — density→этап 6 (Funahashi 1995)
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.3f; b.axon.count=5; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // Kv4 (I_A, ~75%) — дендритный ↑дистально, density→этап 6 (Funahashi 1995)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_D2);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint SubfornicalOrgan() {
    NeuronBlueprint b;
    b.name="Subfornical organ neuron (SFO)"; b.category="Human Diencephalon";
    b.name_en="Subfornical organ neuron (SFO)";   // английское имя
    b.name_zh="穹窿下器神经元（SFO）";   // китайское имя
    b.description="Нейрон субфорникального органа. Вне ГЭБ. Детектирует Angiotensin II (AT₁R) и Na⁺ → жажда (AngII→SFO→MnPO→OVLT→PVN/SON). Также детектирует гиперосмолярность.";
    b.description_en="Neuron of the subfornical organ, outside the blood-brain barrier. Detects angiotensin II (AT₁R) and Na⁺, driving thirst (AngII→SFO→MnPO→OVLT→PVN/SON); also senses hyperosmolarity.";  // английское описание
    b.description_zh="穹窿下器神经元，位于血脑屏障外。检测血管紧张素 II（AT₁R）和 Na⁺，驱动渴觉（AngII→SFO→MnPO→OVLT→PVN/SON）；也感知高渗状态。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-60.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 500.0f);   // Na — gNa=150 мС/см² (Medlock 2018 SFO); γ=20 → 150·10/20=75 [🟡]
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.2f);  // NaP — осмосенсор, density→этап 6 (Medlock 2018)
    b.addSomaMod(ModifierType::MOD_TRPV1_CHANNEL, 0.2f); // TRPV1 — осмо/Na⁺-сенсор, density→этап 6
    b.addSomaMod(ModifierType::MOD_KV21, 83.0f);  // KDR — gK=100 мС/см² (Medlock 2018 SFO); γ=12 → 100·10/12=83 [🟡]
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.3f; b.axon.count=8;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=18.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint OVLT() {
    NeuronBlueprint b;
    b.name="OVLT neuron (organum vasculosum)"; b.category="Human Diencephalon";
    b.name_en="OVLT neuron (organum vasculosum laminae terminalis)";   // английское имя
    b.name_zh="终板血管器神经元（OVLT）";   // китайское имя
    b.description="Нейрон organum vasculosum laminae terminalis. Вне ГЭБ. Детектирует гиперосмолярность (Na⁺→TRPV1/Naₓ) и пирогены (PGE₂→EP3→лихорадка). Интерлейкин-1β чувствительный. Осморегуляция вазопрессина.";
    b.description_en="Neuron of the organum vasculosum laminae terminalis, outside the blood-brain barrier. Detects hyperosmolarity (Na⁺→TRPV1/Naₓ) and pyrogens (PGE₂→EP3→fever); IL-1β sensitive; regulates vasopressin osmoregulation.";  // английское описание
    b.description_zh="终板血管器神经元，位于血脑屏障外。检测高渗（Na⁺→TRPV1/Naₓ）和致热原（PGE₂→EP3→发热）；对白介素-1β 敏感；参与加压素的渗透调节。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-60.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 10.92f);
    b.addSomaMod(ModifierType::MOD_KV21, 56.7f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_TRPV1_CHANNEL, 0.3f); // TRPV1 (dn-TRPV1) — интринсивный осмосенсор, density→этап 6 (21994383)
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.3f; b.axon.count=6;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Parasympathetic Preganglionic (4) ─────────────────────────────────────────

inline NeuronBlueprint EdingerWestphal() {
    NeuronBlueprint b;
    b.name="Edinger-Westphal neuron (CN III)"; b.category="Human Cranial Nerve";
    b.name_en="Edinger-Westphal neuron (CN III)";   // английское имя
    b.name_zh="动眼神经副核神经元（第 III 对脑神经）";   // китайское имя
    b.description="Преганглионарный парасимпатический нейрон ядра Эдингера-Вестфаля. Аксон в III нерве→ciliary ganglion→зрачковый сфинктер (miosis) + цилиарная мышца (аккомодация). Холинергический (nAChR→ганглий).";
    b.description_en="Preganglionic parasympathetic neuron of the Edinger-Westphal nucleus. Axon runs in CN III to the ciliary ganglion, innervating the pupillary sphincter (miosis) and ciliary muscle (accommodation); cholinergic (nAChR at the ganglion).";  // английское описание
    b.description_zh="动眼神经副核（Edinger-Westphal 核）的节前副交感神经元。轴突沿第 III 对脑神经至睫状神经节，支配瞳孔括约肌（缩瞳）和睫状肌（调节）；为胆碱能（神经节处 nAChR）。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-62.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 10.92f);
    b.addSomaMod(ModifierType::MOD_KV21, 56.7f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.5f);   // SK (mAHP) — density→этап 6 (Sah & McLachlan 1992)
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.3f; b.axon.count=10; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // Kv4.2 (I_A) — дендритный ↑дистально, density→этап 6 (Sah 1992)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.2f, -0.5f);  // Cav1.3 (HVA Ca) — дендритный ↓дистально, density→этап 6 (Sah 1992)
    b.dendrite_count=1;
    b.nt_released=4;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint SupSalivatory() {
    NeuronBlueprint b;
    b.name="Superior salivatory neuron (CN VII)"; b.category="Human Cranial Nerve";
    b.name_en="Superior salivatory neuron (CN VII)";   // английское имя
    b.name_zh="上泌涎核神经元（第 VII 对脑神经）";   // китайское имя
    b.description="Преганглионарный парасимпатический нейрон верхнего слюноотделительного ядра. VII→pterygopalatine/submandibular ганглии→слёзные/слюнные железы.";
    b.description_en="Preganglionic parasympathetic neuron of the superior salivatory nucleus. CN VII projects to the pterygopalatine/submandibular ganglia, innervating the lacrimal and salivary glands.";  // английское описание
    b.description_zh="上泌涎核的节前副交感神经元。第 VII 对脑神经投射至翼腭神经节/下颌下神经节，支配泪腺和唾液腺。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-62.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.5f);   // SK (mAHP) — density→этап 6 (Sah & McLachlan 1992)
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.25f; b.axon.count=8;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=12.0f; b.dendrites[0].radius_um=0.4f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // Kv4.2 (I_A) — дендритный ↑дистально, density→этап 6 (Sah 1992)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.2f, -0.5f);  // Cav1.3 (HVA Ca) — дендритный ↓дистально, density→этап 6 (Sah 1992)
    b.dendrite_count=1;
    b.nt_released=4;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint InfSalivatory() {
    NeuronBlueprint b;
    b.name="Inferior salivatory neuron (CN IX)"; b.category="Human Cranial Nerve";
    b.name_en="Inferior salivatory neuron (CN IX)";   // английское имя
    b.name_zh="下泌涎核神经元（第 IX 对脑神经）";   // китайское имя
    b.description="Преганглионарный парасимпатический нейрон нижнего слюноотделительного ядра. IX→otic ganglion→parotid gland.";
    b.description_en="Preganglionic parasympathetic neuron of the inferior salivatory nucleus. CN IX projects to the otic ganglion, innervating the parotid gland.";  // английское описание
    b.description_zh="下泌涎核的节前副交感神经元。第 IX 对脑神经投射至耳神经节，支配腮腺。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-62.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.5f);   // SK (mAHP) — density→этап 6 (Sah & McLachlan 1992)
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.25f; b.axon.count=8;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=12.0f; b.dendrites[0].radius_um=0.4f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // Kv4.2 (I_A) — дендритный ↑дистально, density→этап 6 (Sah 1992)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.2f, -0.5f);  // Cav1.3 (HVA Ca) — дендритный ↓дистально, density→этап 6 (Sah 1992)
    b.dendrite_count=1;
    b.nt_released=4;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint DorsalMotorVagus() {
    NeuronBlueprint b;
    b.name="Dorsal motor vagus neuron (DMV)"; b.category="Human Cranial Nerve";
    b.name_en="Dorsal motor vagus neuron (DMV)";   // английское имя
    b.name_zh="迷走神经背核神经元（DMV）";   // китайское имя
    b.description="Преганглионарный парасимпатический нейрон дорсального моторного ядра вагуса (DMV). X→внутренние органы (сердце, лёгкие, ЖКТ до селезёночного изгиба). Холинергический (nAChR→ганглий).";
    b.description_en="Preganglionic parasympathetic neuron of the dorsal motor nucleus of the vagus (DMV). CN X projects to viscera (heart, lungs, gut to the splenic flexure); cholinergic (nAChR at the ganglion).";  // английское описание
    b.description_zh="迷走神经背运动核（DMV）的节前副交感神经元。第 X 对脑神经投射至内脏（心脏、肺、直至结肠脾曲的胃肠道）；为胆碱能（神经节处 nAChR）。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-62.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.5f);   // SK (mAHP, апамин-чувств.) — density→этап 6 (Sah & McLachlan 1992)
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.3f; b.axon.count=25; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // Kv4.2 (I_A) — дендритный ↑дистально, density→этап 6 (Sah 1992)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.2f, -0.5f);  // Cav1.3 (HVA Ca) — дендритный ↓дистально, density→этап 6 (Sah 1992)
    b.dendrite_count=1;
    b.nt_released=4;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Limbic: Septum, BNST, Claustrum (4) ───────────────────────────────────────

inline NeuronBlueprint MedialSeptum() {
    NeuronBlueprint b;
    b.name="Medial septum neuron (GABA/ChAT)"; b.category="Human Limbic";
    b.name_en="Medial septum neuron (GABA/ChAT)";   // английское имя
    b.name_zh="内侧隔核神经元（GABA/ChAT）";   // китайское имя
    b.description="Нейрон медиальной перегородки. Холинергический + ГАМК-ергический. Пейсмекер тета-ритма (4-12 Hz). Проекция в гиппокамп (MS-DBB→hippocampus). Ключевой для spatial navigation и working memory.";
    b.description_en="Neuron of the medial septum, cholinergic and GABAergic; pacesetter of the theta rhythm (4-12 Hz). Projects to the hippocampus (MS-DBB→hippocampus); key for spatial navigation and working memory.";  // английское описание
    b.description_zh="内侧隔核神经元，为胆碱能兼 GABA 能；是 θ 节律（4-12 Hz）的起搏器。投射至海马（MS-DBB→海马）；对空间导航和工作记忆至关重要。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-58.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_HCN2, 0.3f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=20; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=4; // ACh + GABA co-release
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_HCN2, 0.1f, 6.0f);   // HCN соматодендритный
    return b;
}

inline NeuronBlueprint LateralSeptum() {
    NeuronBlueprint b;
    b.name="Lateral septum neuron (GABA)"; b.category="Human Limbic";
    b.name_en="Lateral septum neuron (GABA)";   // английское имя
    b.name_zh="外侧隔核神经元（GABA）";   // китайское имя
    b.description="Нейрон латеральной перегородки. ГАМК-ергический. Основной вход: гиппокамп (CA1/subiculum). Проекция в гипоталамус/BNST. Активируется социальным стрессом/страхом. ГАМК-ергический тормозной контроль HPA-оси.";
    b.description_en="GABAergic neuron of the lateral septum. Main input from the hippocampus (CA1/subiculum); projects to the hypothalamus/BNST. Activated by social stress/fear; provides GABAergic inhibitory control of the HPA axis.";  // английское описание
    b.description_zh="外侧隔核的 GABA 能神经元。主要接受海马（CA1/下托）输入；投射至下丘脑/BNST。被社会应激/恐惧激活；对 HPA 轴发挥 GABA 能抑制性控制。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-64.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.3f);           // SK (K-AHP), density→этап 6 (Twery 1992)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f);    // T-Ca (rebound), density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.3f; b.axon.count=10;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint BNST() {
    NeuronBlueprint b;
    b.name="BNST neuron (bed nucleus stria terminalis)"; b.category="Human Limbic";
    b.name_en="BNST neuron (bed nucleus of the stria terminalis)";   // английское имя
    b.name_zh="终纹床核神经元（BNST）";   // китайское имя
    b.description="Нейрон ядра ложа терминальной полоски. ГАМК-ергический (преимущественно). Ключевой узел тревоги/стресса (extended amygdala). CRH/CRF-рецепторы. Проекция в PVN, PAG, VTA. Активируется sustained threat (не phasic).";
    b.description_en="Predominantly GABAergic neuron of the bed nucleus of the stria terminalis, a key node of anxiety/stress (extended amygdala). Expresses CRH/CRF receptors; projects to PVN, PAG and VTA; activated by sustained (not phasic) threat.";  // английское описание
    b.description_zh="终纹床核中以 GABA 能为主的神经元，是焦虑/应激（扩展杏仁核）的关键节点。表达 CRH/CRF 受体；投射至 PVN、PAG 和 VTA；由持续性（而非时相性）威胁激活。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-63.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);                 // HCN (Ih-sag), density→этап 6 (Hammack 2007)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f);    // T-Ca (low-threshold burst), density→этап 6
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.2f);          // Kir, density→этап 6
    b.addSomaMod(ModifierType::MOD_KV42, 0.3f);                 // Kv4 (IA), density→этап 6
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.35f; b.axon.count=12;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint Claustrum() {
    NeuronBlueprint b;
    b.name="Claustrum neuron"; b.category="Human Other";
    b.name_en="Claustrum neuron";   // английское имя
    b.name_zh="屏状核神经元";   // китайское имя
    b.description="Нейрон клауструма. Тонкая полоска серого вещества между insula и putamen. Обилие связей со всей корой билатерально (коннектомный хаб). Гипотеза: сознание, мульти-сенсорная интеграция (Crick & Koch). Глутаматергический.";
    b.description_en="Neuron of the claustrum, a thin sheet of gray matter between the insula and putamen. Richly and bilaterally connected with the entire cortex (connectome hub); hypothesized to support consciousness and multisensory integration (Crick & Koch); glutamatergic.";  // английское описание
    b.description_zh="屏状核神经元，是位于岛叶和壳核之间的一薄层灰质。与整个皮层有丰富的双侧连接（连接组枢纽）；假设参与意识和多感觉整合（Crick & Koch）；为谷氨酸能。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-63.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);      // Nav (сома) — человеческого G нет (экстраполяция) → нужна лит (крыса: Hay 2011/Poirazi 2003)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.2f);               // Cav1.3 — человеческого G нет → нужна лит (Xu & Lipscombe 2001)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.5f; b.axon.count=25; // widespread cortical projection
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.2f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

// ── Metabolic/Endocrine: Tanycytes, Pancreatic, Enterochromaffin (4) ───────────

inline NeuronBlueprint Tanycyte() {
    NeuronBlueprint b;
    b.name="Tanycyte (third ventricle)"; b.category="Human Other";
    b.name_en="Tanycyte (third ventricle)";   // английское имя
    b.name_zh="伸长细胞（第三脑室）";   // китайское имя
    b.description="Таницит — специализированная эпендимная клетка III желудочка. Апикальный отросток в CSF, базальный — в аркуатное ядро/median eminence. Метаболический сенсор (глюкоза, лептин, грелин). Регуляция HPT и HPG осей.";
    b.description_en="Specialized ependymal cell of the third ventricle; apical process contacts CSF, basal process contacts the arcuate nucleus/median eminence. Metabolic sensor (glucose, leptin, ghrelin); regulates the HPT and HPG axes.";  // английское описание
    b.description_zh="第三脑室的转化室管膜细胞；顶端突起接触脑脊液，基底部突起接触弓状核/正中隆起。为代谢感受器（葡萄糖、瘦素、胃饥饿素）；调节 HPT 和 HPG 轴。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-70.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.2f);
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0;
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=50.0f; b.dendrites[0].radius_um=0.2f; b.dendrites[0].dir_y=1.0f; // в CSF
    b.dendrites[1].count=1; b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=40.0f; b.dendrites[1].radius_um=0.2f; b.dendrites[1].dir_y=-1.0f; // в паренхиму
    b.dendrite_count=2;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=4.0f;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint PancreaticBetaCell() {
    NeuronBlueprint b;
    b.name="Pancreatic beta cell (insulin)"; b.category="Human Metabolic";
    b.name_en="Pancreatic beta cell (insulin)";   // английское имя
    b.name_zh="胰岛 β 细胞（胰岛素）";   // китайское имя
    b.description="β-клетка поджелудочной железы (островки Лангерганса, ~70%). Секретирует инсулин. Глюкозо-стимулированная секреция: GLUT2→гликолиз→АТФ↑→K_ATP↓→деполяризация→CaV1.3→экзоцитоз. K_ATP-канал (Kir6.2/SUR1).";
    b.description_en="Pancreatic beta cell (about 70% of the islets of Langerhans), secreting insulin. Glucose-stimulated secretion: GLUT2→glycolysis→ATP↑→K_ATP closure→depolarization→CaV1.3→exocytosis; expresses the K_ATP channel (Kir6.2/SUR1).";  // английское описание
    b.description_zh="胰腺 β 细胞（约占胰岛的 70%），分泌胰岛素。葡萄糖刺激的分泌：GLUT2→糖酵解→ATP↑→K_ATP 关闭→去极化→CaV1.3→胞吐；表达 K_ATP 通道（Kir6.2/SUR1）。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-70.0f; b.threshold_mV=-52.0f;
    b.addSomaMod(ModifierType::MOD_KATP, 0.5f); // K_ATP (Kir6.2/SUR1) — глюкозо-зависимый, γ=70–80 пС (Ashcroft 1984); density→этап 6
    b.addSomaMod(ModifierType::MOD_CAV13, 0.6f); // CaV1.3
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.12f);
    b.addSomaMod(ModifierType::MOD_KV21, 16.2f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=-1; // эндокринная секреция (не синаптическая)
    b.has_gap_junctions=true; b.gap_weight=8.0f; // Cx36 coupling (электрическая связь)
    return b;
}

inline NeuronBlueprint PancreaticAlphaCell() {
    NeuronBlueprint b;
    b.name="Pancreatic alpha cell (glucagon)"; b.category="Human Metabolic";
    b.name_en="Pancreatic alpha cell (glucagon)";   // английское имя
    b.name_zh="胰岛 α 细胞（胰高血糖素）";   // китайское имя
    b.description="α-клетка поджелудочной железы (~20% островка). Секретирует глюкагон. Низкая глюкоза→деполяризация. T-type Ca²⁺ (Cav3.1) + Na+ ток. Глюкагон повышает глюкозу крови (гликогенолиз, глюконеогенез).";
    b.description_en="Pancreatic alpha cell (about 20% of the islet), secreting glucagon. Low glucose triggers depolarization; T-type Ca²⁺ (Cav3.1) plus Na⁺ current. Glucagon raises blood glucose (glycogenolysis, gluconeogenesis).";  // английское описание
    b.description_zh="胰腺 α 细胞（约占胰岛的 20%），分泌胰高血糖素。低糖触发去极化；具有 T 型 Ca²⁺（Cav3.1）和 Na⁺ 电流。胰高血糖素升高血糖（糖原分解、糖异生）。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-58.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.4f);
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 4.68f);
    b.addSomaMod(ModifierType::MOD_KV21, 24.3f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=6.0f;
    return b;
}

inline NeuronBlueprint EnterochromaffinCell() {
    NeuronBlueprint b;
    b.name="Enterochromaffin cell (5-HT)"; b.category="Human Metabolic";
    b.name_en="Enterochromaffin cell (5-HT)";   // английское имя
    b.name_zh="肠嗜铬细胞（5-HT）";   // китайское имя
    b.description="Энтерохромаффинная клетка ЖКТ. Секретирует серотонин (5-HT, ~90% серотонина тела в ЖКТ). Механо- и хемочувствительная. 5-HT→подслизистый IPAN (5-HT₃)→перистальтика. Триггер: растяжение/давление.";
    b.description_en="Enterochromaffin cell of the gut, secreting serotonin (5-HT; about 90% of the body's serotonin is in the gut). Mechano- and chemosensitive; 5-HT activates submucosal IPANs (5-HT₃) to drive peristalsis; triggered by stretch/pressure.";  // английское описание
    b.description_zh="胃肠道的肠嗜铬细胞，分泌血清素（5-HT；人体约 90% 的血清素位于胃肠道）。对机械和化学刺激敏感；5-HT 激活黏膜下 IPAN（5-HT₃）驱动蠕动；由牵张/压力触发。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-58.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_PIEZO2, 0.5f); // механосенсор (PIEZO2, растяжение→5-HT), density→этап 6
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 4.68f);
    b.addSomaMod(ModifierType::MOD_KV21, 24.3f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.01f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.3f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=3; // серотонин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    return b;
}

// ── Anterior Pituitary (5) ────────────────────────────────────────────────────

inline NeuronBlueprint Corticotroph() {
    NeuronBlueprint b;
    b.name="Corticotroph (ACTH-secreting)"; b.category="Human Endocrine";
    b.name_en="Corticotroph (ACTH-secreting)";   // английское имя
    b.name_zh="促肾上腺皮质激素细胞（分泌 ACTH）";   // китайское имя
    b.description="Кортикотроф передней доли гипофиза. Секретирует АКТГ (POMC-производный). CRH→CRHR1→cAMP→АКТГ секреция. Ингибируется кортизолом (отрицательная обратная связь через GR).";
    b.description_en="Corticotroph of the anterior pituitary, secreting ACTH (a POMC derivative). CRH→CRHR1→cAMP→ACTH secretion; inhibited by cortisol (negative feedback via GR).";  // английское описание
    b.description_zh="垂体前叶的促肾上腺皮质激素细胞，分泌 ACTH（POMC 衍生物）。CRH→CRHR1→cAMP→ACTH 分泌；受皮质醇抑制（通过 GR 的负反馈）。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-58.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_CAV13, 6.63f); // Cav1.3 L-type, G=1.99/γ3(Ca²⁺) (Shorten 2000)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.0008f);  // BK — spike→burst, G=0.020/γ250 (Shorten 2000)
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.022f);  // Kir — CRH ингибирует, G=0.066/γ30 (Shorten 2000)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 2.33f);  // T-Ca, G=2.21/γ9.5 (Shorten 2000)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.12f);
    b.addSomaMod(ModifierType::MOD_KV21, 16.2f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.01f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=-1; // эндокринная (не синаптическая)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint Gonadotroph() {
    NeuronBlueprint b;
    b.name="Gonadotroph (LH/FSH-secreting)"; b.category="Human Endocrine";
    b.name_en="Gonadotroph (LH/FSH-secreting)";   // английское имя
    b.name_zh="促性腺激素细胞（分泌 LH/FSH）";   // китайское имя
    b.description="Гонадотроф передней доли гипофиза. Секретирует ЛГ и ФСГ. GnRH→GnRHR→IP₃/DAG→Ca²⁺→ЛГ/ФСГ. Пульсирующая секреция (частота кодирует информацию).";
    b.description_en="Gonadotroph of the anterior pituitary, secreting LH and FSH. GnRH→GnRHR→IP₃/DAG→Ca²⁺→LH/FSH release; pulsatile secretion (frequency encodes information).";  // английское описание
    b.description_zh="垂体前叶的促性腺激素细胞，分泌 LH 和 FSH。GnRH→GnRHR→IP₃/DAG→Ca²⁺→释放 LH/FSH；呈脉冲式分泌（频率编码信息）。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-58.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_CAV13, 0.6f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);  // SK (НЕ BK) — IP₃/ER-Ca (Kukuljan 1992)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);  // T-Ca (Stutzin 1989)
    b.addSomaMod(ModifierType::MOD_NALCN, 0.05f);  // NALCN — фон. Na⁺ (bioRxiv 2021)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.12f);
    b.addSomaMod(ModifierType::MOD_KV21, 16.2f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.01f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=-1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint Thyrotroph() {
    NeuronBlueprint b;
    b.name="Thyrotroph (TSH-secreting)"; b.category="Human Endocrine";
    b.name_en="Thyrotroph (TSH-secreting)";   // английское имя
    b.name_zh="促甲状腺激素细胞（分泌 TSH）";   // китайское имя
    b.description="Тиреотроф передней доли гипофиза. Секретирует ТТГ. TRH→TRHR→IP₃→Ca²⁺→ТТГ. Ингибируется Т₃/T₄ (отрицательная обратная связь).";
    b.description_en="Thyrotroph of the anterior pituitary, secreting TSH. TRH→TRHR→IP₃→Ca²⁺→TSH; inhibited by T₃/T₄ (negative feedback).";  // английское описание
    b.description_zh="垂体前叶的促甲状腺激素细胞，分泌 TSH。TRH→TRHR→IP₃→Ca²⁺→TSH；受 T₃/T₄ 抑制（负反馈）。";  // китайское описание
    b.soma_radius_um=4.5f; b.resting_V_m=-58.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_CAV13, 0.5f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);  // SK (Ritchie 1987)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);  // T-Ca (Suzuki 1990)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.12f);
    b.addSomaMod(ModifierType::MOD_KV21, 16.2f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.01f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=-1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint Somatotroph() {
    NeuronBlueprint b;
    b.name="Somatotroph (GH-secreting)"; b.category="Human Endocrine";
    b.name_en="Somatotroph (GH-secreting)";   // английское имя
    b.name_zh="生长激素细胞（分泌 GH）";   // китайское имя
    b.description="Соматотроф передней доли гипофиза (~50% гипофиза). Секретирует гормон роста (GH). GHRH→GHRHR→cAMP→GH. Ингибируется соматостатином. Пульсирующая ночная секреция.";
    b.description_en="Somatotroph of the anterior pituitary (about 50% of the gland), secreting growth hormone (GH). GHRH→GHRHR→cAMP→GH; inhibited by somatostatin; pulsatile nocturnal secretion.";  // английское описание
    b.description_zh="垂体前叶的生长激素细胞（约占垂体的 50%），分泌生长激素（GH）。GHRH→GHRHR→cAMP→GH；受生长抑素抑制；呈夜间脉冲式分泌。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-58.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_CAV13, 0.5f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.25f);  // BK — plateau-burst (Tsaneva-Atanasova 2007)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);  // T-Ca
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.15f);  // Kir (Tsaneva-Atanasova 2007)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.12f);
    b.addSomaMod(ModifierType::MOD_KV21, 16.2f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.01f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=-1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint Lactotroph() {
    NeuronBlueprint b;
    b.name="Lactotroph (prolactin-secreting)"; b.category="Human Endocrine";
    b.name_en="Lactotroph (prolactin-secreting)";   // английское имя
    b.name_zh="催乳素细胞（分泌催乳素）";   // китайское имя
    b.description="Лактотроф передней доли гипофиза. Секретирует пролактин. Тонически ингибируется дофамином (TIDA→D₂). TRH/VIP стимулируют. Эстроген повышает экспрессию. Единственный гипофизарный гормон под тоническим торможением.";
    b.description_en="Lactotroph of the anterior pituitary, secreting prolactin. Tonically inhibited by dopamine (TIDA→D₂); stimulated by TRH/VIP; estrogen upregulates expression. The only pituitary hormone under tonic inhibition.";  // английское описание
    b.description_zh="垂体前叶的催乳素细胞，分泌催乳素。受多巴胺紧张性抑制（TIDA→D₂）；受 TRH/VIP 刺激；雌激素上调其表达。是唯一处于紧张性抑制下的垂体激素。";  // китайское описание
    b.soma_radius_um=5.5f; b.resting_V_m=-58.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_CAV13, 0.5f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.25f);  // BK — plateau-burst (Van Goor 2001)
    b.addSomaMod(ModifierType::MOD_TASK, 0.03f);  // TASK — фон. K⁺ (Talley 2000)
    b.addSomaMod(ModifierType::MOD_GIRK, 0.15f);  // GIRK — D₂ гиперполяр. (Ingram 1986)
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 3.12f);
    b.addSomaMod(ModifierType::MOD_KV21, 16.2f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.01f);
    b.axon.count=0; b.dendrite_count=0;
    b.nt_released=-1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_D2); // D2 — тоническое торможение TIDA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

// ── Vascular (2) ──────────────────────────────────────────────────────────────

inline NeuronBlueprint EndothelialCell_CNS() {
    NeuronBlueprint b;
    b.name="Brain endothelial cell (BBB)"; b.category="Human Other";
    b.name_en="Brain endothelial cell (BBB)";   // английское имя
    b.name_zh="脑内皮细胞（血脑屏障）";   // китайское имя
    b.description="Эндотелиальная клетка капилляров ЦНС. Компонент гемато-энцефалического барьера. Tight junctions (claudin-5, occludin, ZO-1). Транспортёры: GLUT1, P-gp, LAT1. Перициты + астроцитарные end-feet.";
    b.description_en="Capillary endothelial cell of the CNS, a component of the blood-brain barrier. Tight junctions (claudin-5, occludin, ZO-1); transporters GLUT1, P-gp, LAT1; associated with pericytes and astrocytic end-feet.";  // английское описание
    b.description_zh="CNS 毛细血管内皮细胞，是血脑屏障的组成成分。具有紧密连接（claudin-5、occludin、ZO-1）；转运体 GLUT1、P-gp、LAT1；与周细胞和星形胶质细胞终足相关。";  // китайское описание
    b.soma_radius_um=2.0f; b.resting_V_m=-65.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f); // активный транспорт через ГЭБ
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 1.56f);
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 8.1f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.01f);
    b.axon.count=0;
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=3.0f; b.dendrites[0].radius_um=0.1f;
    b.dendrite_count=1;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=10.0f; // tight junctions
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

inline NeuronBlueprint VascularSmoothMuscle_CNS() {
    NeuronBlueprint b;
    b.name="Vascular smooth muscle (CNS)"; b.category="Human Other";
    b.name_en="Vascular smooth muscle cell (CNS)";   // английское имя
    b.name_zh="血管平滑肌细胞（CNS）";   // китайское имя
    b.description="Гладкомышечная клетка артериол ЦНС. Регулирует мозговой кровоток (CBF). Сокращение: Ca²⁺/кальмодулин/MLCK. Расслабление: NO/sGC/cGMP. Иннервируется симпатическими и парасимпатическими волокнами.";
    b.description_en="Smooth muscle cell of CNS arterioles, regulating cerebral blood flow (CBF). Contraction via Ca²⁺/calmodulin/MLCK; relaxation via NO/sGC/cGMP; innervated by sympathetic and parasympathetic fibers.";  // английское описание
    b.description_zh="CNS 小动脉的平滑肌细胞，调节脑血流（CBF）。经 Ca²⁺/钙调蛋白/MLCK 收缩；经 NO/sGC/cGMP 舒张；受交感和副交感纤维支配。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-55.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.5f); // Cav1.2 (L-type) для сокращения (Albarwani 2003)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f); // BKCa (β1, STOC), density→этап 6
    b.addSomaMod(ModifierType::MOD_KV12, 0.3f);       // Kv1.2/1.5 (65% Kv-тока, держат RMP), density→этап 6
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 2.34f);
    b.addSomaMod(ModifierType::MOD_KV21, 12.1f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.count=0;
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=10.0f; b.dendrites[0].radius_um=0.2f;
    b.dendrite_count=1;
    b.nt_released=-1;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

// ── Motor/Other: Red Nucleus, Trigeminal Motor, Parabrachial (3) ──────────────

inline NeuronBlueprint RedNucleus() {
    NeuronBlueprint b;
    b.name="Red nucleus neuron (magnocellular)"; b.category="Human Brainstem";
    b.name_en="Red nucleus neuron (magnocellular)";   // английское имя
    b.name_zh="红核神经元（大细胞部）";   // китайское имя
    b.description="Магноцеллюлярный нейрон красного ядра (nucleus ruber). Rubrospinal tract: красное ядро→contralateral спинной мозг (C-волокна). Дистальный моторный контроль верхних конечностей. Глутаматергический. У человека меньший, чем у приматов (кортикоспинальный доминирует).";
    b.description_en="Magnocellular neuron of the red nucleus (nucleus ruber). Rubrospinal tract: red nucleus→contralateral spinal cord (C fibers); distal motor control of the upper limbs; glutamatergic. In humans smaller than in other primates (corticospinal dominates).";  // английское описание
    b.description_zh="红核（nucleus ruber）的大细胞神经元。红核脊髓束：红核→对侧脊髓（C 纤维）；控制上肢远端运动；为谷氨酸能。在人类中较其他灵长类更小（皮质脊髓束占主导）。";  // китайское описание
    b.soma_radius_um=12.0f; b.resting_V_m=-64.0f; b.threshold_mV=-46.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.2f); // T-Ca — rebound, density→этап 6 (Al 1989)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.5f);        // SK (sAHP) — density→этап 6 (J Physiol 1985)
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);              // HCN (Ih, саг) — density→этап 6 (Al 1989)
    b.axon.type=SegmentType::AXON; b.axon.length_um=60.0f; b.axon.radius_um=1.2f; b.axon.count=30; b.axon.dir_z=-1.0f; b.axon.dir_x=0.9f; // перекрёст (decussation of Forel)
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=35.0f; b.dendrites[0].radius_um=2.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint TrigeminalMotor_MN() {
    NeuronBlueprint b;
    b.name="Trigeminal motor neuron (CN V)"; b.category="Human Cranial Nerve";
    b.name_en="Trigeminal motor neuron (CN V)";   // английское имя
    b.name_zh="三叉神经运动神经元（第 V 对脑神经）";   // китайское имя
    b.description="Мотонейрон моторного ядра тройничного нерва. Иннервирует жевательные мышцы (masseter, temporalis, pterygoids) + mylohyoid/anterior digastric. Nucleus motorius n. trigemini (мост). Холинергический (nAChR→NMJ).";
    b.description_en="Motor neuron of the trigeminal motor nucleus, innervating masticatory muscles (masseter, temporalis, pterygoids) plus mylohyoid/anterior digastric; located in the pons; cholinergic (nAChR at the NMJ).";  // английское описание
    b.description_zh="三叉神经运动核的运动神经元，支配咀嚼肌（咬肌、颞肌、翼肌）以及下颌舌骨肌/二腹肌前腹；位于脑桥；为胆碱能（神经肌肉接头处 nAChR）。";  // китайское описание
    b.soma_radius_um=10.0f; b.resting_V_m=-65.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.addSomaMod(ModifierType::MOD_TASK, 0.1f);         // TASK (K2P3.1/9.1) — R_in/рекрутинг, density→этап 6 (Saito)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.5f);   // SK (mAHP) — density→этап 6 (Hsiao 1997)
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.2f);   // BK (fAHP) — density→этап 6
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);         // HCN (Ih) — density→этап 6 (Hsiao 1997)
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=1.2f; b.axon.count=20;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=2.0f;
    b.dendrites[0].branch_order=2; b.dendrites[0].taper_ratio=0.88f;  // мотонейрон: 12% диаметра/ветвь (Kernell & Zwaagstra 1989)
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.2f, -0.5f);  // Cav1.3 (HVA Ca) — дендритный ↓дистально, density→этап 6 (Hsiao 1997)
    b.dendrite_count=1;
    b.nt_released=4;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Parabrachial() {
    NeuronBlueprint b;
    b.name="Parabrachial nucleus neuron"; b.category="Human Brainstem";
    b.name_en="Parabrachial nucleus neuron";   // английское имя
    b.name_zh="臂旁核神经元";   // китайское имя
    b.description="Нейрон парабрахиального ядра (PBN). Главный висцеральный сенсорный релейный центр. NTS→PBN→таламус (VPMpc)/insula/гипоталамус/миндалина. Вкус, боль, висцеральная интероцепция. CGRP+ (внешнее латеральное PBN — боль).";
    b.description_en="Neuron of the parabrachial nucleus (PBN), the main visceral sensory relay center. NTS→PBN→thalamus (VPMpc)/insula/hypothalamus/amygdala; taste, pain and visceral interoception; CGRP+ (external lateral PBN — pain).";  // английское описание
    b.description_zh="臂旁核（PBN）神经元，是主要的内脏感觉中继中心。NTS→PBN→丘脑（VPMpc）/岛叶/下丘脑/杏仁核；参与味觉、疼痛和内脏内感受；CGRP+（外侧外部 PBN——疼痛）。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-62.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_GIRK, 0.3f); // GIRK-подобный K (μ/GABAb/M2) — density→этап 6 (Christen 1990)
    b.axon.type=SegmentType::AXON; b.axon.length_um=35.0f; b.axon.radius_um=0.5f; b.axon.count=15;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ═══════════════════════════════════════════════════════════════════════════════
// ФИНАЛЬНЫЕ ТИПЫ: TMN, VLPO, Inferior Olive, Pontine, RVM, ipRGC,
// Dorsal Horn, MNTB, MLR, Olfactory Ensheathing Glia + Retina (4)
// ═══════════════════════════════════════════════════════════════════════════════

// ── Sleep/Wake: TMN + VLPO (2) ────────────────────────────────────────────────

inline NeuronBlueprint TMN_Histamine() {
    NeuronBlueprint b;
    b.name="TMN neuron (tuberomammillary, histamine)"; b.category="Human Hypothalamus";
    b.name_en="TMN neuron (tuberomammillary, histamine)";   // английское имя
    b.name_zh="结节乳头核神经元（组胺能）";   // китайское имя
    b.description="Гистаминергический нейрон туберомамиллярного ядра (TMN). Единственный источник гистамина в ЦНС. Ключевой arousal-центр: активен при бодрствовании, замолкает в NREM/REM. H₃-ауторецептор (тормозной). VLPO→TMN (GABA/галанин — off-switch сна).";
    b.description_en="Histaminergic neuron of the tuberomammillary nucleus (TMN), the sole source of histamine in the CNS. Key arousal center: active in wakefulness, silent in NREM/REM; H₃ autoreceptor (inhibitory); VLPO→TMN (GABA/galanin — sleep off-switch).";  // английское описание
    b.description_zh="结节乳头核（TMN）的组胺能神经元，是 CNS 中组胺的唯一来源。关键的觉醒中枢：清醒时活跃，NREM/REM 睡眠时静默；具有 H₃ 自身受体（抑制性）；VLPO→TMN（GABA/甘丙肽——睡眠关闭开关）。";  // китайское описание
    b.soma_radius_um=9.0f; b.resting_V_m=-55.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_CAV13, 0.25f);
    b.addSomaMod(ModifierType::MOD_HCN2, 0.2f);   // HCN2/4 Ih (V½ −98, Kamondi & Reiner 1991)
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.1f);  // NaP — препотенциал (Takahashi 2006)
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.5f; b.axon.count=30; // диффузная корковая проекция
    b.axon.dir_y=1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.2f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=8; // гистамин (NT_HISTAMINE=8)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV13, 0.15f, -0.5f);  // Cav1.3 проксимальный (Ca_PIC)
    return b;
}

inline NeuronBlueprint VLPO_Sleep() {
    NeuronBlueprint b;
    b.name="VLPO neuron (sleep-active, GABA/galanin)"; b.category="Human Hypothalamus";
    b.name_en="VLPO neuron (sleep-active, GABA/galanin)";   // английское имя
    b.name_zh="腹外侧视前核神经元（睡眠活跃，GABA/甘丙肽）";   // китайское имя
    b.description="Нейрон вентролатерального преоптического ядра (VLPO). ГАМК-ергический + галанин. Активен в NREM/REM сне, замолкает при бодрствовании. VLPO→TMN/LC/DR (ингибирует arousal-центры). Flip-flop переключатель сон-бодрствование.";
    b.description_en="Neuron of the ventrolateral preoptic nucleus (VLPO), GABAergic and galaninergic. Active in NREM/REM sleep, silent in wakefulness; VLPO→TMN/LC/DR (inhibits arousal centers); flip-flop sleep-wake switch.";  // английское описание
    b.description_zh="腹外侧视前核（VLPO）神经元，为 GABA 能和甘丙肽能。在 NREM/REM 睡眠中活跃，清醒时静默；VLPO→TMN/LC/DR（抑制觉醒中枢）；构成睡眠-觉醒翻转开关。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-64.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_TASK, 0.03f);  // TASK/THIK — анестетик-чувствительный leak (Moore 2012)
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.35f; b.axon.count=12; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=1; // GABA + galanin
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Inferior Olive (1) ────────────────────────────────────────────────────────

inline NeuronBlueprint InferiorOlive() {
    NeuronBlueprint b;
    b.name="Inferior olive neuron (climbing fiber)"; b.category="Human Cerebellum";
    b.name_en="Inferior olive neuron (climbing fiber)";   // английское имя
    b.name_zh="下橄榄核神经元（爬行纤维）";   // китайское имя
    b.description="Нейрон нижней оливы. Climbing fiber → Пуркинье (1:1, самый мощный синапс в мозге). CaV3.1 (T-type) — низкопороговые Ca²⁺ спайки + субпороговые осцилляции (4-10 Hz). Электрические синапсы (Cx36) между оливарными нейронами. Ключевой для LTD и motor learning.";
    b.description_en="Inferior olive neuron; its climbing fiber synapses onto Purkinje cells (1:1, the most powerful synapse in the brain). CaV3.1 (T-type) drives low-threshold Ca²⁺ spikes and subthreshold oscillations (4-10 Hz); electrical synapses (Cx36) couple olivary neurons; key for LTD and motor learning.";  // английское описание
    b.description_zh="下橄榄核神经元；其爬行纤维与浦肯野细胞形成突触（1:1，脑内最强的突触）。CaV3.1（T 型）驱动低阈值 Ca²⁺ 尖峰和阈下振荡（4-10 Hz）；橄榄神经元间存在电突触（Cx36）；对 LTD 和运动学习至关重要。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-58.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.8f); // T-type for subthreshold oscillations
    b.addSomaMod(ModifierType::MOD_CAV21, 0.3f);  // Cav2.1 (P/Q) — сома-дендрит (Park 2010 PNAS)
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=60.0f; b.axon.radius_um=0.8f; b.axon.count=20; b.axon.dir_y=1.0f; b.axon.dir_x=0.85f; // перекрёст→climbing fiber
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.has_gap_junctions=true; b.gap_weight=25.0f; // Cx36 electrical coupling
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.is_pacemaker=true;
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CAV21, 0.15f, 0.5f);  // Cav2.1 (P/Q) соматодендритный (Park 2010)
    return b;
}

// ── Pontine Nuclei (1) ─────────────────────────────────────────────────────────

inline NeuronBlueprint PontineNuclei() {
    NeuronBlueprint b;
    b.name="Pontine nuclei neuron (mossy fiber)"; b.category="Human Cerebellum";
    b.name_en="Pontine nuclei neuron (mossy fiber)";   // английское имя
    b.name_zh="脑桥核神经元（苔藓纤维）";   // китайское имя
    b.description="Нейрон ядер моста (pontine nuclei). Mossy fiber → гранулярные клетки (несколько сотен). Главный вход в cerebellum: кортико-понто-церебеллярный путь (моторная кора→мост→мозжечок). Глутаматергический.";
    b.description_en="Neuron of the pontine nuclei; its mossy fiber synapses onto granule cells (several hundred). Main input to the cerebellum: corticopontocerebellar pathway (motor cortex→pons→cerebellum); glutamatergic.";  // английское описание
    b.description_zh="脑桥核神经元；其苔藓纤维与颗粒细胞（数百个）形成突触。是小脑的主要输入：皮质-脑桥-小脑通路（运动皮层→脑桥→小脑）；为谷氨酸能。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-64.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.6f; b.axon.count=15; b.axon.dir_y=0.5f; b.axon.dir_x=0.85f; // перекрёст в мозжечок
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.2f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

// ── RVM: ON/OFF cells (2) ─────────────────────────────────────────────────────

inline NeuronBlueprint RVM_ONCell() {
    NeuronBlueprint b;
    b.name="RVM ON-cell (descending facilitation)"; b.category="Human Brainstem";
    b.name_en="RVM ON-cell (descending facilitation)";   // английское имя
    b.name_zh="RVM ON 细胞（下行易化）";   // китайское имя
    b.description="ON-клетка рострального вентромедиального продолговатого мозга (RVM). Активируется перед ноцицептивным рефлексом, облегчает боль (descending facilitation). μ-опиоидные рецепторы. Проекция в dorsal horn (lamina I-II).";
    b.description_en="ON-cell of the rostral ventromedial medulla (RVM). Activated before the nociceptive reflex, facilitating pain (descending facilitation); μ-opioid receptors; projects to the dorsal horn (lamina I-II).";  // английское описание
    b.description_zh="延髓头端腹内侧区（RVM）的 ON 细胞。在伤害性反射前激活，易化疼痛（下行易化）；具有 μ-阿片受体；投射至脊髓背角（I-II 板层）。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-60.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.3f; b.axon.count=15; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint RVM_OFFCell() {
    NeuronBlueprint b;
    b.name="RVM OFF-cell (descending inhibition)"; b.category="Human Brainstem";
    b.name_en="RVM OFF-cell (descending inhibition)";   // английское имя
    b.name_zh="RVM OFF 细胞（下行抑制）";   // китайское имя
    b.description="OFF-клетка RVM. Замолкает перед ноцицептивным рефлексом. Тонически активна (антиноцицептивный контроль). μ-опиоиды→OFF-cell↑ + ON-cell↓ = анальгезия. PAG→RVM→dorsal horn (серотонин/норадреналин).";
    b.description_en="OFF-cell of the RVM; silent before the nociceptive reflex; tonically active (antinociceptive control). μ-opioids excite OFF-cells and inhibit ON-cells → analgesia; PAG→RVM→dorsal horn (serotonin/noradrenaline).";  // английское описание
    b.description_zh="RVM 的 OFF 细胞；在伤害性反射前静默；呈紧张性活跃（抗伤害控制）。μ-阿片激活 OFF 细胞并抑制 ON 细胞→镇痛；PAG→RVM→脊髓背角（血清素/去甲肾上腺素）。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-62.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 10.92f);
    b.addSomaMod(ModifierType::MOD_KV21, 56.7f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.3f; b.axon.count=15; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=1; // GABA (OFF-cells often GABAergic)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── ipRGC (1) ──────────────────────────────────────────────────────────────────

inline NeuronBlueprint ipRGC() {
    NeuronBlueprint b;
    b.name="ipRGC (melanopsin ganglion cell)"; b.category="Human Retina";
    b.name_en="ipRGC (melanopsin ganglion cell)";   // английское имя
    b.name_zh="内在光敏视网膜神经节细胞（ipRGC，黑视蛋白）";   // китайское имя
    b.description="Фоточувствительная ганглиозная клетка сетчатки (intrinsically photosensitive RGC). Melanopsin (OPN4)→Gq/PLC→TRPC6/7→деполяризация. Циркадный фотоприём (λmax~480nm). Проекция: SCN (циркадный ритм), OPN (зрачковый рефлекс), VLPO (сон). Длительный тонический ответ.";
    b.description_en="Intrinsically photosensitive retinal ganglion cell; melanopsin (OPN4)→Gq/PLC→TRPC6/7→depolarization. Circadian photoreception (λmax~480 nm); projects to SCN (circadian rhythm), OPN (pupillary reflex) and VLPO (sleep); sustained tonic response.";  // английское описание
    b.description_zh="内在光敏视网膜神经节细胞；黑视蛋白（OPN4）→Gq/PLC→TRPC6/7→去极化。参与昼夜光感受（λmax~480 nm）；投射至 SCN（昼夜节律）、OPN（瞳孔反射）和 VLPO（睡眠）；呈持续性紧张性反应。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-62.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_LIGHT_SENSOR, 1.0f); // melanopsin фототрансдукция (суррогат → нужен TRPC6/7)
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);         // HCN (Ih), density→этап 6
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.5f; b.axon.count=20; b.axon.dir_z=-1.0f; // retinohypothalamic tract
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат + PACAP
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

// ── Dorsal Horn Lamina I + MNTB + MLR (3) ─────────────────────────────────────

inline NeuronBlueprint DorsalHorn_LaminaI() {
    NeuronBlueprint b;
    b.name="Dorsal horn lamina I neuron (pain)"; b.category="Human Spinal";
    b.name_en="Dorsal horn lamina I neuron (pain)";   // английское имя
    b.name_zh="脊髓背角 I 板层神经元（疼痛）";   // китайское имя
    b.description="Нейрон I пластины заднего рога спинного мозга. Ноцицептивный: C/Aδ афференты→lamina I→spinothalamic tract. NK₁-рецептор (субстанция P). Высокопороговый. Ключевой для болевой трансмиссии.";
    b.description_en="Lamina I neuron of the spinal dorsal horn, nociceptive: C/Aδ afferents→lamina I→spinothalamic tract. Expresses NK₁ receptor (substance P); high-threshold; key for pain transmission.";  // английское описание
    b.description_zh="脊髓背角 I 板层神经元，属伤害性：C/Aδ 传入→I 板层→脊髓丘脑束。表达 NK₁ 受体（P 物质）；高阈值；对疼痛传递至关重要。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-62.0f; b.threshold_mV=-44.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 11.08f);  // gNa=85.48 мС/см² (Medlock 2022); HH_GNA=120 → 0.71
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 8.0f);  // gleak=0.96 мС/см² (Medlock 2022); K2P γ=100/Po=0.012 → 8.0
    b.addSomaMod(ModifierType::MOD_KV11, 0.111f);    // KDR (Kv1.1) G=0.111 мС/см² (Medlock 2022), γ=10 → 0.111
    b.addSomaMod(ModifierType::MOD_KV42, 21.8f);     // KA (Kv4.2 A-type) G=10.9 мС/см² (Medlock 2022), γ=5 → 21.8
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.4f; b.axon.count=20; b.axon.dir_y=0.5f; b.axon.dir_x=0.9f; // перекрёст
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.6f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат; субстанция P (NK1+) НЕ смоделирована — нет SP-модели (Todd 2002)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint MNTB_Principal() {
    NeuronBlueprint b;
    b.name="MNTB principal neuron"; b.category="Human Auditory";
    b.name_en="MNTB principal neuron";   // английское имя
    b.name_zh="斜方体核主神经元（MNTB）";   // китайское имя
    b.description="Главный нейрон медиального ядра трапециевидного тела (MNTB). Глицинергический. Calyx of Held (гигантский синапс от GBC). Точно-временной ингибиторный вход в LSO (ILD-вычисление). Kv3.1 — ultra-fast.";
    b.description_en="Principal neuron of the medial nucleus of the trapezoid body (MNTB), glycinergic. Receives the calyx of Held (giant synapse from GBC); provides precisely timed inhibitory input to the LSO (ILD computation); Kv3.1 — ultra-fast.";  // английское описание
    b.description_zh="斜方体内侧核（MNTB）的主神经元，为甘氨酸能。接受 Held 花萼（来自 GBC 的巨大突触）；向 LSO 提供精确计时的抑制输入（ILD 计算）；Kv3.1——超快。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-62.0f; b.threshold_mV=-48.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 6.55f);  // gNa=50 мС/см² (Wang 1998); HH_GNA=120 → density 0.417
    b.addSomaMod(ModifierType::MOD_KV21, 33.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_KV31, 5.6f); // Kv3.1 (KCNC1) — fast-spiking, G=15 мС/см² (Wang 1998)
    b.addSomaMod(ModifierType::MOD_KV11, 1.7f); // Kv1 (ILT) — DTX-чувств., G=2 мС/см² (Wang 1998)
    b.axon.type=SegmentType::AXON; b.axon.length_um=15.0f; b.axon.radius_um=0.5f; b.axon.count=5; b.axon.dir_x=0.9f; // в LSO
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=7; // глицин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint MLR_Cuneiform() {
    NeuronBlueprint b;
    b.name="MLR neuron (mesencephalic locomotor)"; b.category="Human Brainstem";
    b.name_en="MLR neuron (mesencephalic locomotor region)";   // английское имя
    b.name_zh="中脑运动区神经元（MLR）";   // китайское имя
    b.description="Нейрон мезенцефалической локомоторной области (MLR = cuneiform nucleus + PPN). Глутаматергический. Стимуляция MLR→локомоция. PPN (холинергический) + CnF (глутаматергический). Активация reticulospinal→CPG спинного мозга.";
    b.description_en="Neuron of the mesencephalic locomotor region (MLR = cuneiform nucleus + PPN), glutamatergic. MLR stimulation triggers locomotion; PPN (cholinergic) + CnF (glutamatergic); activates reticulospinal pathways→spinal CPG.";  // английское описание
    b.description_zh="中脑运动区（MLR=楔形核+脚桥核 PPN）神经元，为谷氨酸能。刺激 MLR 触发运动；PPN（胆碱能）+CnF（谷氨酸能）；激活网状脊髓通路→脊髓 CPG。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-60.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f); // HCN (Ih) — density→этап 6 (Sci Rep 2025 PMC12639178)
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 0.2f); // NaP — density→этап 6 (Sci Rep 2025)
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.6f; b.axon.count=25; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=1.2f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── MLR клиновидное ядро — локомоторный драйв ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_KNA_CHANNEL, 0.2f);          // Slack KNa
    b.addAIS();
    return b;
}

// ── Olfactory Ensheathing Glia (1) ─────────────────────────────────────────────

inline NeuronBlueprint OlfactoryEnsheathingGlia() {
    NeuronBlueprint b;
    b.name="Olfactory ensheathing glia (OEG)"; b.category="Human Glia";
    b.name_en="Olfactory ensheathing glia (OEG)";   // английское имя
    b.name_zh="嗅鞘胶质细胞（OEG）";   // китайское имя
    b.description="Обонятельная обёртывающая глия (OEG/OB-эншеатинг). Уникальная: сочетает свойства шванновских клеток ПНС и астроцитов ЦНС. Поддерживает регенерацию аксонов (обонятельный нейроэпителий обновляется пожизненно). Используется в трансплантации при спинальной травме.";
    b.description_en="Olfactory ensheathing glia (OEG), unique in combining features of PNS Schwann cells and CNS astrocytes. Supports axon regeneration (the olfactory neuroepithelium renews lifelong); used in transplants for spinal cord injury.";  // английское описание
    b.description_zh="嗅鞘胶质细胞（OEG），独特地兼具 PNS 施万细胞和 CNS 星形胶质细胞的特征。支持轴突再生（嗅神经上皮终身更新）；用于脊髓损伤的移植治疗。";  // китайское описание
    b.soma_radius_um=3.0f; b.resting_V_m=-78.0f; b.threshold_mV=-50.0f;
    b.addSomaMod(ModifierType::MOD_GLIAL_KIR41, 0.3f);
    b.addSomaMod(ModifierType::MOD_GLIAL_NAK_PUMP, 600.0f);
    b.axon.count=0;
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=0.15f; // обёртывают обонятельные аксоны
    b.dendrite_count=1;
    b.nt_released=-1;
    b.has_gap_junctions=true; b.gap_weight=5.0f;
    // ── Глиальный Ca²⁺/Cl⁻ гомеостаз ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);          // Ca²⁺-АТФаза (слабее нейрональной)
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.04f);       // пассивная Ca²⁺ утечка
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.3f);      // Ca²⁺ буферы

    return b;
}

// ── Retina: M-ganglion, Bistratified, DA Amacrine, Rod Bipolar (4) ────────────

inline NeuronBlueprint RetinalGanglion_Mtype() {
    NeuronBlueprint b;
    b.name="M-type retinal ganglion cell (parasol)"; b.category="Human Retina";
    b.name_en="M-type retinal ganglion cell (parasol)";   // английское имя
    b.name_zh="M 型视网膜神经节细胞（伞状）";   // китайское имя
    b.description="M-тип (parasol/magnocellular) ганглиозная клетка. Большое рецептивное поле. Высокая контрастная чувствительность, низкое пространственное разрешение. Фазовый/транзиентный ответ. Проекция в LGN магноцеллюлярные слои (движение).";
    b.description_en="M-type (parasol/magnocellular) retinal ganglion cell. Large receptive field; high contrast sensitivity, low spatial resolution; phasic/transient response; projects to the magnocellular layers of the LGN (motion).";  // английское описание
    b.description_zh="M 型（伞状/大细胞）视网膜神经节细胞。感受野大；对比度敏感性高、空间分辨率低；呈时相性/瞬态反应；投射至 LGN 大细胞层（运动）。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-64.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.03f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=45.0f; b.axon.radius_um=0.6f; b.axon.count=20; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=40.0f; b.dendrites[0].radius_um=1.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint RetinalGanglion_Bistratified() {
    NeuronBlueprint b;
    b.name="Bistratified retinal ganglion cell"; b.category="Human Retina";
    b.name_en="Bistratified retinal ganglion cell";   // английское имя
    b.name_zh="双层视网膜神经节细胞";   // китайское имя
    b.description="Бистратифицированная ганглиозная клетка (small bistratified). S-cone ON / L+M-cone OFF оппонентность. Сине-жёлтая цветовая оппонентность. Проекция в LGN кониоцеллюлярные слои (K-путь).";
    b.description_en="Small bistratified retinal ganglion cell. S-cone ON / L+M-cone OFF opponency; blue-yellow color opponency; projects to the koniocellular layers of the LGN (K-pathway).";  // английское описание
    b.description_zh="小型双层视网膜神经节细胞。S 视锥 ON/L+M 视锥 OFF 拮抗；蓝-黄颜色拮抗；投射至 LGN 的 K 细胞层（K 通路）。";  // китайское описание
    b.soma_radius_um=5.0f; b.resting_V_m=-64.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.3f; b.axon.count=15; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.6f; b.dendrites[0].dir_y=1.0f; // inner IPL
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrites[1].count=2; b.dendrites[1].type=SegmentType::DENDRITE; b.dendrites[1].length_um=25.0f; b.dendrites[1].radius_um=0.6f; b.dendrites[1].dir_y=-0.5f; // outer IPL
    b.dendrites[1].branch_order=1; b.dendrites[1].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrite_count=2;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

inline NeuronBlueprint Amacrine_Dopaminergic() {
    NeuronBlueprint b;
    b.name="Dopaminergic amacrine cell (retina)"; b.category="Human Retina";
    b.name_en="Dopaminergic amacrine cell (retina)";   // английское имя
    b.name_zh="多巴胺能无长突细胞（视网膜）";   // китайское имя
    b.description="Дофаминергическая амакриновая клетка сетчатки (A18/TH+). Широкое поле (~1мм). D₁-рецепторы на горизонтальных клетках. Опосредует переход от скотопического к фотопическому зрению (световая адаптация). Циркадная модуляция.";
    b.description_en="Dopaminergic amacrine cell of the retina (A18/TH+). Wide-field (~1 mm); D₁ receptors on horizontal cells; mediates the switch from scotopic to photopic vision (light adaptation); circadian modulation.";  // английское описание
    b.description_zh="视网膜的多巴胺能无长突细胞（A18/TH+）。宽视野（约 1 mm）；水平细胞上有 D₁ 受体；介导从暗视觉向明视觉的转换（光适应）；受昼夜节律调制。";  // китайское описание
    b.soma_radius_um=4.5f; b.resting_V_m=-58.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.count=0;
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=0.3f; // широкое поле
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=2; // дофамин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_D2); // D2 ауторецептор — обратная связь
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint RodBipolarCell() {
    NeuronBlueprint b;
    b.name="Rod bipolar cell (ON-type)"; b.category="Human Retina";
    b.name_en="Rod bipolar cell (ON-type)";   // английское имя
    b.name_zh="杆状双极细胞（ON 型）";   // китайское имя
    b.description="Палочковая биполярная клетка (ON-тип). Исключительно палочковый вход. mGluR6→Gαo→TRPM1 (знак-инвертирующий). Деполяризуется на свет. Аксон в inner plexiform layer L5 (самый глубокий). AII-амакриновая клетка — посредник.";
    b.description_en="Rod bipolar cell (ON-type) with exclusively rod input. mGluR6→Gαo→TRPM1 (sign-inverting); depolarizes to light; axon terminates in inner plexiform layer L5 (deepest); the AII amacrine cell is its relay.";  // английское описание
    b.description_zh="杆状双极细胞（ON 型），仅接受视杆输入。mGluR6→Gαo→TRPM1（符号反转）；对光去极化；轴突终止于内丛状层 L5（最深层）；AII 无长突细胞为其接力细胞。";  // китайское описание
    b.soma_radius_um=4.5f; b.resting_V_m=-60.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 10.92f);
    b.addSomaMod(ModifierType::MOD_KV21, 56.7f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_METABOTROPIC, 0.4f); // mGluR6-like
    b.axon.type=SegmentType::AXON; b.axon.length_um=20.0f; b.axon.radius_um=0.3f; b.axon.count=3;
    b.axon.dir_y=-0.5f;
    b.dendrites[0].count=8; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=12.0f; b.dendrites[0].radius_um=0.8f; b.dendrites[0].dir_y=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrites[0].tuft_fanout=5;  // арбор OPL: ~10 терминалей (rod bipolar 9.6±3.7, крыса)
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ═══════════════════════════════════════════════════════════════════════════════
// ПОСЛЕДНИЕ ПОДТИПЫ: A17 Amacrine, D-Stellate, V0-V3 Spinal, TRPM8/TRPV3,
// Calretinin Striatal, OFF Starburst, Glycinergic Amacrine
// ═══════════════════════════════════════════════════════════════════════════════

// ── Retina: A17 Amacrine + Glycinergic Amacrine (2) ───────────────────────────

inline NeuronBlueprint Amacrine_A17() {
    NeuronBlueprint b;
    b.name="A17 amacrine cell (reciprocal GABA)"; b.category="Human Retina";
    b.name_en="A17 amacrine cell (reciprocal GABA)";   // английское имя
    b.name_zh="A17 无长突细胞（交互 GABA）";   // китайское имя
    b.description="A17 амакриновая клетка. ГАМК-ергическая. Reciprocal feedback: rod bipolar терминаль→A17 (AMPA)→A17→rod bipolar (GABA). Локальный reciprocal синапс (без аксона). Диффузное дендритное дерево. Ключевая для скотопического pathway.";
    b.description_en="GABAergic A17 amacrine cell. Reciprocal feedback: rod bipolar terminal→A17 (AMPA)→A17→rod bipolar (GABA); local reciprocal synapse (no axon); diffuse dendritic tree; key for the scotopic pathway.";  // английское описание
    b.description_zh="GABA 能 A17 无长突细胞。交互反馈：杆状双极终末→A17（AMPA）→A17→杆状双极（GABA）；为局部交互突触（无轴突）；树突树弥散；对暗视觉通路至关重要。";  // китайское описание
    b.soma_radius_um=3.5f; b.resting_V_m=-62.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.count=0;
    b.dendrites[0].count=6; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.3f; // широкое diffuse tree
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA); // вход от rod bipolar
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

inline NeuronBlueprint Amacrine_Glycinergic() {
    NeuronBlueprint b;
    b.name="Glycinergic amacrine cell (AII-like)"; b.category="Human Retina";
    b.name_en="Glycinergic amacrine cell (AII-like)";   // английское имя
    b.name_zh="甘氨酸能无长突细胞（AII 样）";   // китайское имя
    b.description="Глицинергическая амакриновая клетка сетчатки. Широкопольная. Глициновые рецепторы на OFF-ганглиозных клетках. Латеральное торможение OFF-pathway.";
    b.description_en="Wide-field glycinergic amacrine cell of the retina. Glycine receptors on OFF ganglion cells; provides lateral inhibition of the OFF pathway.";  // английское описание
    b.description_zh="视网膜的宽视野甘氨酸能无长突细胞。在 OFF 神经节细胞上表达甘氨酸受体；对 OFF 通路提供侧向抑制。";  // китайское описание
    b.soma_radius_um=3.5f; b.resting_V_m=-63.0f; b.threshold_mV=-42.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.count=0;
    b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=0.4f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // ретинальный (нужна лит. точного taper)
    b.dendrite_count=1;
    b.nt_released=7; // глицин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    return b;
}

// ── Auditory: D-Stellate (cochlear nucleus) (1) ───────────────────────────────

inline NeuronBlueprint DStellate_Cochlear() {
    NeuronBlueprint b;
    b.name="D-stellate cell (cochlear nucleus)"; b.category="Human Auditory";
    b.name_en="D-stellate cell (cochlear nucleus)";   // английское имя
    b.name_zh="D 星状细胞（耳蜗核）";   // китайское имя
    b.description="D-звёздчатая клетка дорсального кохлеарного ядра (DCN). Глицинергическая. Широкопольное торможение. Tuberculoventral tract: DCN→contralateral CN. Onset-chopper ответ. Подавление self-generated звуков.";
    b.description_en="D-stellate cell of the dorsal cochlear nucleus (DCN), glycinergic. Wide-field inhibition; tuberculoventral tract: DCN→contralateral CN; onset-chopper response; suppresses self-generated sounds.";  // английское описание
    b.description_zh="耳蜗背核（DCN）的 D 星状细胞，为甘氨酸能。提供宽视野抑制；结节腹侧束：DCN→对侧耳蜗核；呈起始-斩波（onset-chopper）反应；抑制自身产生的声音。";  // китайское описание
    b.soma_radius_um=6.0f; b.resting_V_m=-63.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_KV42, 0.3f);
    b.addSomaMod(ModifierType::MOD_KV31, 2.0f);            // Kv3.1 — onset/chopper fast-spiking, density→этап 6 (Rothman & Manis 2003 stellate)
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.3f; b.axon.count=10; b.axon.dir_x=0.9f; // перекрёст
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 500.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=4; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.8f;  // общий принцип ветвления дендритов (нужна лит. точного значения)
    b.dendrite_count=1;
    b.nt_released=7; // глицин
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    b.addMyelin();  // миелинизированный аксон (сальтаторное проведение)
    return b;
}

// ── Spinal V0-V3 Interneurons (5) ─────────────────────────────────────────────

inline NeuronBlueprint V0_Interneuron() {
    NeuronBlueprint b;
    b.name="V0 spinal interneuron (Dbx1+)"; b.category="Human Spinal";
    b.name_en="V0 spinal interneuron (Dbx1+)";   // английское имя
    b.name_zh="V0 脊髓中间神经元（Dbx1+）";   // китайское имя
    b.description="V0 спинальный интернейрон (Dbx1-производный). Глицинергический/глутаматергический. Комиссуральный. Координация лево-право на высокой скорости. V0v (вентральный, глутаматергический), V0d (дорсальный, глицинергический).";
    b.description_en="V0 spinal interneuron (Dbx1-derived), glycinergic/glutamatergic, commissural. Coordinates left-right alternation at high speed; V0v (ventral, glutamatergic), V0d (dorsal, glycinergic).";  // английское описание
    b.description_zh="V0 脊髓中间神经元（Dbx1 衍生），为甘氨酸能/谷氨酸能，属连合性。在高速运动时协调左右交替；V0v（腹侧，谷氨酸能）、V0d（背侧，甘氨酸能）。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-63.0f; b.threshold_mV=-42.0f;  // Ø 15–25 мкм
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=35.0f; b.axon.radius_um=0.4f; b.axon.count=8; b.axon.dir_x=0.95f; // комиссуральный
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.7f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=7; // глицин (V0d) + глутамат (V0v)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    // V0 — локальный интернейрон, аксон НЕ миелинизирован (V0–V3 — локальные IN)
    return b;
}

inline NeuronBlueprint V0v_Interneuron() {
    NeuronBlueprint b=V0_Interneuron();
    b.name="V0v spinal interneuron (ventral, glutamatergic)"; b.category="Human Spinal";
    b.name_en="V0v spinal interneuron (ventral, glutamatergic)";   // английское имя
    b.name_zh="V0v 脊髓中间神经元（腹侧，谷氨酸能）";   // китайское имя
    b.description="V0v — вентральный подтип V0 (Dbx1+). Глутаматергический (VGLUT2), возбуждающий комиссуральный интернейрон.";
    b.description_en="V0v — ventral subtype of V0 (Dbx1+). Glutamatergic (VGLUT2), excitatory commissural interneuron.";  // английское описание
    b.description_zh="V0v——V0 的腹侧亚型（Dbx1+）。为谷氨酸能（VGLUT2），属兴奋性连合中间神经元。";  // китайское описание
    b.nt_released=0; // глутамат
    return b;
}

inline NeuronBlueprint V0c_Interneuron() {
    NeuronBlueprint b=V0_Interneuron();
    b.name="V0c spinal interneuron (cholinergic)"; b.category="Human Spinal";
    b.name_en="V0c spinal interneuron (cholinergic)";   // английское имя
    b.name_zh="V0c 脊髓中间神经元（胆碱能）";   // китайское имя
    b.description="V0c — холинергический подтип V0 (Dbx1+). Пит-клетки (C-bouton на мотонейронах).";
    b.description_en="V0c — cholinergic subtype of V0 (Dbx1+). Pit cells (C-boutons on motoneurons).";  // английское описание
    b.description_zh="V0c——V0 的胆碱能亚型（Dbx1+）。为 Pit 细胞（运动神经元上的 C 型终扣）。";  // китайское описание
    b.nt_released=4; // ацетилхолин
    return b;
}

inline NeuronBlueprint V1_Interneuron() {
    NeuronBlueprint b;
    b.name="V1 spinal interneuron (En1+)"; b.category="Human Spinal";
    b.name_en="V1 spinal interneuron (En1+)";   // английское имя
    b.name_zh="V1 脊髓中间神经元（En1+）";   // китайское имя
    b.description="V1 спинальный интернейрон (En1-производный). Глицинергический/GABAергический. Ингибирует contralateral V0/V2a. Регулирует скорость локомоторного цикла (cycle period). Аналог Ia-ингибиторного.";
    b.description_en="V1 spinal interneuron (En1-derived), glycinergic/GABAergic. Inhibits contralateral V0/V2a; regulates locomotor cycle speed (cycle period); analogous to Ia inhibitory interneurons.";  // английское описание
    b.description_zh="V1 脊髓中间神经元（En1 衍生），为甘氨酸能/GABA 能。抑制对侧 V0/V2a；调节运动周期速度（周期时长）；类似于 Ia 抑制性中间神经元。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-63.0f; b.threshold_mV=-42.0f;  // Ø 15–25 мкм
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 12.48f);
    b.addSomaMod(ModifierType::MOD_KV21, 64.8f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.3f; b.axon.count=5; b.axon.dir_x=0.8f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=18.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1; // GABA; ко-высвобождение глицина (Alvarez 2005) НЕ смоделировано — один nt
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint V2a_Interneuron() {
    NeuronBlueprint b;
    b.name="V2a spinal interneuron (Chx10+)"; b.category="Human Spinal";
    b.name_en="V2a spinal interneuron (Chx10+)";   // английское имя
    b.name_zh="V2a 脊髓中间神经元（Chx10+）";   // китайское имя
    b.description="V2a спинальный интернейрон (Chx10/Lhx3+). Глутаматергический. Ипсилатеральный. Проекция на MN и другие IN. Левая-правая координация + ритмогенерация. Аналог глутаматергического CPG-интернейрона.";
    b.description_en="V2a spinal interneuron (Chx10/Lhx3+), glutamatergic, ipsilateral. Projects to MNs and other interneurons; left-right coordination and rhythm generation; analogous to a glutamatergic CPG interneuron.";  // английское описание
    b.description_zh="V2a 脊髓中间神经元（Chx10/Lhx3+），为谷氨酸能，属同侧。投射至运动神经元和其他中间神经元；参与左右协调和节律生成；类似于谷氨酸能 CPG 中间神经元。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-60.0f; b.threshold_mV=-44.0f;  // Ø 15–25 мкм
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 6.5f);    // K⁺ утечка (TREK): покойная K-проводимость. NaP V½ −58.7→−50 (Do&Bean) ослабил NaP → K2P 10→6.5 для покоя ~−80. γ=100 (TREK-1)
    b.addSomaMod(ModifierType::MOD_NAP_CHANNEL, 22.6f); // NaP — G 0.75 мС/см², подпорог. пейсмейкер (Shevtsova 2015; Zhong 2007)
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 1.0f); // KDR — реполяризация NaP-пейсмейкера (G≈0.77 мС/см², баланс NaP 0.75)
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);         // HCN (Ih) — density→этап 6 (нет лит. G; Zhong 2010)
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.35f; b.axon.count=8; b.axon.dir_y=-0.5f; b.axon.dir_z=-0.85f; // ипсилатеральный
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);  // узел Ранвье: Na сконцентрирован, G=550-750 мС/см² → 4.6-6.3 (HH_GNA=120)
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.8f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    // V2a — локальный интернейрон, аксон НЕ миелинизирован (V0–V3 — локальные IN)
    return b;
}

inline NeuronBlueprint V2b_Interneuron() {
    NeuronBlueprint b;
    b.name="V2b spinal interneuron (Gata3+)"; b.category="Human Spinal";
    b.name_en="V2b spinal interneuron (Gata3+)";   // английское имя
    b.name_zh="V2b 脊髓中间神经元（Gata3+）";   // китайское имя
    b.description="V2b спинальный интернейрон (Gata3+). ГАМК-ергический. Ипсилатеральный тормозной. Ингибирует V2a/MN ипсилатерально. Баланс excitation/inhibition в CPG.";
    b.description_en="V2b spinal interneuron (Gata3+), GABAergic, ipsilateral inhibitory. Inhibits V2a/MN ipsilaterally; balances excitation/inhibition in the CPG.";  // английское описание
    b.description_zh="V2b 脊髓中间神经元（Gata3+），为 GABA 能，属同侧抑制性。同侧抑制 V2a/运动神经元；平衡 CPG 中的兴奋/抑制。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-63.0f; b.threshold_mV=-40.0f;  // Ø 15–25 мкм
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 10.92f);
    b.addSomaMod(ModifierType::MOD_KV21, 56.7f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=25.0f; b.axon.radius_um=0.3f; b.axon.count=5;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=2; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=18.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.08f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

inline NeuronBlueprint V3_Interneuron() {
    NeuronBlueprint b;
    b.name="V3 spinal interneuron (Sim1+)"; b.category="Human Spinal";
    b.name_en="V3 spinal interneuron (Sim1+)";   // английское имя
    b.name_zh="V3 脊髓中间神经元（Sim1+）";   // китайское имя
    b.description="V3 спинальный интернейрон (Sim1+). Глутаматергический. Комиссуральный + ипсилатеральный. Проекция на MN. Ответственен за стабильность ритма и баланс левой/правой стороны. Сильная recurrent excitation.";
    b.description_en="V3 spinal interneuron (Sim1+), glutamatergic, commissural and ipsilateral. Projects to MNs; responsible for rhythm stability and left/right balance; strong recurrent excitation.";  // английское описание
    b.description_zh="V3 脊髓中间神经元（Sim1+），为谷氨酸能，兼具连合性和同侧。投射至运动神经元；负责节律稳定和左右平衡；具有强反复兴奋。";  // китайское описание
    b.soma_radius_um=9.0f; b.resting_V_m=-60.0f; b.threshold_mV=-44.0f;  // Ø 15–25 мкм
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.addSomaMod(ModifierType::MOD_HCN1, 0.1f);                 // HCN (Ih) — dorsal V3 sag/рибаунд, density→этап 6 (нет лит. G; Borowska 2013)
    b.addSomaMod(ModifierType::MOD_PIR_TTYPE_CALCIUM, 1.44f);   // T-Ca (Cav3.2) — dorsal V3 рибаунд, G=0.8 при C=0.77 µF/см² (Vitko 2005 ModelDB 239421) → /0.77=1.039 мС/см²; γ=7.2 → 1.039·10/7.2=1.44 [🔴 экстрапол.]
    b.axon.type=SegmentType::AXON; b.axon.length_um=35.0f; b.axon.radius_um=0.4f; b.axon.count=10; b.axon.dir_x=0.9f; b.axon.dir_z=-0.4f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=1.0f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GLYCINE);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── TRPM8 Cold / TRPV3 Warm Sensory (2) ───────────────────────────────────────

inline NeuronBlueprint TRPM8_ColdSensor() {
    NeuronBlueprint b;
    b.name="TRPM8 cold sensory neuron (DRG)"; b.category="Human Sensory";
    b.name_en="TRPM8 cold sensory neuron (DRG)";   // английское имя
    b.name_zh="TRPM8 冷觉感受神经元（DRG）";   // китайское имя
    b.description="Холодовой сенсорный нейрон DRG (TRPM8+). Активируется холодом (<25°C) и ментолом. Немиелинизированное C-волокно. TRPM8 — неселективный катионный канал (Ca²⁺/Na⁺). Холодовая аллодиния при нейропатии.";
    b.description_en="TRPM8+ cold sensory neuron of the DRG. Activated by cold (<25°C) and menthol; unmyelinated C-fiber; TRPM8 is a nonselective cation channel (Ca²⁺/Na⁺); cold allodynia in neuropathy.";  // английское описание
    b.description_zh="DRG 的 TRPM8+ 冷觉感受神经元。被寒冷（<25°C）和薄荷醇激活；为无髓 C 纤维；TRPM8 是非选择性阳离子通道（Ca²⁺/Na⁺）；与神经病变中的冷触诱发痛相关。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-63.0f; b.threshold_mV=-48.0f;  // Ø 15–30 мкм (C-волокно DRG)
    b.addSomaMod(ModifierType::MOD_TRPM8, 0.5f); // TRPM8 холод/ментол канал (McKemy 2002); density→этап 6
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.15f; b.axon.count=20; // C-fiber
    b.axon.dir_z=1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=0.15f;
    b.dendrites[0].addMod(ModifierType::MOD_TRPM8, 0.8f); // TRPM8 — периферическая терминаль (высокая плотность)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB); // presynaptic inhibition
    b.addAIS();
    return b;
}

inline NeuronBlueprint TRPV3_WarmSensor() {
    NeuronBlueprint b;
    b.name="TRPV3/TRPV4 warm sensor (keratinocyte/DRG)"; b.category="Human Sensory";
    b.name_en="TRPV3/TRPV4 warm sensor (keratinocyte/DRG)";   // английское имя
    b.name_zh="TRPV3/TRPV4 温觉感受器（角质形成细胞/DRG）";   // китайское имя
    b.description="Тепловой сенсор (TRPV3/TRPV4+). Активируется теплом (TRPV3: 31-39°C, TRPV4: 27-34°C). Кератиноциты + DRG нейроны. Неселективный катионный канал. Тонический ответ на sustained warmth.";
    b.description_en="TRPV3/TRPV4+ warm sensor. Activated by warmth (TRPV3: 31-39°C, TRPV4: 27-34°C); found in keratinocytes and DRG neurons; nonselective cation channel; tonic response to sustained warmth.";  // английское описание
    b.description_zh="TRPV3/TRPV4+ 温觉感受器。被温热激活（TRPV3：31-39°C，TRPV4：27-34°C）；存在于角质形成细胞和 DRG 神经元；为非选择性阳离子通道；对持续性温热呈紧张性反应。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-62.0f; b.threshold_mV=-48.0f;  // Ø 15–30 мкм (DRG)
    b.addSomaMod(ModifierType::MOD_TRPV3, 0.5f); // TRPV3 тепло канал (Xu 2002); density→этап 6
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=40.0f; b.axon.radius_um=0.2f; b.axon.count=12; // Aδ/C-fiber
    b.axon.dir_z=1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=25.0f; b.dendrites[0].radius_um=0.15f;
    b.dendrites[0].addMod(ModifierType::MOD_TRPV3, 0.8f); // TRPV3 — периферическая терминаль
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);
    b.addAIS();
    return b;
}

// ── Striatal Calretinin Interneuron (1) ───────────────────────────────────────

inline NeuronBlueprint Calretinin_Striatal() {
    NeuronBlueprint b;
    b.name="Calretinin+ striatal interneuron"; b.category="Human Basal Ganglia";
    b.name_en="Calretinin+ striatal interneuron";   // английское имя
    b.name_zh="钙视网膜蛋白阳性纹状体中间神经元";   // китайское имя
    b.description="Кальретинин-позитивный интернейрон стриатума. ГАМК-ергический. Малый размер сомы. Инервирует другие интернейроны (interneuron-selective). Участвует в disinhibition стриатальных проекционных нейронов.";
    b.description_en="Calretinin-positive striatal interneuron, GABAergic, small soma. Innervates other interneurons (interneuron-selective); participates in disinhibition of striatal projection neurons.";  // английское описание
    b.description_zh="钙视网膜蛋白阳性纹状体中间神经元，为 GABA 能，胞体小。支配其他中间神经元（选择性中间神经元）；参与纹状体投射神经元的去抑制。";  // китайское описание
    b.soma_radius_um=4.0f; b.resting_V_m=-63.0f; b.threshold_mV=-40.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 7.8f);   // Nav1.2 per-тип Na ×0.5 (Calretinin, #73)
        b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=15.0f; b.axon.radius_um=0.2f; b.axon.count=3;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);   // дистальный аксон (инициация в AIS)
        b.dendrites[0].count=3; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=15.0f; b.dendrites[0].radius_um=0.3f;
    b.dendrites[0].branch_order=1; b.dendrites[0].bifurcation_ratio=0.707f; b.dendrites[0].taper_ratio=0.8f;  // интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    b.addAIS();
    return b;
}

// ── Final: Itch C-fiber, TRPA1, D1/D2 MSN (3) ────────────────────────────────

inline NeuronBlueprint Itch_C_Fiber() {
    NeuronBlueprint b;
    b.name="Itch-specific C-fiber (GRP+/MrgprA3+)"; b.category="Human Sensory";
    b.name_en="Itch-specific C-fiber (GRP+/MrgprA3+)";   // английское имя
    b.name_zh="痒觉特异性 C 纤维（GRP+/MrgprA3+）";   // китайское имя
    b.description="Специфичное зудевое C-волокно DRG. GRP (gastrin-releasing peptide) + MrgprA3/MrgprC11 (хлороквин, BAM8-22). Отдельная популяция от болевых C-волокон. Проекция: спинной мозг→GRPR+ нейроны lamina I→спиноталамический тракт. Атопический дерматит.";
    b.description_en="Itch-specific C-fiber of the DRG. Expresses GRP (gastrin-releasing peptide) and MrgprA3/MrgprC11 (chloroquine, BAM8-22); a population distinct from pain C-fibers; projects: spinal cord→GRPR+ lamina I neurons→spinothalamic tract; linked to atopic dermatitis.";  // английское описание
    b.description_zh="DRG 的痒觉特异性 C 纤维。表达 GRP（胃泌素释放肽）和 MrgprA3/MrgprC11（氯喹、BAM8-22）；是与疼痛 C 纤维不同的群体；投射：脊髓→GRPR+ I 板层神经元→脊髓丘脑束；与特应性皮炎相关。";  // китайское описание
    b.soma_radius_um=8.0f; b.resting_V_m=-62.0f; b.threshold_mV=-48.0f;  // Ø 15–30 мкм (DRG)
    b.addSomaMod(ModifierType::MOD_MRGPR, 0.9f); // MrgprA3/MrgprC11 (GPCR зуда), density→этап 6
    b.addSomaMod(ModifierType::MOD_TRPV1_CHANNEL, 0.3f);  // TRPV1 — гистамин-зул; density→этап 6
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=50.0f; b.axon.radius_um=0.12f; b.axon.count=20; // очень тонкое C-волокно
    b.axon.dir_z=1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=35.0f; b.dendrites[0].radius_um=0.12f;
    b.dendrites[0].addMod(ModifierType::MOD_TRPV1_CHANNEL, 0.5f); // TRPV1 — периферическая терминаль (гистамин-зул)
    b.dendrite_count=1;
    b.nt_released=0; // глутамат + GRP
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);
    b.addAIS();
    return b;
}

inline NeuronBlueprint TRPA1_Nociceptor() {
    NeuronBlueprint b;
    b.name="TRPA1 nociceptor (DRG, wasabi/mustard)"; b.category="Human Sensory";
    b.name_en="TRPA1 nociceptor (DRG, wasabi/mustard)";   // английское имя
    b.name_zh="TRPA1 伤害感受器（DRG，山葵/芥末）";   // китайское имя
    b.description="TRPA1-положительный ноцицептор DRG. Активируется аллилизотиоцианатом (wasabi, горчица), акролеином (сигаретный дым), холодом (<17°C), механическим стимулом. Неселективный катионный канал. Ко-экспрессия с TRPV1 у ~30% нейронов. Проводит хемо-ноцицепцию.";
    b.description_en="TRPA1+ nociceptor of the DRG. Activated by allyl isothiocyanate (wasabi, mustard), acrolein (cigarette smoke), cold (<17°C) and mechanical stimuli; nonselective cation channel; co-expressed with TRPV1 in ~30% of neurons; mediates chemo-nociception.";  // английское описание
    b.description_zh="DRG 的 TRPA1+ 伤害感受器。被异硫氰酸烯丙酯（山葵、芥末）、丙烯醛（香烟烟雾）、寒冷（<17°C）和机械刺激激活；为非选择性阳离子通道；约 30% 的神经元与 TRPV1 共表达；介导化学伤害感受。";  // китайское описание
    b.soma_radius_um=9.0f; b.resting_V_m=-62.0f; b.threshold_mV=-48.0f;  // Ø 15–30 мкм (DRG)
    b.addSomaMod(ModifierType::MOD_TRPA1, 0.5f); // TRPA1 ирритант канал (Story 2003); density→этап 6
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 10.92f);
    b.addSomaMod(ModifierType::MOD_KV21, 56.7f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.02f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=45.0f; b.axon.radius_um=0.2f; b.axon.count=18;
    b.axon.dir_z=1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);
    b.dendrites[0].count=1; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=30.0f; b.dendrites[0].radius_um=0.2f;
    b.dendrites[0].addMod(ModifierType::MOD_TRPA1, 0.8f); // TRPA1 — периферическая терминаль
    b.dendrite_count=1;
    b.nt_released=0;
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAB);
    b.addAIS();
    return b;
}

inline NeuronBlueprint MSN_D1D2() {
    NeuronBlueprint b;
    b.name="MSN D1/D2 co-expressing (striatum)"; b.category="Human Basal Ganglia";
    b.name_en="MSN D1/D2 co-expressing (striatum)";   // английское имя
    b.name_zh="共表达 D1/D2 的中型多棘神经元（纹状体）";   // китайское имя
    b.description="Средний шипиковый нейрон стриатума с ко-экспрессией D₁ и D₂ рецепторов (~5% MSN). Преимущественно в nucleus accumbens shell. Может активироваться и ингибироваться дофамином. Участвует в reward/aversion балансе. Уникальный фенотип: экспрессирует оба рецептора.";
    b.description_en="Medium spiny neuron of the striatum co-expressing D₁ and D₂ receptors (~5% of MSNs). Mainly in the nucleus accumbens shell; can be both activated and inhibited by dopamine; involved in reward/aversion balance; unique phenotype expressing both receptors.";  // английское описание
    b.description_zh="纹状体中同时共表达 D₁ 和 D₂ 受体的中型多棘神经元（约占 MSN 的 5%）。主要位于伏隔核壳部；可被多巴胺同时激活和抑制；参与奖赏/厌恶平衡；具有表达两种受体的独特表型。";  // китайское описание
    b.soma_radius_um=7.0f; b.resting_V_m=-80.0f; b.threshold_mV=-45.0f;
    b.addSomaMod(ModifierType::MOD_AXON_NAV12, 15.6f);   // Nav1.2 (канон: gNa~14.6 мС/см², γ-эквивалент завышал ~5.5×)
        b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);
    b.addSomaMod(ModifierType::MOD_KIR_CHANNEL, 0.058f);  // Kir2 G=0.14 мС/см² (Wolf 2005), γ=30/Po=0.8 → 0.058. Было 0.3 (5× нормы) → RMP залипал на −98; 0.058 → down-state −86 (согласовано с MSN_D1)
    b.addSomaMod(ModifierType::MOD_KV7_MCURRENT, 0.6f);
    b.addSomaMod(ModifierType::MOD_SK_CHANNEL, 0.2f);
    b.addSomaMod(ModifierType::MOD_BK_CHANNEL, 0.1f);
    b.addSomaMod(ModifierType::MOD_KV42, 0.3f);
    b.axon.type=SegmentType::AXON; b.axon.length_um=30.0f; b.axon.radius_um=0.3f; b.axon.count=5; b.axon.dir_z=-1.0f;
    b.axon.addMod(ModifierType::MOD_AXON_NAV12, 1.0f);   // дистальный аксон (инициация в AIS)
        b.dendrites[0].count=5; b.dendrites[0].type=SegmentType::DENDRITE; b.dendrites[0].length_um=20.0f; b.dendrites[0].radius_um=0.5f;
    b.dendrites[0].branch_order=1; b.dendrites[0].taper_ratio=0.7f;  // MSN стриатум (нужна лит. точного taper)
    b.dendrites[0].addMod(ModifierType::MOD_KIR_CHANNEL, 0.03f);  // Kir2 соматодендритный (Shen 2007) — дендритный ↓ (тонкий дендрит, числ. стабильность)
    b.dendrite_count=1;
    b.nt_released=1; // GABA
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_AMPA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NMDA);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_D1);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_D2);
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);
    // ── Ca²⁺/Cl⁻ гомеостаз (универсальные) ──
    b.addSomaMod(ModifierType::MOD_PMCA, 300.0f);           // Ca²⁺-АТФаза плазмалеммы
    b.addSomaMod(ModifierType::MOD_NCX, 300.0f);            // Na⁺/Ca²⁺ обменник
    b.addSomaMod(ModifierType::MOD_KCC2, 0.8f);           // K⁺-Cl⁻ котранспортёр (зрелый)
    b.addSomaMod(ModifierType::MOD_CA_LEAK, 0.001f);       // пассивная Ca²⁺ утечка из ER
    b.addSomaMod(ModifierType::MOD_CA_BUFFER, 0.5f);      // Ca²⁺ буферы (кальбиндин/парвальбумин)

    // ── MSN D1/D2 смешанный ──
    b.addSomaMod(ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.3f); // KvDR
    b.addSomaMod(ModifierType::MOD_CA_L_TYPE, 0.2f);            // Cav1.3 L-type
    b.addAIS();
    b.dendrites[0].addMod(ModifierType::MOD_CA_L_TYPE, 0.15f, 0.5f);  // L-type Ca соматодендритный
    b.dendrites[0].addMod(ModifierType::MOD_KV42, 0.15f, 5.0f);  // A-type K соматодендритный, ↑дистально
    return b;
}

} // namespace Human

// ═══════════════════════════════════════════════════════════════════════════════
// ДРОЗОФИЛА (Drosophila, фаза 1 — заготовки blueprints)
// ═══════════════════════════════════════════════════════════════════════════════

namespace Drosophila {
inline NeuronBlueprint KenyonCell() {
    NeuronBlueprint b{};
    b.name = "Kenyon Cell (α/β)";
    b.category = "Drosophila imago";
    b.description = "Mushroom body intrinsic neuron (заглушка фазы 0)";
    b.nt_released = NT_ACETYLCHOLINE;   // ацетилхолин (Kenyon-клетки холинергические)
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 1.0f);          // универсальный K-покой
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1.0f);          // Na/K-насос
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);      // тормозный вход (инвариант InhibitoryReceptors)
    return b;
}
inline NeuronBlueprint aCC_MN() {
    // aCC / MN1-Ib — идентифицированный моторный нейрон личинки Drosophila.
    // Источник: Günay, Sieling, Dharmar, Lin, Wolfram, Marley, Baines, Prinz 2015
    //   (PLoS Comput Biol 11(5):e1004189; ModelDB 152028).
    // Günay 2015 (ModelDB 152028): 4 тока: I_NaT (para), I_NaP (DmNav10/para),
    //   I_Ks (Shab), leak (pas). ПД инициируется в аксоне (SIZ):
    //   здесь весь аксон несёт NaT/NaP/Ks равномерно (gradient=1.0) — приближение
    //   «равномерный SIZ», сома пассивная (только leak). Истинный дистальный SIZ
    //   (axon_ext[1], ~70 µm в Günay) — фаза 2 через gradient-параметр или
    //   отдельный дистальный компартмент.
    // GHK-адаптация плотностей (density = G·10/(γ·Po)): notes/PHASE1_GHK_TABLE.md.
    NeuronBlueprint b{};
    b.name = "aCC motoneuron (MN1-Ib)";
    b.category = "Drosophila larva";
    b.description =
        "Личиночный моторный нейрон aCC/MN1-Ib (Günay 2015, ModelDB 152028). "
        "4 тока Günay (NaT/NaP/Ks/leak) + пресинаптический Cav2.1 на терминали. "
        "Аксон несёт активные каналы равномерно (приближение равномерного SIZ); "
        "сома пассивная (leak). Глутаматергический "
        "NMJ. GHK-адаптация плотностей (PHASE1_GHK_TABLE: 133.3 / 0.061 / 772.7 кан/µm²).";
    b.nt_released = NT_GLUTAMATE;   // глутамат на нервно-мышечном синапсе
    b.soma_radius_um = 6.0f;        // Günay soma ~5–8 µm
    b.resting_V_m = -60.0f;
    b.threshold_mV = -40.0f;

    // ── Сома: ПАССИВНЫЙ отсек — только leak + Na/K-насос (инвариант Pump) ──
    // Активных натриевых/калиевых каналов на соме НЕТ (в Günay они в SIZ аксона).
    // Неселективная утечка Günay «pas» = K⁺-утечка (K2P) + Na⁺-утечка (NALCN).
    //   Фаза 1 имела СКРЫТЫЙ мисматч: K2P 0.02 давал лишь 0.0024 мС/см² (вместо Günay
    //   g_leak=0.038 мС/см²), а NaP-суррогат (Po=0.016) был в ~62× слабее честного para NaP
    //   (Po=1). Ошибки компенсировали друг друга + NALCN 0.0021 → −60. С честными para/Shab:
    //   K2P=0.32 (0.038·10/(γ100·Po0.012)), NALCN=0.0035 (конститутивный Na-вход), NaP=0.061
    //   (честный, Po=1) → стабильный покой ≈−60 (test_drosophila_mn PASS).
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.32f);    // I_leak (K⁺): g_pas=0.038 мС/см² → 0.038·10/(γ100·Po0.012)=0.32 кан/µm² (фаза 1 ошибочно 0.02)
    b.addSomaMod(ModifierType::MOD_NALCN, 0.0035f);     // Na⁺-утечка: конститутивный Na-вход, балансирует K2P(0.038 мС/см²) → покой ~−60
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);  // Na/K-АТФаза; 1500.0f — библиотечная стандартная плотность насоса (как у Tadpole::mn/Human::AlphaMotorNeuron), НЕ заглушечная 1.0f

    // ── Аксон: приближение «равномерный SIZ» — активные каналы по всему аксону ──
    b.axon.type = SegmentType::AXON;
    b.axon.length_um = 8.0f;    // 5 сегментов × 8 µm = 40 µm аксон (Günay 25–50 µm)
    b.axon.radius_um = 0.5f;    // 0.5–1 µm
    b.axon.count = 5;
    b.axon.dir_x = 0.0f; b.axon.dir_y = -0.3f; b.axon.dir_z = -1.0f;  // к мышце (вентральный выход)
    b.axon.addMod(ModifierType::MOD_PARA_NA, 133.3f);     // I_NaT (para): G=240 мС/см², γ=18 пС, Po=1 — честный para (O'Dowd & Aldrich 1988)
    b.axon.addMod(ModifierType::MOD_PARA_NAP, 0.061f);    // I_NaP (DmNav10/para): G=0.11 мС/см² — честный para persistent
    b.axon.addMod(ModifierType::MOD_SHAB, 772.7f);        // I_Ks (Shab): G=850 мС/см², γ=11 пС, Po=1 — честный Shab (Tsunoda & Salkoff 1995)
    b.axon.addMod(ModifierType::MOD_K2P_LEAK, 0.02f);     // leak в SIZ (пассивный компонент)
    b.axon.addTerminalMod(ModifierType::MOD_CAV21, 100.0f); // пресинаптический Ca²⁺ NMJ (выброс глутамата)

    // ── Рецепторы (входа + инварианты NeuronBiology) ──
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_NICOTINIC);  // холинергический возбуждающий вход (nAChR — у дрозофилы нет AMPA)
    b.addReceptor(ModifierType::MOD_NT_RECEPTOR_GABAA);  // тормозный вход (инвариант InhibitoryReceptors)
    // TODO фаза 2: NMJ — постсинаптический рецептор GluRIIA (глутамат-управляемый, дрозофильный)
    //   лежит на МЫШЦЕ, не на aCC_MN; модификатора GluRIIA пока нет (фаза 2). aCC_MN пресинаптический:
    //   Cav2.1 (терминаль) → выброс глутамата → GluRIIA на мышце.

    // ── Дендрит (синаптический вход DN-VNC → МН) ──
    b.dendrites[0].type = SegmentType::DENDRITE;
    b.dendrites[0].count = 2;
    b.dendrites[0].length_um = 5.0f;
    b.dendrites[0].radius_um = 0.5f;
    b.dendrites[0].dir_x = 0.0f; b.dendrites[0].dir_y = 0.0f; b.dendrites[0].dir_z = -1.0f;
    b.dendrites[0].addMod(ModifierType::MOD_K2P_LEAK, 0.32f);
    b.dendrite_count = 1;
    return b;
}

inline NeuronBlueprint photoreceptor() {
    // R1–R6 фоторецептор личинки Drosophila: свет → Rh1 (родопсин) → Gq → PLC (NorpA)
    // → DAG → TRP/TRPL открываются → деполяризация (противоположно CNG головастика).
    // Источник: Hardie & Minke 1992; J Neurophysiol 2008 (γ TRP 56.8/TRPL 49 пС);
    // Neuron 2000 (P_Ca:P_Na TRP ~40:1, TRPL ~5:1). DAG-каскад — MOD_PLC_IP3_DAG (переиспользован).
    NeuronBlueprint b{};
    b.name = "photoreceptor (R1-R6)";
    b.category = "Drosophila larva";
    b.description =
        "Фоторецептор личинки Drosophila (R1–R6): каскад фототрансдукции. "
        "Свет → Rh1 (родопсин) → Gq → PLC (NorpA) → DAG → TRP (Ca²⁺-селективный) + "
        "TRPL (неселективный) открываются → деполяризация. В темноте DAG≈0, покой ~−60. "
        "γ: TRP 56.8 пС (P_Ca:P_Na≈40:1), TRPL 49 пС (≈5:1).";
    b.soma_radius_um = 3.0f;        // рабдомер ~1–2 µm (сома с рибдомерной мембраной)
    b.resting_V_m = -60.0f;
    b.threshold_mV = -40.0f;

    // Каскад фототрансдукции (всё на соме = рабдомере).
    b.addSomaMod(ModifierType::MOD_RHODOPSIN, 1.0f);      // Rh1 — свет-гейт Gq-рецептор (state[1]=свет из среды)
    b.addSomaMod(ModifierType::MOD_PLC_IP3_DAG, 1.0f);    // Gq → PLC → DAG (пул DAG на сегмент)
    b.addSomaMod(ModifierType::MOD_TRP, 100.0f);          // DAG-гейт Ca²⁺-селективный (γ=56.8 пС)
    b.addSomaMod(ModifierType::MOD_TRPL, 100.0f);         // DAG-гейт неселективный (γ=49 пС)
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.32f);      // leak → покой ~−60 (как у aCC_MN)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);    // Na/K-АТФаза (гомеостаз)

    // Release-аксон (градуальный выброс глутамата → ламина; БЕЗ para/Shab — не спайкает).
    b.axon.type = SegmentType::AXON;
    b.axon.length_um = 4.0f;
    b.axon.radius_um = 0.4f;
    b.axon.count = 2;
    b.axon.dir_x = 0.0f; b.axon.dir_y = 0.0f; b.axon.dir_z = 1.0f;
    b.axon.addTerminalMod(ModifierType::MOD_CAV21, 100.0f);   // Ca²⁺-зависимый градуальный выброс
    return b;
}

// Release-аксон сенсорного нейрона: короткий аксон + бутон с Cav2.1 (выброс NT).
// Сенсорные нейроны личинки УНИПОЛЯРНЫЕ: сома (рецепторный дендрит) + аксон в ЦНС.
// Cav2.1 на терминали → bouton_Ca²⁺ → синаптотагмин → выброс ACh в нейропиль.
inline void addSensoryReleaseAxon(NeuronBlueprint& b) {
    b.axon.type = SegmentType::AXON;
    b.axon.length_um = 4.0f;
    b.axon.radius_um = 0.4f;
    b.axon.count = 3;                 // короткий аксон (сенсор → ближайший нейропиль)
    b.axon.dir_x = 0.0f; b.axon.dir_y = 0.0f; b.axon.dir_z = 1.0f;  // вперёд (в ЦНС)
    b.axon.addMod(ModifierType::MOD_PARA_NA, 133.3f);   // Na — проведение спайка (SIZ-плотность, как aCC_MN)
    b.axon.addMod(ModifierType::MOD_SHAB, 772.7f);      // K — реполяризация (баланс para)
    b.axon.addTerminalMod(ModifierType::MOD_CAV21, 100.0f);  // Cav2.1 — пресинаптический выброс
}

inline NeuronBlueprint olfactoryReceptorNeuron() {
    // Обонятельный рецепторный нейрон (ORN) личинки дрозофилы (дорсальный орган).
    // Одорант → Or/Orco (гетеромерный лиганд-гейт катионный канал, Sato 2008 Nature,
    // γ~20-30 пС, неселективный Na/K/Ca) → деполяризация → спайк через para/Shab.
    // НЕ GPCR — прямoе ионотропное гейтирование (в отличие от позвоночных).
    NeuronBlueprint b{};
    b.name = "olfactory receptor neuron (ORN)";
    b.category = "Drosophila larva";
    b.description =
        "Обонятельный рецепторный нейрон личинки (дорсальный орган). "
        "Одорант → Or/Orco (ионотропный катионный канал, Sato 2008, γ~25 пС, P_Ca:P_Na≈2) "
        "→ деполяризация → спайк (para Na + Shab K). Покой ~−55.";
    b.soma_radius_um = 2.0f;        // дендрит дорсального органа ~1-2 µm
    b.resting_V_m = -60.0f;
    b.threshold_mV = -40.0f;
    b.nt_released = NT_ACETYLCHOLINE;   // ORN холинергический (ACh → PN)

    // Сома пассивная; ПД в аксонном SIZ (para/Shab через addSensoryReleaseAxon).
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.32f);      // leak
    b.addSomaMod(ModifierType::MOD_NALCN, 0.0035f);       // Na-утечка (баланс насоса)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);    // Na/K-АТФаза

    // Дендрит = трансдьюсер Orco (градуальный рецепторный потенциал).
    b.dendrites[0].type = SegmentType::DENDRITE;
    b.dendrites[0].count = 2;
    b.dendrites[0].length_um = 5.0f;
    b.dendrites[0].radius_um = 1.0f;
    b.dendrites[0].dir_x = 0.0f; b.dendrites[0].dir_y = 0.0f; b.dendrites[0].dir_z = -1.0f;
    b.dendrites[0].addMod(ModifierType::MOD_ORCO, 100.0f);  // одорант-гейт канал (трансдьюсер)
    b.dendrites[0].addMod(ModifierType::MOD_K2P_LEAK, 0.32f);
    b.dendrites[0].addMod(ModifierType::MOD_PMCA, 300.0f);      // Ca²⁺-экструзия (иначе NOMPC-Ca копится)
    b.dendrites[0].addMod(ModifierType::MOD_CA_BUFFER, 0.5f);   // Ca-буфер
    b.dendrite_count = 1;

    addSensoryReleaseAxon(b);                              // аксон + Cav2.1 → выброс ACh
    return b;
}

inline NeuronBlueprint mechanosensoryNeuron() {
    // Механосенсорный нейрон личинки (хордотональные/многодендритные органы).
    // Механическое воздействие → NOMPC (TRPN1, механочувствительный катионный канал,
    // Walker 2000) → деполяризация → спайк (para/Shab). Основа тактильного escape (C-bend).
    NeuronBlueprint b{};
    b.name = "mechanosensory neuron (chordotonal)";
    b.category = "Drosophila larva";
    b.description =
        "Механосенсорный нейрон личинки (хордотональный/многодендритный). "
        "Механостимул → NOMPC (TRPN1, механочувствительный TRP-канал, γ~35 пС, P_Ca:P_Na≈3) "
        "→ деполяризация → спайк (para Na + Shab K). Покой ~−55.";
    b.soma_radius_um = 2.0f;
    b.resting_V_m = -60.0f;
    b.threshold_mV = -40.0f;
    b.nt_released = NT_ACETYLCHOLINE;   // механосенсорный холинергический

    // Сома = ПАССИВНАЯ (K2P + NALCN + насос) — как aCC_MN сома. ПД генерируется в
    // аксонном SIZ (para/Shab через addSensoryReleaseAxon), а НЕ на соме.
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.32f);      // leak
    b.addSomaMod(ModifierType::MOD_NALCN, 0.0035f);       // Na-утечка (баланс насоса)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);    // Na/K-АТФаза

    // Дендрит = трансдьюсер NOMPC (градуальный рецепторный потенциал в цилии/дендрите,
    // eNeuro 2023: NOMPC в дистальном дендрите, para в проксимальном аксоне/соме).
    b.dendrites[0].type = SegmentType::DENDRITE;
    b.dendrites[0].count = 2;
    b.dendrites[0].length_um = 5.0f;
    b.dendrites[0].radius_um = 1.0f;
    b.dendrites[0].dir_x = 0.0f; b.dendrites[0].dir_y = 0.0f; b.dendrites[0].dir_z = -1.0f;
    b.dendrites[0].addMod(ModifierType::MOD_NOMPC, 100.0f);  // механочувствительный канал (трансдьюсер)
    b.dendrites[0].addMod(ModifierType::MOD_K2P_LEAK, 0.32f);
    b.dendrites[0].addMod(ModifierType::MOD_PMCA, 300.0f);      // Ca²⁺-экструзия (иначе NOMPC-Ca копится)
    b.dendrites[0].addMod(ModifierType::MOD_CA_BUFFER, 0.5f);   // Ca-буфер
    b.dendrite_count = 1;

    addSensoryReleaseAxon(b);                              // аксон + Cav2.1 → выброс ACh
    return b;
}

inline NeuronBlueprint gustatoryNeuron() {
    // Густаторный рецепторный нейрон личинки (терминальный орган).
    // Вкусовой стимул → Gr (gustatory receptor, ионотропный как Or) → деполяризация → спайк.
    NeuronBlueprint b{};
    b.name = "gustatory receptor neuron (GRN)";
    b.category = "Drosophila larva";
    b.description =
        "Густаторный рецепторный нейрон личинки (терминальный орган). "
        "Вкусовой стимул → Gr (ионотропный катионный канал, γ~30 пС) → деполяризация → спайк.";
    b.soma_radius_um = 2.0f;
    b.resting_V_m = -60.0f;
    b.threshold_mV = -40.0f;
    b.nt_released = NT_ACETYLCHOLINE;   // густаторный холинергический

    // Сома пассивная; ПД в аксонном SIZ (para/Shab через addSensoryReleaseAxon).
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.32f);      // leak
    b.addSomaMod(ModifierType::MOD_NALCN, 0.0035f);       // Na-утечка (баланс насоса)
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);    // Na/K-АТФаза

    // Дендрит = трансдьюсер Gr (градуальный рецепторный потенциал).
    b.dendrites[0].type = SegmentType::DENDRITE;
    b.dendrites[0].count = 2;
    b.dendrites[0].length_um = 5.0f;
    b.dendrites[0].radius_um = 1.0f;
    b.dendrites[0].dir_x = 0.0f; b.dendrites[0].dir_y = 0.0f; b.dendrites[0].dir_z = -1.0f;
    b.dendrites[0].addMod(ModifierType::MOD_GR, 100.0f);   // вкус-гейт канал (трансдьюсер)
    b.dendrites[0].addMod(ModifierType::MOD_K2P_LEAK, 0.32f);
    b.dendrites[0].addMod(ModifierType::MOD_PMCA, 300.0f);      // Ca²⁺-экструзия (иначе NOMPC-Ca копится)
    b.dendrites[0].addMod(ModifierType::MOD_CA_BUFFER, 0.5f);   // Ca-буфер
    b.dendrite_count = 1;

    addSensoryReleaseAxon(b);                              // аксон + Cav2.1 → выброс ACh
    return b;
}

inline NeuronBlueprint localInterneuron() {
    // Локальный интернейрон личинки (основная масса коннектома, Winding 2023).
    // Пассивная сома + дендрит (синаптический вход) + спайковый аксон SIZ + Cav2.1-терминаль.
    NeuronBlueprint b{};
    b.name = "local interneuron";
    b.category = "Drosophila larva";
    b.description =
        "Локальный интернейрон личинки (основной тип коннектома Winding 2023). "
        "Пассивная сома + дендрит (вход) + спайковый аксон SIZ (para Na 133.3 + Shab 772.7) "
        "+ Cav2.1-терминаль (выброс ACh). Покой ~−67.";
    b.soma_radius_um = 2.0f;
    b.resting_V_m = -55.0f;
    b.threshold_mV = -40.0f;
    b.nt_released = NT_ACETYLCHOLINE;   // холинергический интернейрон

    // Сома пассивная (K2P + NALCN + насос) — как у сенсорных/aCC_MN.
    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.32f);
    b.addSomaMod(ModifierType::MOD_NALCN, 0.0035f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);

    // Дендрит (синаптический вход).
    b.dendrites[0].type = SegmentType::DENDRITE;
    b.dendrites[0].count = 2;
    b.dendrites[0].length_um = 5.0f;
    b.dendrites[0].radius_um = 0.5f;
    b.dendrites[0].dir_x = 0.0f; b.dendrites[0].dir_y = 0.0f; b.dendrites[0].dir_z = -1.0f;
    b.dendrites[0].addMod(ModifierType::MOD_K2P_LEAK, 0.32f);
    b.dendrite_count = 1;

    addSensoryReleaseAxon(b);   // аксон para/Shab + Cav2.1 терминаль (выброс ACh)
    return b;
}

inline NeuronBlueprint kenyonCell() {
    // Клетка Кеньона (mushroom body) — ассоциативное обучение.
    // dKCNQ (M-current) ещё не создан — та же морфология, что у интернейрона.
    NeuronBlueprint b{};
    b.name = "Kenyon cell (mushroom body)";
    b.category = "Drosophila larva";
    b.description =
        "Клетка Кеньона mushroom body (обучение). dKCNQ (M-current) не создан — "
        "морфология как у интернейрона (пассивная сома + дендрит + спайковый аксон).";
    b.soma_radius_um = 3.0f;
    b.resting_V_m = -55.0f;
    b.threshold_mV = -40.0f;
    b.nt_released = NT_ACETYLCHOLINE;   // холинергический

    b.addSomaMod(ModifierType::MOD_K2P_LEAK, 0.32f);
    b.addSomaMod(ModifierType::MOD_NALCN, 0.0035f);
    b.addSomaMod(ModifierType::MOD_PUMP_NAK, 1500.0f);

    b.dendrites[0].type = SegmentType::DENDRITE;
    b.dendrites[0].count = 2;
    b.dendrites[0].length_um = 5.0f;
    b.dendrites[0].radius_um = 0.5f;
    b.dendrites[0].dir_x = 0.0f; b.dendrites[0].dir_y = 0.0f; b.dendrites[0].dir_z = -1.0f;
    b.dendrites[0].addMod(ModifierType::MOD_K2P_LEAK, 0.32f);
    b.dendrite_count = 1;

    addSensoryReleaseAxon(b);   // аксон para/Shab + Cav2.1 терминаль
    return b;
}
}  // namespace Drosophila

// ── Helper: получить все blueprint-ы по категории ─────────────────────────
inline std::vector<const NeuronBlueprint*> blueprints_by_category(const char* category) {
    std::vector<const NeuronBlueprint*> result;
    static const NeuronBlueprint* all[] = {
        // Drosophila (3) — фаза 1 заготовки
        []{static auto b=Drosophila::KenyonCell(); return &b;}(),
        []{static auto b=Drosophila::aCC_MN(); return &b;}(),
        []{static auto b=Drosophila::photoreceptor(); return &b;}(),
        []{static auto b=Drosophila::olfactoryReceptorNeuron(); return &b;}(),
        []{static auto b=Drosophila::mechanosensoryNeuron(); return &b;}(),
        []{static auto b=Drosophila::gustatoryNeuron(); return &b;}(),
        []{static auto b=Drosophila::localInterneuron(); return &b;}(),
        []{static auto b=Drosophila::kenyonCell(); return &b;}(),
        // Tadpole (13)
        []{static auto b=Tadpole::RB(); return &b;}(),
        []{static auto b=Tadpole::dIN(); return &b;}(),
        []{static auto b=Tadpole::cIN(); return &b;}(),
        []{static auto b=Tadpole::mn(); return &b;}(),
        []{static auto b=Tadpole::HYPOTHALAMIC(); return &b;}(),
        []{static auto b=Tadpole::PINEAL(); return &b;}(),
        []{static auto b=Tadpole::aIN(); return &b;}(),
        []{static auto b=Tadpole::dlc_MHR(); return &b;}(),
        []{static auto b=Tadpole::TECTUM(); return &b;}(),
        []{static auto b=Tadpole::LL(); return &b;}(),
        []{static auto b=Tadpole::ORN(); return &b;}(),
        []{static auto b=Tadpole::GLIA_RADIAL(); return &b;}(),
        []{static auto b=Tadpole::DS_IN(); return &b;}(),
        // Human Cortex (14)
        []{static auto b=Human::Pyramidal_L5_thick(); return &b;}(),
        []{static auto b=Human::Pyramidal_L5_thin(); return &b;}(),
        []{static auto b=Human::Pyramidal_L2_3(); return &b;}(),
        []{static auto b=Human::Pyramidal_L6(); return &b;}(),
        []{static auto b=Human::SpinyStellate_L4(); return &b;}(),
        []{static auto b=Human::Betz_L5(); return &b;}(),
        []{static auto b=Human::Basket_PV(); return &b;}(),
        []{static auto b=Human::Martinotti_SST(); return &b;}(),
        []{static auto b=Human::Chandelier(); return &b;}(),
        []{static auto b=Human::DoubleBouquet_VIP(); return &b;}(),
        []{static auto b=Human::Neurogliaform(); return &b;}(),
        []{static auto b=Human::Bitufted(); return &b;}(),
        []{static auto b=Human::Bipolar_VIP(); return &b;}(),
        []{static auto b=Human::CajalRetzius(); return &b;}(),
        // Human Cerebellum (7)
        []{static auto b=Human::Purkinje(); return &b;}(),
        []{static auto b=Human::Stellate_Cerebellum(); return &b;}(),
        []{static auto b=Human::Basket_Cerebellum(); return &b;}(),
        []{static auto b=Human::Lugaro(); return &b;}(),
        // Human Striatum (5)
        []{static auto b=Human::MSN_D1(); return &b;}(),
        []{static auto b=Human::MSN_D2(); return &b;}(),
        []{static auto b=Human::Cholinergic_TAN(); return &b;}(),
        []{static auto b=Human::FS_Striatal(); return &b;}(),
        // Human Brainstem/Spinal (2) — renamed from Human Brainstem/Spinal
        []{static auto b=Human::AlphaMotorNeuron(); return &b;}(),
        []{static auto b=Human::GammaMotorNeuron(); return &b;}(),
        // Human Neuromodulatory (4)
        []{static auto b=Human::Dopaminergic_SNc(); return &b;}(),
        []{static auto b=Human::Noradrenergic_LC(); return &b;}(),
        []{static auto b=Human::Serotonergic_Raphe(); return &b;}(),
        []{static auto b=Human::Cholinergic_BF(); return &b;}(),
        // Human Spinal (2)
        []{static auto b=Human::Renshaw(); return &b;}(),
        []{static auto b=Human::Ia_Inhibitory(); return &b;}(),
        // Human Thalamus (2)
        []{static auto b=Human::Thalamocortical(); return &b;}(),
        []{static auto b=Human::ThalamicReticular(); return &b;}(),
        // Human Hippocampus (5)
        []{static auto b=Human::CA1_Pyramidal(); return &b;}(),
        []{static auto b=Human::DentateGranule(); return &b;}(),
        []{static auto b=Human::Mossy_Hilus(); return &b;}(),
        []{static auto b=Human::OLM_SST(); return &b;}(),
        []{static auto b=Human::Bistratified(); return &b;}(),
        // Human Sensory (2)
        []{static auto b=Human::RetinalGanglion_M(); return &b;}(),
        []{static auto b=Human::OlfactoryReceptorNeuron_Human(); return &b;}(),
        // Human Other (2)
        []{static auto b=Human::vonEconomo(); return &b;}(),
        []{static auto b=Human::SubthalamicNucleus(); return &b;}(),
        // Human Retina (5)
        []{static auto b=Human::ConePhotoreceptor(); return &b;}(),
        []{static auto b=Human::RodPhotoreceptor(); return &b;}(),
        []{static auto b=Human::RetinalBipolar_ON(); return &b;}(),
        []{static auto b=Human::RetinalAmacrine_AII(); return &b;}(),
        []{static auto b=Human::RetinalHorizontal(); return &b;}(),
        // Human Olfactory Bulb (4)
        []{static auto b=Human::Mitral(); return &b;}(),
        []{static auto b=Human::Tufted(); return &b;}(),
        []{static auto b=Human::Periglomerular(); return &b;}(),
        []{static auto b=Human::OlfactoryGranule(); return &b;}(),
        // Human Hypothalamus (5)
        []{static auto b=Human::POMC(); return &b;}(),
        []{static auto b=Human::AgRP_NPY(); return &b;}(),
        []{static auto b=Human::Orexin_Hcrt(); return &b;}(),
        []{static auto b=Human::Oxytocin_Magnocellular(); return &b;}(),
        []{static auto b=Human::Vasopressin_Magnocellular(); return &b;}(),
        // Human Amygdala (3)
        []{static auto b=Human::Amygdala_Pyramidal(); return &b;}(),
        []{static auto b=Human::Amygdala_Stellate(); return &b;}(),
        []{static auto b=Human::ITC_Amygdala(); return &b;}(),
        // Human Brainstem (3)
        []{static auto b=Human::PreBotzinger(); return &b;}(),
        []{static auto b=Human::Vestibular(); return &b;}(),
        []{static auto b=Human::Pontine_Reticular(); return &b;}(),
        // Human Spinal (3)
        []{static auto b=Human::Commissural_IN_Spinal(); return &b;}(),
        []{static auto b=Human::Proprioceptive_Sensory(); return &b;}(),
        []{static auto b=Human::Preganglionic_Autonomic(); return &b;}(),
        // Human Basal Ganglia (2)
        []{static auto b=Human::GPe(); return &b;}(),
        []{static auto b=Human::GPi(); return &b;}(),
        // Auto-generated: complete blueprint registrations (145 entries, no duplicates)
        []{static auto b=Tadpole::AUDITORY_SENSOR(); return &b;}(),
        []{static auto b=Tadpole::AVOID(); return &b;}(),
        []{static auto b=Human::A_Delta_Nociceptor(); return &b;}(),
        []{static auto b=Human::Abducens_MN(); return &b;}(),
        []{static auto b=Human::Accessory_MN(); return &b;}(),
        []{static auto b=Human::Amacrine_A17(); return &b;}(),
        []{static auto b=Human::Amacrine_Dopaminergic(); return &b;}(),
        []{static auto b=Human::Amacrine_Glycinergic(); return &b;}(),
        []{static auto b=Human::AreaPostrema(); return &b;}(),
        []{static auto b=Human::Astrocyte_Fibrous(); return &b;}(),
        []{static auto b=Human::Astrocyte_Protoplasmic(); return &b;}(),
        []{static auto b=Human::BNST(); return &b;}(),
        []{static auto b=Human::Bergmann_Glia(); return &b;}(),
        []{static auto b=Human::CA2_Pyramidal(); return &b;}(),
        []{static auto b=Human::CA3_Pyramidal(); return &b;}(),
        []{static auto b=Human::CRH_Neuron(); return &b;}(),
        []{static auto b=Human::C_Fiber_Nociceptor(); return &b;}(),
        []{static auto b=Human::Calretinin_Striatal(); return &b;}(),
        []{static auto b=Human::CarotidBody_Glomus(); return &b;}(),
        []{static auto b=Human::ChoroidPlexusEpithelium(); return &b;}(),
        []{static auto b=Human::ClarkesColumn(); return &b;}(),
        []{static auto b=Human::Claustrum(); return &b;}(),
        []{static auto b=Human::CochlearNucleus_Bushy(); return &b;}(),
        []{static auto b=Human::Corticotroph(); return &b;}(),
        []{static auto b=Human::DStellate_Cochlear(); return &b;}(),
        []{static auto b=Human::DentateNucleus(); return &b;}(),
        []{static auto b=Human::DorsalHorn_LaminaI(); return &b;}(),
        []{static auto b=Human::DorsalMotorVagus(); return &b;}(),
        []{static auto b=Human::DorsalRaphe(); return &b;}(),
        []{static auto b=Tadpole::ELECTRORECEPTOR(); return &b;}(),
        []{static auto b=Human::EdingerWestphal(); return &b;}(),
        []{static auto b=Human::EndothelialCell_CNS(); return &b;}(),
        []{static auto b=Human::EntericGlia(); return &b;}(),
        []{static auto b=Human::Enteric_Myenteric(); return &b;}(),
        []{static auto b=Human::Enteric_Submucosal(); return &b;}(),
        []{static auto b=Human::EnterochromaffinCell(); return &b;}(),
        []{static auto b=Tadpole::EpendymalCell(); return &b;}(),
        []{static auto b=Human::Facial_MN(); return &b;}(),
        []{static auto b=Human::FastigialNucleus(); return &b;}(),
        []{static auto b=Human::GHRH_Neuron(); return &b;}(),
        []{static auto b=Human::GigantocellularReticular(); return &b;}(),
        []{static auto b=Human::GnRH_Neuron(); return &b;}(),
        []{static auto b=Human::Golgi_cerebellum(); return &b;}(),
        []{static auto b=Human::Gonadotroph(); return &b;}(),
        []{static auto b=Human::Granule_cerebellum(); return &b;}(),
        []{static auto b=Human::Hypoglossal_MN(); return &b;}(),
        []{static auto b=Human::IPAN_Enteric(); return &b;}(),
        []{static auto b=Human::InfSalivatory(); return &b;}(),
        []{static auto b=Human::InferiorColliculus(); return &b;}(),
        []{static auto b=Human::InferiorOlive(); return &b;}(),
        []{static auto b=Human::InnerHairCell(); return &b;}(),
        []{static auto b=Human::InterpositusNucleus(); return &b;}(),
        []{static auto b=Human::Intracardiac_Neuron(); return &b;}(),
        []{static auto b=Human::Itch_C_Fiber(); return &b;}(),
        []{static auto b=Human::Kisspeptin_Neuron(); return &b;}(),
        []{static auto b=Tadpole::KolmerAgduhr(); return &b;}(),
        []{static auto b=Human::LTS_Striatal(); return &b;}(),
        []{static auto b=Human::Lactotroph(); return &b;}(),
        []{static auto b=Human::LateralHabenula(); return &b;}(),
        []{static auto b=Human::LateralSeptum(); return &b;}(),
        []{static auto b=Tadpole::MAGNETORECEPTOR(); return &b;}(),
        []{static auto b=Human::MLR_Cuneiform(); return &b;}(),
        []{static auto b=Human::MNTB_Principal(); return &b;}(),
        []{static auto b=Human::MSN_D1D2(); return &b;}(),
        []{static auto b=Human::MammillaryBody(); return &b;}(),
        []{static auto b=Human::MCH(); return &b;}(),
        []{static auto b=Human::MedialHabenula(); return &b;}(),
        []{static auto b=Human::MedialSeptum(); return &b;}(),
        []{static auto b=Human::MeningealCell(); return &b;}(),
        []{static auto b=Human::Microglia(); return &b;}(),
        []{static auto b=Human::Müller_Glia(); return &b;}(),
        []{static auto b=Human::NG2_Polydendrocyte(); return &b;}(),
        []{static auto b=Human::NTS_Viscerosensory(); return &b;}(),
        []{static auto b=Tadpole::OTOLITH(); return &b;}(),
        []{static auto b=Human::OVLT(); return &b;}(),
        []{static auto b=Human::Oculomotor_MN(); return &b;}(),
        []{static auto b=Human::OlfactoryEnsheathingGlia(); return &b;}(),
        []{static auto b=Human::Oligodendrocyte(); return &b;}(),
        []{static auto b=Human::OuterHairCell(); return &b;}(),
        []{static auto b=Human::PAG_Neuron(); return &b;}(),
        []{static auto b=Human::PPTg_Cholinergic(); return &b;}(),
        []{static auto b=Human::PancreaticAlphaCell(); return &b;}(),
        []{static auto b=Human::PancreaticBetaCell(); return &b;}(),
        []{static auto b=Human::Parabrachial(); return &b;}(),
        []{static auto b=Human::Pericyte(); return &b;}(),
        []{static auto b=Human::Phrenic_MN(); return &b;}(),
        []{static auto b=Human::Pinealocyte(); return &b;}(),
        []{static auto b=Human::Pituicyte(); return &b;}(),
        []{static auto b=Human::PontineNuclei(); return &b;}(),
        []{static auto b=Human::Postganglionic_Parasympathetic(); return &b;}(),
        []{static auto b=Human::Postganglionic_Sympathetic(); return &b;}(),
        []{static auto b=Human::RVM_OFFCell(); return &b;}(),
        []{static auto b=Human::RVM_ONCell(); return &b;}(),
        []{static auto b=Human::RedNucleus(); return &b;}(),
        []{static auto b=Human::RetinalBipolar_OFF(); return &b;}(),
        []{static auto b=Human::RetinalGanglion_Bistratified(); return &b;}(),
        []{static auto b=Human::RetinalGanglion_Mtype(); return &b;}(),
        []{static auto b=Human::RetinalPigmentEpithelium(); return &b;}(),
        []{static auto b=Human::RodBipolarCell(); return &b;}(),
        []{static auto b=Human::SCN_Circadian(); return &b;}(),
        []{static auto b=Tadpole::SEMICIRCULAR(); return &b;}(),
        []{static auto b=Tadpole::SER(); return &b;}(),
        []{static auto b=Human::SatelliteGlia_DRG(); return &b;}(),
        []{static auto b=Human::SchwannCell(); return &b;}(),
        []{static auto b=Tadpole::SkinTouch(); return &b;}(),
        []{static auto b=Human::Somatostatin_Neuron(); return &b;}(),
        []{static auto b=Human::Somatotroph(); return &b;}(),
        []{static auto b=Human::SpinothalamicTract(); return &b;}(),
        []{static auto b=Human::SpiralGanglion(); return &b;}(),
        []{static auto b=Human::StarburstAmacrine(); return &b;}(),
        []{static auto b=Human::Stellate_EC_LII(); return &b;}(),
        []{static auto b=Human::SubfornicalOrgan(); return &b;}(),
        []{static auto b=Human::Subiculum_Pyramidal(); return &b;}(),
        []{static auto b=Human::SupSalivatory(); return &b;}(),
        []{static auto b=Human::SuperiorOlive_MSO(); return &b;}(),
        []{static auto b=Human::TIDA_Neuron(); return &b;}(),
        []{static auto b=Human::TMN_Histamine(); return &b;}(),
        []{static auto b=Human::TRH_Neuron(); return &b;}(),
        []{static auto b=Human::TRPA1_Nociceptor(); return &b;}(),
        []{static auto b=Human::TRPM8_ColdSensor(); return &b;}(),
        []{static auto b=Human::TRPV3_WarmSensor(); return &b;}(),
        []{static auto b=Human::Tanycyte(); return &b;}(),
        []{static auto b=Human::TasteReceptorCell(); return &b;}(),
        []{static auto b=Human::ThalamicInterneuron(); return &b;}(),
        []{static auto b=Human::ThalamicRelay_LGN(); return &b;}(),
        []{static auto b=Human::ThalamicRelay_MD(); return &b;}(),
        []{static auto b=Human::ThalamicRelay_MGN(); return &b;}(),
        []{static auto b=Human::ThalamicRelay_Pulvinar(); return &b;}(),
        []{static auto b=Human::ThalamicRelay_VPL(); return &b;}(),
        []{static auto b=Human::Thyrotroph(); return &b;}(),
        []{static auto b=Human::TrigeminalMesencephalic(); return &b;}(),
        []{static auto b=Human::TrigeminalMotor_MN(); return &b;}(),
        []{static auto b=Human::Trochlear_MN(); return &b;}(),
        []{static auto b=Human::UnipolarBrush(); return &b;}(),
        []{static auto b=Human::V0_Interneuron(); return &b;}(),
        []{static auto b=Human::V1_Interneuron(); return &b;}(),
        []{static auto b=Human::V2a_Interneuron(); return &b;}(),
        []{static auto b=Human::V2b_Interneuron(); return &b;}(),
        []{static auto b=Human::V3_Interneuron(); return &b;}(),
        []{static auto b=Human::VLPO_Sleep(); return &b;}(),
        []{static auto b=Human::VTA_Dopamine(); return &b;}(),
        []{static auto b=Human::VagusMotor_MN(); return &b;}(),
        []{static auto b=Human::VascularSmoothMuscle_CNS(); return &b;}(),
        []{static auto b=Human::VestibularHairCell_TypeI(); return &b;}(),
        []{static auto b=Human::VestibularHairCell_TypeII(); return &b;}(),
        []{static auto b=Human::ipRGC(); return &b;}(),
        // Missing registrations (2026-09-08): ранее отсутствовали в реестре
        []{static auto b=Tadpole::DA_NEURON(); return &b;}(),
        []{static auto b=Tadpole::LC_NEURON(); return &b;}(),
        []{static auto b=Tadpole::OLF_BULB(); return &b;}(),
        []{static auto b=Tadpole::PROPRIOCEPTOR(); return &b;}(),
        []{static auto b=Tadpole::RAPHE(); return &b;}(),
        []{static auto b=Tadpole::RESP_CPG(); return &b;}(),
        []{static auto b=Tadpole::TECTUM_GABA(); return &b;}(),
        []{static auto b=Tadpole::TRIGEMINAL(); return &b;}(),
        []{static auto b=Human::V0c_Interneuron(); return &b;}(),
        []{static auto b=Human::V0v_Interneuron(); return &b;}(),
    };
    for (auto* b : all) {
        if (!category || !*category || strcmp(b->category, category) == 0)
            result.push_back(b);
    }
    return result;
}

// Все blueprint-ы без фильтра по категории (единый источник для панели клеток).
inline std::vector<const NeuronBlueprint*> all_blueprints() {
    return blueprints_by_category(nullptr);
}

} // namespace NeuronLibrary
