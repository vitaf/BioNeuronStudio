// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include <cstring>
#include <cstdio>
#include "../src/experiment_templates.h"
#include "../src/data_model.h"

static int P=0,F=0;
#define CHK(c,f,...) do{if(c){P++;printf("  [PASS] " f "\n",##__VA_ARGS__);}else{F++;printf("  [FAIL] " f "\n",##__VA_ARGS__);}}while(0)

// ═══════════════════════════════════════════════════════════════════════════════
// Эксперимент 1: Motion Detection — структура + модификаторы + детекция
// ═══════════════════════════════════════════════════════════════════════════════
static void test_motion_detection() {
    NetworkModel m;
    ExperimentDetection det;
    uint32_t out_id = build_motion_detection_network(m, &det);

    // Структура
    int somas = 0, axons = 0;
    for (auto& seg : m.segments) {
        if (seg.type == SegmentType::SOMA) somas++;
        if (seg.type == SegmentType::AXON) axons++;
    }
    CHK(somas == 11, "Motion: 11 somas (got %d)", somas);
    CHK(axons == 19, "Motion: 19 axons (got %d)", axons);

    int gaba = 0, ampa = 0;
    for (auto& syn : m.synapses) {
        for (int r = 0; r < syn.post_receptor_count; r++) {
            if (syn.post_receptors[r].mod_type() == ModifierType::MOD_NT_RECEPTOR_GABAA) gaba++;
            if (syn.post_receptors[r].mod_type() == ModifierType::MOD_NT_RECEPTOR_AMPA) ampa++;
        }
    }
    CHK(gaba == 9, "Motion: 9 GABA-A synapses (got %d)", gaba);
    CHK(ampa == 10, "Motion: 10 AMPA synapses (got %d)", ampa);

    // Новые модификаторы
    char report[256];
    bool ok = verify_template_modifiers(m, 1, report, sizeof(report));
    CHK(ok, "Motion: all required modifiers present: %s", report);

    // Детекция
    CHK(det.output_segment_id == out_id, "Motion: detection output_id matches");
    CHK(det.probe_label != nullptr, "Motion: detection probe_label set");
    CHK(det.condition != nullptr, "Motion: detection condition set");
    CHK(det.expected_min == 1.0f, "Motion: detection expected_min=1");
}

// ═══════════════════════════════════════════════════════════════════════════════
// Эксперимент 2: Direction-Selective — структура + модификаторы + детекция
// ═══════════════════════════════════════════════════════════════════════════════
static void test_direction_selective() {
    NetworkModel m;
    ExperimentDetection det;
    uint32_t out_id = build_direction_selective_network(m, &det);

    int somas = 0;
    for (auto& seg : m.segments)
        if (seg.type == SegmentType::SOMA) somas++;
    CHK(somas == 21, "DirSel: 21 somas (got %d)", somas);

    int delay10 = 0;
    for (auto& syn : m.synapses)
        if (syn.delay >= 9.9f && syn.delay <= 10.1f) delay10++;
    CHK(delay10 == 5, "DirSel: 5 delay=10ms synapses (got %d)", delay10);

    int low_na = 0;
    for (auto& seg : m.segments) {
        if (seg.type != SegmentType::SOMA) continue;
        for (int mi = 0; mi < seg.modifier_count; mi++)
            if (seg.modifiers[mi].mod_type() == ModifierType::MOD_AXON_NAV12 &&
                seg.modifiers[mi].density < 0.5f)
                { low_na++; break; }
    }
    CHK(low_na == 5, "DirSel: 5 low-Na coincidence detectors (got %d)", low_na);

    // Межнейроны должны иметь K2P_LEAK + PUMP_NAK
    bool inter_ok = false;
    for (auto& seg : m.segments) {
        if (seg.type != SegmentType::SOMA) continue;
        if (seg.position.y > -20 && seg.position.y < -10) {  // D-нейроны ~y=-15
            bool has_leak = false, has_pump = false;
            for (int mi = 0; mi < seg.modifier_count; mi++) {
                if (seg.modifiers[mi].mod_type() == ModifierType::MOD_K2P_LEAK) has_leak = true;
                if (seg.modifiers[mi].mod_type() == ModifierType::MOD_PUMP_NAK) has_pump = true;
            }
            if (has_leak && has_pump) { inter_ok = true; break; }
        }
    }
    CHK(inter_ok, "DirSel: interneurons have K2P_LEAK+PUMP_NAK");

    char report[256];
    bool ok = verify_template_modifiers(m, 2, report, sizeof(report));
    CHK(ok, "DirSel: all required modifiers present: %s", report);

    CHK(det.output_segment_id == out_id, "DirSel: detection output_id matches");
    CHK(det.probe_label != nullptr, "DirSel: detection probe_label set");
}

