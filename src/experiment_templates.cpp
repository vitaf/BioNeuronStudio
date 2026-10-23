// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// experiment_templates.cpp — построители нейронных сетей для лабораторных экспериментов

#include "experiment_templates.h"
#include <cstdio>

// ═══════════════════════════════════════════════════════════════════════════════
// Хелперы — биологически полный набор модификаторов
//   K2P_LEAK: K⁺ утечка (покой -65mV)
//   NaK_HH:   Na⁺/K⁺ потенциал-зависимые (спайк)
//   Cl_leak:  пассивная Cl⁻ проводимость
//   KCC2:     K⁺-Cl⁻ котранспортёр (Cl⁻ экструзия — критичен для GABA-A/глицина)
//   PUMP_NAK: Na⁺/K⁺-АТФаза (градиенты)
//   CA_LEAK:  пассивная Ca²⁺ утечка (гомеостаз)
//   CA_BUFFER: быстрый Ca²⁺ буфер (парвальбумин-подобный)
//   THERMAL_NOISE: стохастический шум (Джонсон-Найквист, σ≈0.05mV RMS)
// ═══════════════════════════════════════════════════════════════════════════════
static SegmentSnapshot* make_receptor(NetworkModel& m, float x, float y, float z,
                                       float radius = 4.0f, float len = 8.0f) {
    auto* s = m.create_segment({x, y, z}, SegmentType::SOMA, {0, 0, 1});
    s->length = len;
    s->radius = radius;
    s->V_m = -65.0f;
    s->add_modifier(ModifierType::MOD_K2P_LEAK, 1.0f);
    s->add_modifier(ModifierType::MOD_AXON_NAV12, 12.48f);
    s->add_modifier(ModifierType::MOD_IONOTROPIC_CL, 0.1f);
    s->add_modifier(ModifierType::MOD_KCC2, 0.6f);          // Cl⁻ экструзия (GABA-A/глицин)
    s->add_modifier(ModifierType::MOD_PUMP_NAK, 0.4f);
    s->add_modifier(ModifierType::MOD_CA_LEAK, 0.3f);
    s->add_modifier(ModifierType::MOD_CA_BUFFER, 0.4f);
    s->add_modifier(ModifierType::MOD_THERMAL_NOISE, 0.05f);
    return s;
}

static SegmentSnapshot* make_interneuron(NetworkModel& m, float x, float y, float z) {
    auto* s = m.create_segment({x, y, z}, SegmentType::SOMA, {0, 0, 1});
    s->length = 6.0f;
    s->radius = 3.0f;
    s->V_m = -65.0f;
    s->add_modifier(ModifierType::MOD_K2P_LEAK, 1.0f);
    s->add_modifier(ModifierType::MOD_AXON_NAV12, 9.36f);
    s->add_modifier(ModifierType::MOD_IONOTROPIC_CL, 0.1f);
    s->add_modifier(ModifierType::MOD_KCC2, 0.6f);
    s->add_modifier(ModifierType::MOD_PUMP_NAK, 0.3f);
    s->add_modifier(ModifierType::MOD_CA_LEAK, 0.3f);
    s->add_modifier(ModifierType::MOD_CA_BUFFER, 0.4f);
    s->add_modifier(ModifierType::MOD_THERMAL_NOISE, 0.05f);
    return s;
}

static SegmentSnapshot* make_axon(NetworkModel& m, const SegmentSnapshot& soma,
                                   float dx, float dy, float dz, float len,
                                   float radius = 1.0f) {
    auto* a = m.create_segment(
        {soma.position.x + dx, soma.position.y + dy, soma.position.z + dz},
        SegmentType::AXON, {dx, dy, dz});
    a->length = len;
    a->radius = radius;
    a->V_m = -65.0f;
    m.connections.push_back({0, soma.id, a->id});
    return a;
}

