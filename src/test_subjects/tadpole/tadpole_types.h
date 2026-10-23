// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_types.h — структуры данных модели головастика (Roberts et al. 2014)

#pragma once
#include "../../data_model.h"
#include <vector>
#include <cstdint>

// ── Типы нейронов головастика ──────────────────────────────────────────────
enum class TadpoleNeuronType : uint8_t {
    RB  = 0,  // Rohon-Beard: тактильный сенсор (дорсальный)
    dIN = 1,  // descending interneuron: возбуждающий CPG
    cIN = 2,  // commissural interneuron: тормозной перекрёстный
    mn  = 3,  // motoneuron: моторный выход на мышцы

    // Интероцептивные (голод)
    HYPOTHALAMIC = 4,  // гипоталамический интероцептивный нейрон

    // Фоторецепторы
    PINEAL = 5,  // пинеальный фоторецептор / глазное пятно

    // Тормозные интернейроны
    aIN = 6,  // ascending interneuron: тормозной ипсилатеральный (GABA)

    // Стволовые инициаторы плавания
    dlc_MHR = 7,  // диэнцефалический локомоторный центр + мезэнцефалическая ретикулярная формация

    // Сенсорные центры
    TECTUM = 8,  // зрительный центр (крыша среднего мозга) — интеграция лево/право
    LL     = 9,  // lateral line (боковая линия) — детекция потока
    ORN    = 10, // olfactory receptor neuron — обонятельный сенсор (хемотаксис)
    GLIA_RADIAL = 11, // радиальная глия спинного мозга — K⁺ spatial buffer, Kir4.1, синцитий
    DS_IN    = 12, // direction-selective inhibitory interneuron — латеральное торможение LL (глицин)
    SER      = 13, // Search/Exploration/Retrieval — орексиновый поисковый интернейрон
    AVOID    = 14, // Avoidance command neuron — ретикулоспинальный escape-нейрон (тень→C-поворот)
    AUDITORY_SENSOR = 15, // Auditory/vibration sensor — механотрансдукция (аудиотаксис)
    OTOLITH         = 16, // Otolith hair cell — гравитация + линейное ускорение (утрикулюс/саккулюс)
    SEMICIRCULAR    = 17, // Semicircular canal — угловое ускорение (горизонтальный канал)
    ELECTRORECEPTOR = 18, // Ampullary electroreceptor — ампулы Лоренцини, детекция E-полей (СПЕКУЛЯТИВНО: Xenopus laevis не имеет электрорецепторов)
    MAGNETORECEPTOR = 19, // Magnetite mechanoreceptor — Fe₃O₄-цепочки, компасная ориентация
    // Нейромодуляторные системы (bio-enrichment)
    RAPHE       = 20, // Raphe nuclei — серотонинергические, 5-HT volume transmission (brainstem)
    DA_NEURON   = 21, // Dopaminergic — posterior tuberculum/VTA-подобные, D1/D2 модуляция
    LC_NEURON   = 22, // Locus coeruleus-подобные — норадренергические, α1/α2 модуляция (arousal)
    // Сенсорные системы (bio-enrichment)
    TRIGEMINAL  = 23, // Trigeminal (Vth nerve) — головные механосенсоры, head touch
    OLF_BULB    = 24, // Olfactory bulb — митральные/туфтедные клетки, ORN→OB→HYPO
    // Моторные/проприоцептивные (bio-enrichment)
    PROPRIOCEPTOR = 25, // Muscle stretch receptor — проприоцепция миотома (НЕ RB!)
    RESP_CPG    = 26, // Respiratory CPG — pre-Bötzinger-подобный ритм-генератор дыхания
    TECTUM_GABA = 27, // ГАБКергический тектальный интернейрон (разделён из TECTUM — устранение двух-NT бага)
    MHR_GABA    = 28, // ГАБКергический ретикулоспинальный тормозной нейрон (Perrins 2002) — подавляет escape при плавании
    COUNT       = 29,
};