// ═══════════════════════════════════════════════════════════════════════════════
// Эксперимент 3: STDP LTP — структура + полный каскад + детекция
// ═══════════════════════════════════════════════════════════════════════════════
static void test_stdp_ltp() {
    NetworkModel m;
    uint32_t pre_id, post_id, syn_id;
    ExperimentDetection det;
    build_stdp_ltp_network(m, pre_id, post_id, syn_id, &det);

    auto* post = m.find_segment(post_id);
    CHK(post != nullptr, "STDP-LTP: post neuron found");

    // Базовый каскад + Ca²⁺/K⁺/Cl⁻ гомеостаз (16 модификаторов — лимит сегмента)
    struct Need { ModifierType type; const char* name; float min_density; };
    Need needed[] = {
        {ModifierType::MOD_CAMKII, "CaMKII", 0.9f},
        {ModifierType::MOD_CALCINEURIN, "Calcineurin", 0.9f},
        {ModifierType::MOD_CA_L_TYPE, "Cav1.x", 0.4f},
        {ModifierType::MOD_KV42, "Kv4.2", 0.2f},
        {ModifierType::MOD_ECB_SYNTHESIS, "eCB", 0.2f},
        {ModifierType::MOD_PP1_INHIBITOR_DARPP32, "PP1/DARPP-32", 0.5f},
        {ModifierType::MOD_PMCA, "PMCA", 0.4f},
        {ModifierType::MOD_NCX, "NCX", 0.2f},
    };
    for (int ni = 0; ni < 8; ni++) {
        auto& n = needed[ni];
        bool found = false;
        for (int mi = 0; mi < post->modifier_count; mi++)
            if (post->modifiers[mi].mod_type() == n.type && post->modifiers[mi].density >= n.min_density)
                { found = true; break; }
        CHK(found, "STDP-LTP: %s present (density >= %.1f)", n.name, n.min_density);
    }

    // K2P_LEAK на pre и post
    bool pre_leak = false, post_leak = false;
    for (auto& seg : m.segments) {
        if (seg.type != SegmentType::SOMA) continue;
        for (int mi = 0; mi < seg.modifier_count; mi++) {
            if (seg.modifiers[mi].mod_type() != ModifierType::MOD_K2P_LEAK) continue;
            if (seg.id == pre_id) pre_leak = true;
            if (seg.id == post_id) post_leak = true;
        }
    }
    CHK(pre_leak && post_leak, "STDP-LTP: K2P_LEAK on both pre and post");

    // Синапс
    auto* syn = m.find_synapse(syn_id);
    CHK(syn != nullptr, "STDP-LTP: synapse found");
    bool has_ampa = false, has_nmda = false;
    for (int r = 0; r < syn->post_receptor_count; r++) {
        if (syn->post_receptors[r].mod_type() == ModifierType::MOD_NT_RECEPTOR_AMPA) has_ampa = true;
        if (syn->post_receptors[r].mod_type() == ModifierType::MOD_NT_RECEPTOR_NMDA) has_nmda = true;
    }
    CHK(has_ampa && has_nmda, "STDP-LTP: AMPA+NMDA receptors");

    // SYNAPTIC_RELEASE на pre-терминале
    bool has_release = false;
    for (auto& seg : m.segments)
        for (int mi = 0; mi < seg.modifier_count; mi++)
            if (seg.modifiers[mi].mod_type() == ModifierType::MOD_SYNAPTIC_RELEASE)
                { has_release = true; break; }
    CHK(has_release, "STDP-LTP: SYNAPTIC_RELEASE on pre-terminal");

    char report[256];
    bool ok = verify_template_modifiers(m, 3, report, sizeof(report));
    CHK(ok, "STDP-LTP: all required modifiers present: %s", report);

    // Детекция
    CHK(det.condition != nullptr && strstr(det.condition, "pre_before_post"),
        "STDP-LTP: detection condition = pre_before_post");
    CHK(det.expected_min > 0.0f, "STDP-LTP: expected_min > 0 (LTP => weight increase)");
}