static SynapseSnapshot* make_ampa_synapse(NetworkModel& m, uint32_t pre_id, uint32_t post_id,
                                           float weight = 0.5f, float delay = 1.0f) {
    auto* syn = m.create_synapse(pre_id, post_id, SynapseType::CHEMICAL);
    syn->weight = weight;
    syn->delay = delay;
    syn->pre_area = 0.15f;
    syn->post_area = 0.15f;
    syn->cleft_nt[0] = 1.0f;  // глутамат
    syn->post_receptors[0].type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_AMPA);
    syn->post_receptors[0].density = 0.6f;
    syn->post_receptor_count = 1;
    return syn;
}

static SynapseSnapshot* make_gaba_synapse(NetworkModel& m, uint32_t pre_id, uint32_t post_id,
                                           float weight = 0.7f, float delay = 2.0f) {
    auto* syn = m.create_synapse(pre_id, post_id, SynapseType::CHEMICAL);
    syn->weight = weight;
    syn->delay = delay;
    syn->pre_area = 0.15f;
    syn->post_area = 0.15f;
    syn->cleft_nt[2] = 1.0f;  // ГАМК
    syn->post_receptors[0].type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_GABAA);
    syn->post_receptors[0].density = 0.7f;
    syn->post_receptor_count = 1;
    return syn;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Эксперимент 1: Motion Detection через асимметричное латеральное торможение