// ── Стадии развития ────────────────────────────────────────────────────────
enum class TadpoleStage : uint8_t {
    EARLY_TAILBUD  = 0,  // ~24hpf: 1-2 сегмента, первые нейроны
    LATE_TAILBUD   = 1,  // ~36hpf: 5-7 сегментов, базовый CPG
    HATCHING       = 2,  // ~48hpf: 10 сегментов, полноценное плавание
    FREE_SWIMMING  = 3,  // ~72hpf: полная сеть, фототаксис, поиск пищи
};

inline int segments_for_stage(TadpoleStage s) {
    switch (s) {
        case TadpoleStage::EARLY_TAILBUD:  return 2;
        case TadpoleStage::LATE_TAILBUD:   return 5;
        case TadpoleStage::HATCHING:       return 10;
        case TadpoleStage::FREE_SWIMMING:  return 10;
    }
    return 5;
}

// ── Шаблон нейрона для генерации ───────────────────────────────────────────
struct NeuronTemplate {
    TadpoleNeuronType type;
    float dv_position;       // дорсовентральная позиция (0=floor plate, 100=roof plate)
    float lr_side;           // -1 = лево, +1 = право
    int   segment_index;     // спинальный сегмент (0..N-1, 0=ростральный)
    float z_position;        // Z-позиция сомы (мкм)
    float radius;            // радиус сомы (мкм)

    // Модификаторы по умолчанию для этого типа нейрона
    std::vector<ModifierType> default_modifiers;
};

// ── Шаблон аксона ──────────────────────────────────────────────────────────
struct AxonTemplate {
    uint32_t soma_segment_id;    // от какой сомы растёт
    Vec3     start_pos;          // начальная позиция
    Vec3     growth_direction;   // направление роста (единичный вектор)
    float    segment_length;     // длина одного сегмента аксона (мкм)
    float    segment_radius;     // радиус аксонного сегмента (мкм)
    int      num_segments;       // количество сегментов в аксоне
    float    branch_probability; // P0 ветвления на каждом сегменте (0..1)
    std::vector<float> branch_zones;  // Z-позиции зон ветвления
    float    branch_spread;      // разброс зоны ветвления (мкм)
    SegmentType seg_type;        // AXON или DENDRITE
};

// ── Синаптическая вероятность по типам ─────────────────────────────────────
struct SynapseProbMatrix {
    // P0[pre_type][post_type] — базовая вероятность синапса
    static float get(TadpoleNeuronType pre, TadpoleNeuronType post);
};

// ── Параметры генерации ────────────────────────────────────────────────────
struct TadpoleGenerationParams {
    TadpoleStage stage = TadpoleStage::LATE_TAILBUD;

    // Геометрия спинного мозга (Xenopus hatching st37/38: ~800-1000μm длина)
    float segment_spacing  = 150.0f;   // расстояние между группами нейронов (мкм) — нет строгой сегментации
    float dv_range_min     = 0.0f;     // дорсовентральный минимум (floor plate)
    float dv_range_max     = 120.0f;   // дорсовентральный максимум (roof plate) — реальный размер
    float midline_x        = 0.0f;     // X-позиция средней линии
    float cord_radius      = 60.0f;    // радиус спинного мозга (мкм) — полуширина