// ═══════════════════════════════════════════════════════════════════════════════
// Эксперимент 4: STDP LTD — усиленный Calcineurin + детекция
// ═══════════════════════════════════════════════════════════════════════════════
static void test_stdp_ltd() {
    NetworkModel m;
    uint32_t pre_id, post_id, syn_id;
    ExperimentDetection det;
    build_stdp_ltd_network(m, pre_id, post_id, syn_id, &det);

    auto* post = m.find_segment(post_id);
    CHK(post != nullptr, "STDP-LTD: post neuron found");

    float cn_density = 0.0f;
    for (int mi = 0; mi < post->modifier_count; mi++)
        if (post->modifiers[mi].mod_type() == ModifierType::MOD_CALCINEURIN)
            cn_density = post->modifiers[mi].density;
    CHK(cn_density >= 1.4f && cn_density <= 1.6f,
        "STDP-LTD: Calcineurin density=%.2f (expected 1.5)", cn_density);

    // PP1 должен быть (LTD-специфичен)
    bool has_pp1 = false;
    for (int mi = 0; mi < post->modifier_count; mi++)
        if (post->modifiers[mi].mod_type() == ModifierType::MOD_PP1_INHIBITOR_DARPP32) has_pp1 = true;
    CHK(has_pp1, "STDP-LTD: PP1 present");

    char report[256];
    bool ok = verify_template_modifiers(m, 4, report, sizeof(report));
    CHK(ok, "STDP-LTD: all required modifiers present: %s", report);

    // Детекция LTD (ожидается уменьшение веса)
    CHK(det.condition != nullptr && strstr(det.condition, "post_before_pre"),
        "STDP-LTD: detection condition = post_before_pre");
    CHK(det.expected_max < 0.0f, "STDP-LTD: expected_max < 0 (LTD => weight decrease)");
}

// ═══════════════════════════════════════════════════════════════════════════════
// Тест 5: verify_template_modifiers — негативные случаи
// ═══════════════════════════════════════════════════════════════════════════════
static void test_verify_bad_model() {
    // Пустая модель — должно сообщить об отсутствующих модификаторах
    NetworkModel empty;
    char report[256] = {};
    bool ok = verify_template_modifiers(empty, 1, report, sizeof(report));
    CHK(!ok, "Empty model: verify fails (expected)");
    CHK(strlen(report) > 0, "Empty model: report non-empty: %s", report);

    // STDP без PP1/DARPP32 — должно сообщить
    NetworkModel partial;
    auto* s = partial.create_segment({0,0,0}, SegmentType::SOMA, {0,0,1});
    s->add_modifier(ModifierType::MOD_K2P_LEAK, 1.0f);
    s->add_modifier(ModifierType::MOD_AXON_NAV12, 0.5f);
    s->add_modifier(ModifierType::MOD_IONOTROPIC_CL, 0.1f);
    s->add_modifier(ModifierType::MOD_PUMP_NAK, 0.3f);
    s->add_modifier(ModifierType::MOD_THERMAL_NOISE, 0.05f);
    // Нет PP1, DARPP32, CaMKII, etc.
    report[0] = '\0';
    ok = verify_template_modifiers(partial, 3, report, sizeof(report));
    CHK(!ok, "Partial STDP: verify fails (expected)");
    CHK(strstr(report, "PP1") || strstr(report, "CaMKII"),
        "Partial STDP: missing STDP modifiers reported");
}

int main() {
    printf("=== Experiment Templates Verification ===\n");
    test_motion_detection();
    test_direction_selective();
    test_stdp_ltp();
    test_stdp_ltd();
    test_verify_bad_model();
    int t = P + F;
    printf("\n=== TEMPLATES: %d PASS, %d FAIL (%d%%) ===\n", P, F, t > 0 ? P * 100 / t : 0);
    return F > 0 ? 1 : 0;
}