//
// 10 рецепторов R0..R9 вдоль оси X (шаг 35 µm).
// Каждый R_{i+1} ингибирует R_i через GABA-A (правый→левый).
// При правостороннем движении (R0→R9): ингибирование запаздывает → output спайки.
// При левостороннем (R9→R0): ведущий рецептор ингибирует следующего → блокада.
// ═══════════════════════════════════════════════════════════════════════════════
uint32_t build_motion_detection_network(NetworkModel& model,
                                         ExperimentDetection* detection) {
    const int N = 10;
    const float spacing = 35.0f;
    const float start_x = -(N - 1) * spacing * 0.5f;

    uint32_t r_ids[N];
    uint32_t r_axon_ids[N];
    uint32_t r_lateral_ids[N];

    for (int i = 0; i < N; i++) {
        float x = start_x + i * spacing;
        auto* soma = make_receptor(model, x, 0, 0, 4.0f, 8.0f);
        r_ids[i] = soma->id;

        auto* ax = make_axon(model, *soma, 0, -5, 0, 35.0f, 1.0f);
        r_axon_ids[i] = ax->id;

        soma->add_modifier(ModifierType::MOD_NT_RECEPTOR_GABAA, 0.4f);

        if (i > 0) {
            auto* lat = make_axon(model, *soma, -5, -1, 0, spacing, 0.5f);
            r_lateral_ids[i] = lat->id;
        }
    }

    auto* out = make_receptor(model, 0, -50, 0, 5.0f, 10.0f);
    uint32_t out_id = out->id;

    for (int i = 0; i < N; i++)
        make_ampa_synapse(model, r_axon_ids[i], out_id, 0.5f, 1.0f);

    for (int i = 0; i < N - 1; i++)
        make_gaba_synapse(model, r_lateral_ids[i + 1], r_ids[i], 0.75f, 2.0f);

    // ── Детекция ──────────────────────────────────────────────────────────
    if (detection) {
        detection->description = "Детектор движения: output-нейрон спайкит только при правосторонней стимуляции";
        detection->output_segment_id = out_id;
        detection->probe_label = "Output MotionDetector";
        detection->metric_name = "spike_count";
        detection->condition = "rightward_sequential_stimulation_R0_to_R9";
        detection->expected_min = 1.0f;   // хотя бы 1 спайк при правосторонней
        detection->expected_max = 100.0f;
    }

    printf("[MotionDetector] %d рецепторов + 1 output, %d AMPA + %d GABA-A синапсов\n",
           N, N, N - 1);
    return out_id;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Эксперимент 2: Direction-Selective Circuit (Barlow-Levick delay-line)
//
// Для каждой пары (R_{i-1}, R_i):
//   R_{i-1} → delay-интернейрон D_u → C_u (медленный путь, задержка синапса 10ms)
//   R_i → C_u напрямую (быстрый путь, задержка 1ms)
// C_u — coincidence-детектор (пониженная плотность Na-каналов).
// При правостороннем движении с интервалом ~9ms: сигналы совпадают → C_u спайк.
// ═══════════════════════════════════════════════════════════════════════════════
uint32_t build_direction_selective_network(NetworkModel& model,
                                            ExperimentDetection* detection) {
    const int N = 10;
    const float spacing = 30.0f;
    const float start_x = -(N - 1) * spacing * 0.5f;

    uint32_t r_ids[N];
    uint32_t r_fast_axon[N];
    uint32_t r_slow_axon[N];
    uint32_t d_ids[N / 2];
    uint32_t c_ids[N / 2];

    for (int i = 0; i < N; i++) {
        float x = start_x + i * spacing;
        auto* soma = make_receptor(model, x, 0, 0, 4.0f, 8.0f);
        r_ids[i] = soma->id;

        auto* fast = make_axon(model, *soma, 0, -5, 0, 25.0f, 1.0f);
        r_fast_axon[i] = fast->id;

        auto* slow = make_axon(model, *soma, 8, -3, 0, 20.0f, 0.5f);
        r_slow_axon[i] = slow->id;
    }

    for (int u = 0; u < N / 2; u++) {
        int i_left = u * 2;
        int i_right = u * 2 + 1;
        float cx = (start_x + i_left * spacing + start_x + i_right * spacing) * 0.5f;

        auto* d_soma = make_interneuron(model, cx + 8, -15, 0);
        d_ids[u] = d_soma->id;
        auto* d_axon = make_axon(model, *d_soma, 0, -5, 0, 20.0f, 0.8f);

        make_ampa_synapse(model, r_slow_axon[i_left], d_ids[u], 0.6f, 1.0f);

        auto* c_soma = make_receptor(model, cx, -35, 0, 4.0f, 8.0f);
        c_soma->V_m = -65.0f;
        for (int m = 0; m < c_soma->modifier_count; m++) {
            if (c_soma->modifiers[m].mod_type() == ModifierType::MOD_AXON_NAV12) {
                c_soma->modifiers[m].density = 0.4f;
                break;
            }
        }
        c_ids[u] = c_soma->id;

        make_ampa_synapse(model, d_axon->id, c_ids[u], 0.6f, 10.0f);
        make_ampa_synapse(model, r_fast_axon[i_right], c_ids[u], 0.5f, 1.0f);
    }

    auto* out = make_receptor(model, 0, -65, 0, 5.0f, 10.0f);
    uint32_t out_id = out->id;

    for (int u = 0; u < N / 2; u++) {
        auto* c_seg = model.find_segment(c_ids[u]);
        auto* c_axon = make_axon(model, *c_seg, 0, -5, 0, 25.0f, 1.0f);
        make_ampa_synapse(model, c_axon->id, out_id, 0.5f, 1.0f);
    }

    // ── Детекция ──────────────────────────────────────────────────────────
    if (detection) {
        detection->description = "Селектор направления: Barlow-Levick delay-line. "
                                 "Output спайкит только при правостороннем движении (~9ms интервал)";
        detection->output_segment_id = out_id;
        detection->probe_label = "Output DirSelective";
        detection->metric_name = "spike_count_rightward_vs_leftward";
        detection->condition = "rightward_R0_R9_9ms_interval";
        detection->expected_min = 1.0f;
        detection->expected_max = 100.0f;
    }

    printf("[DirectionSelective] %d рецепторов + %d D + %d C + 1 output\n",
           N, N / 2, N / 2);
    return out_id;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Хелпер: STDP-пара (pre + post) с полным молекулярным каскадом
// Обновлён 2026-06-17: +K2P_LEAK, +PP1/DARPP32, +Ca²⁺ гомеостаз, +детекция
// ═══════════════════════════════════════════════════════════════════════════════
static void build_stdp_pair(NetworkModel& model,
                             uint32_t& pre_soma_id, uint32_t& post_soma_id,
                             uint32_t& synapse_id,
                             ExperimentDetection* detection,
                             const char* exp_name)
{
    auto* pre_soma = make_receptor(model, -40, 0, 0, 5.0f, 10.0f);
    pre_soma_id = pre_soma->id;
    auto* pre_term = make_axon(model, *pre_soma, 30, -5, 0, 15.0f, 1.5f);
    uint32_t pre_term_id = pre_term->id;
    if (auto* pre_seg = model.find_segment(pre_term_id))
        pre_seg->add_modifier(ModifierType::MOD_SYNAPTIC_RELEASE, 0.5f);

    auto* post_soma = make_receptor(model, 40, 0, 0, 5.0f, 10.0f);
    post_soma_id = post_soma->id;
    // Молекулярный каскад STDP
    post_soma->add_modifier(ModifierType::MOD_CA_L_TYPE, 0.5f);     // Cav1.x — Ca²⁺ вход
    post_soma->add_modifier(ModifierType::MOD_CAMKII, 1.0f);        // CaMKII — LTP-киназа
    post_soma->add_modifier(ModifierType::MOD_CALCINEURIN, 1.0f);   // PP2B — LTD-фосфатаза
    post_soma->add_modifier(ModifierType::MOD_KV42, 0.3f);          // Kv4.2 — A-type K⁺ (фосфорилируется CaMKII)
    post_soma->add_modifier(ModifierType::MOD_ECB_SYNTHESIS, 0.3f); // eCB — 2-AG синтез
    post_soma->add_modifier(ModifierType::MOD_PP1_INHIBITOR_DARPP32, 0.8f);  // PP1/DARPP-32 — PKA→p-DARPP32→inhibit PP1→facilitated LTP
    // Ca²⁺ гомеостаз: выведение Ca²⁺ критично для STDP ресета после индукции
    // CA_LEAK, CA_BUFFER, KCC2 уже добавлены в make_receptor
    post_soma->add_modifier(ModifierType::MOD_PMCA, 0.5f);          // PMCA — Ca²⁺-АТФаза (ATP-завис. выброс 1Ca²⁺)
    post_soma->add_modifier(ModifierType::MOD_NCX, 0.3f);           // NCX — Na⁺/Ca²⁺ обменник (3Na⁺ in : 1Ca²⁺ out)

    auto* syn = model.create_synapse(pre_term_id, post_soma_id, SynapseType::CHEMICAL);
    synapse_id = syn->id;
    syn->weight = 1.0f;
    syn->delay = 1.0f;
    syn->pre_area = 0.15f;
    syn->post_area = 0.15f;
    syn->cleft_nt[0] = 1.0f;  // глутамат
    syn->post_receptors[0].type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_AMPA);
    syn->post_receptors[0].density = 0.6f;
    syn->post_receptors[1].type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_NMDA);
    syn->post_receptors[1].density = 0.5f;
    syn->post_receptor_count = 2;

    // ── Детекция ──────────────────────────────────────────────────────────
    if (detection) {
        detection->output_segment_id = post_soma_id;
        detection->probe_label = exp_name;
        detection->metric_name = "synapse_weight_delta";
        detection->description = "STDP: Δsyn.weight после pre-before-post (LTP) или post-before-pre (LTD)";
        detection->expected_min = -2.0f;  // LTD: уменьшение веса
        detection->expected_max = 2.0f;   // LTP: увеличение веса
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Эксперимент 3: STDP Hebbian LTP (pre-before-post)
// ═══════════════════════════════════════════════════════════════════════════════
void build_stdp_ltp_network(NetworkModel& model,
    uint32_t& pre_soma_id, uint32_t& post_soma_id, uint32_t& synapse_id,
    ExperimentDetection* detection)
{
    build_stdp_pair(model, pre_soma_id, post_soma_id, synapse_id,
                    detection, "STDP LTP (Hebb)");
    if (detection) {
        detection->condition = "pre_before_post_10ms";
        detection->expected_min = 0.05f;   // LTP: Δw > 0
        detection->expected_max = 2.0f;
    }
    printf("[STDP-LTP] Pre=%u Post=%u Syn=%u (CaMKII+PP1+DARPP32+L-type+Kv4.2+eCB+Ca²⁺ homeo)\n",
           pre_soma_id, post_soma_id, synapse_id);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Эксперимент 4: STDP LTD (post-before-pre, anti-Hebb)
// ═══════════════════════════════════════════════════════════════════════════════
void build_stdp_ltd_network(NetworkModel& model,
    uint32_t& pre_soma_id, uint32_t& post_soma_id, uint32_t& synapse_id,
    ExperimentDetection* detection)
{
    build_stdp_pair(model, pre_soma_id, post_soma_id, synapse_id,
                    detection, "STDP LTD (anti-Hebb)");
    if (detection) {
        detection->condition = "post_before_pre_10ms";
        detection->expected_min = -2.0f;   // LTD: Δw < 0
        detection->expected_max = -0.05f;
    }
    if (auto* post_seg = model.find_segment(post_soma_id)) {
        for (int m = 0; m < post_seg->modifier_count; m++) {
            if (post_seg->modifiers[m].mod_type() == ModifierType::MOD_CALCINEURIN) {
                post_seg->modifiers[m].density = 1.5f;
                break;
            }
        }
    }
    printf("[STDP-LTD] Pre=%u Post=%u Syn=%u (усиленный Calcineurin + PP1/DARPP32)\n",
           pre_soma_id, post_soma_id, synapse_id);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Проверка наличия всех необходимых модификаторов в модели эксперимента
// ═══════════════════════════════════════════════════════════════════════════════
bool verify_template_modifiers(const NetworkModel& model, int exp_type,
                               char* report, size_t report_size) {
    // Собираем все типы модификаторов со всех сегментов
    bool has[130] = {};
    for (auto& seg : model.segments)
        for (int m = 0; m < seg.modifier_count; m++) {
            int mt = (int)seg.modifiers[m].type;
            if (mt >= 0 && mt < 130)
                has[mt] = true;
        }

    struct Required { ModifierType type; const char* name; };
    Required req_all[] = {
        {ModifierType::MOD_K2P_LEAK, "K2P_LEAK"},
        {ModifierType::MOD_AXON_NAV12, "NaK_HH"},
        {ModifierType::MOD_IONOTROPIC_CL, "Cl_leak"},
        {ModifierType::MOD_KCC2, "KCC2"},
        {ModifierType::MOD_PUMP_NAK, "Na/K-ATPase"},
        {ModifierType::MOD_CA_LEAK, "Ca_leak"},
        {ModifierType::MOD_CA_BUFFER, "Ca_buffer"},
        {ModifierType::MOD_THERMAL_NOISE, "ThermalNoise"},
    };
    Required req_stdp[] = {
        {ModifierType::MOD_CA_L_TYPE, "Cav1.x L-type"},
        {ModifierType::MOD_CAMKII, "CaMKII"},
        {ModifierType::MOD_CALCINEURIN, "Calcineurin"},
        {ModifierType::MOD_KV42, "Kv4.2"},
        {ModifierType::MOD_ECB_SYNTHESIS, "eCB synthesis"},
        {ModifierType::MOD_PP1_INHIBITOR_DARPP32, "PP1/DARPP-32"},
        {ModifierType::MOD_PMCA, "PMCA"},
        {ModifierType::MOD_NCX, "NCX"},
    };

    char* p = report; size_t rem = report_size; int missing = 0;
    auto check = [&](const Required& r) {
        if (!has[(int)r.type]) {
            int n = snprintf(p, rem, "%s%s", missing ? ", " : "", r.name);
            if (n > 0 && (size_t)n < rem) { p += n; rem -= n; }
            missing++;
        }
    };

    for (auto& r : req_all) check(r);
    if (exp_type >= 3)  // STDP
        for (auto& r : req_stdp) check(r);

    if (missing > 0) {
        *p = '\0';
        return false;
    }
    snprintf(report, report_size, "OK — все модификаторы на месте");
    return true;
}