    // Нейроны на гемисегмент — полные биологические значения (Roberts et al. 2014, Borisyuk 2011)
    int rb_per_hemisegment  = 10;  // RB: 10-11 (биол)
    int din_per_hemisegment = 13;  // dIN: 13-14 (биол)
    int cin_per_hemisegment = 26;  // cIN: ~27 (биол)
    int mn_per_hemisegment  = 24;  // mn: 24-25 (биол)
    int ain_per_hemisegment = 10;  // aIN: 9-10 (биол)
    int dlc_count           = 4;   // dlc/MHR: стволовые инициаторы плавания
    int mhr_gaba_count      = 4;   // MHR_GABA: ГАБКергические ретикулоспинальные (тормозят escape)
    int tectum_count        = 0;   // TECTUM: зрительный центр (default 0, появляется с HATCHING)
    int tectum_gaba_count   = 0;   // TECTUM_GABA: ГАБКергический тектальный интернейрон (появляется с HATCHING, как TECTUM)
    int ll_per_side         = 0;   // LL: нейромастов на сторону (default 0, появляется с HATCHING)
    int orn_count           = 8;   // ORN: обонятельных рецепторных нейронов (усилено для хемотаксиса)
    int ser_count           = 2;   // SER: орексиновых поисковых нейронов
    int avoid_count         = 2;   // AVOID: командных нейронов избегания тени
    int auditory_count      = 2;   // AUDITORY_SENSOR: вибрационных/акустических сенсоров
    int otolith_count       = 2;   // OTOLITH: отолитовых волосковых клеток (левая/правая утрикула)
    int semicircular_count  = 2;   // SEMICIRCULAR: ампулярных волосковых клеток (левый/правый горизонтальный канал)
    int glia_per_hemisegment = 5;  // GLIA_RADIAL: глиальных клеток на гемисегмент (биол: плотное покрытие для K⁺-буферинга)
    float cpg_glial_factor   = 0.5f; // множитель плотности Kir4.1 в глии (Na/K-ATPase α2 — полная плотность всегда).
                                      // Снижен: головастик имеет незрелую глию с пониженной Kir4.1 экспрессией.
    int electroreceptor_count = 2; // ELECTRORECEPTOR: ампулярных электрорецепторов (левая/правая)
    int magnetoreceptor_count = 2; // MAGNETORECEPTOR: магнетит-содержащих клеток (левая/правая)
    // Bio-enrichment counts
    int raphe_count         = 4;   // RAPHE: серотонинергических нейронов (медиальные, маленькое ядро)
    int da_count            = 4;   // DA_NEURON: допаминергических (2 на сторону, posterior tuberculum)
    int lc_count            = 4;   // LC_NEURON: норадренергических (2 на сторону, locus coeruleus)
    int trigeminal_count    = 6;   // TRIGEMINAL: головных механосенсоров (3 на сторону, Vth nerve)
    int olf_bulb_count      = 8;   // OLF_BULB: митральных/туфтедных клеток (4 на сторону)
    int proprioceptor_count = 16;  // PROPRIOCEPTOR: мышечных stretch-рецепторов (по 1 на миотом)
    int resp_cpg_count      = 6;   // RESP_CPG: дыхательных pacemaker-нейронов

    // Параметры сегментов (из измерений Xenopus st37/38)
    float axon_segment_length = 40.0f;   // длина одного сегмента аксона (мкм) — компромисс детальность/производительность
    float dendrite_seg_length = 30.0f;   // длина сегмента дендрита (мкм)
    float soma_radius_rb      = 8.0f;    // RB: диаметр 12-20μm → радиус 6-10
    float soma_radius_din     = 5.0f;    // dIN: диаметр 8-15μm → радиус 4-7
    float soma_radius_cin     = 4.5f;    // cIN: диаметр 8-12μm → радиус 4-6
    float soma_radius_mn      = 6.0f;    // mn: диаметр 10-18μm → радиус 5-9
    float soma_radius_pineal  = 3.0f;    // pineal: мелкие фоторецепторы
    float soma_radius_hypo    = 5.0f;    // hypothalamic: средние
    float soma_radius_ain     = 4.5f;    // aIN: ~cIN-размер (8-12μm диаметр)
    float soma_radius_dlc     = 5.0f;    // dlc/MHR: средние
    float soma_radius_tectum  = 5.5f;    // TECTUM: средне-крупные
    float soma_radius_tectum_gaba = 4.5f;// TECTUM_GABA: тормозной интернейрон (мельче проекционного)
    float soma_radius_mhr_gaba   = 4.5f;// MHR_GABA: тормозной ретикулоспинальный (~aIN-размер)
    float soma_radius_ll      = 4.0f;    // LL: мелкие биполярные
    float soma_radius_orn     = 3.5f;    // ORN: мелкие биполярные обонятельные
    float soma_radius_ser     = 5.0f;    // SER: орексиновые гипоталамические
    float soma_radius_avoid   = 6.0f;    // AVOID: крупный командный нейрон (Mauthner-подобный)
    float soma_radius_auditory = 3.5f;   // AUDITORY_SENSOR: мелкий механорецептор
    float soma_radius_otolith      = 4.0f;   // OTOLITH: средние волосковые клетки (~8μm диаметр)
    float soma_radius_semicircular = 3.5f;   // SEMICIRCULAR: мелкие волосковые клетки кристы (~7μm диаметр)
    float soma_radius_electroreceptor = 4.0f;  // ELECTRORECEPTOR: средняя ампула (~8μm диаметр)
    float soma_radius_magnetoreceptor = 3.5f;  // MAGNETORECEPTOR: мелкая магнетит-клетка (~7μm диаметр)
    // Bio-enrichment radii
    float soma_radius_raphe      = 5.0f;  // RAPHE: средние серотонинергические (~10μm)
    float soma_radius_da         = 4.5f;  // DA_NEURON: дофаминергические (~9μm)
    float soma_radius_lc         = 5.5f;  // LC_NEURON: норадренергические (~11μm)
    float soma_radius_trigeminal = 7.0f;  // TRIGEMINAL: крупные ганглиозные (~14μm)
    float soma_radius_olf_bulb   = 5.0f;  // OLF_BULB: митральные клетки (~10μm)
    float soma_radius_proprio    = 4.0f;  // PROPRIOCEPTOR: средние (~8μm)
    float soma_radius_resp_cpg   = 4.5f;  // RESP_CPG: средние pacemaker (~9μm)
    float dendrite_radius     = 1.0f;    // радиус дендрита (мкм)
    float axon_radius         = 0.6f;    // радиус аксона (мкм) — 0.5-2μm в реальности

    // Хелпер: радиус сомы по типу нейрона
    float soma_radius_for(TadpoleNeuronType t) const {
        switch (t) {
        case TadpoleNeuronType::RB:           return soma_radius_rb;
        case TadpoleNeuronType::dIN:          return soma_radius_din;
        case TadpoleNeuronType::cIN:          return soma_radius_cin;
        case TadpoleNeuronType::mn:           return soma_radius_mn;
        case TadpoleNeuronType::PINEAL:       return soma_radius_pineal;
        case TadpoleNeuronType::HYPOTHALAMIC: return soma_radius_hypo;
        case TadpoleNeuronType::aIN:          return soma_radius_ain;
        case TadpoleNeuronType::dlc_MHR:      return soma_radius_dlc;
        case TadpoleNeuronType::TECTUM:       return soma_radius_tectum;
        case TadpoleNeuronType::LL:           return soma_radius_ll;
        case TadpoleNeuronType::ORN:          return soma_radius_orn;
        case TadpoleNeuronType::GLIA_RADIAL:  return 4.0f;
        case TadpoleNeuronType::DS_IN:        return 4.0f;  // маленькое сома (тормозной интернейрон)
        case TadpoleNeuronType::SER:          return soma_radius_ser;
        case TadpoleNeuronType::AVOID:        return soma_radius_avoid;
        case TadpoleNeuronType::AUDITORY_SENSOR: return soma_radius_auditory;
        case TadpoleNeuronType::OTOLITH:         return soma_radius_otolith;
        case TadpoleNeuronType::SEMICIRCULAR:    return soma_radius_semicircular;
        case TadpoleNeuronType::ELECTRORECEPTOR: return soma_radius_electroreceptor;
        case TadpoleNeuronType::MAGNETORECEPTOR: return soma_radius_magnetoreceptor;
        case TadpoleNeuronType::RAPHE:       return soma_radius_raphe;
        case TadpoleNeuronType::DA_NEURON:   return soma_radius_da;
        case TadpoleNeuronType::LC_NEURON:   return soma_radius_lc;
        case TadpoleNeuronType::TRIGEMINAL:  return soma_radius_trigeminal;
        case TadpoleNeuronType::OLF_BULB:    return soma_radius_olf_bulb;
        case TadpoleNeuronType::PROPRIOCEPTOR: return soma_radius_proprio;
        case TadpoleNeuronType::RESP_CPG:    return soma_radius_resp_cpg;
        case TadpoleNeuronType::TECTUM_GABA: return soma_radius_tectum_gaba;
        case TadpoleNeuronType::MHR_GABA:    return soma_radius_mhr_gaba;
        default: return 5.0f;
        }
    }

    // Синаптогенез
    float synapse_radius      = 100.0f;  // расстояние обнаружения (мкм) — с учётом больших аксонов
    float synapse_lambda      = 25.0f;   // пространственная константа (мкм)

    // CPG-специфичные параметры (стадийно-зависимые, биологическая основа: Roberts 2014)
    int   cpg_glycine_axons_per_contact = 2;    // число аксонных сегментов cIN→dIN (биол: 1-3)
    float cpg_glycine_weight            = 2.5f; // вес глицинового синапса cIN→dIN
    float cpg_glycine_tau_clearance     = 25.0f;// клиренс глицина (ms)
    float cpg_din_to_cin_weight         = 2.0f; // вес dIN→cIN (AMPA)
    float cpg_gap_junction_weight       = 0.10f;// вес gap junctions dIN↔dIN
    bool  cpg_cross_segmental_inhib     = false;// межсегментное торможение (появляется с HATCHING)
    float cpg_kcc2_din_min              = 0.5f; // KCC2 на dIN: минимум (растёт с развитием)
    float cpg_kcc2_din_max              = 0.7f; // KCC2 на dIN: максимум
    float cpg_nap_din                   = 0.02f;// NaP на dIN: пейсмекерная плотность (0.15=early)
    float cpg_hcn_din                   = 0.2f; // HCN на dIN: пейсмекерная плотность (0.5=early)

    // STDP и консолидация
    bool enable_stdp          = true;
    bool enable_consolidation = true;

    // Сенсоры и среда
    bool enable_hunger_sensor = true;
    bool enable_light_sensor  = true;
    int  hypothalamic_count   = 4;       // гипоталамических нейронов
    int  pineal_count         = 2;       // пинеальных фоторецепторов

    // Cl⁻ онтогенетический переключатель (NKCC1→KCC2)
    float nkcc1_density       = 0.0f;    // 0 = не добавлен (EARLY/LATE_TAILBUD), >0 = активен
    float initial_cl_i_mm     = 5.0f;    // начальный [Cl⁻]i в mM (5=зрелый, 25=незрелый)
};

// ── Bio-enrichment: per-stage overrides ────────────────────────────────────
inline void apply_stage_bio_enrichment(TadpoleGenerationParams& p, TadpoleStage stage);

// ── Конфигурация по умолчанию ──────────────────────────────────────────────
inline TadpoleGenerationParams default_tadpole_params(TadpoleStage stage) {
    TadpoleGenerationParams p;
    p.stage = stage;
    p.segment_spacing = 150.0f;

    // Масштабирование числа нейронов по стадии (основано на Roberts et al. 2014):
    switch (stage) {
    case TadpoleStage::EARLY_TAILBUD:
        p.rb_per_hemisegment  = 4;  p.din_per_hemisegment = 3;
        p.cin_per_hemisegment = 3;  p.mn_per_hemisegment  = 0;   // MN ст.27 (не на EARLY)
        p.ain_per_hemisegment = 0;  p.dlc_count = 0;              // aIN/dlc ст.27-31
        // БИО: реальный Xenopus — RB ст.22, dIN/cIN ст.24, MN ст.27, aIN/dlC ст.27-31.
        // МН нет → нет моторного выхода; aIN/dlC нет → чисто спинальный CPG без стволового драйва.
        // --- Cl⁻ ОНТОГЕНЕТИЧЕСКИЙ ПЕРЕКЛЮЧАТЕЛЬ (EARLY_TAILBUD) ---
        // Био: NKCC1↑ KCC2↓ → [Cl⁻]i~25mM → E_Cl~-45mV → glycine/GABA ДЕПОЛЯРИЗУЮЩИЕ
        // Ритм: пейсмекерный dIN (NaP+HCN+T-Ca), НЕ реципрокное торможение
        p.nkcc1_density = 0.5f; p.initial_cl_i_mm = 25.0f;
        p.cpg_kcc2_din_min = 0.1f; p.cpg_kcc2_din_max = 0.2f;
        // cIN→dIN crossed glycine = 0 (торможение невозможно при высоком [Cl⁻]i)
        p.cpg_glycine_axons_per_contact = 0;
        p.cpg_glycine_weight = 0.0f;
        p.cpg_glycine_tau_clearance = 12.0f;
        p.cpg_din_to_cin_weight = 1.2f;
        p.cpg_gap_junction_weight = 0.06f;
        p.cpg_glial_factor = 0.4f;
        // Пейсмекерные параметры dIN (усилены для intrinsic bursting)
        p.cpg_nap_din = 0.15f;   // 7.5× от нормы (0.02) — персистентная деполяризация
        p.cpg_hcn_din = 0.5f;    // 2.5× от нормы (0.2) — медленные подпороговые осцилляции
        break;
    case TadpoleStage::LATE_TAILBUD:
        p.rb_per_hemisegment  = 8;  p.din_per_hemisegment = 8;
        p.cin_per_hemisegment = 15; p.mn_per_hemisegment  = 14;
        p.ain_per_hemisegment = 8;
        // --- Cl⁻ ПЕРЕХОДНЫЙ ПЕРИОД (LATE_TAILBUD, ст.27-31) ---
        // Био: NKCC1↓ KCC2↑ → [Cl⁻]i~15mM → E_Cl~-50mV → glycine слабо-ингибирующий
        // Ритм: СМЕШАННЫЙ — частично пейсмекерный (NaP+HCN), частично реципрокное торможение
        p.nkcc1_density = 0.3f; p.initial_cl_i_mm = 15.0f;
        p.cpg_kcc2_din_min = 0.4f; p.cpg_kcc2_din_max = 0.6f;
        // cIN→dIN glycine: слабый вес (0.8) — переход от возбуждения к торможению
        p.cpg_glycine_axons_per_contact = 2;
        p.cpg_glycine_weight = 0.8f;
        p.cpg_glycine_tau_clearance = 14.0f;
        p.cpg_din_to_cin_weight = 1.8f;
        p.cpg_gap_junction_weight = 0.05f;
        p.cpg_glial_factor = 0.45f;
        // Пейсмекер: умеренный (переход от intrinsic bursting к PIR-зависимому)
        p.cpg_nap_din = 0.08f;   // 4× от нормы (0.02) — частичная деполяризация
        p.cpg_hcn_din = 0.3f;    // 1.5× от нормы (0.2) — умеренные осцилляции
        break;
    case TadpoleStage::HATCHING:
        p.rb_per_hemisegment  = 10; p.din_per_hemisegment = 11; // ~85% био
        p.cin_per_hemisegment = 20; p.mn_per_hemisegment  = 20; // ~80% био
        p.ain_per_hemisegment = 9;
        p.tectum_count        = 4;  // зрительный центр появляется
        p.tectum_gaba_count   = 4;  // ГАБКергический тектальный интернейрон (свет→торможение AVOID)
        p.ll_per_side         = 1;  // lateral line: по 1 нейромасту на сторону на сегмент
        // CPG: зрелые параметры для стабильного плавания
        p.cpg_glycine_axons_per_contact = 3;
        p.cpg_glycine_weight = 2.4f;
        p.cpg_glycine_tau_clearance = 15.0f;
        p.cpg_din_to_cin_weight = 2.2f;
        p.cpg_gap_junction_weight = 0.05f;
        p.cpg_cross_segmental_inhib = true;
        p.cpg_kcc2_din_min = 0.4f; p.cpg_kcc2_din_max = 0.6f; // CPG fix: снижен (0.9-1.1→0.4-0.6) — Cl⁻ dynamics
        p.cpg_glial_factor = 0.5f;
        p.nkcc1_density = 0.3f; p.initial_cl_i_mm = 8.0f;
        break;
    case TadpoleStage::FREE_SWIMMING:
        p.rb_per_hemisegment  = 10; p.din_per_hemisegment = 13; // полные био: 10-11 RB, 13-14 dIN
        p.cin_per_hemisegment = 26; p.mn_per_hemisegment  = 24; // полные био: ~27 cIN, 24-25 mn
        p.ain_per_hemisegment = 10;
        p.tectum_count        = 4;
        p.tectum_gaba_count   = 4;
        p.ll_per_side         = 1;
        // CPG: полное биологическое торможение, mature swimming
        p.cpg_glycine_axons_per_contact = 3;
        p.cpg_glycine_weight = 2.8f;
        p.cpg_glycine_tau_clearance = 15.0f;
        p.cpg_din_to_cin_weight = 2.5f;
        p.cpg_gap_junction_weight = 0.04f;
        p.cpg_cross_segmental_inhib = true;
        p.cpg_kcc2_din_min = 0.5f; p.cpg_kcc2_din_max = 0.7f; // CPG fix: снижен (1.0-1.2→0.5-0.7) — Cl⁻ dynamics
        p.cpg_glial_factor = 0.5f;
        p.nkcc1_density = 0.0f; p.initial_cl_i_mm = 5.0f;
        break;
    }
    p.glia_per_hemisegment = 3;  // усиленный K⁺-буферинг
    p.otolith_count      = 2;    // вестибулярный: отолиты — ON (P2: гравитация)
    p.semicircular_count = 2;    // вестибулярный: полукружные каналы — ON (P2: ускорение)
    p.electroreceptor_count = 0; // электрорецепция: ампулы Лоренцини — off по умолчанию
    p.magnetoreceptor_count = 0; // магниторецепция: Fe₃O₄-клетки — off по умолчанию
    // Bio-enrichment defaults (overridden per-stage below)
    p.raphe_count       = 0;  // off until LATE_TAILBUD
    p.da_count          = 0;  // off until HATCHING
    p.lc_count          = 0;  // off until HATCHING
    p.trigeminal_count  = 6;  // ON from EARLY — head touch is fundamental
    p.olf_bulb_count    = 0;  // off until LATE_TAILBUD
    p.proprioceptor_count = 0; // off until LATE_TAILBUD (MNs appear)
    p.resp_cpg_count    = 0;  // off until HATCHING
    apply_stage_bio_enrichment(p, stage);
    return p;
}

// Per-stage overrides for bio-enrichment counts
inline void apply_stage_bio_enrichment(TadpoleGenerationParams& p, TadpoleStage stage) {
    switch (stage) {
    case TadpoleStage::EARLY_TAILBUD:
        p.trigeminal_count = 6;  // head touch reflex present
        break;
    case TadpoleStage::LATE_TAILBUD:
        p.trigeminal_count = 6;
        p.raphe_count      = 4;  // serotonin system online
        p.olf_bulb_count   = 8;  // olfactory bulb appears with ORN
        p.proprioceptor_count = 2 * segments_for_stage(stage) * 2; // per segment, both sides
        break;
    case TadpoleStage::HATCHING:
        p.trigeminal_count = 6;
        p.raphe_count      = 4;
        p.olf_bulb_count   = 8;
        p.proprioceptor_count = 2 * segments_for_stage(stage) * 2;
        p.da_count         = 4;  // dopamine system online
        p.lc_count         = 4;  // noradrenaline system online
        p.resp_cpg_count   = 6;  // respiratory CPG online
        break;
    case TadpoleStage::FREE_SWIMMING:
        p.trigeminal_count = 6;
        p.raphe_count      = 4;
        p.olf_bulb_count   = 8;
        p.proprioceptor_count = 2 * segments_for_stage(stage) * 2;
        p.da_count         = 4;
        p.lc_count         = 4;
        p.resp_cpg_count   = 6;
        break;
    }
}
