// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_develop.cpp — реализация 7 правил развития нервной системы головастика
// Модель: Roberts, Conte, Hull, Merrison-Hort, al Azad, Buhl, Borisyuk, Soffe (2014)
// J Neurosci 34(2):608–621. «Can Simple Rules Control Development of a Pioneer
// Vertebrate Neuronal Network Generating Behavior?»

#include "tadpole_develop.h"
#include "../../serialization.h"  // rebuild_neuron_tree()
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <random>
#include <set>
#include <unordered_map>
#include <map>
#include <set>

// Коллбэк для прокачки событий UI во время долгих операций
static void (*g_poll_ui_events)() = nullptr;
void TadpoleDevelop::SetPollEventsCallback(void (*cb)()) { g_poll_ui_events = cb; }
static inline void poll_ui() { if (g_poll_ui_events) g_poll_ui_events(); }

// ── Вспомогательные константы ──────────────────────────────────────────────
static const float PI_F = 3.14159265f;
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

// ── Матрица вероятностей синаптогенеза P0 ───────────────────────────────────
float SynapseProbMatrix::get(TadpoleNeuronType pre, TadpoleNeuronType post) {
    // P0[pre][post] — Roberts et al. 2014 (адаптировано под плотность сети)
    // Индексы: RB=0..ORN=10. Типы 11-23 (DS_IN..MuscleSpindle) получают 0.0 —
    // их синаптические связи задаются явно в add_cpg_circuit/form_synapses,
    // а не через вероятностную матрицу.
    static const float matrix[11][11] = {
        // post: RB     dIN     cIN     mn      HYPO    PINEAL  aIN     dlc_MHR TECTUM  LL    ORN
        {        0.00f, 0.50f,  0.00f,  0.10f,  0.00f,  0.00f,  0.00f,  0.00f,  0.00f,  0.00f, 0.00f }, // RB
        {        0.00f, 0.10f,  0.40f,  0.40f,  0.20f,  0.00f,  0.25f,  0.10f,  0.00f,  0.00f, 0.00f }, // dIN
        {        0.00f, 0.35f,  0.15f,  0.35f,  0.10f,  0.00f,  0.10f,  0.05f,  0.00f,  0.00f, 0.00f }, // cIN
        {        0.00f, 0.00f,  0.00f,  0.00f,  0.00f,  0.00f,  0.00f,  0.00f,  0.00f,  0.00f, 0.00f }, // mn
        {        0.00f, 0.25f,  0.10f,  0.20f,  0.00f,  0.00f,  0.05f,  0.00f,  0.00f,  0.00f, 0.30f }, // HYPO
        {        0.00f, 0.30f,  0.15f,  0.25f,  0.00f,  0.00f,  0.05f,  0.00f,  0.60f,  0.00f, 0.00f }, // PINEAL
        {        0.00f, 0.35f,  0.15f,  0.20f,  0.05f,  0.00f,  0.10f,  0.05f,  0.00f,  0.00f, 0.00f }, // aIN
        {        0.00f, 0.40f,  0.20f,  0.15f,  0.00f,  0.00f,  0.10f,  0.00f,  0.00f,  0.00f, 0.00f }, // dlc_MHR
        {        0.00f, 0.35f,  0.20f,  0.15f,  0.00f,  0.00f,  0.00f,  0.00f,  0.10f,  0.00f, 0.00f }, // TECTUM
        {        0.00f, 0.30f,  0.00f,  0.20f,  0.00f,  0.00f,  0.00f,  0.00f,  0.00f,  0.10f, 0.00f }, // LL
        {        0.00f, 0.15f,  0.00f,  0.10f,  0.70f,  0.00f,  0.00f,  0.05f,  0.00f,  0.00f, 0.00f }, // ORN
    };
    int pi = static_cast<int>(pre);
    int pj = static_cast<int>(post);
    if (pi < 0 || pi > 10 || pj < 0 || pj > 10) return 0.0f;
    return matrix[pi][pj];
}

// ── Конструктор ────────────────────────────────────────────────────────────
TadpoleDevelop::TadpoleDevelop(const TadpoleGenerationParams& params)
    : params_(params), rng_state_(std::random_device{}()) {}

// ── Хелперы ────────────────────────────────────────────────────────────────
float TadpoleDevelop::random_float(float min, float max) {
    uint32_t x = rng_state_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state_ = x;
    float t = (float)(x & 0x7FFFFFFFu) / (float)0x7FFFFFFFu;
    return min + t * (max - min);
}

// ── Биологически-адекватная плотность модификатора ──────────────────────
static float modifier_density(ModifierType mt, float jitter) {
    switch (mt) {
    case ModifierType::MOD_AXON_NAV12:       return 15.6f + jitter * 9.36f;  // 15.6-25.0 — Na (бывш. IONOTROPIC_NAK ×15.6)
    case ModifierType::MOD_PUMP_NAK:        return 1500.0f + jitter * 150.0f;  // молекул/µm² (литературная плотность сомы)
    case ModifierType::MOD_PIR_TTYPE_CALCIUM: return 0.7f + jitter * 0.3f;// 0.7-1.0 — PIR макс
    case ModifierType::MOD_HCN2: return 0.2f + jitter * 0.2f;  // 0.2-0.4 — slow Ih
    case ModifierType::MOD_KV42:            return 0.4f + jitter * 0.3f;  // 0.4-0.7 — A-type
    case ModifierType::MOD_CA_L_TYPE:       return 0.3f + jitter * 0.2f;  // 0.3-0.5 — trigger
    case ModifierType::MOD_PHYSICAL_SENSOR: return 0.5f + jitter * 0.3f;  // 0.5-0.8
    case ModifierType::MOD_PIEZO2:         return 0.5f + jitter * 0.3f;  // механо (PIEZO2), density→этап 6
    case ModifierType::MOD_TMC1:           return 0.5f + jitter * 0.3f;  // MET (TMC1), density→этап 6
    case ModifierType::MOD_LIGHT_SENSOR:    return 0.5f + jitter * 0.3f;
    case ModifierType::MOD_HUNGER_SENSOR:   return 0.5f + jitter * 0.3f;
    // Ca²⁺/K⁺/Cl⁻ гомеостаз (98-102)
    case ModifierType::MOD_PMCA:           return 300.0f + jitter * 50.0f;  // молекул/µm² (PMCA ~300, Stauffer 1995)
    case ModifierType::MOD_NCX:            return 300.0f + jitter * 50.0f;  // молекул/µm² (NCX ~250-400, Physiol Rev 1999)
    case ModifierType::MOD_KCC2:           return 0.6f + jitter * 0.3f;  // 0.6-0.9 — КРИТИЧЕН
    case ModifierType::MOD_CA_LEAK:        return 0.08f + jitter * 0.04f;// вход
    case ModifierType::MOD_CA_BUFFER:      return 0.6f + jitter * 0.2f;  // 0.6-0.8
    // Ионные каналы ритмогенеза (103-106)
    case ModifierType::MOD_SK_CHANNEL:     return 0.12f + jitter * 0.10f; // 0.12-0.22 — базовая (cIN переопределяется)
    case ModifierType::MOD_BK_CHANNEL:     return 0.1f + jitter * 0.1f;   // fAHP
    case ModifierType::MOD_NAP_CHANNEL:    return 0.01f + jitter * 0.02f; // 0.01-0.03 — ослаблен (не мешать rebound)
    case ModifierType::MOD_KIR_CHANNEL:    return 0.4f + jitter * 0.3f;   // ×10 scaling fix
    case ModifierType::MOD_K2P_LEAK:       return 2.5f + jitter * 1.0f;   // ×10 scaling fix
    case ModifierType::MOD_OLFACTORY_RECEPTOR: return 0.5f + jitter * 0.3f;// 0.5-0.8 — обонятельный GPCR Gs
    // Новые сенсорные изоформы (144-146)
    case ModifierType::MOD_CAV14: return 1.0f + jitter * 0.5f;   // Cav1.4 (γ=4) — градуальный выброс фоторецептора
    case ModifierType::MOD_CABP4: return 1.0f + jitter * 0.3f;   // CaBP4 — модулятор Cav1.4 (изобилен)
    case ModifierType::MOD_CACC:  return 1.0f + jitter * 0.5f;   // CaCC/ANO2 (γ=2) — Cl⁻-эффлюкс
    case ModifierType::MOD_GLAST: return 1.0f + jitter * 0.5f;   // GLAST/GLT-1 — глиальный захват глутамата
    case ModifierType::MOD_GLYT1: return 1.0f + jitter * 0.5f;   // GlyT1 — глиальный захват глицина
    case ModifierType::MOD_GAT3:  return 1.0f + jitter * 0.5f;   // GAT3 — глиальный захват GABA
    // Глиальные (109-110)
    case ModifierType::MOD_GLIAL_KIR41:    return 3.0f + jitter * 2.0f;   // ×10 scaling fix
    case ModifierType::MOD_GLIAL_NAK_PUMP: return 600.0f + jitter * 60.0f;   // молекул/µm² (глия ~600, Stirling & Sarthy 1985)
    default: return 0.8f + jitter * 0.4f;  // standard 0.8-1.2
    }
}

int TadpoleDevelop::random_int(int min, int max) {
    uint32_t x = rng_state_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state_ = x;
    return min + (int)(x % (uint32_t)(max - min + 1));
}

Vec3 TadpoleDevelop::random_direction(Vec3 base, float spread_angle) {
    float len = sqrtf(base.x*base.x + base.y*base.y + base.z*base.z);
    if (len < 1e-6f) return {0, 0, -1};
    Vec3 dir = {base.x/len, base.y/len, base.z/len};
    float angle = random_float(-spread_angle, spread_angle) * M_PI / 180.0f;
    float ax = random_float(0, 2.0f * M_PI);
    // Поворот на случайный угол вокруг случайной оси, перпендикулярной dir
    Vec3 perp;
    if (fabsf(dir.x) < 0.9f) perp = {1, 0, 0};
    else perp = {0, 1, 0};
    float dot = perp.x*dir.x + perp.y*dir.y + perp.z*dir.z;
    perp.x -= dot * dir.x; perp.y -= dot * dir.y; perp.z -= dot * dir.z;
    float plen = sqrtf(perp.x*perp.x + perp.y*perp.y + perp.z*perp.z);
    if (plen < 1e-6f) return dir;
    perp.x /= plen; perp.y /= plen; perp.z /= plen;
    Vec3 rdir;
    rdir.x = dir.x * cosf(angle) + perp.x * sinf(angle) * cosf(ax) + (perp.y*dir.z - perp.z*dir.y) * sinf(angle) * sinf(ax);
    rdir.y = dir.y * cosf(angle) + perp.y * sinf(angle) * cosf(ax) + (perp.z*dir.x - perp.x*dir.z) * sinf(angle) * sinf(ax);
    rdir.z = dir.z * cosf(angle) + perp.z * sinf(angle) * cosf(ax) + (perp.x*dir.y - perp.y*dir.x) * sinf(angle) * sinf(ax);
    return rdir;
}

Vec3 TadpoleDevelop::neuron_position(const NeuronTemplate& nt) {
    // X: лево/право с разбросом ±25μm + индивидуальный шум
    float x = params_.midline_x + nt.lr_side * (20.0f + random_float(0, 10.0f));
    // Y: дорсовентральная с разбросом ±5μm (разные нейроны одного типа)
    float y = nt.dv_position + random_float(-5.0f, 5.0f);
    // Z: используется предвычисленная z_position (уже содержит segment_spacing или явную позицию)
    float z = nt.z_position;
    return {x, y, z};
}

// ── Текущий нейрон (для группировки сегментов) ─────────────────────────────
    uint32_t current_neuron_id_ = 0;

// ── Рост одного сегмента: герметичная стыковка ────────────────────────────
TadpoleDevelop::GrowResult TadpoleDevelop::grow_one_segment(
    Vec3 base, Vec3 raw_tip, const Vec3& fallback_dir,
    float fallback_len, SegmentType type, float rad, float Vm, uint32_t prev_id)
{
    Vec3 tip = apply_barriers(raw_tip, fallback_dir);
    Vec3 adir = {tip.x - base.x, tip.y - base.y, tip.z - base.z};
    float alen = sqrtf(adir.x*adir.x + adir.y*adir.y + adir.z*adir.z);
    if (alen < 0.001f) { adir = fallback_dir; alen = fallback_len; }
    else { adir.x /= alen; adir.y /= alen; adir.z /= alen; }
    uint32_t seg_id = create_segment(base, type, adir, alen, rad, Vm);
    connect_segments(prev_id, seg_id);
    return {seg_id, tip};
}

// ── Проверка коллизий ──────────────────────────────────────────────────────
Vec3 TadpoleDevelop::avoid_collision(Vec3 pos, float min_dist) {
    for (int iter = 0; iter < 5; iter++) {
        bool any = false;
        for (auto& other : model_.segments) {
            if (other.neuron_id == current_neuron_id_) continue;
            float dx = pos.x - other.position.x;
            float dy = pos.y - other.position.y;
            float dz = pos.z - other.position.z;
            float dist = sqrtf(dx*dx + dy*dy + dz*dz);
            float lim = (other.type == SegmentType::SOMA) ? min_dist * 4.0f : min_dist;
            if (dist < lim && dist > 0.001f) {
                float push = (lim - dist) / dist;
                pos.x += dx * push * 0.5f;
                pos.y += dy * push * 0.5f;
                pos.z += dz * push * 0.5f;
                any = true;
            }
        }
        if (!any) break;
    }
    return pos;
}

// ── Ионные концентрации по умолчанию (биологические, mM) ──────────────────
static void set_default_ions(SegmentSnapshot& seg) {
    seg.intra_ions[0] = 0.015f;   // Na⁺  внутри 15 mM
    seg.intra_ions[1] = 0.140f;   // K⁺   внутри 140 mM
    seg.intra_ions[2] = 0.00005f; // Ca²⁺ внутри 50 nM
    seg.intra_ions[3] = 0.005f;   // Cl⁻  внутри 5 mM
    seg.extra_ions[0] = 0.140f;   // Na⁺  снаружи 140 mM
    seg.extra_ions[1] = 0.005f;   // K⁺   снаружи 5 mM
    seg.extra_ions[2] = 0.0012f;  // Ca²⁺ снаружи 1.2 mM
    seg.extra_ions[3] = 0.130f;   // Cl⁻  снаружи 130 mM
}

// ── Создание сегментов ─────────────────────────────────────────────────────
uint32_t TadpoleDevelop::create_segment(Vec3 pos, SegmentType type, Vec3 dir,
                                         float len, float rad, float Vm) {
    // Коллизии пока отключены — сначала геометрия, потом refinement
    // if (type != SegmentType::SOMA) pos = avoid_collision(pos, rad * 3.0f);
    uint32_t id = next_id_++;
    SegmentSnapshot seg;
    seg.id = id;
    seg.position = pos;
    seg.direction = dir;
    seg.type = type;
    seg.length = len;
    seg.radius = rad;
    seg.V_m = Vm;
    seg.neuron_id = current_neuron_id_;
    set_default_ions(seg);
    model_.segments.push_back(seg);
    seg_index_[id] = model_.segments.size() - 1;
    total_segments_++;
    return id;
}

uint32_t TadpoleDevelop::create_soma(const NeuronTemplate& nt) {
    Vec3 pos = neuron_position(nt);
    return create_segment(pos, SegmentType::SOMA, {0, 1, 0},
                          nt.radius * 2.0f, nt.radius, -65.0f);
}

void TadpoleDevelop::add_modifier(uint32_t seg_id, ModifierType mt, float density) {
    auto it = seg_index_.find(seg_id);
    if (it != seg_index_.end() && it->second < model_.segments.size())
        model_.segments[it->second].add_modifier(mt, density);
}

void TadpoleDevelop::connect_segments(uint32_t a, uint32_t b, float /*resistance*/) {
    IntraConnection conn;
    conn.id = next_id_++;
    conn.segment_a = a;
    conn.segment_b = b;
    model_.connections.push_back(conn);
}

uint32_t TadpoleDevelop::create_synapse(uint32_t pre, uint32_t post, int nt_type,
                                         float weight, ModifierType post_receptor) {
    SynapseSnapshot syn;
    syn.id = next_id_++;
    syn.pre_id = pre;
    syn.post_id = post;
    syn.type = SynapseType::CHEMICAL;
    syn.weight = weight;
    syn.delay = 1.0f;
    // Постсинаптический рецептор
    if (syn.post_receptor_count < MAX_POST_RECEPTORS) {
        syn.post_receptors[syn.post_receptor_count].type = static_cast<uint8_t>(post_receptor);
        syn.post_receptors[syn.post_receptor_count].density = weight;
        syn.post_receptor_count++;
    }
    // Позиции для pre_area/post_area
    auto pre_it = seg_index_.find(pre);
    if (pre_it != seg_index_.end() && pre_it->second < model_.segments.size()) {
        auto& s = model_.segments[pre_it->second];
        syn.pre_pos = s.position;
        syn.pre_area = 2.0f * M_PI * s.radius * s.length * 0.1f;
    }
    auto post_it = seg_index_.find(post);
    if (post_it != seg_index_.end() && post_it->second < model_.segments.size()) {
        auto& s = model_.segments[post_it->second];
        syn.post_pos = s.position;
        syn.post_area = 2.0f * M_PI * s.radius * s.length * 0.1f;
    }
    syn.cleft_nt[nt_type] = 1.0f;
    model_.synapses.push_back(syn);
    total_synapses_++;
    return syn.id;
}

// ── Создание PRE/POSTSYNAPSE пары для синаптического контакта ──────────────
TadpoleDevelop::SynapticContact TadpoleDevelop::create_synaptic_contact(
    uint32_t pre_seg_id, uint32_t post_seg_id,
    uint32_t pre_neuron_id, uint32_t post_neuron_id)
{
    SynapticContact contact = {0, 0};

    // Найти pre- и post-сегменты через индекс (O(1))
    SegmentSnapshot* pre_seg = nullptr;
    SegmentSnapshot* post_seg = nullptr;
    auto pre_it = seg_index_.find(pre_seg_id);
    if (pre_it != seg_index_.end() && pre_it->second < model_.segments.size())
        pre_seg = &model_.segments[pre_it->second];
    auto post_it = seg_index_.find(post_seg_id);
    if (post_it != seg_index_.end() && post_it->second < model_.segments.size())
        post_seg = &model_.segments[post_it->second];
    if (!pre_seg || !post_seg) return contact;

    // Копируем значения ДО push_back (вектор может переаллоцироваться!)
    Vec3 pre_pos_raw = pre_seg->position;
    Vec3 pre_dir = pre_seg->direction;
    float pre_len = pre_seg->length;
    float pre_vm = pre_seg->V_m;
    Vec3 post_pos_raw = post_seg->position;
    float post_vm = post_seg->V_m;

    float dx = post_pos_raw.x - pre_pos_raw.x;
    float dy = post_pos_raw.y - pre_pos_raw.y;
    float dz = post_pos_raw.z - pre_pos_raw.z;
    float dist = sqrtf(dx*dx + dy*dy + dz*dz);
    if (dist < 0.001f) { dx = 0; dy = -1; dz = 0; dist = 1; }
    Vec3 dir_to_post = {dx/dist, dy/dist, dz/dist};

    Vec3 pre_tip = {
        pre_pos_raw.x + pre_dir.x * pre_len,
        pre_pos_raw.y + pre_dir.y * pre_len,
        pre_pos_raw.z + pre_dir.z * pre_len
    };
    Vec3 pre_pos = {
        pre_tip.x + dir_to_post.x * 1.5f,
        pre_tip.y + dir_to_post.y * 1.5f,
        pre_tip.z + dir_to_post.z * 1.5f
    };

    uint32_t pre_syn_id = next_id_++;
    SegmentSnapshot pre_syn;
    pre_syn.id = pre_syn_id;
    pre_syn.position = pre_pos;
    pre_syn.direction = dir_to_post;
    pre_syn.type = SegmentType::PRESYNAPSE;
    pre_syn.length = 15.0f;   // увеличен для стабильности ионных концентраций
    pre_syn.radius = 2.5f;
    pre_syn.V_m = pre_vm;  // наследуем V_m родителя (избегаем catastrophic gradient)
    pre_syn.neuron_id = pre_neuron_id;
    set_default_ions(pre_syn);
    // Стабилизирующие каналы (геом. R_coupling PRE↔родитель может быть низким)
    pre_syn.add_modifier(ModifierType::MOD_K2P_LEAK, modifier_density(ModifierType::MOD_K2P_LEAK, 0.5f));
    pre_syn.add_modifier(ModifierType::MOD_KIR_CHANNEL, modifier_density(ModifierType::MOD_KIR_CHANNEL, 0.3f));
    pre_syn.add_modifier(ModifierType::MOD_AXON_NAV12, modifier_density(ModifierType::MOD_AXON_NAV12, 0.5f));
    pre_syn.add_modifier(ModifierType::MOD_PUMP_NAK, modifier_density(ModifierType::MOD_PUMP_NAK, 0.3f));
    pre_syn.add_modifier(ModifierType::MOD_SYNAPTIC_RELEASE, 0.9f);
    // ПРИБЛИЖЕНИЕ: L-type Ca (Cav1) для синаптического высвобождения.
    // В реальности быстрое высвобождение опосредуется P/Q-типом (Cav2.1) и N-типом (Cav2.2).
    // L-type находится на соме/дендритах, не на активной зоне. Используется здесь
    // как единственный доступный Ca²⁺ канал — модель не имеет отдельных Cav2.1/Cav2.2.
    pre_syn.add_modifier(ModifierType::MOD_CA_L_TYPE, modifier_density(ModifierType::MOD_CA_L_TYPE, 0.5f));
    // Гомеостаз PRE: Ca²⁺ экструзия критична (L-type Ca даёт массивный вход)
    pre_syn.add_modifier(ModifierType::MOD_PMCA, modifier_density(ModifierType::MOD_PMCA, 0.5f));
    pre_syn.add_modifier(ModifierType::MOD_NCX, modifier_density(ModifierType::MOD_NCX, 0.5f));
    pre_syn.add_modifier(ModifierType::MOD_CA_BUFFER, modifier_density(ModifierType::MOD_CA_BUFFER, 0.5f));
    pre_syn.add_modifier(ModifierType::MOD_CA_LEAK, modifier_density(ModifierType::MOD_CA_LEAK, 0.5f));
    model_.segments.push_back(pre_syn);
    seg_index_[pre_syn_id] = model_.segments.size() - 1;

    // POSTSYNAPSE: рядом с post-сегментом, сдвинут к pre
    Vec3 post_pos = {
        post_pos_raw.x - dir_to_post.x * 1.5f,
        post_pos_raw.y - dir_to_post.y * 1.5f,
        post_pos_raw.z - dir_to_post.z * 1.5f
    };

    uint32_t post_syn_id = next_id_++;
    SegmentSnapshot post_syn;
    post_syn.id = post_syn_id;
    post_syn.position = post_pos;
    post_syn.direction = {-dir_to_post.x, -dir_to_post.y, -dir_to_post.z};
    post_syn.type = SegmentType::POSTSYNAPSE;
    post_syn.length = 15.0f;   // увеличен для стабильности ионных концентраций
    post_syn.radius = 2.5f;
    post_syn.V_m = post_vm;  // наследуем V_m родителя
    post_syn.neuron_id = post_neuron_id;
    set_default_ions(post_syn);
    // Стабилизирующие каналы
    post_syn.add_modifier(ModifierType::MOD_K2P_LEAK, modifier_density(ModifierType::MOD_K2P_LEAK, 0.5f));
    post_syn.add_modifier(ModifierType::MOD_KIR_CHANNEL, modifier_density(ModifierType::MOD_KIR_CHANNEL, 0.3f));
    post_syn.add_modifier(ModifierType::MOD_AXON_NAV12, modifier_density(ModifierType::MOD_AXON_NAV12, 0.5f));
    post_syn.add_modifier(ModifierType::MOD_PUMP_NAK, modifier_density(ModifierType::MOD_PUMP_NAK, 0.3f));
    // Гомеостаз POST: KCC2 критичен (Cl⁻ вход через глицин/GABA-A рецепторы)
    post_syn.add_modifier(ModifierType::MOD_KCC2, modifier_density(ModifierType::MOD_KCC2, 0.5f));
    post_syn.add_modifier(ModifierType::MOD_CA_LEAK, modifier_density(ModifierType::MOD_CA_LEAK, 0.5f));
    post_syn.add_modifier(ModifierType::MOD_CA_BUFFER, modifier_density(ModifierType::MOD_CA_BUFFER, 0.5f));
    model_.segments.push_back(post_syn);
    seg_index_[post_syn_id] = model_.segments.size() - 1;

    // IntraConnection'ы: pre_seg → PRE → POST → post_seg
    IntraConnection c1;
    c1.id = next_id_++; c1.segment_a = pre_seg_id; c1.segment_b = pre_syn_id;
    model_.connections.push_back(c1);

    IntraConnection c2;
    c2.id = next_id_++; c2.segment_a = pre_syn_id; c2.segment_b = post_syn_id;
    model_.connections.push_back(c2);

    IntraConnection c3;
    c3.id = next_id_++; c3.segment_a = post_syn_id; c3.segment_b = post_seg_id;
    model_.connections.push_back(c3);

    contact.pre_syn_id = pre_syn_id;
    contact.post_syn_id = post_syn_id;
    return contact;
}

// ═══════════════════════════════════════════════════════════════════════════════
// ПРАВИЛО 1: Дифференцировка нейронов по дорсовентральной позиции
// ═══════════════════════════════════════════════════════════════════════════════
void TadpoleDevelop::differentiate_neurons() {
    int n_segments = segments_for_stage(params_.stage);
    neurons_.clear();

    for (int seg = 0; seg < n_segments; seg++) {
        float z = -seg * params_.segment_spacing;

        // Левая сторона
        for (int i = 0; i < params_.rb_per_hemisegment; i++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::RB;
            nt.dv_position = 90.0f + random_float(-3, 3);
            nt.lr_side = -1.0f;
            nt.segment_index = seg;
            nt.z_position = z + random_float(-10, 10);
            nt.radius = params_.soma_radius_for(nt.type);
            nt.default_modifiers = {ModifierType::MOD_PIEZO2, ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
            neurons_.push_back(nt);
        }
        for (int i = 0; i < params_.din_per_hemisegment; i++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::dIN;
            nt.dv_position = 70.0f + random_float(-5, 5);
            nt.lr_side = -1.0f;
            nt.segment_index = seg;
            nt.z_position = z + random_float(-10, 10);
            nt.radius = params_.soma_radius_for(nt.type);
            nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK,
                                    ModifierType::MOD_PIR_TTYPE_CALCIUM, ModifierType::MOD_HCN2, ModifierType::MOD_KV42};
            neurons_.push_back(nt);
        }
        for (int i = 0; i < params_.cin_per_hemisegment; i++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::cIN;
            nt.dv_position = 45.0f + random_float(-5, 5);
            nt.lr_side = -1.0f;
            nt.segment_index = seg;
            nt.z_position = z + random_float(-10, 10);
            nt.radius = params_.soma_radius_for(nt.type);
            nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK, ModifierType::MOD_KV42};
            neurons_.push_back(nt);
        }
        for (int i = 0; i < params_.mn_per_hemisegment; i++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::mn;
            nt.dv_position = 20.0f + random_float(-5, 5);
            nt.lr_side = -1.0f;
            nt.segment_index = seg;
            nt.z_position = z + random_float(-10, 10);
            nt.radius = params_.soma_radius_for(nt.type);
            nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK, ModifierType::MOD_KV42};
            neurons_.push_back(nt);
        }
        for (int i = 0; i < params_.ain_per_hemisegment; i++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::aIN;
            nt.dv_position = 55.0f + random_float(-5, 5);
            nt.lr_side = -1.0f;
            nt.segment_index = seg;
            nt.z_position = z + random_float(-10, 10);
            nt.radius = params_.soma_radius_for(nt.type);
            nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK, ModifierType::MOD_KV42};
            neurons_.push_back(nt);
        }

        // Правая сторона
        for (int i = 0; i < params_.rb_per_hemisegment; i++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::RB;
            nt.dv_position = 90.0f + random_float(-3, 3);
            nt.lr_side = +1.0f;
            nt.segment_index = seg;
            nt.z_position = z + random_float(-10, 10);
            nt.radius = params_.soma_radius_for(nt.type);
            nt.default_modifiers = {ModifierType::MOD_PIEZO2, ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
            neurons_.push_back(nt);
        }
        for (int i = 0; i < params_.din_per_hemisegment; i++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::dIN;
            nt.dv_position = 70.0f + random_float(-5, 5);
            nt.lr_side = +1.0f;
            nt.segment_index = seg;
            nt.z_position = z + random_float(-10, 10);
            nt.radius = params_.soma_radius_for(nt.type);
            nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK,
                                    ModifierType::MOD_PIR_TTYPE_CALCIUM, ModifierType::MOD_HCN2};
            neurons_.push_back(nt);
        }
        for (int i = 0; i < params_.cin_per_hemisegment; i++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::cIN;
            nt.dv_position = 45.0f + random_float(-5, 5);
            nt.lr_side = +1.0f;
            nt.segment_index = seg;
            nt.z_position = z + random_float(-10, 10);
            nt.radius = params_.soma_radius_for(nt.type);
            nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK, ModifierType::MOD_KV42};
            neurons_.push_back(nt);
        }
        for (int i = 0; i < params_.mn_per_hemisegment; i++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::mn;
            nt.dv_position = 20.0f + random_float(-5, 5);
            nt.lr_side = +1.0f;
            nt.segment_index = seg;
            nt.z_position = z + random_float(-10, 10);
            nt.radius = params_.soma_radius_for(nt.type);
            nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK, ModifierType::MOD_KV42};
            neurons_.push_back(nt);
        }
        for (int i = 0; i < params_.ain_per_hemisegment; i++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::aIN;
            nt.dv_position = 55.0f + random_float(-5, 5);
            nt.lr_side = +1.0f;
            nt.segment_index = seg;
            nt.z_position = z + random_float(-10, 10);
            nt.radius = params_.soma_radius_for(nt.type);
            nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK, ModifierType::MOD_KV42};
            neurons_.push_back(nt);
        }
    }

    // dlc/MHR: стволовые инициаторы плавания (ростральнее гипоталамуса)
    for (int i = 0; i < params_.dlc_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::dlc_MHR;
        nt.dv_position = 50.0f + random_float(-10, 10);
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 250.0f + random_float(-30, 30);  // впереди pineal (180)
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};  // PIR из type-логики: HCN2 + KV42 + NaP
        neurons_.push_back(nt);
    }

    // MHR_GABA: ГАБКергические ретикулоспинальные тормозные нейроны (Perrins 2002) — подавляют escape при плавании
    for (int i = 0; i < params_.mhr_gaba_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::MHR_GABA;
        nt.dv_position = 50.0f + random_float(-10, 10);
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 210.0f + random_float(-20, 20);  // mid-hindbrain ретикулярная формация
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK, ModifierType::MOD_K2P_LEAK};
        neurons_.push_back(nt);
    }

    // Гипоталамические нейроны (ростральнее спинного мозга)
    if (params_.enable_hunger_sensor) {
        for (int i = 0; i < params_.hypothalamic_count; i++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::HYPOTHALAMIC;
            nt.dv_position = 50.0f;
            nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
            nt.segment_index = -1;
            nt.z_position = 150.0f + random_float(-20, 20);
            nt.radius = params_.soma_radius_for(nt.type);
            nt.default_modifiers = {ModifierType::MOD_HUNGER_SENSOR, ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
            neurons_.push_back(nt);
        }
    }

    // Пинеальные фоторецепторы (дорсальнее всего, в голове)
    if (params_.enable_light_sensor) {
        for (int i = 0; i < params_.pineal_count; i++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::PINEAL;
            nt.dv_position = 98.0f;
            nt.lr_side = 0.0f;
            nt.segment_index = -1;
            nt.z_position = 180.0f + random_float(-10, 10);
            nt.radius = params_.soma_radius_for(nt.type) * 0.6f;
            // ПРИБЛИЖЕНИЕ: криптохром не является первичным фотопигментом Xenopus.
            // Пинеальные фоторецепторы используют пинопсин/меланопсин (Opn4x).
            // Криптохром участвует в циркадных ритмах и магниторецепции.
            nt.default_modifiers = {ModifierType::MOD_LIGHT_SENSOR, ModifierType::MOD_CAV14,
                                    ModifierType::MOD_CABP4, ModifierType::MOD_K2P_LEAK, ModifierType::MOD_PUMP_NAK};
            neurons_.push_back(nt);
        }
    }

    // TECTUM: зрительный центр (крыша среднего мозга) — 2 левых + 2 правых (глутаматергические проекционные)
    for (int i = 0; i < params_.tectum_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::TECTUM;
        nt.dv_position = 100.0f + random_float(-3, 3);
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 200.0f + random_float(-20, 20);
        nt.radius = params_.soma_radius_for(nt.type);
        // OFF-ответ: LIGHT_SENSOR (CNG, открыт в темноте) — тень/dimming → деполяризация тектума (van Rheede 2015)
        nt.default_modifiers = {ModifierType::MOD_LIGHT_SENSOR, ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // TECTUM_GABA: ГАБКергический тектальный интернейрон (разделён из TECTUM — свет→торможение AVOID)
    for (int i = 0; i < params_.tectum_gaba_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::TECTUM_GABA;
        nt.dv_position = 100.0f + random_float(-3, 3);
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 250.0f + random_float(-20, 20);
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_PHYSICAL_SENSOR, ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // LL: lateral line нейроны (по 1 на сегмент на каждой стороне)
    if (params_.ll_per_side > 0) {
        for (int seg = 0; seg < n_segments; seg++) {
            float z = -seg * params_.segment_spacing;
            for (int side = 0; side < 2; side++) {
                NeuronTemplate nt;
                nt.type = TadpoleNeuronType::LL;
                nt.dv_position = 80.0f + random_float(-3, 3);
                nt.lr_side = (side == 0) ? -1.0f : 1.0f;
                nt.segment_index = seg;
                nt.z_position = z + random_float(-10, 10);
                nt.radius = params_.soma_radius_for(nt.type);
                nt.default_modifiers = {ModifierType::MOD_TMC1,
                                        ModifierType::MOD_CAV13, ModifierType::MOD_BK_CHANNEL,
                                        ModifierType::MOD_K2P_LEAK, ModifierType::MOD_PUMP_NAK};
                neurons_.push_back(nt);
            }
        }
    }

    // ORN: обонятельные рецепторные нейроны в «носу» (ростральная голова)
    for (int i = 0; i < params_.orn_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::ORN;
        nt.dv_position = 95.0f + random_float(-3, 3);
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 220.0f + random_float(-15, 15);
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_OLFACTORY_RECEPTOR,
                                ModifierType::MOD_AXON_NAV16, ModifierType::MOD_CACC,
                                ModifierType::MOD_KV_DELAYED_RECTIFIER, ModifierType::MOD_K2P_LEAK, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // SER: поисковые орексиновые нейроны гипоталамуса
    // Интегрируют голод (HYPO→SER) и обонятельный вход (ORN→SER, тормозной)
    // Активны при поиске пищи → широкие повороты; заторможены при обнаружении еды
    for (int i = 0; i < params_.ser_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::SER;
        nt.dv_position = 50.0f + random_float(-5, 5);
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 160.0f + random_float(-20, 20);
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // AVOID: командные нейроны избегания тени (ретикулярная формация, Mauthner-подобные)
    // Дорсальный ростральный ствол — интегрируют зрительный вход и запускают C-поворот
    for (int i = 0; i < params_.avoid_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::AVOID;
        nt.dv_position = 100.0f + random_float(-5, 5);
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 100.0f + random_float(-20, 20);
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // AUDITORY_SENSOR: вибрационные/акустические сенсоры (механотрансдукция)
    // Латеральная поверхность головы — детекция колебаний воды (аудиотаксис)
    for (int i = 0; i < params_.auditory_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::AUDITORY_SENSOR;
        nt.dv_position = 80.0f + random_float(-8, 8);
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 240.0f + random_float(-10, 10);
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_VIBRATION_SENSOR,
                                ModifierType::MOD_CAV13, ModifierType::MOD_BK_CHANNEL,
                                ModifierType::MOD_K2P_LEAK, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // OTOLITH: отолитовые волосковые клетки — гравитация + линейное ускорение
    // Вентральный ростральный отдел (ниже аудиторного, ближе к вестибулярному аппарату)
    for (int i = 0; i < params_.otolith_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::OTOLITH;
        nt.dv_position = 30.0f + random_float(-5, 5);  // вентральный (near floor plate)
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 280.0f + random_float(-10, 10); // самый передний (ростральный)
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_OTOLITH_HAIR_CELL,
                                ModifierType::MOD_CAV13, ModifierType::MOD_BK_CHANNEL,
                                ModifierType::MOD_K2P_LEAK, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // SEMICIRCULAR: ампулярные волосковые клетки горизонтального канала — угловое ускорение
    // Дорсо-латеральный ростральный отдел (между аудиторным и отолитовым по Z)
    for (int i = 0; i < params_.semicircular_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::SEMICIRCULAR;
        nt.dv_position = 60.0f + random_float(-5, 5);
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 260.0f + random_float(-10, 10);
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_SEMICIRCULAR_CUPULA,
                                ModifierType::MOD_CAV13, ModifierType::MOD_BK_CHANNEL,
                                ModifierType::MOD_K2P_LEAK, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // ELECTRORECEPTOR: ампулярные электрорецепторы — ампулы Лоренцини
    // Средне-дорсальный ростральный отдел (поверхность головы — поры ампул)
    for (int i = 0; i < params_.electroreceptor_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::ELECTRORECEPTOR;
        nt.dv_position = 55.0f + random_float(-5, 10);  // поверхность головы
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 230.0f + random_float(-10, 10); // перед аудиторным
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_ELECTRORECEPTOR_AMPULLARY,
                                ModifierType::MOD_CAV13, ModifierType::MOD_BK_CHANNEL, ModifierType::MOD_CACC,
                                ModifierType::MOD_K2P_LEAK, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // MAGNETORECEPTOR: магнетит-содержащие клетки — компасная ориентация
    // Средне-вентральный ростральный отдел (около обонятельного эпителия)
    for (int i = 0; i < params_.magnetoreceptor_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::MAGNETORECEPTOR;
        nt.dv_position = 45.0f;  // номинально 45 — джиттер добавляется в neuron_position (иначе двойной разброс → Y вне [40,55])
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 210.0f + random_float(-10, 10); // впереди
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_MAGNETITE_MECHANORECEPTOR,
                                ModifierType::MOD_CAV13, ModifierType::MOD_K2P_LEAK, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // ── Bio-enrichment: нейромодуляторные системы ──────────────────────────

    // RAPHE: серотонинергические нейроны (raphe nuclei brainstem) — 5-HT volume transmission
    for (int i = 0; i < params_.raphe_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::RAPHE;
        nt.dv_position = 102.0f + random_float(-3, 3);   // дорсальнее всех, roof plate
        nt.lr_side = 0.0f;                                // медиальные (raphe = midline)
        nt.segment_index = -1;
        nt.z_position = 225.0f + random_float(-25, 25);   // ростральный brainstem
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // DA_NEURON: дофаминергические (posterior tuberculum/VTA-подобные)
    for (int i = 0; i < params_.da_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::DA_NEURON;
        nt.dv_position = 60.0f + random_float(-5, 5);
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 175.0f + random_float(-25, 25);
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // LC_NEURON: норадренергические (locus coeruleus-подобные) — arousal
    for (int i = 0; i < params_.lc_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::LC_NEURON;
        nt.dv_position = 97.0f + random_float(-3, 3);
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 200.0f + random_float(-20, 20);
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // ── Bio-enrichment: сенсорные системы ──────────────────────────────────

    // TRIGEMINAL: головные механосенсоры (Vth cranial nerve)
    for (int i = 0; i < params_.trigeminal_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::TRIGEMINAL;
        nt.dv_position = 92.0f + random_float(-3, 3);    // как RB но ростральнее
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 75.0f + random_float(-15, 15);    // голова (Z=60-90)
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_PIEZO2,
                                ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // OLF_BULB: обонятельная луковица — митральные/туфтедные клетки
    for (int i = 0; i < params_.olf_bulb_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::OLF_BULB;
        nt.dv_position = 60.0f + random_float(-5, 5);
        nt.lr_side = (i % 2 == 0) ? -1.0f : 1.0f;
        nt.segment_index = -1;
        nt.z_position = 120.0f + random_float(-20, 20);
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_OLFACTORY_RECEPTOR,
                                ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // ── Bio-enrichment: моторные/проприоцептивные ─────────────────────────

    // PROPRIOCEPTOR: мышечные stretch-рецепторы (по одному на миотом-сегмент)
    for (int seg = 0; seg < n_segments; seg++) {
        for (int side = 0; side < 2; side++) {
            NeuronTemplate nt;
            nt.type = TadpoleNeuronType::PROPRIOCEPTOR;
            nt.dv_position = 17.0f + random_float(-3, 3);   // рядом с MN (DV 15-25)
            nt.lr_side = (side == 0) ? -1.0f : 1.0f;
            nt.segment_index = seg;
            nt.z_position = -seg * params_.segment_spacing;
            nt.radius = params_.soma_radius_for(nt.type);
            nt.default_modifiers = {ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
            neurons_.push_back(nt);
        }
    }

    // ── Bio-enrichment: дыхательный CPG ────────────────────────────────────

    // RESP_CPG: дыхательный ритм-генератор (pre-Bötzinger-подобный)
    for (int i = 0; i < params_.resp_cpg_count; i++) {
        NeuronTemplate nt;
        nt.type = TadpoleNeuronType::RESP_CPG;
        nt.dv_position = 85.0f + random_float(-5, 5);
        nt.lr_side = 0.0f;                               // медиальные
        nt.segment_index = -1;
        nt.z_position = 200.0f + random_float(-20, 20);   // ростральный brainstem
        nt.radius = params_.soma_radius_for(nt.type);
        nt.default_modifiers = {ModifierType::MOD_NAP_CHANNEL,     // pacemaker (NaP)
                                ModifierType::MOD_KNA_CHANNEL,       // burst termination
                                ModifierType::MOD_SK_CHANNEL,        // AHP
                                ModifierType::MOD_AXON_NAV12, ModifierType::MOD_KV11, ModifierType::MOD_PUMP_NAK};
        neurons_.push_back(nt);
    }

    // GLIA_RADIAL: радиальная глия спинного мозга — глиальные клетки, K⁺ spatial buffer
    for (int seg = 0; seg < n_segments; seg++) {
        for (int side = 0; side < 2; side++) {
            for (int i = 0; i < params_.glia_per_hemisegment; i++) {
                NeuronTemplate nt;
                nt.type = TadpoleNeuronType::GLIA_RADIAL;
                nt.dv_position = 50.0f + random_float(-5, 5);  // глия между dIN (60-80) и cIN (40-55)
                nt.lr_side = (side == 0) ? -1.0f : 1.0f;
                nt.segment_index = seg;
                nt.z_position = -seg * params_.segment_spacing;
                nt.radius = params_.soma_radius_for(nt.type);
                nt.default_modifiers = {ModifierType::MOD_GLIAL_KIR41,
                                        ModifierType::MOD_GLIAL_NAK_PUMP,
                                        ModifierType::MOD_GLAST, ModifierType::MOD_GLYT1, ModifierType::MOD_GAT3};
                neurons_.push_back(nt);
            }
        }
    }

    // Создаём сомы для всех нейронов (каждый получает уникальный neuron_id)
    for (auto& nt : neurons_) {
        current_neuron_id_++;
        uint32_t soma_id = create_soma(nt);
        for (auto mt : nt.default_modifiers) {
            float jitter = random_float(0, 1.0f);
            float density = modifier_density(mt, jitter);
            // Kir4.1: умножаем на cpg_glial_factor (незрелая глия → пониженная экспрессия Kir4.1)
            // Na/K-ATPase α2: НЕ умножаем — фундаментальный насос, экспрессируется
            //   на полную плотность даже в незрелых астроцитах (биол: α2 constitutive).
            if (nt.type == TadpoleNeuronType::GLIA_RADIAL && mt == ModifierType::MOD_GLIAL_KIR41)
                density *= params_.cpg_glial_factor;
            add_modifier(soma_id, mt, density);
        }
        // Универсальные модификаторы Ca²⁺/K⁺/Cl⁻ гомеостаза — всем нейронам
        {
            float jitter = random_float(0, 1.0f);
            add_modifier(soma_id, ModifierType::MOD_PMCA,    modifier_density(ModifierType::MOD_PMCA, jitter));
            add_modifier(soma_id, ModifierType::MOD_NCX,     modifier_density(ModifierType::MOD_NCX, jitter));
            add_modifier(soma_id, ModifierType::MOD_CA_LEAK, modifier_density(ModifierType::MOD_CA_LEAK, jitter));
            add_modifier(soma_id, ModifierType::MOD_CA_BUFFER, modifier_density(ModifierType::MOD_CA_BUFFER, jitter));
            add_modifier(soma_id, ModifierType::MOD_K2P_LEAK, modifier_density(ModifierType::MOD_K2P_LEAK, jitter));
            // Пассивная Cl⁻ утечка — baseline для ECl динамики (CPG fix: предотвращает Cl⁻ bistability)
            add_modifier(soma_id, ModifierType::MOD_IONOTROPIC_CL, 0.3f);
            // NKCC1→KCC2 онтогенетический Cl⁻ переключатель
            if (params_.nkcc1_density > 0.001f) {
                add_modifier(soma_id, ModifierType::MOD_NKCC1, params_.nkcc1_density + jitter * 0.1f);
                auto* seg = model_.find_segment(soma_id);
                if (seg) seg->intra_ions[3] = params_.initial_cl_i_mm * 0.001f;
            }
            float kcc2_dens = (nt.type == TadpoleNeuronType::dIN)
                ? (params_.cpg_kcc2_din_min + jitter * (params_.cpg_kcc2_din_max - params_.cpg_kcc2_din_min))
                : modifier_density(ModifierType::MOD_KCC2, jitter);
            add_modifier(soma_id, ModifierType::MOD_KCC2, kcc2_dens);
        }
        // Типо-специфичные ионные каналы ритмогенеза (минимальные плотности)
        {
            float jitter = random_float(0, 1.0f);
            switch (nt.type) {
            case TadpoleNeuronType::dIN:
                add_modifier(soma_id, ModifierType::MOD_SK_CHANNEL,  modifier_density(ModifierType::MOD_SK_CHANNEL, jitter));
                add_modifier(soma_id, ModifierType::MOD_NAP_CHANNEL, params_.cpg_nap_din + jitter * 0.03f);
                add_modifier(soma_id, ModifierType::MOD_KIR_CHANNEL, modifier_density(ModifierType::MOD_KIR_CHANNEL, jitter));
                // Delayed rectifier K⁺
                add_modifier(soma_id, ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.15f + jitter * 0.10f);
                {
                    auto* seg = model_.find_segment(soma_id);
                    if (seg) {
                        // L/R асимметрия: левый pacemaker (-55mV), правый follower (-75mV)
                        float dIN_vm = (seg->position.x < 0) ? -55.0f : -75.0f;
                        seg->V_m = dIN_vm; seg->prev_V_m = dIN_vm;
                        for (int j = 0; j < seg->modifier_count; j++) {
                            if (seg->modifiers[j].mod_type() == ModifierType::MOD_HCN2) {
                                seg->modifiers[j].density = params_.cpg_hcn_din + jitter * 0.1f;
                                seg->modifiers[j].state[4] = 250.0f;  // tau_open HCN2
                                seg->modifiers[j].state[3] = 0.4f;    // P_max
                            }
                            if (seg->modifiers[j].mod_type() == ModifierType::MOD_PUMP_NAK) {
                                seg->modifiers[j].state[2] = 0.3f;    // p_rate: снижен с 1.0 (было 7× ускорение)
                                // Delayed rectifier K⁺ теперь обеспечивает реполяризацию —
                                // нефизиологичное ускорение насоса больше не нужно.
                            }
                        }
                    }
                }
                break;
            case TadpoleNeuronType::cIN:
                add_modifier(soma_id, ModifierType::MOD_SK_CHANNEL,  0.3f + jitter * 0.15f);
                add_modifier(soma_id, ModifierType::MOD_KIR_CHANNEL, modifier_density(ModifierType::MOD_KIR_CHANNEL, jitter));
                add_modifier(soma_id, ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.12f + jitter * 0.08f);
                {
                    auto* seg = model_.find_segment(soma_id);
                    if (seg) for (int j = 0; j < seg->modifier_count; j++) {
                        // CPG fix: cIN только через d→c AMPA, без spontaneous firing (NAK_CIN=0.05)
                        if (seg->modifiers[j].mod_type() == ModifierType::MOD_AXON_NAV12)
                            seg->modifiers[j].density = 0.05f;
                        if (seg->modifiers[j].mod_type() == ModifierType::MOD_PUMP_NAK)
                            seg->modifiers[j].state[2] = 0.2f;
                    }
                }
                break;
            case TadpoleNeuronType::mn:
                add_modifier(soma_id, ModifierType::MOD_BK_CHANNEL,  modifier_density(ModifierType::MOD_BK_CHANNEL, jitter));
                add_modifier(soma_id, ModifierType::MOD_SK_CHANNEL,  modifier_density(ModifierType::MOD_SK_CHANNEL, jitter));
                add_modifier(soma_id, ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.10f + jitter * 0.10f);
                break;
            case TadpoleNeuronType::aIN:
                add_modifier(soma_id, ModifierType::MOD_SK_CHANNEL,  modifier_density(ModifierType::MOD_SK_CHANNEL, jitter));
                add_modifier(soma_id, ModifierType::MOD_KIR_CHANNEL, modifier_density(ModifierType::MOD_KIR_CHANNEL, jitter));
                add_modifier(soma_id, ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.12f + jitter * 0.08f);
                break;
            case TadpoleNeuronType::MHR_GABA:
                // GABAergic ретикулоспинальный тормозной (Perrins 2002): SK (AHP) + Kv (реполяризация)
                add_modifier(soma_id, ModifierType::MOD_SK_CHANNEL,  modifier_density(ModifierType::MOD_SK_CHANNEL, jitter));
                add_modifier(soma_id, ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.12f + jitter * 0.08f);
                break;
            case TadpoleNeuronType::AVOID:
                // KIR: inward rectifier K+ с ПОВЫШЕННОЙ плотностью (~0.15-0.20).
                // Биол. основа: Mauthner-подобные escape-нейроны имеют высокий Kir2.1,
                // удерживающий V_m вблизи E_K. Стандартная плотность KIR (0.04-0.07)
                // недостаточна для компенсации NaK GHK-тока (density=1.0). K2P (0.2-0.3)
                // замедляет симуляцию. Баланс: KIR 0.15-0.20 — быстрее K2P, стабильнее
                // стандартного KIR. Без растормаживания AVOID молчит.
                add_modifier(soma_id, ModifierType::MOD_KIR_CHANNEL, 1.5f + jitter * 0.5f);   // ×10 scaling fix
                break;
            case TadpoleNeuronType::dlc_MHR:
                add_modifier(soma_id, ModifierType::MOD_NAP_CHANNEL, 0.08f + jitter * 0.04f);   // усилен: 0.08-0.12 (пейсмекерный bursting)
                add_modifier(soma_id, ModifierType::MOD_SK_CHANNEL,  modifier_density(ModifierType::MOD_SK_CHANNEL, jitter));
                add_modifier(soma_id, ModifierType::MOD_KV42,       0.3f + jitter * 0.2f);
                add_modifier(soma_id, ModifierType::MOD_KIR_CHANNEL, 0.3f + jitter * 0.2f);
                add_modifier(soma_id, ModifierType::MOD_KV_DELAYED_RECTIFIER, 0.12f + jitter * 0.08f);
                // V_m: -65→-58 — эндогенный bursting ствола мозга
                // HCN с тюнингом (как у dIN): медленная активация, ослабленный P_max
                {
                    add_modifier(soma_id, ModifierType::MOD_HCN2, 0.15f + jitter * 0.1f);
                    auto* seg = model_.find_segment(soma_id);
                    if (seg) {
                        seg->V_m = -58.0f; seg->prev_V_m = -58.0f;
                        for (int j = 0; j < seg->modifier_count; j++) {
                            if (seg->modifiers[j].mod_type() == ModifierType::MOD_HCN2) {
                                seg->modifiers[j].state[4] = 250.0f;
                                seg->modifiers[j].state[3] = 0.15f;
                            }
                        }
                    }
                }
                break;
            case TadpoleNeuronType::OTOLITH:
                add_modifier(soma_id, ModifierType::MOD_BK_CHANNEL,  modifier_density(ModifierType::MOD_BK_CHANNEL, jitter));
                break;
            case TadpoleNeuronType::SEMICIRCULAR:
                add_modifier(soma_id, ModifierType::MOD_BK_CHANNEL,  modifier_density(ModifierType::MOD_BK_CHANNEL, jitter));
                break;
            case TadpoleNeuronType::ELECTRORECEPTOR:
                add_modifier(soma_id, ModifierType::MOD_BK_CHANNEL,  modifier_density(ModifierType::MOD_BK_CHANNEL, jitter));
                break;
            case TadpoleNeuronType::MAGNETORECEPTOR:
                add_modifier(soma_id, ModifierType::MOD_BK_CHANNEL,  modifier_density(ModifierType::MOD_BK_CHANNEL, jitter));
                break;
            default: break;
            }
        }
        // ── Метаботропные рецепторы (нейромодуляция) ──────────────────
        {
            float jitter = random_float(0, 1.0f);
            switch (nt.type) {
            case TadpoleNeuronType::cIN:
                add_modifier(soma_id, ModifierType::MOD_NT_RECEPTOR_MGLUR2,  0.1f + jitter * 0.1f);  // ауто-ингибирование глицина
                add_modifier(soma_id, ModifierType::MOD_NT_RECEPTOR_5HT1A,  0.08f + jitter * 0.07f); // серотонин → модуляция CPG
                break;
            case TadpoleNeuronType::dIN:
                add_modifier(soma_id, ModifierType::MOD_NT_RECEPTOR_D2,     0.1f + jitter * 0.1f);  // дофамин ↓ возбудимость
                add_modifier(soma_id, ModifierType::MOD_NT_RECEPTOR_5HT1A,  0.08f + jitter * 0.07f); // серотонин → модуляция CPG
                break;
            case TadpoleNeuronType::dlc_MHR:
                add_modifier(soma_id, ModifierType::MOD_NT_RECEPTOR_D1,     0.15f + jitter * 0.1f); // дофамин ↑ = легче запустить плавание
                break;
            case TadpoleNeuronType::mn:
                add_modifier(soma_id, ModifierType::MOD_NT_RECEPTOR_5HT2A,  0.1f + jitter * 0.1f);  // серотонин ↑ моторный gain
                break;
            default: break;
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// ПРАВИЛА 2+3: Рост аксонов по химическим градиентам + направление
// ═══════════════════════════════════════════════════════════════════════════════
void TadpoleDevelop::grow_axons() {
    int soma_idx = 0;
    for (auto& nt : neurons_) {
        if (soma_idx >= (int)model_.segments.size()) break;
        uint32_t soma_id = model_.segments[soma_idx].id;
        Vec3 soma_pos = model_.segments[soma_idx].position;
        current_neuron_id_ = model_.segments[soma_idx].neuron_id;  // наследуем neuron_id от сомы
        soma_idx++;

        int n_axon_segs = 0;
        Vec3 grow_dir;
        float seg_len = params_.axon_segment_length;
        float seg_rad = params_.axon_radius;
        float soma_r = nt.radius;  // индивидуальный радиус сомы этого нейрона

        switch (nt.type) {
        case TadpoleNeuronType::GLIA_RADIAL:
            // Глиальные клетки: нет аксонов/дендритов — только сома с Kir4.1 + Na/K-АТФазой
            axons_.push_back({soma_id, soma_pos, {0,0,0}, 0, 0, 0, 0.0f, {}, 0, SegmentType::SOMA});
            break;
        case TadpoleNeuronType::RB: {
            // Ростральная ветвь: первый сегмент от ПОВЕРХНОСТИ сомы
            grow_dir = {nt.lr_side * 0.3f, 0.1f, 0.8f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r,
                         soma_pos.y + grow_dir.y * soma_r,
                         soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 8; k++) {  // ~300μm рострально
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad, -70.0f, prev);
                uint32_t seg_id = gr.seg_id;
                Vec3 tip = gr.tip;
                prev = seg_id;
                base = tip;
                n_axon_segs++;
            }
            // Каудальная ветвь (~900μm)
            grow_dir = {nt.lr_side * 0.3f, -0.1f, -1.0f};
            base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            prev = soma_id;
            for (int k = 0; k < 22; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad, -70.0f, prev);
                uint32_t seg_id = gr.seg_id;
                Vec3 tip = gr.tip;
                prev = seg_id;
                base = tip;
                n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::dIN: {
            grow_dir = {nt.lr_side * 0.5f, -0.2f, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 20; k++) {  // ~800μm каудально
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad, -70.0f, prev);
                uint32_t seg_id = gr.seg_id;
                Vec3 tip = gr.tip;
                prev = seg_id;
                base = tip;
                n_axon_segs++;
            }
            // Дендриты: 2×30μm = 60μm (DV-охват 50-80μm)
            float dlen = params_.dendrite_seg_length;
            grow_dir = {nt.lr_side * 0.5f, 0.3f, 0.8f};
            base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            prev = soma_id;
            for (int k = 0; k < 2; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * dlen, base.y + grow_dir.y * dlen, base.z + grow_dir.z * dlen}, grow_dir, dlen, SegmentType::DENDRITE, params_.dendrite_radius, -67.0f, prev);
                uint32_t seg_id = gr.seg_id;
                Vec3 tip = gr.tip;
                prev = seg_id;
                base = tip;
                n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::cIN: {
            // Пересечение средней линии (~30-50μm, 2 сегмента)
            grow_dir = {-nt.lr_side * 1.5f, 0, 0};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t crossing_last = soma_id;
            for (int k = 0; k < 2; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len * 0.7f, base.y + 0.1f * seg_len, base.z + grow_dir.z * seg_len * 0.7f}, grow_dir, seg_len * 0.7f, SegmentType::AXON, seg_rad, -70.0f, crossing_last);
                uint32_t seg_id = gr.seg_id;
                Vec3 tip = gr.tip;
                crossing_last = seg_id;
                base = tip;
                n_axon_segs++;
            }
            // Каудально после перекрёста (~600μm)
            grow_dir = {0, -0.2f, -1.0f};
            uint32_t prev = crossing_last;
            for (int k = 0; k < 15; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad, -70.0f, prev);
                uint32_t seg_id = gr.seg_id;
                Vec3 tip = gr.tip;
                prev = seg_id;
                base = tip;
                n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::mn: {
            // Вентральный выход
            grow_dir = {0, -1.0f, 0.5f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t ventral_last = soma_id;
            for (int k = 0; k < 2; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad, -70.0f, ventral_last);
                uint32_t seg_id = gr.seg_id;
                Vec3 tip = gr.tip;
                ventral_last = seg_id;
                base = tip;
                n_axon_segs++;
            }
            // Каудально вдоль миотома (~400μm)
            grow_dir = {0, -0.5f, -1.0f};
            uint32_t prev = ventral_last;
            for (int k = 0; k < 10; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad, -70.0f, prev);
                uint32_t seg_id = gr.seg_id;
                Vec3 tip = gr.tip;
                prev = seg_id;
                base = tip;
                n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::aIN: {
            // Восходящий аксон (рострально, ипсилатерально)
            grow_dir = {nt.lr_side * 0.4f, -0.1f, 0.8f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 12; k++) {  // ~480μm рострально
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad, -70.0f, prev);
                uint32_t seg_id = gr.seg_id;
                Vec3 tip = gr.tip;
                prev = seg_id;
                base = tip;
                n_axon_segs++;
            }
            // Короткая каудальная ветвь
            grow_dir = {nt.lr_side * 0.2f, -0.1f, -1.0f};
            base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            prev = soma_id;
            for (int k = 0; k < 4; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad, -70.0f, prev);
                uint32_t seg_id = gr.seg_id;
                Vec3 tip = gr.tip;
                prev = seg_id;
                base = tip;
                n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::dlc_MHR: {
            // Длинная нисходящая проекция в спинной мозг
            grow_dir = {nt.lr_side * 0.2f, -0.15f, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 25; k++) {  // ~1000μm каудально
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad, -70.0f, prev);
                uint32_t seg_id = gr.seg_id;
                Vec3 tip = gr.tip;
                prev = seg_id;
                base = tip;
                n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::HYPOTHALAMIC: {
            grow_dir = {nt.lr_side * 0.3f, -0.3f, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 5; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad * 0.8f, -70.0f, prev);
                uint32_t seg_id = gr.seg_id;
                Vec3 tip = gr.tip;
                prev = seg_id;
                base = tip;
                n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::SER: {
            // Короткая каудальная проекция к dIN (ростральный ствол)
            grow_dir = {nt.lr_side * 0.3f, -0.2f, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 3; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad * 0.7f, -70.0f, prev);
                prev = gr.seg_id; base = gr.tip; n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::AVOID: {
            // Длинная нисходящая проекция (escape-командный нейрон, как dlc_MHR)
            grow_dir = {nt.lr_side * 0.2f, -0.15f, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 15; k++) {  // ~600μm каудально
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad, -70.0f, prev);
                uint32_t seg_id = gr.seg_id; Vec3 tip = gr.tip;
                prev = seg_id; base = tip; n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::PINEAL: {
            grow_dir = {0, -0.3f, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 4; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad * 0.8f, -70.0f, prev);
                prev = gr.seg_id; base = gr.tip; n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::TECTUM: {
            grow_dir = {0, -0.5f, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 6; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad, -70.0f, prev);
                prev = gr.seg_id; base = gr.tip; n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::TECTUM_GABA: {
            grow_dir = {0, -0.5f, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 6; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad, -70.0f, prev);
                prev = gr.seg_id; base = gr.tip; n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::LL: {
            float lr_sign = (nt.lr_side < 0) ? -1.0f : 1.0f;
            grow_dir = {lr_sign * 0.3f, 0, -0.95f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 3; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad * 0.7f, -70.0f, prev);
                prev = gr.seg_id; base = gr.tip; n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::ORN: {
            // Короткий аксон к обонятельной луковице → гипоталамус
            grow_dir = {0, 0, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 3; k++) {  // 3 сегмента — достать до HYPO
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad * 0.8f, -70.0f, prev);
                prev = gr.seg_id; base = gr.tip; n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::AUDITORY_SENSOR: {
            // Короткий аксон к стволу → dIN (аудиотаксис)
            grow_dir = {nt.lr_side * 0.3f, -0.2f, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 4; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad * 0.7f, -70.0f, prev);
                prev = gr.seg_id; base = gr.tip; n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::OTOLITH: {
            // Короткие аксоны к стволу → dIN/mn (постуральный контроль)
            grow_dir = {nt.lr_side * 0.2f, -0.4f, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 4; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad * 0.7f, -70.0f, prev);
                prev = gr.seg_id; base = gr.tip; n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::ELECTRORECEPTOR: {
            // Короткие аксоны к стволу → dIN/cIN (ориентация на источник поля)
            grow_dir = {nt.lr_side * 0.5f, -0.2f, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 4; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad * 0.7f, -70.0f, prev);
                prev = gr.seg_id; base = gr.tip; n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::MAGNETORECEPTOR: {
            // Короткие аксоны к стволу → dIN/PINEAL/HYPOTHALAMIC (компасная навигация)
            grow_dir = {nt.lr_side * 0.3f, -0.3f, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 4; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad * 0.7f, -70.0f, prev);
                prev = gr.seg_id; base = gr.tip; n_axon_segs++;
            }
            break;
        }
        case TadpoleNeuronType::DS_IN: {
            // Минимальный аксон: DS_IN — тормозной интернейрон LL, локальные связи
            grow_dir = {0, 0, -1.0f};
            Vec3 base = {soma_pos.x + grow_dir.x * soma_r, soma_pos.y + grow_dir.y * soma_r, soma_pos.z + grow_dir.z * soma_r};
            uint32_t prev = soma_id;
            for (int k = 0; k < 2; k++) {
                auto gr = grow_one_segment(base, {base.x + grow_dir.x * seg_len, base.y + grow_dir.y * seg_len, base.z + grow_dir.z * seg_len}, grow_dir, seg_len, SegmentType::AXON, seg_rad * 0.5f, -70.0f, prev);
                prev = gr.seg_id; base = gr.tip; n_axon_segs++;
            }
            break;
        }
        default: break;  // COUNT и будущие типы
        }

        // Запись в шаблон аксона
        AxonTemplate at;
        at.soma_segment_id = soma_id;
        at.start_pos = soma_pos;
        at.growth_direction = grow_dir;
        at.segment_length = seg_len;
        at.segment_radius = seg_rad;
        at.num_segments = n_axon_segs;
        at.branch_probability = (nt.type == TadpoleNeuronType::RB) ? 0.3f :
                                (nt.type == TadpoleNeuronType::dIN) ? 0.15f :
                                (nt.type == TadpoleNeuronType::aIN) ? 0.08f :
                                (nt.type == TadpoleNeuronType::dlc_MHR) ? 0.12f :
                                (nt.type == TadpoleNeuronType::TECTUM) ? 0.2f :
                                (nt.type == TadpoleNeuronType::LL) ? 0.05f : 0.1f;
        at.seg_type = SegmentType::AXON;
        axons_.push_back(at);
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// ПРАВИЛО 4: Физические барьеры
// ═══════════════════════════════════════════════════════════════════════════════
Vec3 TadpoleDevelop::apply_barriers(Vec3 pos, Vec3 dir) {
    Vec3 result = pos;

    // Floor plate: y < 3 мкм — мягкое отражение
    if (result.y < 3.0f) result.y = 3.0f + (3.0f - result.y) * 0.5f;
    // Roof plate: y > 97 мкм
    if (result.y > 97.0f) result.y = 97.0f - (result.y - 97.0f) * 0.5f;
    // Notochord: |x| < 3 && y < 8 — мягкое отталкивание
    if (fabsf(result.x) < 3.0f && result.y < 8.0f) {
        float push = (result.x >= 0) ? 3.0f - result.x : -3.0f - result.x;
        result.x += push * 0.8f;
    }

    return result;
}

// ═══════════════════════════════════════════════════════════════════════════════
// ПРАВИЛО 5: Ветвление аксонов (коллатерали) + дендриты от сомы
// ═══════════════════════════════════════════════════════════════════════════════
void TadpoleDevelop::branch_axons() {
    int seg_count = (int)model_.segments.size();
    for (int i = 0; i < seg_count; i++) {
        // Не обрабатываем сегменты, созданные в этом же цикле (избегаем рекурсии)
        if (i >= seg_count) break;
        auto& seg = model_.segments[i];
        if (seg.type != SegmentType::AXON) continue;

        // Вероятность коллатерали зависит от DV-позиции сомы
        float branch_p = 0.0f;
        int chain_len = 0;
        if (seg.position.y > 85.0f)       { branch_p = 0.25f; chain_len = 2; }  // RB
        else if (seg.position.y > 60.0f)  { branch_p = 0.12f; chain_len = 2; }  // dIN
        else if (seg.position.y > 35.0f)  { branch_p = 0.08f; chain_len = 2; }  // cIN
        else                               { branch_p = 0.04f; chain_len = 1; }  // mn

        if (random_float(0, 1.0f) < branch_p) {
            current_neuron_id_ = seg.neuron_id;

            // Начало коллатерали: от середины родительского сегмента
            float mid_x = seg.position.x + seg.direction.x * seg.length * 0.5f;
            float mid_y = seg.position.y + seg.direction.y * seg.length * 0.5f;
            float mid_z = seg.position.z + seg.direction.z * seg.length * 0.5f;

            // Направление: перпендикуляр к родителю
            Vec3 perp = {seg.direction.y, -seg.direction.x, 0};  // XY-перпендикуляр
            float plen = sqrtf(perp.x*perp.x + perp.y*perp.y + perp.z*perp.z);
            if (plen < 0.1f) perp = {0, 0, 1};  // fallback
            else { perp.x /= plen; perp.y /= plen; perp.z /= plen; }

            // Случайный знак + небольшой Z-наклон
            float sign = (random_float(0,1) < 0.5f) ? 1.0f : -1.0f;
            Vec3 collat_dir = {perp.x * sign * 0.7f + seg.direction.x * 0.3f,
                               perp.y * sign * 0.7f + seg.direction.y * 0.3f,
                               seg.direction.z * 0.5f + (random_float(0,1)-0.5f) * 0.3f};
            float dlen = sqrtf(collat_dir.x*collat_dir.x + collat_dir.y*collat_dir.y + collat_dir.z*collat_dir.z);
            collat_dir.x /= dlen; collat_dir.y /= dlen; collat_dir.z /= dlen;

            // Цепочка сегментов коллатерали (аксонная, не дендритная!)
            float collat_len = params_.axon_segment_length * 0.6f;
            float collat_rad = params_.axon_radius * 0.8f;
            Vec3 base = {mid_x, mid_y, mid_z};
            uint32_t prev = seg.id;
            for (int k = 0; k < chain_len; k++) {
                auto gr = grow_one_segment(base, {base.x + collat_dir.x * collat_len, base.y + collat_dir.y * collat_len, base.z + collat_dir.z * collat_len}, collat_dir, collat_len, SegmentType::AXON, collat_rad, -70.0f, prev);
                uint32_t cid = gr.seg_id;
                Vec3 tip = gr.tip;
                prev = cid;
                base = tip;
                // Лёгкий изгиб для естественного вида
                collat_dir.x += random_float(-0.08f, 0.08f);
                collat_dir.y += random_float(-0.08f, 0.08f);
                dlen = sqrtf(collat_dir.x*collat_dir.x + collat_dir.y*collat_dir.y + collat_dir.z*collat_dir.z);
                collat_dir.x /= dlen; collat_dir.y /= dlen; collat_dir.z /= dlen;
            }
        }
    }

    // Добавляем дендриты от сом (кроме dIN, у которых уже есть)
    // Важно: собираем ID сом ДО цикла, т.к. create_segment модифицирует model_.segments!
    std::vector<uint32_t> soma_ids;
    for (auto& seg : model_.segments) {
        if (seg.type == SegmentType::SOMA) {
            soma_ids.push_back(seg.id);
        }
    }
    for (size_t si = 0; si < soma_ids.size() && si < neurons_.size(); si++) {
        uint32_t soma_id = soma_ids[si];
        TadpoleNeuronType nt_type = neurons_[si].type;
        if (nt_type == TadpoleNeuronType::RB) continue;  // RB: нет дендритов
        if (nt_type == TadpoleNeuronType::dIN) continue;  // уже имеют дендриты

        // Найти сегмент сомы по ID через индекс (O(1))
        SegmentSnapshot* soma_seg = nullptr;
        auto som_it = seg_index_.find(soma_id);
        if (som_it != seg_index_.end() && som_it->second < model_.segments.size())
            soma_seg = &model_.segments[som_it->second];
        if (!soma_seg) continue;
        // Кэшируем до push_back — grow_one_segment реаллоцирует model_.segments!
        uint32_t cached_neuron_id = soma_seg->neuron_id;
        uint32_t cached_soma_id = soma_seg->id;
        float cached_radius = soma_seg->radius;
        Vec3 cached_pos = soma_seg->position;

        current_neuron_id_ = cached_neuron_id;
        if (nt_type == TadpoleNeuronType::RB) continue;  // RB: нет дендритов
        if (nt_type == TadpoleNeuronType::LL) continue;  // LL: нет дендритов (биполярные)
        if (nt_type == TadpoleNeuronType::ORN) continue; // ORN: нет дендритов (биполярные обонятельные)
        if (nt_type == TadpoleNeuronType::SER) continue; // SER: нет дендритов (гипоталамический интернейрон)
        if (nt_type == TadpoleNeuronType::AVOID) continue; // AVOID: нет дендритов (командный нейрон)
        if (nt_type == TadpoleNeuronType::AUDITORY_SENSOR) continue; // AUDITORY: нет дендритов (сенсорный нейрон)
        if (nt_type == TadpoleNeuronType::OTOLITH) continue; // OTOLITH: нет дендритов (сенсорный нейрон)
        if (nt_type == TadpoleNeuronType::SEMICIRCULAR) continue; // SEMICIRCULAR: нет дендритов (сенсорный нейрон)
        if (nt_type == TadpoleNeuronType::ELECTRORECEPTOR) continue; // ELECTRORECEPTOR: нет дендритов (сенсорный нейрон)
        if (nt_type == TadpoleNeuronType::MAGNETORECEPTOR) continue; // MAGNETORECEPTOR: нет дендритов (сенсорный нейрон)
        if (nt_type == TadpoleNeuronType::GLIA_RADIAL) continue; // Глия: нет дендритов
        int n_dend = (nt_type == TadpoleNeuronType::dIN) ? 3 :
                     (nt_type == TadpoleNeuronType::cIN) ? 1 :
                     (nt_type == TadpoleNeuronType::mn) ? 2 :
                     (nt_type == TadpoleNeuronType::TECTUM) ? 2 : 1;
        float dend_len = params_.dendrite_seg_length;
        float dend_rad = params_.dendrite_radius;

        for (int d = 0; d < n_dend; d++) {
            // Дендрит от сомы в дорсальном/ростральном направлении
            float angle = random_float(0, 2.0f * 3.14159f);
            Vec3 dend_dir = {cosf(angle) * 0.5f, 0.6f + random_float(-0.2f, 0.2f), sinf(angle) * 0.5f};
            float dlen2 = sqrtf(dend_dir.x*dend_dir.x + dend_dir.y*dend_dir.y + dend_dir.z*dend_dir.z);
            dend_dir.x /= dlen2; dend_dir.y /= dlen2; dend_dir.z /= dlen2;

            // Цепочка из 1-2 дендритных сегментов от ПОВЕРХНОСТИ сомы
            Vec3 base = {cached_pos.x + dend_dir.x * cached_radius,
                         cached_pos.y + dend_dir.y * cached_radius,
                         cached_pos.z + dend_dir.z * cached_radius};
            uint32_t prev = cached_soma_id;
            int dchain = (random_float(0,1) < 0.4f) ? 2 : 1;
            for (int k = 0; k < dchain; k++) {
                auto gr = grow_one_segment(base, {base.x + dend_dir.x * dend_len, base.y + dend_dir.y * dend_len, base.z + dend_dir.z * dend_len}, dend_dir, dend_len, SegmentType::DENDRITE, dend_rad, -67.0f, prev);
                uint32_t did = gr.seg_id;
                Vec3 tip = gr.tip;
                prev = did;
                base = tip;
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// ПРАВИЛО 6: Синаптогенез
// ═══════════════════════════════════════════════════════════════════════════════
void TadpoleDevelop::form_synapses() {
    int n_segs = (int)model_.segments.size();

    // neuron_id → тип нейрона (O(n) вместо O(n²) spatial search)
    std::unordered_map<uint32_t, TadpoleNeuronType> neuron_type_map;
    int soma_idx = 0;
    for (int i = 0; i < n_segs; i++) {
        if (model_.segments[i].type == SegmentType::SOMA && soma_idx < (int)neurons_.size()) {
            neuron_type_map[model_.segments[i].neuron_id] = neurons_[soma_idx].type;
            soma_idx++;
        }
    }
    // Для несомовых сегментов: neuron_id уже задан при создании
    std::vector<TadpoleNeuronType> seg_neuron_type(n_segs);
    for (int i = 0; i < n_segs; i++) {
        auto it = neuron_type_map.find(model_.segments[i].neuron_id);
        seg_neuron_type[i] = (it != neuron_type_map.end()) ? it->second : TadpoleNeuronType::RB;
    }

    // Предварительно разделяем сегменты на AXON и POST (SOMA/DENDRITE)
    std::vector<int> axon_idx, post_idx;
    axon_idx.reserve(n_segs);
    post_idx.reserve(n_segs);
    for (int i = 0; i < n_segs; i++) {
        if (model_.segments[i].type == SegmentType::AXON)
            axon_idx.push_back(i);
        else if (model_.segments[i].type == SegmentType::SOMA ||
                 model_.segments[i].type == SegmentType::DENDRITE)
            post_idx.push_back(i);
    }

    // Для каждой пары (pre=AXON, post=SOMA/DENDRITE): проверка расстояния и вероятности
    int total_axons = (int)axon_idx.size();
    int poll_counter = 0, axons_processed = 0;
    int last_pct = 25;

    for (int ai = 0; ai < total_axons; ai++) {
        int i = axon_idx[ai];
        TadpoleNeuronType pre_type = seg_neuron_type[i];
        axons_processed++;

        if (total_axons > 0 && axons_processed % 50 == 0) {
            int pct = 25 + (axons_processed * 50) / total_axons;
            if (pct > last_pct && progress_cb_) {
                last_pct = pct;
                progress_cb_(pct, "Поиск синаптических контактов...");
            }
        }

        if (++poll_counter % 200 == 0) poll_ui();

        for (int pj : post_idx) {
            if (i == pj) continue;
            TadpoleNeuronType post_type = seg_neuron_type[pj];

            // Кэшируем ЗНАЧЕНИЯ, а не ссылки — push_back в create_synaptic_contact
            // может переаллоцировать model_.segments, инвалидируя ссылки
            float pre_x = model_.segments[i].position.x;
            float pre_y = model_.segments[i].position.y;
            float pre_z = model_.segments[i].position.z;
            uint32_t pre_id = model_.segments[i].id;
            uint32_t pre_nid = model_.segments[i].neuron_id;
            float post_x = model_.segments[pj].position.x;
            float post_y = model_.segments[pj].position.y;
            float post_z = model_.segments[pj].position.z;
            uint32_t post_id = model_.segments[pj].id;
            uint32_t post_nid = model_.segments[pj].neuron_id;

            float dx = pre_x - post_x;
            float dy = pre_y - post_y;
            float dz = pre_z - post_z;
            float dist2 = dx*dx + dy*dy + dz*dz;
            float max_dist2 = params_.synapse_radius * params_.synapse_radius;
            if (dist2 > max_dist2) continue;

            float dist = sqrtf(dist2);

            float P0 = SynapseProbMatrix::get(pre_type, post_type);
            if (P0 <= 0.0f) continue;

            float P = P0 * expf(-dist / params_.synapse_lambda);
            if (random_float(0, 1.0f) < P) {
                // Выбор типа синапса по pre→post
                ModifierType receptor = ModifierType::MOD_NT_RECEPTOR_AMPA;
                int nt_type = 0;  // Glutamate

                if (pre_type == TadpoleNeuronType::cIN) {
                    // cIN — глицинергический (тормозной)
                    receptor = ModifierType::MOD_NT_RECEPTOR_GLYCINE;
                    nt_type = 7;  // Glycine
                } else if (pre_type == TadpoleNeuronType::aIN) {
                    // aIN — GABAергический (тормозной, ипсилатеральный)
                    receptor = ModifierType::MOD_NT_RECEPTOR_GABAA;
                    nt_type = 1;  // GABA
                }

                // CPG fix: cIN→cIN глицин деполяризует при Vm>ECl → positive feedback
                // Взаимное торможение cIN-популяций создаёт синхронизацию вместо альтернации
                if (pre_type == TadpoleNeuronType::cIN && post_type == TadpoleNeuronType::cIN) continue;

                float weight = 0.5f + random_float(0, 0.5f);

                // Создаём PRE/POSTSYNAPSE сегменты
                auto contact = create_synaptic_contact(pre_id, post_id, pre_nid, post_nid);

                // Gap junctions между dIN↔dIN (cIN↔cIN отключены — CPG fix)
                if (pre_type == TadpoleNeuronType::dIN && post_type == TadpoleNeuronType::dIN) {
                    if (random_float(0, 1.0f) < 0.5f) {
                        // Химический синапс через PRE/POST
                        SynapseSnapshot syn;
                        syn.id = next_id_++;
                        syn.pre_id = contact.pre_syn_id;
                        syn.post_id = contact.post_syn_id;
                        syn.type = SynapseType::CHEMICAL;
                        syn.weight = weight;
                        syn.delay = 1.0f;
                        if (syn.post_receptor_count < MAX_POST_RECEPTORS) {
                            syn.post_receptors[syn.post_receptor_count].type = static_cast<uint8_t>(receptor);
                            syn.post_receptors[syn.post_receptor_count].density = weight;
                            syn.post_receptor_count++;
                            // NMDA: усиленный — держит деполяризацию между PIR-циклами
                            if (syn.post_receptor_count < MAX_POST_RECEPTORS) {
                                syn.post_receptors[syn.post_receptor_count].type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_NMDA);
                                syn.post_receptors[syn.post_receptor_count].density = weight * 1.5f;
                                syn.post_receptor_count++;
                            }
                            // GABA-B: только для GABAergic (aIN→dIN). Глицин НЕ активирует GABA-B.
                            // Био-корректно: глубокая гиперполяризация для PIR достигается через
                            // увеличенный глициновый вес + tau_clearance, не через GABA-B на глицине.
                            if (pre_type == TadpoleNeuronType::aIN && syn.post_receptor_count < MAX_POST_RECEPTORS) {
                                syn.post_receptors[syn.post_receptor_count].type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_GABAB);
                                syn.post_receptors[syn.post_receptor_count].density = weight * 1.2f;
                                syn.post_receptor_count++;
                            }
                        }
                        syn.cleft_nt[nt_type] = 1.0f;
                        syn.pre_area = 1.5f;  // фиксированная площадь синаптического контакта (~0.1 μm² × 15)
                        syn.post_area = 1.5f;  // фиксированная площадь синаптического контакта (~0.1 μm² × 15)
                        model_.synapses.push_back(syn);
                        total_synapses_++;
                    } else {
                        // Electrical synapse через PRE/POST
                        SynapseSnapshot syn;
                        syn.id = next_id_++;
                        syn.pre_id = contact.pre_syn_id;
                        syn.post_id = contact.post_syn_id;
                        syn.type = SynapseType::ELECTRICAL;
                        syn.weight = weight * 0.3f;
                        syn.delay = 2.0f + random_float(0, 3.0f);  // 2-5 ms
                        syn.pre_area = 1.5f;  // фиксированная площадь синаптического контакта (~0.1 μm² × 15)
                        syn.post_area = 1.5f;  // фиксированная площадь синаптического контакта (~0.1 μm² × 15)
                        model_.synapses.push_back(syn);
                        total_synapses_++;
                    }
                } else {
                    // Химический синапс через PRE/POST
                    SynapseSnapshot syn;
                    syn.id = next_id_++;
                    syn.pre_id = contact.pre_syn_id;
                    syn.post_id = contact.post_syn_id;
                    syn.type = SynapseType::CHEMICAL;
                    syn.weight = weight;
                    syn.delay = 1.0f;
                    if (syn.post_receptor_count < MAX_POST_RECEPTORS) {
                        syn.post_receptors[syn.post_receptor_count].type = static_cast<uint8_t>(receptor);
                        syn.post_receptors[syn.post_receptor_count].density = weight;
                        syn.post_receptor_count++;
                    }
                    syn.cleft_nt[nt_type] = 1.0f;
                    syn.pre_area = 1.5f;  // фиксированная площадь синаптического контакта (~0.1 μm² × 15)
                    syn.post_area = 1.5f;  // фиксированная площадь синаптического контакта (~0.1 μm² × 15)
                    model_.synapses.push_back(syn);
                    total_synapses_++;
                }
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// ПРАВИЛО 7: Назначение STDP и консолидации
// ═══════════════════════════════════════════════════════════════════════════════
void TadpoleDevelop::assign_plasticity() {
    if (!params_.enable_stdp && !params_.enable_consolidation) return;

    // Строим карту segment_id → TadpoleNeuronType
    std::map<uint32_t, TadpoleNeuronType> seg_type_map;
    int soma_idx = 0;
    for (auto& seg : model_.segments) {
        if (seg.type == SegmentType::SOMA && soma_idx < (int)neurons_.size()) {
            seg_type_map[seg.id] = neurons_[soma_idx].type;
            soma_idx++;
        }
    }
    // Пропагируем тип нейрона на все его сегменты
    std::map<uint32_t, TadpoleNeuronType> neuron_type_map;
    for (auto& seg : model_.segments) {
        if (seg.type == SegmentType::SOMA) continue;
        // Ищем сому того же нейрона
        for (auto& soma_seg : model_.segments) {
            if (soma_seg.type == SegmentType::SOMA && soma_seg.neuron_id == seg.neuron_id) {
                auto it = seg_type_map.find(soma_seg.id);
                if (it != seg_type_map.end()) {
                    neuron_type_map[seg.id] = it->second;
                }
                break;
            }
        }
    }

    for (auto& syn : model_.synapses) {
        if (syn.type != SynapseType::CHEMICAL) continue;

        // Определяем тип pre-нейрона
        auto it = neuron_type_map.find(syn.pre_id);
        if (it == neuron_type_map.end()) {
            // Фолбек: поиск по соме
            auto sit = seg_type_map.find(syn.pre_id);
            if (sit != seg_type_map.end()) it = sit;
            else continue;
        }
        TadpoleNeuronType pre_type = it->second;

        bool is_glutamatergic = (pre_type == TadpoleNeuronType::dIN ||
                                  pre_type == TadpoleNeuronType::RB ||
                                  pre_type == TadpoleNeuronType::dlc_MHR ||
                                  pre_type == TadpoleNeuronType::HYPOTHALAMIC ||
                                  pre_type == TadpoleNeuronType::PINEAL ||
                                  pre_type == TadpoleNeuronType::TECTUM ||
                                  pre_type == TadpoleNeuronType::LL ||
                                  pre_type == TadpoleNeuronType::OTOLITH ||
                                  pre_type == TadpoleNeuronType::SEMICIRCULAR ||
                                  pre_type == TadpoleNeuronType::ELECTRORECEPTOR ||
                                  pre_type == TadpoleNeuronType::MAGNETORECEPTOR);

        if (is_glutamatergic && params_.enable_stdp) {
            // STDP: CaMKII + Calcineurin + L-type Ca на пост-сегмент
            SegmentSnapshot* post_seg = nullptr;
            for (auto& seg : model_.segments) {
                if (seg.id == syn.post_id) { post_seg = &seg; break; }
            }
            if (post_seg && post_seg->type != SegmentType::AXON) {
                post_seg->add_modifier(ModifierType::MOD_CAMKII, 0.3f);
                post_seg->add_modifier(ModifierType::MOD_CALCINEURIN, 0.3f);
                post_seg->add_modifier(ModifierType::MOD_CA_L_TYPE, 0.2f);
            }
        }

        // Bio-enrichment: endocannabinoid retrograde signaling (eCB synthesis on post-segment)
        if (params_.enable_stdp) {
            SegmentSnapshot* post_seg = nullptr;
            for (auto& seg : model_.segments) {
                if (seg.id == syn.post_id) { post_seg = &seg; break; }
            }
            if (post_seg && post_seg->type != SegmentType::AXON) {
                post_seg->add_modifier(ModifierType::MOD_ECB_SYNTHESIS, 0.15f);
            }
        }

        if (params_.enable_consolidation) {
            SegmentSnapshot* post_seg = nullptr;
            for (auto& seg : model_.segments) {
                if (seg.id == syn.post_id) { post_seg = &seg; break; }
            }
            if (post_seg && post_seg->type != SegmentType::AXON) {
                post_seg->add_modifier(ModifierType::MOD_MAPK_ERK, 0.2f);
                post_seg->add_modifier(ModifierType::MOD_IKK_NFKB, 0.2f);
                post_seg->add_modifier(ModifierType::MOD_MTORC1, 0.2f);
                post_seg->add_modifier(ModifierType::MOD_PROTEIN_SYNTH, 0.15f);
                post_seg->add_modifier(ModifierType::MOD_COFILIN, 0.15f);
                post_seg->add_modifier(ModifierType::MOD_MMP9, 0.15f);
            }
        }
    }

    // Soma-level gene expression modifiers (all neurons, when consolidation enabled)
    if (params_.enable_consolidation) {
        for (auto& seg : model_.segments) {
            if (seg.type != SegmentType::SOMA) continue;
            bool has_creb = false;
            for (int m = 0; m < seg.modifier_count; m++)
                if (seg.modifiers[m].mod_type() == ModifierType::MOD_NB_CREB_TRANSCRIPTION)
                    { has_creb = true; break; }
            if (!has_creb) {
                seg.add_modifier(ModifierType::MOD_NB_CREB_TRANSCRIPTION, 0.12f);
                seg.add_modifier(ModifierType::MOD_NB_SOMA_THERMAL, 0.1f);
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// ТЕСТ: проверка целостности сгенерированной сети
// ═══════════════════════════════════════════════════════════════════════════════
static void run_integrity_tests(NetworkModel& model) {
    printf("[TEST] === ЗАПУСК ТЕСТОВ ЦЕЛОСТНОСТИ ===\n");

    // Строим карты (unordered_map — O(1) вместо O(log n))
    std::unordered_map<uint32_t, int> conn_count;
    std::unordered_map<uint32_t, std::vector<uint32_t>> adj;
    for (auto& c : model.connections) {
        conn_count[c.segment_a]++;
        conn_count[c.segment_b]++;
        adj[c.segment_a].push_back(c.segment_b);
        adj[c.segment_b].push_back(c.segment_a);
    }

    // Быстрый поиск сегмента по ID (единоразово строим индекс)
    std::unordered_map<uint32_t, SegmentSnapshot*> seg_by_id;
    for (auto& seg : model.segments) seg_by_id[seg.id] = &seg;

    // Тест 1: нет сегментов-сирот (0 связей у не-сомы)
    printf("[TEST] 1. Поиск сегментов-сирот (0 связей)...\n");
    int orphans = 0;
    for (auto& seg : model.segments) {
        if (conn_count[seg.id] == 0) {
            if (seg.type != SegmentType::SOMA) {
                if (orphans < 10) printf("[TEST]   СИРОТА seg #%u type=%d neuron=%u pos=(%.0f,%.0f,%.0f)\n",
                       seg.id, (int)seg.type, seg.neuron_id, seg.position.x, seg.position.y, seg.position.z);
                orphans++;
            }
        }
    }
    printf("[TEST]   Всего сирот (не-сома): %d / %zu\n", orphans, model.segments.size());

    // Тест 2: связность внутри нейрона — все сегменты нейрона должны быть в одной компоненте связности
    printf("[TEST] 2. Проверка связности нейронов...\n");
    int broken_neurons = 0;
    for (auto& ni : model.neurons) {
        // Собираем все сегменты этого нейрона
        std::set<uint32_t> neuron_segs;
        for (size_t s = ni.segment_start; s < ni.segment_start + ni.segment_count && s < model.segments.size(); s++) {
            neuron_segs.insert(model.segments[s].id);
        }
        if (neuron_segs.size() <= 1) continue;  // нейрон из одного сегмента — ок

        // BFS от первого сегмента
        uint32_t start = *neuron_segs.begin();
        std::set<uint32_t> visited;
        std::vector<uint32_t> queue = {start};
        visited.insert(start);
        while (!queue.empty()) {
            uint32_t v = queue.back(); queue.pop_back();
            for (uint32_t nb : adj[v]) {
                if (neuron_segs.count(nb) && !visited.count(nb)) {
                    visited.insert(nb);
                    queue.push_back(nb);
                }
            }
        }

        if (visited.size() < neuron_segs.size()) {
            if (broken_neurons < 5) {
                printf("[TEST]   РАЗОРВАН нейрон %u: %zu/%zu сегментов в главной компоненте\n",
                       ni.id, visited.size(), neuron_segs.size());
                // Показать оторванные
                int shown = 0;
                for (uint32_t sid : neuron_segs) {
                    if (!visited.count(sid) && shown < 3) {
                        auto it = seg_by_id.find(sid);
                        if (it != seg_by_id.end()) printf("[TEST]     seg #%u type=%d pos=(%.0f,%.0f,%.0f) conns=%d\n",
                               sid, (int)it->second->type, it->second->position.x, it->second->position.y, it->second->position.z, conn_count[sid]);
                        shown++;
                    }
                }
            }
            broken_neurons++;
        }
    }
    printf("[TEST]   Нейронов с разорванной связностью: %d / %zu\n", broken_neurons, model.neurons.size());

    // Тест 3: визуальная близость — концы соединённых сегментов должны быть рядом
    // Проверяем ТОЛЬКО внутринейронные геометрические соединения:
    // SOMA→DENDRITE/AXON и DENDRITE/AXON→следующий в цепи.
    // PRE/POSTSYNAPSE пропускаются — это синаптические элементы, размещаемые
    // в точке контакта (не часть геометрической цепи нейрона).
    // Межнейронные (синапсы, CPG, глия) — легитимно на расстоянии.
    printf("[TEST] 3. Проверка визуальной близости соединённых сегментов...\n");
    int distant_pairs = 0;
    for (auto& conn : model.connections) {
        auto it_a = seg_by_id.find(conn.segment_a);
        auto it_b = seg_by_id.find(conn.segment_b);
        if (it_a == seg_by_id.end() || it_b == seg_by_id.end()) continue;
        auto* sa = it_a->second;
        auto* sb = it_b->second;
        if (sa->neuron_id != sb->neuron_id) continue;
        if (sa->type == SegmentType::PRESYNAPSE || sa->type == SegmentType::POSTSYNAPSE) continue;
        if (sb->type == SegmentType::PRESYNAPSE || sb->type == SegmentType::POSTSYNAPSE) continue;
        float ax = sa->position.x + sa->direction.x * sa->length;
        float ay = sa->position.y + sa->direction.y * sa->length;
        float az = sa->position.z + sa->direction.z * sa->length;
        float d_ab = sqrtf((ax-sb->position.x)*(ax-sb->position.x) + (ay-sb->position.y)*(ay-sb->position.y) + (az-sb->position.z)*(az-sb->position.z));
        float d_aa = sqrtf((sa->position.x-sb->position.x)*(sa->position.x-sb->position.x) + (sa->position.y-sb->position.y)*(sa->position.y-sb->position.y) + (sa->position.z-sb->position.z)*(sa->position.z-sb->position.z));
        float max_gap = fmaxf(sa->length, sb->length) * 2.0f;
        if (d_ab > max_gap && d_aa > max_gap) {
            if (distant_pairs < 10) printf("[TEST]   ДАЛЕКО: seg #%u → #%u gap_ab=%.0f gap_aa=%.0f (max=%.0f)\n",
                   conn.segment_a, conn.segment_b, d_ab, d_aa, max_gap);
            distant_pairs++;
        }
    }
    printf("[TEST]   Визуально далёких пар: %d / %zu\n", distant_pairs, model.connections.size());

    printf("[TEST] === ТЕСТЫ ЗАВЕРШЕНЫ ===\n");
    if (orphans == 0 && broken_neurons == 0 && distant_pairs == 0) {
        printf("[TEST] ✓ ВСЕ ПРОВЕРКИ ПРОЙДЕНЫ\n");
    } else {
        printf("[TEST] ✗ НАЙДЕНЫ ПРОБЛЕМЫ: сирот=%d разрывов=%d далёких=%d\n",
               orphans, broken_neurons, distant_pairs);
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// ГЛАВНАЯ ТОЧКА ВХОДА
// ═══════════════════════════════════════════════════════════════════════════════
NetworkModel TadpoleDevelop::generate_connectome() {
    model_ = NetworkModel{};
    model_.bion_mode = 0;  // BIOLOGICAL
    // show_smooth_joints: пользователь включает через меню Вид
    model_.show_grid = true;
    next_id_ = 1;
    total_segments_ = 0;
    total_synapses_ = 0;
    neurons_.clear();
    axons_.clear();
    seg_index_.clear();

    printf("[Tadpole] Стадия: %d, сегментов спинного мозга: %d\n",
           (int)params_.stage, segments_for_stage(params_.stage));

    // 1. Размещение клеток (быстро: создание шаблонов нейронов)
    if (progress_cb_) progress_cb_(0, "Размещение клеток...");
    differentiate_neurons();
    poll_ui();
    printf("[Tadpole] Правило 1: дифференцировано %zu нейронов\n", neurons_.size());

    // Предварительная аллокация векторов под ожидаемый объём генерации
    {
        size_t N = neurons_.size();
        model_.segments.reserve(N * 80);       // сомы + аксоны + дендриты + ветки + PRE/POST
        model_.synapses.reserve(N * 25);       // вероятностные + гарантированные CPG-синапсы
        model_.connections.reserve(N * 120);   // intra-segmental + synapse contact chains + glia
    }

    // 2. Рост отростков (аксоны + дендриты по градиентам)
    if (progress_cb_) progress_cb_(5, "Рост отростков...");
    grow_axons();
    poll_ui();
    printf("[Tadpole] Правила 2+3: выращено %zu аксонов, всего %d сегментов\n",
           axons_.size(), total_segments_);

    // 3. Ветвление отростков
    if (progress_cb_) progress_cb_(20, "Ветвление отростков...");
    branch_axons();
    poll_ui();
    printf("[Tadpole] Правило 5: ветвление завершено, всего %d сегментов\n", total_segments_);

    // 4. Синаптогенез (самый долгий этап: O(N²) проверок расстояний)
    if (progress_cb_) progress_cb_(25, "Поиск синаптических контактов...");
    form_synapses();
    poll_ui();
    printf("[Tadpole] Правило 6: создано %d синапсов\n", total_synapses_);

    // 5. CPG-усиление: гарантированные перекрёстные связи
    if (progress_cb_) progress_cb_(75, "CPG-усиление...");
    int cpg_added = add_cpg_circuit();
    poll_ui();
    printf("[Tadpole] CPG: добавлено %d гарантированных связей\n", cpg_added);

    // 6. Глиальная сеть
    if (progress_cb_) progress_cb_(80, "Глиальная сеть...");
    int glial_added = add_glial_network();
    poll_ui();
    printf("[Tadpole] Глия: добавлено %d связей (EXTRA_ONLY + синцитий)\n", glial_added);

    // 7. Пластичность (STDP/консолидация)
    if (progress_cb_) progress_cb_(85, "Назначение пластичности...");
    assign_plasticity();
    poll_ui();
    printf("[Tadpole] Правило 7: STDP/консолидация назначены\n");

    // 8. Разрешение пространственных коллизий (spatial binning, 3 итерации)
    if (progress_cb_) progress_cb_(90, "Разрешение коллизий...");
    printf("[Tadpole] Разрешение коллизий...\n");
    poll_ui();

    // neuron_id → индексы сегментов (один раз)
    std::unordered_map<uint32_t, std::vector<size_t>> neuron_seg_indices;
    for (size_t k = 0; k < model_.segments.size(); k++)
        neuron_seg_indices[model_.segments[k].neuron_id].push_back(k);

    // Собираем индексы сом и считаем max_radius для grid
    std::vector<size_t> soma_indices;
    float max_soma_r = 0;
    for (size_t k = 0; k < model_.segments.size(); k++) {
        if (model_.segments[k].type == SegmentType::SOMA) {
            soma_indices.push_back(k);
            if (model_.segments[k].radius > max_soma_r)
                max_soma_r = model_.segments[k].radius;
        }
    }
    // Grid: ячейка = 2× max_min_dist = 2.5 × 2 × max_soma_r × 2 ≈ 10×max_r
    float cell_size = max_soma_r * 10.0f;
    if (cell_size < 50.0f) cell_size = 50.0f;

    auto has_modifier = [](const SegmentSnapshot& s, ModifierType mt) {
        for (int m = 0; m < s.modifier_count; m++)
            if (s.modifiers[m].type == (uint8_t)mt) return true;
        return false;
    };

    for (int iter = 0; iter < 10; iter++) {
        if (progress_cb_) {
            int pct = 90 + iter;
            progress_cb_(pct, "Разрешение коллизий...");
        }
        // Пространственная сетка: cell_key → индексы сом в этой ячейке
        std::unordered_map<uint64_t, std::vector<size_t>> grid;
        for (size_t si_idx : soma_indices) {
            auto& s = model_.segments[si_idx];
            int cx = (int)floorf(s.position.x / cell_size);
            int cy = (int)floorf(s.position.y / cell_size);
            int cz = (int)floorf(s.position.z / cell_size);
            uint64_t key = ((uint64_t)(uint32_t)cx << 42) |
                           ((uint64_t)(uint32_t)cy << 21) |
                            (uint64_t)(uint32_t)cz;
            grid[key].push_back(si_idx);
        }

        int collisions_resolved = 0;
        for (size_t si_idx : soma_indices) {
            auto& si = model_.segments[si_idx];
            int cx = (int)floorf(si.position.x / cell_size);
            int cy = (int)floorf(si.position.y / cell_size);
            int cz = (int)floorf(si.position.z / cell_size);

            // Проверяем свою ячейку и 13 соседей (половина 3×3×3 для дедупликации)
            for (int dx = 0; dx <= 1; dx++) {
            for (int dy = -1; dy <= 1; dy++) {
            for (int dz = -1; dz <= 1; dz++) {
                if (dx == 0 && dy < 0) continue;
                if (dx == 0 && dy == 0 && dz < 0) continue;
                uint64_t nkey = ((uint64_t)(uint32_t)(cx+dx) << 42) |
                                ((uint64_t)(uint32_t)(cy+dy) << 21) |
                                 (uint64_t)(uint32_t)(cz+dz);
                auto git = grid.find(nkey);
                if (git == grid.end()) continue;

                for (size_t sj_idx : git->second) {
                    auto& sj = model_.segments[sj_idx];
                    if (si.neuron_id == sj.neuron_id) continue;

                    float dx2 = si.position.x - sj.position.x;
                    float dy2 = si.position.y - sj.position.y;
                    float dz2 = si.position.z - sj.position.z;
                    float dist2 = dx2*dx2 + dy2*dy2 + dz2*dz2;
                    float min_dist = (si.radius + sj.radius) * 2.5f;
                    float min_dist2 = min_dist * min_dist;
                    if (dist2 >= min_dist2 || dist2 <= 0.0001f) continue;

                    // Сенсорные нейроны (магниторецептор) на уникальных ростральных позициях
                    // не раздвигаем — их позиция биологически фиксирована (компасная ориентация).
                    if (has_modifier(si, ModifierType::MOD_MAGNETITE_MECHANORECEPTOR) ||
                        has_modifier(sj, ModifierType::MOD_MAGNETITE_MECHANORECEPTOR))
                        continue;

                    float dist = sqrtf(dist2);
                    float push = (min_dist - dist) / dist * 0.3f;
                    float px = dx2 * push, py = dy2 * push, pz = dz2 * push;
                    auto it = neuron_seg_indices.find(sj.neuron_id);
                    if (it != neuron_seg_indices.end()) {
                        for (size_t k : it->second) {
                            model_.segments[k].position.x += px;
                            model_.segments[k].position.y += py;
                            model_.segments[k].position.z += pz;
                        }
                    }
                    collisions_resolved++;
                }
            }}}
            // Даём UI дышать каждые ~100 проверок
            if ((si_idx - soma_indices[0]) % 100 == 0) poll_ui();
        }
        if (collisions_resolved == 0) break;
    }

    // Сортировка индексов (8 байт) вместо 1692-байтных SegmentSnapshot
    if (progress_cb_) progress_cb_(96, "Сортировка сегментов...");
    poll_ui();
    {
        std::vector<size_t> sorted_idx(model_.segments.size());
        for (size_t i = 0; i < sorted_idx.size(); i++) sorted_idx[i] = i;
        std::sort(sorted_idx.begin(), sorted_idx.end(), [&](size_t a, size_t b) {
            return model_.segments[a].neuron_id < model_.segments[b].neuron_id;
        });
        std::vector<SegmentSnapshot> sorted;
        sorted.reserve(model_.segments.size());
        for (size_t idx : sorted_idx) sorted.push_back(std::move(model_.segments[idx]));
        model_.segments = std::move(sorted);
    }

    // Восстановление дерева нейронов
    if (progress_cb_) progress_cb_(98, "Индексация нейронов...");
    poll_ui();
    rebuild_neuron_tree(model_);

    // ── ЗАПУСК АВТОМАТИЧЕСКИХ ТЕСТОВ ─────────────────────────────────
    if (progress_cb_) progress_cb_(99, "Тесты целостности...");
    poll_ui();
    run_integrity_tests(model_);

    // ── ДИАГНОСТИКА ЦЕЛОСТНОСТИ НЕЙРОНОВ ──────────────────────────────
    printf("[Tadpole] === ДИАГНОСТИКА ===\n");
    printf("[Tadpole] Нейронов: %zu, сегментов: %d, связей: %zu, синапсов: %zu\n",
           model_.neurons.size(), total_segments_, model_.connections.size(), model_.synapses.size());

    // Карта: segment_id → neuron_id
    std::map<uint32_t, uint32_t> seg_to_neuron;
    for (auto& seg : model_.segments) seg_to_neuron[seg.id] = seg.neuron_id;

    // Карта: segment_id → сколько связей
    std::map<uint32_t, int> seg_conn_count;
    for (auto& c : model_.connections) {
        seg_conn_count[c.segment_a]++;
        seg_conn_count[c.segment_b]++;
    }

    // Считаем сегменты-сироты (0 связей) по каждому нейрону
    std::map<uint32_t, int> orphan_per_neuron;
    std::map<uint32_t, int> total_per_neuron;
    int total_orphans = 0;
    for (auto& seg : model_.segments) {
        total_per_neuron[seg.neuron_id]++;
        if (seg_conn_count[seg.id] == 0 && seg.type != SegmentType::SOMA) {
            orphan_per_neuron[seg.neuron_id]++;
            total_orphans++;
        }
    }

    printf("[Tadpole] Сегментов-сирот (без связей, не-сома): %d из %d (%.1f%%)\n",
           total_orphans, total_segments_, 100.0f * total_orphans / total_segments_);

    // Первые 5 нейронов с сиротами — детально
    int shown = 0;
    for (auto& [nid, count] : orphan_per_neuron) {
        if (shown >= 5) break;
        printf("[Tadpole]   Нейрон %u: %d сирот из %d сегментов\n",
               nid, count, total_per_neuron[nid]);
        // Показать первые 3 сироты
        int sshown = 0;
        for (auto& seg : model_.segments) {
            if (seg.neuron_id == nid && seg_conn_count[seg.id] == 0 && seg.type != SegmentType::SOMA) {
                printf("[Tadpole]     seg #%u type=%d pos=(%.0f,%.0f,%.0f)\n",
                       seg.id, (int)seg.type, seg.position.x, seg.position.y, seg.position.z);
                if (++sshown >= 3) break;
            }
        }
        shown++;
    }
    printf("[Tadpole] === КОНЕЦ ДИАГНОСТИКИ ===\n");

    if (progress_cb_) progress_cb_(100, "Готово");
    return model_;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Детерминированный CPG-шаблон для Build Panel
// ═══════════════════════════════════════════════════════════════════════════════
NetworkModel TadpoleDevelop::generate_cpg_template(int n_segments) {
    NetworkModel model;
    model.bion_mode = BION_MODE_BIOLOGICAL;

    uint32_t next_id = 1;
    float seg_spacing = 150.0f;
    float midline = 0.0f;
    float soma_r = 5.0f;
    float axon_r = 0.6f;
    float seg_len = 40.0f;

    // СПИСОК: neuron_id, тип, сторона
    struct CpNeuron {
        uint32_t soma_id;
        TadpoleNeuronType type;
        float lr_side; // -1 left, +1 right
        int segment_index;
        std::vector<uint32_t> axon_ids;
    };
    std::vector<CpNeuron> cp_neurons;

    auto make_soma = [&](TadpoleNeuronType t, float lr, int seg_idx, float dv) -> uint32_t {
        float x = midline + lr * 20.0f;
        float y = dv;
        float z = -seg_idx * seg_spacing;
        uint32_t id = next_id++;
        SegmentSnapshot seg;
        seg.id = id;
        seg.position = {x, y, z};
        seg.direction = {0, 1, 0};
        seg.type = SegmentType::SOMA;
        seg.length = soma_r * 2.0f;
        seg.radius = soma_r;
        // Био L/R гетерогенность: левый pacemaker (-55mV), правый follower (-75mV)
        // cpg_config.h: 20mV асимметрия обязательна для альтернации
        float vm_jitter = ((float)(rand() % 60) - 30.0f) / 10.0f;  // ±3mV
        seg.V_m = ((lr < 0) ? -55.0f : -75.0f) + vm_jitter;
        seg.prev_V_m = seg.V_m;
        seg.neuron_id = id; // каждый нейрон = уникальный ID
        // Ионы по умолчанию (как в debug_network)
        seg.intra_ions[0] = 0.015f; seg.intra_ions[1] = 0.140f;
        seg.intra_ions[2] = 0.00005f; seg.intra_ions[3] = 0.005f;
        seg.extra_ions[0] = 0.140f; seg.extra_ions[1] = 0.005f;
        seg.extra_ions[2] = 0.0012f; seg.extra_ions[3] = 0.130f;
        // Параметры из cpg_config.h (синхронизированы с Core CPG-тюнингом)
        float nak_dens = (t == TadpoleNeuronType::cIN) ? 0.05f : 0.8f;  // NAK_CIN=0.05: cIN firing через d→c AMPA, не spontaneous
        seg.add_modifier(ModifierType::MOD_AXON_NAV12, nak_dens);
        seg.add_modifier(ModifierType::MOD_PUMP_NAK, 0.3f);
        // K2P = 2.0f (cpg_config.h), ±20% стохастическая гетерогенность
        float rand_factor = 0.8f + (float)(rand() % 40) / 100.0f;  // 0.8-1.2
        float k2p = 2.0f * rand_factor;  // cpg_config.h: K2P=2.0
        seg.add_modifier(ModifierType::MOD_K2P_LEAK, k2p);
        seg.add_modifier(ModifierType::MOD_KIR_CHANNEL, 0.5f);   // ×10 scaling fix
        seg.add_modifier(ModifierType::MOD_KCC2, 0.5f);   // CPG fix: KCC2=0.5 (cpg_config.h)
        seg.add_modifier(ModifierType::MOD_NB_SOMA_ATP, 0.5f);
        seg.ATP_level = 1.0f;
        if (t == TadpoleNeuronType::dIN) {
            // Левые dIN: сильный пейсмекер (HCN×2, SK×2 для паузы)
            // Правые dIN: ведомые (слабее пейсмекер, только rebound)
            float hcn_dens  = (lr < 0) ? 0.15f : 0.04f;
            float sk_dens   = (lr < 0) ? 0.8f  : 0.3f;
            float nap_dens  = (lr < 0) ? 0.05f : 0.01f;
            seg.add_modifier(ModifierType::MOD_PIR_TTYPE_CALCIUM, 0.3f);
            seg.add_modifier(ModifierType::MOD_HCN2, hcn_dens);
            seg.add_modifier(ModifierType::MOD_SK_CHANNEL, sk_dens);
            seg.add_modifier(ModifierType::MOD_BK_CHANNEL, 0.15f);
            seg.add_modifier(ModifierType::MOD_CAV13, 0.2f);
            seg.add_modifier(ModifierType::MOD_CA_LEAK, 0.2f);
            seg.add_modifier(ModifierType::MOD_CA_BUFFER, 0.5f);
            seg.add_modifier(ModifierType::MOD_NAP_CHANNEL, nap_dens);
            seg.add_modifier(ModifierType::MOD_IONOTROPIC_CL, 0.3f);  // CPG fix: Cl⁻ leak (cpg_config.h)
            // Реполяризующие K⁺ каналы (cpg_config.h: KV42=0.4, KNA=0.25)
            seg.add_modifier(ModifierType::MOD_KV42, 0.4f);
            seg.add_modifier(ModifierType::MOD_KNA_CHANNEL, 0.25f);
        }
        if (t == TadpoleNeuronType::cIN) {
            float sk_dens = (lr < 0) ? 0.5f : 0.2f;  // левые cIN: сильнее AHP → быстрее устают
            seg.add_modifier(ModifierType::MOD_SK_CHANNEL, sk_dens);
            seg.add_modifier(ModifierType::MOD_IONOTROPIC_CL, 0.3f);  // CPG fix: Cl⁻ leak (cpg_config.h)
            seg.add_modifier(ModifierType::MOD_KV42, 0.4f);           // cpg_config.h
            seg.add_modifier(ModifierType::MOD_KNA_CHANNEL, 0.15f);   // cpg_config.h
        }
        if (t == TadpoleNeuronType::aIN) {
            seg.add_modifier(ModifierType::MOD_KV42, 0.4f);
            seg.add_modifier(ModifierType::MOD_SK_CHANNEL, 0.12f);
        }
        if (t == TadpoleNeuronType::RB) {
            seg.add_modifier(ModifierType::MOD_PIEZO2, 0.5f);
        }
        model.segments.push_back(seg);
        return id;
    };

    auto grow_axon_chain = [&](uint32_t from_id, Vec3 start, Vec3 dir, int count,
                                float rad, float len, SegmentType stype,
                                uint32_t neuron_id) -> std::vector<uint32_t> {
        std::vector<uint32_t> ids;
        Vec3 pos = start;
        uint32_t prev = from_id;
        // Найти V_m родительского сегмента чтобы избежать catastrophic gradient
        float parent_vm = -70.0f;
        for (auto& s : model.segments) { if (s.id == from_id) { parent_vm = s.V_m; break; } }
        float chain_vm = parent_vm;
        for (int k = 0; k < count; k++) {
            uint32_t id = next_id++;
            float px = pos.x + dir.x * len * 0.5f;
            float py = pos.y + dir.y * len * 0.5f;
            float pz = pos.z + dir.z * len * 0.5f;
            SegmentSnapshot seg;
            seg.id = id;
            seg.position = {px, py, pz};
            seg.direction = dir;
            seg.type = stype;
            seg.length = len;
            seg.radius = rad;
            seg.V_m = chain_vm; seg.prev_V_m = chain_vm;
            seg.neuron_id = neuron_id;
            // Ионы — КРИТИЧНО: без них K2P и другие каналы дают нулевой ток
            seg.intra_ions[0] = 0.015f; seg.intra_ions[1] = 0.140f;
            seg.intra_ions[2] = 0.00005f; seg.intra_ions[3] = 0.005f;
            seg.extra_ions[0] = 0.140f; seg.extra_ions[1] = 0.005f;
            seg.extra_ions[2] = 0.0012f; seg.extra_ions[3] = 0.130f;
            seg.ATP_level = 1.0f;
            // Базовые каналы для реполяризации аксона
            seg.add_modifier(ModifierType::MOD_AXON_NAV12, 0.5f);
            seg.add_modifier(ModifierType::MOD_PUMP_NAK, 0.3f);
            seg.add_modifier(ModifierType::MOD_K2P_LEAK, 1.5f);   // ×10 scaling fix
            seg.add_modifier(ModifierType::MOD_NB_SOMA_ATP, 0.3f);
            model.segments.push_back(seg);
            IntraConnection conn;
            conn.id = next_id++;
            conn.segment_a = prev;
            conn.segment_b = id;
            model.connections.push_back(conn);
            ids.push_back(id);
            pos = {pos.x + dir.x * len, pos.y + dir.y * len, pos.z + dir.z * len};
            prev = id;
        }
        return ids;
    };

    // Создание PRE/POSTSYNAPSE + SynapseSnapshot
    // Кэшируем данные ДО push_back чтобы избежать инвалидации указателей
    auto make_synapse = [&](uint32_t pre, uint32_t post, ModifierType receptor,
                             int nt_type, float weight, SynapseType stype = SynapseType::CHEMICAL,
                             float delay = 1.0f) {
        // КЭШ: читаем данные pre/post ДО любых push_back
        Vec3 pre_pos, pre_dir, post_pos;
        float pre_len, pre_vm = -55.0f, post_vm = -62.0f;
        uint32_t pre_nid, post_nid;
        bool found = false;
        for (auto& seg : model.segments) {
            if (seg.id == pre) {
                pre_pos = seg.position; pre_dir = seg.direction;
                pre_len = seg.length; pre_nid = seg.neuron_id;
                pre_vm = seg.V_m;
            }
            if (seg.id == post) {
                post_pos = seg.position; post_nid = seg.neuron_id;
                post_vm = seg.V_m;
                found = true;
            }
        }
        if (!found) return;

        // Направление от pre к post
        float dx = post_pos.x - pre_pos.x;
        float dy = post_pos.y - pre_pos.y;
        float dz = post_pos.z - pre_pos.z;
        float dist = sqrtf(dx*dx + dy*dy + dz*dz);
        if (dist < 0.001f) { dx = 0; dy = -1; dz = 0; dist = 1; }
        Vec3 dir_to_post = {dx/dist, dy/dist, dz/dist};

        // PRESYNAPSE (собрать, потом push_back)
        Vec3 pre_tip = {pre_pos.x + pre_dir.x * pre_len,
                        pre_pos.y + pre_dir.y * pre_len,
                        pre_pos.z + pre_dir.z * pre_len};
        uint32_t pre_syn_id = next_id++;
        SegmentSnapshot pre_syn;
        pre_syn.id = pre_syn_id;
        pre_syn.position = {pre_tip.x + dir_to_post.x * 1.5f, pre_tip.y + dir_to_post.y * 1.5f, pre_tip.z + dir_to_post.z * 1.5f};
        pre_syn.direction = dir_to_post;
        pre_syn.type = SegmentType::PRESYNAPSE;
        pre_syn.length = 15.0f; pre_syn.radius = 2.5f; pre_syn.V_m = pre_vm; pre_syn.prev_V_m = pre_vm;
        pre_syn.neuron_id = pre_nid;
        pre_syn.intra_ions[0]=0.015f; pre_syn.intra_ions[1]=0.140f; pre_syn.intra_ions[2]=0.00005f; pre_syn.intra_ions[3]=0.005f;
        pre_syn.extra_ions[0]=0.140f; pre_syn.extra_ions[1]=0.005f; pre_syn.extra_ions[2]=0.0012f; pre_syn.extra_ions[3]=0.130f;
        pre_syn.ATP_level = 1.0f;
        // Стабилизирующие каналы (иначе PRE взрывается за 1 тик из-за геом. R_coupling)
        pre_syn.add_modifier(ModifierType::MOD_K2P_LEAK, 1.5f);
        pre_syn.add_modifier(ModifierType::MOD_KIR_CHANNEL, 0.5f);
        pre_syn.add_modifier(ModifierType::MOD_AXON_NAV12, 0.7f);
        pre_syn.add_modifier(ModifierType::MOD_PUMP_NAK, 0.3f);
        pre_syn.add_modifier(ModifierType::MOD_SYNAPTIC_RELEASE, 0.9f);
        pre_syn.add_modifier(ModifierType::MOD_PMCA, 300.0f);
        pre_syn.add_modifier(ModifierType::MOD_NCX, 300.0f);
        pre_syn.add_modifier(ModifierType::MOD_CA_BUFFER, 0.8f);

        // POSTSYNAPSE (собрать до push_back)
        uint32_t post_syn_id = next_id++;
        SegmentSnapshot post_syn;
        post_syn.id = post_syn_id;
        post_syn.position = {post_pos.x - dir_to_post.x * 1.5f, post_pos.y - dir_to_post.y * 1.5f, post_pos.z - dir_to_post.z * 1.5f};
        post_syn.direction = {-dir_to_post.x, -dir_to_post.y, -dir_to_post.z};
        post_syn.type = SegmentType::POSTSYNAPSE;
        post_syn.length = 15.0f; post_syn.radius = 2.5f; post_syn.V_m = post_vm; post_syn.prev_V_m = post_vm;
        post_syn.neuron_id = post_nid;
        post_syn.intra_ions[0]=0.015f; post_syn.intra_ions[1]=0.140f; post_syn.intra_ions[2]=0.00005f; post_syn.intra_ions[3]=0.005f;
        post_syn.extra_ions[0]=0.140f; post_syn.extra_ions[1]=0.005f; post_syn.extra_ions[2]=0.0012f; post_syn.extra_ions[3]=0.130f;
        post_syn.ATP_level = 1.0f;
        // Стабилизирующие каналы (иначе POST взрывается за 1 тик из-за геом. R_coupling)
        post_syn.add_modifier(ModifierType::MOD_K2P_LEAK, 1.5f);
        post_syn.add_modifier(ModifierType::MOD_KIR_CHANNEL, 0.5f);
        post_syn.add_modifier(ModifierType::MOD_AXON_NAV12, 0.7f);
        post_syn.add_modifier(ModifierType::MOD_PUMP_NAK, 0.3f);
        post_syn.add_modifier(ModifierType::MOD_KCC2, 0.7f);
        post_syn.add_modifier(ModifierType::MOD_CA_BUFFER, 0.8f);

        // ТЕПЕРЬ push_back — после того как все данные скопированы
        model.segments.push_back(pre_syn);
        model.segments.push_back(post_syn);

        // IntraConnection'ы: pre → PRE ... POST → post (без PRE↔POST electrical)
        // Spine neck R=0.15 под био Rin (K2P=0.2, не суррогат 0.015)
        model.connections.push_back({next_id++, pre, pre_syn_id, 1});
        model.connections.push_back({next_id++, post_syn_id, post, 1});

        // SynapseSnapshot
        SynapseSnapshot syn;
        syn.id = next_id++;
        syn.pre_id = pre_syn_id;
        syn.post_id = post_syn_id;
        syn.type = stype;
        syn.weight = weight;
        syn.delay = delay;
        if (stype == SynapseType::CHEMICAL && syn.post_receptor_count < MAX_POST_RECEPTORS) {
            syn.post_receptors[0].type = static_cast<uint8_t>(receptor);
            syn.post_receptors[0].density = weight;
            syn.post_receptor_count = 1;
        }
        syn.tau_clearance = (receptor == ModifierType::MOD_NT_RECEPTOR_GLYCINE) ? 14.0f : 100.0f;
        syn.release_probability = 0.7f;
        syn.release_amount = 1.2f;
        syn.cleft_nt[nt_type] = 1.0f;
        syn.pre_area = 1.5f;
        syn.post_area = 1.5f;
        model.synapses.push_back(syn);
    };

    // ── Генерация сегментов ──────────────────────────────────────────
    for (int seg_idx = 0; seg_idx < n_segments; seg_idx++) {
        for (float lr : {-1.0f, 1.0f}) {
            // dIN (DV=70) — 3 нейрона на сторону (вариант Г: больше нейронов = bio alternation)
            for (int n = 0; n < 3; n++) {
                float dv_jitter = n * 4.0f;  // 0, 4, 8µm разнесение по DV
                uint32_t din_soma = make_soma(TadpoleNeuronType::dIN, lr, seg_idx, 70.0f + dv_jitter);
                Vec3 din_start = {midline + lr * 20.0f + lr * (0.5f + n * 0.3f) * soma_r,
                                  70.0f + dv_jitter - 0.2f * soma_r,
                                  -seg_idx * seg_spacing - (1.0f + n * 0.3f) * soma_r};
                auto din_axons = grow_axon_chain(din_soma, din_start, {lr * 0.5f, -0.2f, -1.0f},
                                                  10, axon_r, seg_len, SegmentType::AXON, din_soma);
                cp_neurons.push_back({din_soma, TadpoleNeuronType::dIN, lr, seg_idx, din_axons});
            }

            // cIN (DV=45) — 2 нейрона на сторону
            for (int n = 0; n < 2; n++) {
                float dv_jitter = (n == 0) ? 0 : 3.0f;
                uint32_t cin_soma = make_soma(TadpoleNeuronType::cIN, lr, seg_idx, 45.0f + dv_jitter);
                Vec3 cross_start = {midline + lr * 20.0f - lr * (1.5f + n * 0.3f) * soma_r,
                                    45.0f + dv_jitter,
                                    -seg_idx * seg_spacing + n * 2.0f};
                auto cross_axons = grow_axon_chain(cin_soma, cross_start, {-lr * 1.5f, 0, 0},
                                                    2, axon_r, seg_len * 0.7f, SegmentType::AXON, cin_soma);
                Vec3 last_pos = {cross_start.x - lr * 1.5f * 2 * seg_len * 0.7f,
                                 45.0f + dv_jitter + 0.2f * seg_len * 0.7f,
                                 -seg_idx * seg_spacing + n * 2.0f};
                uint32_t cross_last = cross_axons.empty() ? cin_soma : cross_axons.back();
                auto cin_caudal = grow_axon_chain(cross_last, last_pos, {0, -0.2f, -1.0f},
                                                   8, axon_r, seg_len, SegmentType::AXON, cin_soma);
                std::vector<uint32_t> all_cin_axons = cross_axons;
                all_cin_axons.insert(all_cin_axons.end(), cin_caudal.begin(), cin_caudal.end());
                cp_neurons.push_back({cin_soma, TadpoleNeuronType::cIN, lr, seg_idx, all_cin_axons});
            }

            // mn (DV=20)
            uint32_t mn_soma = make_soma(TadpoleNeuronType::mn, lr, seg_idx, 20.0f);
            Vec3 mn_start = {midline + lr * 20.0f,
                             20.0f - 1.0f * soma_r,
                             -seg_idx * seg_spacing + 0.5f * soma_r};
            auto mn_axons = grow_axon_chain(mn_soma, mn_start, {0, -1.0f, 0.5f},
                                             2, axon_r, seg_len, SegmentType::AXON, mn_soma);
            Vec3 mn_caudal_start = {mn_start.x,
                                     mn_start.y - 2.0f * seg_len,
                                     mn_start.z + 2.0f * 0.5f * seg_len};
            uint32_t mn_last = mn_axons.empty() ? mn_soma : mn_axons.back();
            auto mn_caudal = grow_axon_chain(mn_last, mn_caudal_start, {0, -0.5f, -1.0f},
                                              5, axon_r, seg_len, SegmentType::AXON, mn_soma);
            std::vector<uint32_t> all_mn_axons = mn_axons;
            all_mn_axons.insert(all_mn_axons.end(), mn_caudal.begin(), mn_caudal.end());
            cp_neurons.push_back({mn_soma, TadpoleNeuronType::mn, lr, seg_idx, all_mn_axons});

            // aIN (DV=55) — GABAergic ascending interneuron, key to alternation
            {
                uint32_t ain_soma = make_soma(TadpoleNeuronType::aIN, lr, seg_idx, 55.0f);
                Vec3 ain_start = {midline + lr * 20.0f - lr * 0.5f * soma_r,
                                  55.0f,
                                  -seg_idx * seg_spacing};
                auto ain_axons = grow_axon_chain(ain_soma, ain_start, {-lr * 1.0f, 0.3f, 1.5f},
                                                  2, axon_r, seg_len * 0.7f, SegmentType::AXON, ain_soma);
                cp_neurons.push_back({ain_soma, TadpoleNeuronType::aIN, lr, seg_idx, ain_axons});
            }
        }

        // RB на первом сегменте (сенсор)
        if (seg_idx == 0) {
            for (float lr : {-1.0f, 1.0f}) {
                uint32_t rb_soma = make_soma(TadpoleNeuronType::RB, lr, seg_idx, 90.0f);
                Vec3 rb_start = {midline + lr * 20.0f + lr * 0.3f * soma_r,
                                 90.0f + 0.1f * soma_r,
                                 -seg_idx * seg_spacing + 0.8f * soma_r};
                auto rb_axons = grow_axon_chain(rb_soma, rb_start, {lr * 0.3f, 0.1f, 0.8f},
                                                 4, axon_r, seg_len, SegmentType::AXON, rb_soma);
                cp_neurons.push_back({rb_soma, TadpoleNeuronType::RB, lr, seg_idx, rb_axons});
            }
        }
    }

    // ── Синапсы ──────────────────────────────────────────────────────
    // Вспомогательная: найти нейрон по типу, стороне, сегменту
    auto find_neurons = [&](TadpoleNeuronType t, float lr, int seg_idx) -> std::vector<CpNeuron*> {
        std::vector<CpNeuron*> result;
        for (auto& n : cp_neurons) {
            if (n.type == t && n.lr_side == lr && n.segment_index == seg_idx)
                result.push_back(&n);
        }
        return result;
    };

    float w_ampa  = 3.0f;    // dIN→cIN AMPA вес (cpg_config.h: D2C_W=3.0)
    float w_gly   = 20.0f;   // cIN→dIN glycine — сильное торможение
    float w_mn    = 1.5f;    // dIN→mn AMPA вес (cpg_config.h: D2M_W=1.5)
    float gap_delay = 2.0f;

    for (int seg = 0; seg < n_segments; seg++) {
        for (float lr : {-1.0f, 1.0f}) {
            float contra_lr = -lr;

            // dIN → cIN (ипсилатерально, AMPA+NMDA, 3 паралл. синапса как в debug_network)
            for (auto* din : find_neurons(TadpoleNeuronType::dIN, lr, seg)) {
                for (auto* cin_n : find_neurons(TadpoleNeuronType::cIN, lr, seg)) {
                    if (!din->axon_ids.empty()) {
                        for (int n = 0; n < 3 && n < (int)din->axon_ids.size(); n++) {
                            make_synapse(din->axon_ids[n], cin_n->soma_id,
                                         ModifierType::MOD_NT_RECEPTOR_AMPA, 0, w_ampa, SynapseType::CHEMICAL);
                            // Добавляем NMDA co-receptor на последний созданный синапс
                            if (!model.synapses.empty() && model.synapses.back().post_receptor_count < MAX_POST_RECEPTORS) {
                                model.synapses.back().post_receptors[1].type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_NMDA);
                                model.synapses.back().post_receptors[1].density = w_ampa * 1.5f;
                                model.synapses.back().post_receptor_count = 2;
                            }
                        }
                    }
                }
                // dIN → mn (ипсилатерально, AMPA)
                for (auto* mn_n : find_neurons(TadpoleNeuronType::mn, lr, seg)) {
                    if (!din->axon_ids.empty())
                        make_synapse(din->axon_ids[0], mn_n->soma_id,
                                     ModifierType::MOD_NT_RECEPTOR_AMPA, 0, w_mn, SynapseType::CHEMICAL);
                }
            }

            // cIN → dIN (контралатерально, glycine, 3 паралл. на пару, все сегменты)
            for (auto* cin_n : find_neurons(TadpoleNeuronType::cIN, lr, seg)) {
                for (int tseg = 0; tseg < n_segments; tseg++) {
                    for (auto* din_contra : find_neurons(TadpoleNeuronType::dIN, contra_lr, tseg)) {
                        int syn_count = 0;
                        for (auto aid : cin_n->axon_ids) {
                            if (syn_count >= 3) break;
                            make_synapse(aid, din_contra->soma_id,
                                         ModifierType::MOD_NT_RECEPTOR_GLYCINE, 7, w_gly, SynapseType::CHEMICAL);
                            syn_count++;
                        }
                    }
                }
            }

            // cIN → cIN ОТКЛЮЧЕН (CPG fix): глицин деполяризует при Vm>ECl → positive feedback
            // Взаимное торможение cIN-популяций создаёт синхронизацию вместо альтернации
            // Альтернация через c→d glycine inhibition + PIR, не через c→c

            // aIN → dIN (контралатерально, GABA) — асимметричное торможение
            for (auto* ain : find_neurons(TadpoleNeuronType::aIN, lr, seg)) {
                for (int tseg = 0; tseg < n_segments; tseg++) {
                    for (auto* din_contra : find_neurons(TadpoleNeuronType::dIN, contra_lr, tseg)) {
                        if (!ain->axon_ids.empty())
                            make_synapse(ain->axon_ids[0], din_contra->soma_id,
                                         ModifierType::MOD_NT_RECEPTOR_GABAA, 1, w_gly * 0.4f, SynapseType::CHEMICAL);
                    }
                }
            }

            // dIN → aIN (ипсилатерально, AMPA) — возбуждение aIN при firing dIN
            for (auto* din : find_neurons(TadpoleNeuronType::dIN, lr, seg)) {
                for (auto* ain_n : find_neurons(TadpoleNeuronType::aIN, lr, seg)) {
                    if (!din->axon_ids.empty())
                        make_synapse(din->axon_ids[0], ain_n->soma_id,
                                     ModifierType::MOD_NT_RECEPTOR_AMPA, 0, w_ampa, SynapseType::CHEMICAL);
                }
            }

            // Gap junctions dIN↔dIN внутри сегмента (ипсилатерально)
            auto dins = find_neurons(TadpoleNeuronType::dIN, lr, seg);
            for (size_t i = 0; i < dins.size(); i++)
                for (size_t j = i + 1; j < dins.size(); j++)
                    make_synapse(dins[i]->soma_id, dins[j]->soma_id,
                                 ModifierType::MOD_NT_RECEPTOR_AMPA, 0,
                                 0.01f, SynapseType::ELECTRICAL, gap_delay);
            // cIN↔cIN gap junctions ОТКЛЮЧЕНЫ (CPG fix): электротонический синцитий
            // синхронизирует cIN-популяции, шунтирует crossed inhibition

            // RB → dIN (AMPA, только на первом сегменте)
            if (seg == 0) {
                for (auto* rb : find_neurons(TadpoleNeuronType::RB, lr, 0)) {
                    for (auto* din : find_neurons(TadpoleNeuronType::dIN, lr, 0)) {
                        if (!rb->axon_ids.empty())
                            make_synapse(rb->axon_ids[0], din->soma_id,
                                         ModifierType::MOD_NT_RECEPTOR_AMPA, 0, w_ampa * 1.2f, SynapseType::CHEMICAL);
                    }
                }
            }

            // Межсегментные gap junctions dIN↔dIN, cIN↔cIN — УБРАНЫ
            // (создают электротонический синцитий, шунтируют crossed inhibition)
            // Координация сегментов — через cIN long propriospinal аксоны, не gap junctions.
        }
    }

    // dIN↔dIN контралатеральные — УБРАНЫ (синхронизируют L/R, глушат альтернацию)
    // В биологии головастика контралатеральные electrical synapses крайне редки (cc<2%)
    // Альтернация через chemical mutual inhibition (cIN→dIN glycine)

    // ── Завершение ────────────────────────────────────────────────────
    rebuild_neuron_tree(model);
    printf("[CPG Template] Сгенерирована CPG-сеть: %d сегментов, %zu нейронов, %zu синапсов\n",
           n_segments, model.neurons.size(), model.synapses.size());

    return model;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Стадийная сеть для онтогенеза (N сегментов, пропорциональное масштабирование)
// ═══════════════════════════════════════════════════════════════════════════════
NetworkModel TadpoleDevelop::generate_staged_network(int n_segments) {
    // Выбираем ближайшую стадию к запрошенному числу сегментов
    // ПРИБЛИЖЕНИЕ: все типы нейронов присутствуют с EARLY_TAILBUD.
    // В реальном Xenopus: RB ст.22, dIN/cIN ст.24, MN ст.27, aIN/dlC ст.27-31.
    // Модель упрощает — дифференцировка зависит только от числа сегментов.
    TadpoleStage stage;
    if (n_segments <= 2)      stage = TadpoleStage::EARLY_TAILBUD;
    else if (n_segments <= 5) stage = TadpoleStage::LATE_TAILBUD;
    else if (n_segments <= 10) stage = TadpoleStage::HATCHING;
    else                      stage = TadpoleStage::FREE_SWIMMING;

    TadpoleGenerationParams params = default_tadpole_params(stage);

    // Пропорциональное масштабирование кол-ва нейронов относительно стадии
    int base_segments = segments_for_stage(stage);
    float scale = (float)n_segments / (float)base_segments;
    if (scale > 1.5f) scale = 1.5f; // не больше 1.5x от базовой стадии

    params.rb_per_hemisegment  = std::max(1, (int)(params.rb_per_hemisegment * scale));
    params.din_per_hemisegment = std::max(1, (int)(params.din_per_hemisegment * scale));
    params.cin_per_hemisegment = std::max(1, (int)(params.cin_per_hemisegment * scale));
    params.mn_per_hemisegment  = std::max(1, (int)(params.mn_per_hemisegment * scale));
    params.ain_per_hemisegment = std::max(1, (int)(params.ain_per_hemisegment * scale));

    TadpoleDevelop dev(params);
    return dev.generate_connectome();
}

// ═══════════════════════════════════════════════════════════════════════════════
// Захват состояния нейронов для сохранения при онтогенезе
// ═══════════════════════════════════════════════════════════════════════════════
std::vector<TadpoleDevelop::NeuronState> TadpoleDevelop::capture_neuron_states(
    const NetworkModel& network, float segment_spacing)
{
    std::vector<NeuronState> states;
    for (const auto& seg : network.segments) {
        if (seg.type != SegmentType::SOMA) continue;
        NeuronState ns = {};
        ns.V_m = seg.V_m;
        for (int i = 0; i < ION_COUNT; i++) {
            ns.intra_ions[i] = seg.intra_ions[i];
            ns.extra_ions[i] = seg.extra_ions[i];
        }
        for (int i = 0; i < NT_COUNT; i++) {
            ns.intra_nt[i] = seg.intra_nt[i];
            ns.neurotransmitters[i] = seg.neurotransmitters[i];
        }
        ns.temperature = seg.temperature;
        ns.ATP_level = seg.ATP_level;
        ns.I_buffer = seg.I_buffer;
        ns.transcription_signal = seg.transcription_signal;
        ns.modifier_count = seg.modifier_count;
        for (int i = 0; i < seg.modifier_count && i < MAX_MODIFIERS_PER_SEGMENT; i++)
            ns.modifiers[i] = seg.modifiers[i];

        float y = seg.position.y;
        if (y >= 90.0f && y <= 110.0f && seg.position.z >= 80.0f && seg.position.z <= 120.0f)
            ns.type = TadpoleNeuronType::AVOID;
        else if (y >= 70.0f && y <= 90.0f && seg.position.z >= 230.0f)
            ns.type = TadpoleNeuronType::AUDITORY_SENSOR;
        else if (y >= 25.0f && y <= 40.0f && seg.position.z >= 270.0f)
            ns.type = TadpoleNeuronType::OTOLITH;
        else if (y >= 50.0f && y <= 65.0f && seg.position.z >= 220.0f && seg.position.z <= 240.0f)
            ns.type = TadpoleNeuronType::ELECTRORECEPTOR;
        else if (y >= 40.0f && y <= 55.0f && seg.position.z >= 200.0f && seg.position.z <= 220.0f)
            ns.type = TadpoleNeuronType::MAGNETORECEPTOR;
        else if (y >= 55.0f && y <= 70.0f && seg.position.z >= 250.0f)
            ns.type = TadpoleNeuronType::SEMICIRCULAR;
        else if (y >= 97.0f)
            ns.type = (seg.position.z > 160.0f) ? TadpoleNeuronType::TECTUM : TadpoleNeuronType::PINEAL;
        else if (y >= 87.0f && y <= 96.0f) ns.type = TadpoleNeuronType::RB;
        else if (y >= 77.0f && y <= 85.0f) ns.type = TadpoleNeuronType::LL;
        else if (y >= 65.0f && y <= 76.0f) ns.type = TadpoleNeuronType::dIN;
        else if (y >= 45.0f && y <= 55.0f && seg.position.z >= 140.0f)
            ns.type = TadpoleNeuronType::SER;
        else if (y >= 50.0f && y <= 60.0f) ns.type = TadpoleNeuronType::aIN;
        else if (y >= 40.0f && y <= 49.0f) ns.type = TadpoleNeuronType::cIN;
        else if (y >= 15.0f && y <= 25.0f) ns.type = TadpoleNeuronType::mn;
        else if (y >= 40.0f && y <= 60.0f && seg.position.z > 100.0f)
            ns.type = TadpoleNeuronType::HYPOTHALAMIC;
        else ns.type = TadpoleNeuronType::RB;

        ns.lr_side = (seg.position.x < 0) ? -1.0f : 1.0f;
        ns.segment_index = (int)(-seg.position.z / segment_spacing + 0.5f);
        if (ns.segment_index < 0) ns.segment_index = 0;
        states.push_back(ns);
    }
    return states;
}

// ═══════════════════════════════════════════════════════════════════════════════
// Перенос сохранённых состояний в новую сеть
// ═══════════════════════════════════════════════════════════════════════════════
int TadpoleDevelop::transfer_neuron_states(NetworkModel& grown,
    const std::vector<NeuronState>& saved, float segment_spacing)
{
    int transferred = 0;
    for (auto& seg : grown.segments) {
        if (seg.type != SegmentType::SOMA) continue;
        float y = seg.position.y;
        TadpoleNeuronType new_type;
        if (y >= 90.0f && y <= 110.0f && seg.position.z >= 80.0f && seg.position.z <= 120.0f)
            new_type = TadpoleNeuronType::AVOID;
        else if (y >= 70.0f && y <= 90.0f && seg.position.z >= 230.0f)
            new_type = TadpoleNeuronType::AUDITORY_SENSOR;
        else if (y >= 25.0f && y <= 40.0f && seg.position.z >= 270.0f)
            new_type = TadpoleNeuronType::OTOLITH;
        else if (y >= 50.0f && y <= 65.0f && seg.position.z >= 220.0f && seg.position.z <= 240.0f)
            new_type = TadpoleNeuronType::ELECTRORECEPTOR;
        else if (y >= 40.0f && y <= 55.0f && seg.position.z >= 200.0f && seg.position.z <= 220.0f)
            new_type = TadpoleNeuronType::MAGNETORECEPTOR;
        else if (y >= 55.0f && y <= 70.0f && seg.position.z >= 250.0f)
            new_type = TadpoleNeuronType::SEMICIRCULAR;
        else if (y >= 97.0f)
            new_type = (seg.position.z > 160.0f) ? TadpoleNeuronType::TECTUM : TadpoleNeuronType::PINEAL;
        else if (y >= 87.0f && y <= 96.0f) new_type = TadpoleNeuronType::RB;
        else if (y >= 77.0f && y <= 85.0f) new_type = TadpoleNeuronType::LL;
        else if (y >= 65.0f && y <= 76.0f) new_type = TadpoleNeuronType::dIN;
        else if (y >= 45.0f && y <= 55.0f && seg.position.z >= 140.0f)
            new_type = TadpoleNeuronType::SER;
        else if (y >= 50.0f && y <= 60.0f) new_type = TadpoleNeuronType::aIN;
        else if (y >= 40.0f && y <= 49.0f) new_type = TadpoleNeuronType::cIN;
        else if (y >= 15.0f && y <= 25.0f) new_type = TadpoleNeuronType::mn;
        else if (y >= 40.0f && y <= 60.0f && seg.position.z > 100.0f)
            new_type = TadpoleNeuronType::HYPOTHALAMIC;
        else continue;

        float new_lr = (seg.position.x < 0) ? -1.0f : 1.0f;
        int new_seg = (int)(-seg.position.z / segment_spacing + 0.5f);
        if (new_seg < 0) new_seg = 0;

        const NeuronState* best = nullptr;
        float best_dist = 999999.0f;
        for (const auto& s : saved) {
            if (s.type != new_type) continue;
            if (s.lr_side * new_lr < 0) continue;
            float dist = fabsf((float)(s.segment_index - new_seg));
            if (dist < best_dist) { best_dist = dist; best = &s; }
        }
        if (best && best_dist < 3.0f) {
            seg.V_m = best->V_m;
            for (int i = 0; i < ION_COUNT; i++) {
                seg.intra_ions[i] = best->intra_ions[i];
                seg.extra_ions[i] = best->extra_ions[i];
            }
            for (int i = 0; i < NT_COUNT; i++) {
                seg.intra_nt[i] = best->intra_nt[i];
                seg.neurotransmitters[i] = best->neurotransmitters[i];
            }
            seg.temperature = best->temperature;
            seg.ATP_level = best->ATP_level;
            seg.I_buffer = best->I_buffer;
            seg.transcription_signal = best->transcription_signal;
            seg.modifier_count = best->modifier_count;
            for (int i = 0; i < best->modifier_count && i < MAX_MODIFIERS_PER_SEGMENT; i++)
                seg.modifiers[i] = best->modifiers[i];
            transferred++;
        }
    }
    return transferred;
}


// ── CPG-контур: гарантированные перекрёстные тормозные + gap junctions ──
int TadpoleDevelop::add_cpg_circuit() {
    int added = 0;

    // Собираем нейроны по типу, стороне и сегменту
    struct NeuronRef { uint32_t soma_id; float x; int seg; std::vector<uint32_t> axon_ids; };
    std::unordered_map<int, std::vector<NeuronRef>> left_din, right_din, left_cin, right_cin, left_ain, right_ain;

    // Определяем типы нейронов по DV-позиции сомы
    std::unordered_map<uint32_t, TadpoleNeuronType> type_of_neuron;
    for (const auto& seg : model_.segments) {
        if (seg.type == SegmentType::SOMA) {
            if (seg.position.y > 60.0f && seg.position.y < 80.0f)
                type_of_neuron[seg.neuron_id] = TadpoleNeuronType::dIN;
            else if (seg.position.y > 40.0f && seg.position.y < 55.0f)
                type_of_neuron[seg.neuron_id] = TadpoleNeuronType::cIN;
            else if (seg.position.y > 55.0f && seg.position.y < 65.0f)
                type_of_neuron[seg.neuron_id] = TadpoleNeuronType::aIN;
        }
    }

    // Собираем аксоны для каждого нейрона
    std::unordered_map<uint32_t, std::vector<uint32_t>> axons_of;
    for (const auto& seg : model_.segments) {
        if (seg.type == SegmentType::AXON || seg.type == SegmentType::PRESYNAPSE)
            axons_of[seg.neuron_id].push_back(seg.id);
    }

    // Группируем dIN и cIN по стороне и сегменту
    for (const auto& seg : model_.segments) {
        if (seg.type != SegmentType::SOMA) continue;
        auto tit = type_of_neuron.find(seg.neuron_id);
        if (tit == type_of_neuron.end()) continue;

        NeuronRef nr = { seg.id, seg.position.x,
                         (int)(-seg.position.z / 150.0f + 0.5f),
                         axons_of[seg.neuron_id] };
        if (tit->second == TadpoleNeuronType::dIN) {
            if (seg.position.x < 0) left_din[nr.seg].push_back(nr);
            else right_din[nr.seg].push_back(nr);
        } else if (tit->second == TadpoleNeuronType::cIN) {
            if (seg.position.x < 0) left_cin[nr.seg].push_back(nr);
            else right_cin[nr.seg].push_back(nr);
        } else if (tit->second == TadpoleNeuronType::aIN) {
            if (seg.position.x < 0) left_ain[nr.seg].push_back(nr);
            else right_ain[nr.seg].push_back(nr);
        }
    }

    // Быстрый O(1) поиск сегмента через seg_index_ + кэш позиций/сторон
    auto find_seg = [&](uint32_t id) -> SegmentSnapshot* {
        auto it = seg_index_.find(id);
        return (it != seg_index_.end() && it->second < model_.segments.size())
            ? &model_.segments[it->second] : nullptr;
    };
    auto seg_pos_x = [&](uint32_t id) -> float {
        auto it = seg_index_.find(id);
        return (it != seg_index_.end() && it->second < model_.segments.size())
            ? model_.segments[it->second].position.x : 0.0f;
    };

    // Предварительно собираем списки ID по типам нейронов (один раз, не в цикле!)
    std::vector<uint32_t> hypo_ids, orn_ids, ser_ids, rostral_cin_ids;
    for (auto& seg : model_.segments) {
        if (seg.type != SegmentType::SOMA) continue;
        if (seg.position.y >= 40.0f && seg.position.y <= 60.0f && seg.position.z >= 100.0f)
            hypo_ids.push_back(seg.id);
        if (seg.position.y >= 92.0f && seg.position.z >= 190.0f)
            orn_ids.push_back(seg.id);
        if (seg.position.y >= 45.0f && seg.position.y <= 55.0f &&
            seg.position.z >= 140.0f && seg.position.z <= 180.0f)
            ser_ids.push_back(seg.id);
        if (seg.position.y >= 40.0f && seg.position.y <= 50.0f && seg.position.z >= 150.0f)
            rostral_cin_ids.push_back(seg.id);
    }
    // Фильтруем SER: без MOD_HUNGER_SENSOR и MOD_OLFACTORY_RECEPTOR
    auto has_mod = [](SegmentSnapshot& s, ModifierType t) -> bool {
        for (int i = 0; i < s.modifier_count && i < MAX_MODIFIERS_PER_SEGMENT; i++)
            if (s.modifiers[i].mod_type() == t) return true;
        return false;
    };
    ser_ids.erase(std::remove_if(ser_ids.begin(), ser_ids.end(), [&](uint32_t id) {
        auto it = seg_index_.find(id);
        if (it == seg_index_.end()) return true;
        auto& s = model_.segments[it->second];
        return has_mod(s, ModifierType::MOD_HUNGER_SENSOR) ||
               has_mod(s, ModifierType::MOD_OLFACTORY_RECEPTOR);
    }), ser_ids.end());

    auto make_chem_syn = [&](uint32_t pre, uint32_t post, ModifierType receptor,
                              int nt, float w, bool add_gaba_b = false) {
        auto pre_it = seg_index_.find(pre);
        auto post_it = seg_index_.find(post);
        if (pre_it == seg_index_.end() || post_it == seg_index_.end()) return;
        uint32_t pre_nid = model_.segments[pre_it->second].neuron_id;
        uint32_t post_nid = model_.segments[post_it->second].neuron_id;

        auto contact = create_synaptic_contact(pre, post, pre_nid, post_nid);

        SynapseSnapshot syn;
        syn.id = next_id_++;
        syn.pre_id = contact.pre_syn_id; syn.post_id = contact.post_syn_id;
        syn.type = SynapseType::CHEMICAL;
        syn.weight = w; syn.delay = 1.0f;
        syn.post_receptors[0].type = static_cast<uint8_t>(receptor);
        syn.post_receptors[0].density = w;
        syn.post_receptor_count = 1;
        syn.cleft_nt[nt] = 1.0f;
        // NMDA на глутаматных синапсах
        if (receptor == ModifierType::MOD_NT_RECEPTOR_AMPA && syn.post_receptor_count < MAX_POST_RECEPTORS) {
            syn.post_receptors[1].type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_NMDA);
            syn.post_receptors[1].density = w * 1.5f;
            syn.post_receptor_count = 2;
        }
        // GABA-B на тормозных синапсах — ТОЛЬКО если явно запрошено (add_gaba_b=true)
        // БИОЛОГИЯ: GABA-B продлевает гиперполяризацию (tau~100ms),
        // что БЛОКИРУЕТ PIR (m-ворота T-type Ca не успевают открыться).
        // Поэтому на cIN→dIN (CPG перекрёстное торможение) GABA-B НЕ нужен.
        if (add_gaba_b &&
            receptor == ModifierType::MOD_NT_RECEPTOR_GABAA &&  // GABA-B активируется ТОЛЬКО GABA, не глицином
            syn.post_receptor_count < MAX_POST_RECEPTORS) {
            syn.post_receptors[2].type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_GABAB);
            syn.post_receptors[2].density = w * 1.0f;
            syn.post_receptor_count = 3;
        }
        syn.pre_area = 1.5f;  // фиксированная площадь синаптического контакта (~0.1 μm² × 15)
        syn.post_area = 1.5f;  // фиксированная площадь синаптического контакта (~0.1 μm² × 15)
        model_.synapses.push_back(syn);
        added++;
    };

    auto make_elec_syn = [&](uint32_t pre, uint32_t post, float w) {
        auto pre_it = seg_index_.find(pre);
        auto post_it = seg_index_.find(post);
        if (pre_it == seg_index_.end() || post_it == seg_index_.end()) return;
        uint32_t pre_nid = model_.segments[pre_it->second].neuron_id;
        uint32_t post_nid = model_.segments[post_it->second].neuron_id;

        auto contact = create_synaptic_contact(pre, post, pre_nid, post_nid);

        SynapseSnapshot syn;
        syn.id = next_id_++;
        syn.pre_id = contact.pre_syn_id; syn.post_id = contact.post_syn_id;
        syn.type = SynapseType::ELECTRICAL;
        syn.weight = w; syn.delay = 1.0f;
        syn.pre_area = 1.5f;  // фиксированная площадь синаптического контакта (~0.1 μm² × 15)
        syn.post_area = 1.5f;  // фиксированная площадь синаптического контакта (~0.1 μm² × 15)
        model_.synapses.push_back(syn);
        added++;
    };

    int n_seg = 0;
    for (auto& p : left_din) n_seg = std::max(n_seg, p.first + 1);
    for (auto& p : right_din) n_seg = std::max(n_seg, p.first + 1);

    float dw = params_.cpg_din_to_cin_weight;
    float gw = params_.cpg_glycine_weight;
    float gtau = params_.cpg_glycine_tau_clearance;
    int   nax = params_.cpg_glycine_axons_per_contact;
    bool  cross = params_.cpg_cross_segmental_inhib;
    float gapw = params_.cpg_gap_junction_weight;

    for (int seg = 0; seg < n_seg; seg++) {
        // dIN → cIN (ипсилатерально, AMPA+NMDA) — стадийно-зависимый вес
        for (auto& din : left_din[seg])
            for (auto& cin_n : left_cin[seg])
                if (!din.axon_ids.empty())
                    make_chem_syn(din.axon_ids[0], cin_n.soma_id,
                                  ModifierType::MOD_NT_RECEPTOR_AMPA, 0, dw);
        for (auto& din : right_din[seg])
            for (auto& cin_n : right_cin[seg])
                if (!din.axon_ids.empty())
                    make_chem_syn(din.axon_ids[0], cin_n.soma_id,
                                  ModifierType::MOD_NT_RECEPTOR_AMPA, 0, dw);

        // cIN → dIN (контралатерально, glycine) — перекрёстное торможение. GABA-B не используется (bio: только на GABAergic синапсах)
        // Количество контактов и вес — стадийно-зависимые (Roberts 2014)
        int dseg_min = cross ? seg - 1 : seg;
        int dseg_max = cross ? seg + 1 : seg;
        for (int dseg = dseg_min; dseg <= dseg_max; dseg++) {
            if (dseg < 0 || dseg >= n_seg) continue;
            float seg_w = (dseg == seg) ? gw : gw * 0.6f;  // ослаблено на соседние
            for (auto& cin_n : left_cin[seg])
                for (auto& din : right_din[dseg])
                    for (size_t ai = 0; ai < std::min(cin_n.axon_ids.size(), (size_t)nax); ai++) {
                        make_chem_syn(cin_n.axon_ids[ai], din.soma_id,
                                      ModifierType::MOD_NT_RECEPTOR_GLYCINE, 7, seg_w);
                        if (!model_.synapses.empty())
                            model_.synapses.back().tau_clearance = gtau;
                    }
            for (auto& cin_n : right_cin[seg])
                for (auto& din : left_din[dseg])
                    for (size_t ai = 0; ai < std::min(cin_n.axon_ids.size(), (size_t)nax); ai++) {
                        make_chem_syn(cin_n.axon_ids[ai], din.soma_id,
                                      ModifierType::MOD_NT_RECEPTOR_GLYCINE, 7, seg_w);
                        if (!model_.synapses.empty())
                            model_.synapses.back().tau_clearance = gtau;
                    }
        }

        // HYPO → dIN (ипсилатерально, AMPA+NMDA) — голодовая мотивация
        {
            for (uint32_t hid : hypo_ids) {
                float hx = seg_pos_x(hid);
                bool is_left = hx < 0;
                auto& target_din = is_left ? left_din[0] : right_din[0];
                for (auto& din : target_din)
                    make_chem_syn(hid, din.soma_id,
                                  ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 1.2f);
            }
        }

        // ORN → HYPOTHALAMIC (ипсилатерально, AMPA) — обонятельный вход
        {
            for (uint32_t oid : orn_ids) {
                float ox = seg_pos_x(oid);
                bool is_left = ox < 0;
                // ORN → ипсилатеральный HYPOTHALAMIC (2 контакта)
                for (uint32_t hid : hypo_ids) {
                    float hx = seg_pos_x(hid);
                    if (is_left != (hx < 0)) continue;
                    for (int ci = 0; ci < 2; ci++)
                        make_chem_syn(oid, hid,
                                      ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.8f);
                }
                // ORN → ипсилатеральный dIN (прямой обонятельно-моторный рефлекс)
                auto& target_din = is_left ? left_din[0] : right_din[0];
                for (auto& din : target_din)
                    make_chem_syn(oid, din.soma_id,
                                  ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.4f);
            }
        }

        // ── SER (поисковый нейрон): интеграция голода и обоняния ──────
        {
            // HYPO → SER (ипсилатерально, AMPA, голод → поиск)
            for (uint32_t hid : hypo_ids) {
                bool is_left = seg_pos_x(hid) < 0;
                for (uint32_t sid : ser_ids) {
                    if (is_left != (seg_pos_x(sid) < 0)) continue;
                    for (int ci = 0; ci < 2; ci++)
                        make_chem_syn(hid, sid, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.6f);
                }
            }
            // ORN → cIN → SER (ORN глутамат→cIN, cIN глицин→SER)
            for (uint32_t oid : orn_ids) {
                bool is_left = seg_pos_x(oid) < 0;
                for (uint32_t cid : rostral_cin_ids) {
                    if (is_left != (seg_pos_x(cid) < 0)) continue;
                    make_chem_syn(oid, cid, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.4f);
                }
            }
            for (uint32_t cid : rostral_cin_ids) {
                bool cin_left = seg_pos_x(cid) < 0;
                for (uint32_t sid : ser_ids) {
                    if (cin_left != (seg_pos_x(sid) < 0)) continue;
                    make_chem_syn(cid, sid, ModifierType::MOD_NT_RECEPTOR_GLYCINE, 7, 0.5f);
                }
            }
            // SER → dIN (ипсилатерально, AMPA)
            for (uint32_t sid : ser_ids) {
                bool is_left = seg_pos_x(sid) < 0;
                auto& target_din = is_left ? left_din[0] : right_din[0];
                for (auto& din : target_din)
                    make_chem_syn(sid, din.soma_id, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.5f);
            }
        }

        // ── AVOID (командный нейрон избегания тени) ─────────────────
        // Биол. основа: ретикулоспинальные Mauthner-подобные нейроны.
        // TECTUM (OFF-ответ, LIGHT_SENSOR/CNG) → AVOID (глутамат/AMPA, возбуждение):
        //   тень/dimming → тектум деполяризуется → AVOID → C-поворот (Perrins 2002, van Rheede 2015).
        // TECTUM_GABA → TECTUM (GABA, внутритектальное рекуррентное торможение) — Khakhalin 2014.
        // AVOID → contra-dIN (AMPA, w=2.0): мощный перекрёстный escape-поворот.
        // AVOID → ipsi-cIN (AMPA, w=1.5): push-pull усиление асимметрии.
        {
            auto has_mod = [](SegmentSnapshot& s, ModifierType t) -> bool {
                for (int i = 0; i < s.modifier_count && i < MAX_MODIFIERS_PER_SEGMENT; i++)
                    if (s.modifiers[i].mod_type() == t) return true;
                return false;
            };
            // Собираем AVOID-сомы (dv≈100 с двойным jitter ±10, z≈100±20, без спец. модификаторов)
            std::vector<uint32_t> avoid_ids;
            for (auto& aseg : model_.segments) {
                if (aseg.type == SegmentType::SOMA &&
                    aseg.position.y >= 90.0f && aseg.position.y <= 110.0f &&
                    aseg.position.z >= 80.0f && aseg.position.z <= 120.0f &&
                    !has_mod(aseg, ModifierType::MOD_LIGHT_SENSOR) &&
                    !has_mod(aseg, ModifierType::MOD_HUNGER_SENSOR) &&
                    !has_mod(aseg, ModifierType::MOD_HCN2))
                    avoid_ids.push_back(aseg.id);
            }
            // TECTUM → AVOID (ипсилатерально, глутамат/AMPA): тень → OFF-тектум деполяризуется → возбуждает AVOID → C-поворот (Perrins 2002, van Rheede 2015)
            {
                std::vector<uint32_t> tect_ids;
                for (auto& tseg : model_.segments) {
                    if (tseg.type == SegmentType::SOMA &&
                        tseg.position.y >= 95.0f && tseg.position.y <= 105.0f &&
                        tseg.position.z >= 160.0f && tseg.position.z < 230.0f)
                        tect_ids.push_back(tseg.id);
                }
                for (uint32_t tid : tect_ids) {
                    auto* ts = find_seg(tid);
                    if (!ts) continue;
                    bool is_left = ts->position.x < 0;
                    for (uint32_t aid : avoid_ids) {
                        auto* as_ = find_seg(aid);
                        if (!as_) continue;
                        bool avoid_left = as_->position.x < 0;
                        if (is_left != avoid_left) continue;
                        make_chem_syn(tid, aid,
                                      ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 2.0f);
                    }
                }
            }
            // TECTUM_GABA → TECTUM (GABA, внутритектальное рекуррентное торможение) — Khakhalin 2014
            {
                std::vector<uint32_t> tect_gaba_ids, tect_ids;
                for (auto& tseg : model_.segments) {
                    if (tseg.type != SegmentType::SOMA) continue;
                    if (tseg.position.y < 95.0f || tseg.position.y > 105.0f) continue;
                    if (tseg.position.z >= 230.0f) tect_gaba_ids.push_back(tseg.id);
                    else if (tseg.position.z >= 160.0f) tect_ids.push_back(tseg.id);
                }
                for (uint32_t gid : tect_gaba_ids) {
                    auto* gs = find_seg(gid);
                    if (!gs) continue;
                    bool is_left = gs->position.x < 0;
                    for (uint32_t tid : tect_ids) {
                        auto* ts = find_seg(tid);
                        if (!ts) continue;
                        if (is_left != (ts->position.x < 0)) continue;
                        make_chem_syn(gid, tid, ModifierType::MOD_NT_RECEPTOR_GABAA, 1, 1.5f);
                    }
                }
            }
            // MHR_GABA → AVOID (GABA): подавление escape при активном плавании (Perrins 2002)
            {
                for (auto& mseg : model_.segments) {
                    if (mseg.type == SegmentType::SOMA &&
                        mseg.position.y < 60.0f &&
                        mseg.position.z >= 180.0f && mseg.position.z <= 240.0f) {
                        for (uint32_t aid : avoid_ids) {
                            make_chem_syn(mseg.id, aid, ModifierType::MOD_NT_RECEPTOR_GABAA, 1, 1.5f);
                        }
                    }
                }
            }
            // AVOID → dIN (контралатерально, AMPA, w=2.0): мощный перекрёстный escape
            for (uint32_t aid : avoid_ids) {
                auto* as_ = find_seg(aid);
                if (!as_) continue;
                bool is_left = as_->position.x < 0;
                // Контралатерально: левый AVOID → правые dIN (поворот направо от тени)
                auto& target_din = is_left ? right_din[0] : left_din[0];
                for (auto& din : target_din)
                    make_chem_syn(aid, din.soma_id,
                                  ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 2.0f);
                // Ипсилатерально в cIN: усиление асимметрии (push-pull)
                auto& target_cin = is_left ? left_cin[0] : right_cin[0];
                for (auto& cin_n : target_cin)
                    make_chem_syn(aid, cin_n.soma_id,
                                  ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 1.5f);
            }
        }

        // ── AUDITORY_SENSOR (вибрация/звук) → CPG (аудиотаксис) ──────
        // Звук слева → левый AUDITORY_SENSOR → левый dIN → поворот к источнику
        // ВАЖНО: собираем ID до вызова make_chem_syn — create_synaptic_contact меняет model_.segments!
        {
            std::vector<uint32_t> auditory_ids, aud_ipsi_din_ids, aud_ipsi_cin_ids;
            for (auto& aseg : model_.segments) {
                if (aseg.type == SegmentType::SOMA &&
                    aseg.position.y >= 70.0f && aseg.position.y <= 90.0f &&
                    aseg.position.z >= 230.0f && aseg.position.z <= 250.0f)
                    auditory_ids.push_back(aseg.id);
            }
            // Предварительно собираем целевые ID
            for (auto& dseg : model_.segments) {
                if (dseg.type != SegmentType::SOMA) continue;
                if (dseg.position.y >= 65.0f && dseg.position.y <= 75.0f)
                    aud_ipsi_din_ids.push_back(dseg.id);
                if (dseg.position.y >= 40.0f && dseg.position.y <= 55.0f)
                    aud_ipsi_cin_ids.push_back(dseg.id);
            }
            for (uint32_t aid : auditory_ids) {
                auto* aud = find_seg(aid);
                if (!aud) continue;
                bool is_left = aud->position.x < 0;

                // AUDITORY → ипсилатеральный dIN (AMPA, w=0.6)
                for (uint32_t did : aud_ipsi_din_ids) {
                    auto* ds = find_seg(did);
                    if (!ds) continue;
                    if (is_left != (ds->position.x < 0)) continue;
                    make_chem_syn(aid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.6f);
                }
                // AUDITORY → контралатеральный dIN (AMPA, w=0.3)
                for (uint32_t did : aud_ipsi_din_ids) {
                    auto* ds = find_seg(did);
                    if (!ds) continue;
                    if (is_left == (ds->position.x < 0)) continue;
                    make_chem_syn(aid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.3f);
                }
                // AUDITORY → ипсилатеральный cIN (AMPA, w=0.4)
                for (uint32_t cid : aud_ipsi_cin_ids) {
                    auto* cs = find_seg(cid);
                    if (!cs) continue;
                    if (is_left != (cs->position.x < 0)) continue;
                    make_chem_syn(aid, cid, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.4f);
                }
            }
        }

        // ── OTOLITH (гравитация/ускорение) → постуральный контроль ──────
        // Отолит слева → ипсилатеральный dIN (постуральная коррекция)
        // Отолит → mn (выпрямительный рефлекс)
        // ВАЖНО: собираем ID до вызова make_chem_syn — create_synaptic_contact меняет model_.segments!
        {
            std::vector<uint32_t> otolith_ids, ipsi_din_ids, contra_din_ids, ipsi_cin_ids, ipsi_mn_ids;
            for (auto& oseg : model_.segments) {
                if (oseg.type == SegmentType::SOMA &&
                    oseg.position.y >= 25.0f && oseg.position.y <= 40.0f &&
                    oseg.position.z >= 270.0f && oseg.position.z <= 290.0f)
                    otolith_ids.push_back(oseg.id);
            }
            // Предварительно собираем целевые ID
            for (auto& dseg : model_.segments) {
                if (dseg.type != SegmentType::SOMA) continue;
                if (dseg.position.y >= 65.0f && dseg.position.y <= 75.0f) {
                    ipsi_din_ids.push_back(dseg.id); // фильтр left/right будет внутри цикла
                }
                if (dseg.position.y >= 40.0f && dseg.position.y <= 55.0f) {
                    ipsi_cin_ids.push_back(dseg.id);
                }
                if (dseg.position.y >= 15.0f && dseg.position.y <= 25.0f) {
                    ipsi_mn_ids.push_back(dseg.id);
                }
            }
            for (uint32_t oid : otolith_ids) {
                auto* oto = find_seg(oid);
                if (!oto) continue;
                bool is_left = oto->position.x < 0;

                // OTOLITH → ипсилатеральный dIN (AMPA, w=0.8)
                for (uint32_t did : ipsi_din_ids) {
                    auto* ds = find_seg(did);
                    if (!ds) continue;
                    if (is_left != (ds->position.x < 0)) continue;
                    make_chem_syn(oid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.8f);
                }
                // OTOLITH → контралатеральный dIN (AMPA, w=0.3)
                for (uint32_t did : ipsi_din_ids) {
                    auto* ds = find_seg(did);
                    if (!ds) continue;
                    if (is_left == (ds->position.x < 0)) continue;
                    make_chem_syn(oid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.3f);
                }
                // OTOLITH → ипсилатеральный cIN (AMPA, w=0.5)
                for (uint32_t cid : ipsi_cin_ids) {
                    auto* cs = find_seg(cid);
                    if (!cs) continue;
                    if (is_left != (cs->position.x < 0)) continue;
                    make_chem_syn(oid, cid, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.5f);
                }
                // OTOLITH → ипсилатеральный mn (AMPA, w=0.4)
                for (uint32_t mid : ipsi_mn_ids) {
                    auto* ms = find_seg(mid);
                    if (!ms) continue;
                    if (is_left != (ms->position.x < 0)) continue;
                    make_chem_syn(oid, mid, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.4f);
                }
            }
        }

        // ── SEMICIRCULAR (угловое ускорение) → поворотный контроль ──────
        // Левый горизонтальный канал → левый dIN (поворот налево через CPG)
        // Билатеральная push-pull: левый канал возбуждает левый CPG,
        //   правый канал заторможен (через cIN-mediated lateral inhibition)
        // ВАЖНО: собираем ID до вызова make_chem_syn — create_synaptic_contact меняет model_.segments!
        {
            std::vector<uint32_t> semicirc_ids, ipsi_din_ids, ipsi_cin_ids, dlc_ids;
            for (auto& sseg : model_.segments) {
                if (sseg.type == SegmentType::SOMA &&
                    sseg.position.y >= 55.0f && sseg.position.y <= 70.0f &&
                    sseg.position.z >= 250.0f && sseg.position.z <= 270.0f)
                    semicirc_ids.push_back(sseg.id);
            }
            // Предварительно собираем целевые ID
            for (auto& dseg : model_.segments) {
                if (dseg.type != SegmentType::SOMA) continue;
                if (dseg.position.y >= 65.0f && dseg.position.y <= 75.0f)
                    ipsi_din_ids.push_back(dseg.id);
                if (dseg.position.y >= 40.0f && dseg.position.y <= 55.0f)
                    ipsi_cin_ids.push_back(dseg.id);
                if (dseg.position.y >= 100.0f && dseg.position.y <= 110.0f && dseg.position.z >= 100.0f)
                    dlc_ids.push_back(dseg.id);
            }
            for (uint32_t sid : semicirc_ids) {
                auto* scc = find_seg(sid);
                if (!scc) continue;
                bool is_left = scc->position.x < 0;

                // SEMICIRCULAR → ипсилатеральный dIN (AMPA, w=0.7)
                for (uint32_t did : ipsi_din_ids) {
                    auto* ds = find_seg(did);
                    if (!ds) continue;
                    if (is_left != (ds->position.x < 0)) continue;
                    make_chem_syn(sid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.7f);
                }
                // SEMICIRCULAR → контралатеральный dIN (AMPA, w=0.2)
                for (uint32_t did : ipsi_din_ids) {
                    auto* ds = find_seg(did);
                    if (!ds) continue;
                    if (is_left == (ds->position.x < 0)) continue;
                    make_chem_syn(sid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.2f);
                }
                // SEMICIRCULAR → ипсилатеральный cIN (AMPA, w=0.5)
                for (uint32_t cid : ipsi_cin_ids) {
                    auto* cs = find_seg(cid);
                    if (!cs) continue;
                    if (is_left != (cs->position.x < 0)) continue;
                    make_chem_syn(sid, cid, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.5f);
                }
                // SEMICIRCULAR → dlc_MHR (AMPA, w=0.6)
                for (uint32_t did : dlc_ids) {
                    auto* ds = find_seg(did);
                    if (!ds) continue;
                    if (is_left != (ds->position.x < 0)) continue;
                    make_chem_syn(sid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.6f);
                }
            }
        }

        // ── ELECTRORECEPTOR (электрическое поле) → ориентация на источник ──
        // ВАЖНО: собираем ID до вызова make_chem_syn!
        {
            std::vector<uint32_t> electro_ids, er_ipsi_din_ids, er_ipsi_cin_ids, er_dlc_ids;
            for (auto& eseg : model_.segments) {
                if (eseg.type == SegmentType::SOMA &&
                    eseg.position.y >= 50.0f && eseg.position.y <= 65.0f &&
                    eseg.position.z >= 220.0f && eseg.position.z <= 240.0f)
                    electro_ids.push_back(eseg.id);
            }
            for (auto& dseg : model_.segments) {
                if (dseg.type != SegmentType::SOMA) continue;
                if (dseg.position.y >= 65.0f && dseg.position.y <= 75.0f)
                    er_ipsi_din_ids.push_back(dseg.id);
                if (dseg.position.y >= 40.0f && dseg.position.y <= 55.0f)
                    er_ipsi_cin_ids.push_back(dseg.id);
                if (dseg.position.y >= 100.0f && dseg.position.y <= 110.0f && dseg.position.z >= 100.0f)
                    er_dlc_ids.push_back(dseg.id);
            }
            for (uint32_t eid : electro_ids) {
                auto* er = find_seg(eid);
                if (!er) continue;
                bool is_left = er->position.x < 0;
                for (uint32_t did : er_ipsi_din_ids) {
                    auto* ds = find_seg(did);
                    if (!ds) continue;
                    if (is_left != (ds->position.x < 0)) continue;
                    make_chem_syn(eid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.5f);
                }
                for (uint32_t did : er_ipsi_din_ids) {
                    auto* ds = find_seg(did);
                    if (!ds) continue;
                    if (is_left == (ds->position.x < 0)) continue;
                    make_chem_syn(eid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.2f);
                }
                for (uint32_t cid : er_ipsi_cin_ids) {
                    auto* cs = find_seg(cid);
                    if (!cs) continue;
                    if (is_left != (cs->position.x < 0)) continue;
                    make_chem_syn(eid, cid, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.4f);
                }
                for (uint32_t did : er_dlc_ids) {
                    auto* ds = find_seg(did);
                    if (!ds) continue;
                    if (is_left != (ds->position.x < 0)) continue;
                    make_chem_syn(eid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.3f);
                }
            }
        }

        // ── MAGNETORECEPTOR (магнитное поле) → компасная навигация ──
        // ВАЖНО: собираем ID до вызова make_chem_syn!
        {
            std::vector<uint32_t> magneto_ids, mr_ipsi_din_ids, mr_ipsi_cin_ids, mr_pineal_ids, mr_hypo_ids;
            for (auto& mseg : model_.segments) {
                if (mseg.type == SegmentType::SOMA &&
                    mseg.position.y >= 40.0f && mseg.position.y <= 55.0f &&
                    mseg.position.z >= 200.0f && mseg.position.z <= 220.0f)
                    magneto_ids.push_back(mseg.id);
            }
            for (auto& dseg : model_.segments) {
                if (dseg.type != SegmentType::SOMA) continue;
                if (dseg.position.y >= 65.0f && dseg.position.y <= 75.0f)
                    mr_ipsi_din_ids.push_back(dseg.id);
                if (dseg.position.y >= 40.0f && dseg.position.y <= 55.0f)
                    mr_ipsi_cin_ids.push_back(dseg.id);
                if (dseg.position.y >= 95.0f && dseg.position.z >= 150.0f)
                    mr_pineal_ids.push_back(dseg.id);
                if (dseg.position.y >= 40.0f && dseg.position.y <= 60.0f && dseg.position.z >= 120.0f)
                    mr_hypo_ids.push_back(dseg.id);
            }
            for (uint32_t mid : magneto_ids) {
                auto* mr = find_seg(mid);
                if (!mr) continue;
                bool is_left = mr->position.x < 0;
                for (uint32_t did : mr_ipsi_din_ids) {
                    auto* ds = find_seg(did);
                    if (!ds) continue;
                    if (is_left != (ds->position.x < 0)) continue;
                    make_chem_syn(mid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.6f);
                }
                for (uint32_t did : mr_ipsi_din_ids) {
                    auto* ds = find_seg(did);
                    if (!ds) continue;
                    if (is_left == (ds->position.x < 0)) continue;
                    make_chem_syn(mid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.2f);
                }
                for (uint32_t cid : mr_ipsi_cin_ids) {
                    auto* cs = find_seg(cid);
                    if (!cs) continue;
                    if (is_left != (cs->position.x < 0)) continue;
                    make_chem_syn(mid, cid, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.4f);
                }
                for (uint32_t pid : mr_pineal_ids) {
                    auto* ps = find_seg(pid);
                    if (!ps) continue;
                    if (is_left != (ps->position.x < 0)) continue;
                    make_chem_syn(mid, pid, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.3f);
                }
                for (uint32_t hid : mr_hypo_ids) {
                    auto* hs = find_seg(hid);
                    if (!hs) continue;
                    if (is_left != (hs->position.x < 0)) continue;
                    make_chem_syn(mid, hid, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.3f);
                }
            }
        }

        // ── Мультисенсорная интеграция в dlc_MHR ───────────────────
        // TECTUM (зрительный) → dlc_MHR: свет → поворот
        // LL (lateral line) → dlc_MHR: поток воды → ускорение/поворот
        // dlc_MHR интегрирует сенсорные входы и модулирует CPG-драйв
        {
            std::vector<uint32_t> dlc_ids;
            for (auto& dseg : model_.segments) {
                if (dseg.type == SegmentType::SOMA &&
                    dseg.position.y >= 100.0f && dseg.position.z >= 100.0f)
                    dlc_ids.push_back(dseg.id);
            }
            // TECTUM → dlc_MHR (AMPA, зрительный вход)
            {
                std::vector<uint32_t> tect_dlc_ids;
                for (auto& tseg : model_.segments) {
                    if (tseg.type == SegmentType::SOMA &&
                        tseg.position.y >= 95.0f && tseg.position.y <= 105.0f &&
                        tseg.position.z >= 160.0f && tseg.position.z < 230.0f)
                        tect_dlc_ids.push_back(tseg.id);
                }
                for (uint32_t tid : tect_dlc_ids) {
                    for (uint32_t did : dlc_ids) {
                        // Перезапрашиваем указатели внутри цикла — make_chem_syn инвалидирует!
                        auto* ts = find_seg(tid);
                        auto* ds = find_seg(did);
                        if (!ts || !ds) continue;
                        bool t_left = ts->position.x < 0, d_left = ds->position.x < 0;
                        // Контралатеральная проекция сильнее (поворот от стимула)
                        float tw = (t_left != d_left) ? 0.4f : 0.2f;
                        make_chem_syn(tid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, tw);
                    }
                }
            }
            // LL → dlc_MHR (AMPA, гидродинамический вход)
            {
                std::vector<uint32_t> ll_dlc_ids;
                for (auto& lseg : model_.segments) {
                    if (lseg.type == SegmentType::SOMA &&
                        lseg.position.y >= 77.0f && lseg.position.y <= 85.0f)
                        ll_dlc_ids.push_back(lseg.id);
                }
                for (uint32_t lid : ll_dlc_ids) {
                    for (uint32_t did : dlc_ids) {
                        // Перезапрашиваем указатели внутри цикла — make_chem_syn инвалидирует!
                        auto* ls = find_seg(lid);
                        auto* ds = find_seg(did);
                        if (!ls || !ds) continue;
                        bool l_left = ls->position.x < 0, d_left = ds->position.x < 0;
                        float lw = (l_left != d_left) ? 0.3f : 0.15f;
                        make_chem_syn(lid, did, ModifierType::MOD_NT_RECEPTOR_AMPA, 0, lw);
                    }
                }
            }
        }

        // dlc_MHR → dIN (ипсилатерально, AMPA+NMDA) — нисходящий драйв ствола мозга
        // Усилен для компенсации высоких K2P/KIR в большой сети
        {
            std::vector<uint32_t> dlc_ids;
            for (auto& dseg : model_.segments) {
                if (dseg.type == SegmentType::SOMA &&
                    dseg.position.y >= 100.0f && dseg.position.z >= 100.0f)
                    dlc_ids.push_back(dseg.id);
            }
            for (uint32_t did : dlc_ids) {
                auto* ds = find_seg(did);
                if (!ds) continue;
                bool is_left = ds->position.x < 0;
                auto& target_din = is_left ? left_din[0] : right_din[0];
                for (auto& din : target_din) {
                    make_chem_syn(did, din.soma_id,
                                  ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 2.5f);
                    if (!model_.synapses.empty())
                        model_.synapses.back().tau_clearance = 20.0f;  // длинный EPSP → надёжная деполяризация
                }
            }
        }

        // RB → dIN (ипсилатерально, AMPA) — гарантированный сенсорный вход
        {
            std::vector<std::pair<uint32_t, int>> rb_pairs;  // soma_id, segment_index
            for (auto& rseg : model_.segments) {
                if (rseg.type == SegmentType::SOMA &&
                    rseg.position.y >= 85.0f && rseg.position.y <= 95.0f) {
                    int rb_seg = (int)(-rseg.position.z / 150.0f + 0.5f);
                    if (rb_seg < 0) rb_seg = 0;
                    rb_pairs.push_back({rseg.id, rb_seg});
                }
            }
            for (auto& [rid, rseg_idx] : rb_pairs) {
                auto* rs = find_seg(rid);
                if (!rs) continue;
                bool is_left = rs->position.x < 0;
                auto& target_din = is_left ? left_din[rseg_idx] : right_din[rseg_idx];
                for (auto& din : target_din)
                    // 2 синаптических контакта RB→dIN (биол: множественные boutons)
                    for (int ci = 0; ci < 2; ci++)
                        make_chem_syn(rid, din.soma_id,
                                      ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 1.5f);  // усилен для компенсации K2P/KIR
            }
        }

        // Gap junctions: dIN↔dIN ипсилатеральные межсегментные (стадийно-зависимый вес)
        if (seg < n_seg - 1) {
            for (auto& a : left_din[seg]) for (auto& b : left_din[seg + 1])
                make_elec_syn(a.soma_id, b.soma_id, gapw);
            for (auto& a : right_din[seg]) for (auto& b : right_din[seg + 1])
                make_elec_syn(a.soma_id, b.soma_id, gapw);
        }

        // Gap junctions: dIN↔dIN ипсилатеральные внутри сегмента — синхронизация популяции
        for (size_t i = 0; i < left_din[seg].size(); i++)
            for (size_t j = i + 1; j < left_din[seg].size(); j++)
                make_elec_syn(left_din[seg][i].soma_id, left_din[seg][j].soma_id, 0.06f);
        for (size_t i = 0; i < right_din[seg].size(); i++)
            for (size_t j = i + 1; j < right_din[seg].size(); j++)
                make_elec_syn(right_din[seg][i].soma_id, right_din[seg][j].soma_id, 0.06f);

        // Gap junctions: dIN↔dIN контралатеральные внутри сегмента — слабая кросс-связь
        for (auto& a : left_din[seg]) for (auto& b : right_din[seg])
            make_elec_syn(a.soma_id, b.soma_id, 0.03f);

        // cIN↔cIN gap junctions ОТКЛЮЧЕНЫ (CPG fix): электротонический синцитий
        // синхронизирует cIN-популяции, шунтирует crossed inhibition
        // cIN → cIN ОТКЛЮЧЕН (CPG fix): глицин деполяризует при Vm>ECl → positive feedback
        // Взаимное торможение cIN-популяций создаёт синхронизацию вместо альтернации
        // Био: альтернация достигается через c→d inhibition + PIR, не через c→c

        // aIN → dIN (ипсилатерально, GABA) — mid-cycle burst truncation
        // Биологически: aIN рекрутируется dIN → truncate burst → sharp swimming
        for (auto& ainfo : left_ain[seg])
            for (auto& din : left_din[seg])
                make_chem_syn(ainfo.soma_id, din.soma_id,
                              ModifierType::MOD_NT_RECEPTOR_GABAA, 1, 0.25f, true);
        for (auto& ainfo : right_ain[seg])
            for (auto& din : right_din[seg])
                make_chem_syn(ainfo.soma_id, din.soma_id,
                              ModifierType::MOD_NT_RECEPTOR_GABAA, 1, 0.25f, true);
    }

    // ── PINEAL → dIN (БИЛАТЕРАЛЬНО, AMPA) — зрительный вход в CPG ─────
    // PINEAL — срединный орган (x≈0), детектирует общий уровень освещённости.
    // Подключается к dIN ОБЕИХ сторон симметрично (w=0.8).
    // Асимметрия лево/право обеспечивается TECTUM (см. ниже).
    {
        std::vector<uint32_t> pineal_ids;
        for (auto& pseg : model_.segments) {
            if (pseg.type != SegmentType::SOMA) continue;
            // PINEAL: y∈[93,103], z∈[170,190], x≈0 (срединный)
            if (pseg.position.y < 93.0f || pseg.position.y > 103.0f) continue;
            if (pseg.position.z < 170.0f || pseg.position.z > 190.0f) continue;
            if (std::abs(pseg.position.x) > 5.0f) continue;  // не латеральный (не TECTUM/ORN)
            pineal_ids.push_back(pseg.id);
        }
        for (uint32_t pid : pineal_ids) {
            // Билатерально: PINEAL → левый И правый dIN[0] (симметрично)
            for (auto& din : left_din[0])
                make_chem_syn(pid, din.soma_id,
                              ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.8f);
            for (auto& din : right_din[0])
                make_chem_syn(pid, din.soma_id,
                              ModifierType::MOD_NT_RECEPTOR_AMPA, 0, 0.8f);
        }
    }

    // ── TECTUM → dIN (ипсилатерально, AMPA, 3 паралл. синапса) ──────────
    // Асимметрия TECTUM лево/право → асимметрия dIN → поворот к свету.
    // Био: тектальные проекции на ретикулоспинальную систему преимущественно
    // ипсилатеральные (Zompa & Dubuc 1996, Isa & Sasaki 2002).
    // Каждый TECTUM→dIN образует 3 параллельных AMPA+NMDA синапса (w=2.5)
    // для надёжного преодоления K2P/KIR leak и генерации асимметрии.
    {
        constexpr float tect_din_w = 2.5f;
        constexpr int   tect_din_n = 3;    // параллельных синапсов на пару
        std::vector<uint32_t> tect_cpg_ids;
        for (auto& tseg : model_.segments) {
            if (tseg.type != SegmentType::SOMA) continue;
            if (tseg.position.y < 95.0f || tseg.position.y > 105.0f) continue;
            if (tseg.position.z < 160.0f) continue;
            if (tseg.position.z >= 230.0f) continue;  // исключить TECTUM_GABA (z=250)
            tect_cpg_ids.push_back(tseg.id);
        }
        for (uint32_t tid : tect_cpg_ids) {
            auto* ts = find_seg(tid);
            if (!ts) continue;
            bool is_left = ts->position.x < 0;
            auto& ipsi_din = is_left ? left_din[0] : right_din[0];
            for (auto& din : ipsi_din)
                for (int i = 0; i < tect_din_n; i++)
                    make_chem_syn(tid, din.soma_id,
                                  ModifierType::MOD_NT_RECEPTOR_AMPA, 0, tect_din_w);
        }
    }

    // ── Аксо-аксональные синапсы: aIN → dIN_пресинапс (GABA-A) ──────────
    // Биология: aIN (ascending interneuron) обеспечивает пресинаптическое
    // торможение сенсорных входов и dIN-аксонов через GABA-A рецепторы
    // на пресинаптических терминалах. Деполяризация PRESYNAPSE →
    // ↓Ca²⁺ вход → ↓release probability. Ключевой механизм gate control.
    {
        // Собираем PRESYNAPSE ID всех dIN→cIN синапсов
        std::vector<uint32_t> din_presyn_ids;
        for (auto& syn : model_.synapses) {
            if (syn.type != SynapseType::CHEMICAL) continue;
            if (syn.post_receptor_count == 0) continue;
            // dIN→cIN: AMPA-рецептор на постсинапсе
            if (syn.post_receptors[0].mod_type() != ModifierType::MOD_NT_RECEPTOR_AMPA) continue;
            // Проверяем что pre-сегмент принадлежит dIN (DV 35-55, Z<100 для dIN)
            auto* pre_seg = find_seg(syn.pre_id);
            auto* post_seg = find_seg(syn.post_id);
            if (!pre_seg || !post_seg) continue;
            // dIN: DV 35-55, cIN: DV 55-75
            if (pre_seg->position.y >= 35.0f && pre_seg->position.y <= 55.0f &&
                post_seg->position.y >= 55.0f && post_seg->position.y <= 77.0f)
                din_presyn_ids.push_back(syn.pre_id);
        }

        // aIN → dIN_пресинапс (GABA-A, пресинаптическое торможение)
        for (size_t pi = 0; pi < din_presyn_ids.size(); pi++) {
            // Берём подмножество пресинапсов (каждый 3-й) для разреженности
            if (pi % 3 != 0) continue;
            uint32_t presyn_id = din_presyn_ids[pi];
            auto* presyn_seg = find_seg(presyn_id);
            if (!presyn_seg) continue;

            // Находим aIN на той же стороне и в том же сегменте
            float px = presyn_seg->position.x;
            int presyn_seg_idx = (int)(-presyn_seg->position.z / 150.0f + 0.5f);
            if (presyn_seg_idx < 0 || presyn_seg_idx >= n_seg) continue;

            auto& ain_pool = (px < 0) ? left_ain[presyn_seg_idx] : right_ain[presyn_seg_idx];
            for (auto& ainfo : ain_pool) {
                if (ainfo.axon_ids.empty()) continue;
                // aIN аксон → dIN PRESYNAPSE (GABA-A, вес 0.15 — слабое пресинаптическое торможение)
                make_chem_syn(ainfo.axon_ids[0], presyn_id,
                              ModifierType::MOD_NT_RECEPTOR_GABAA, 1, 0.15f, true);
                added++;
                break; // один aIN на пресинапс
            }
        }
    }

    total_synapses_ += added;
    return added;
}

// ── add_glial_network() — радиальная глия: K⁺-буферинг, синцитий ─────────────
// Создаёт сеть глиальных клеток, связанных с нейронами через EXTRA_ONLY
// (coupling_resistance=0) и друг с другом через AXIAL (синцитий connexin-43).
int TadpoleDevelop::add_glial_network() {
    int added = 0;

    // Идентификация глиальных клеток: наличие MOD_GLIAL_KIR41
    auto has_glial_mod = [&](const SegmentSnapshot& seg) -> bool {
        for (int j = 0; j < seg.modifier_count; j++)
            if (seg.modifiers[j].mod_type() == ModifierType::MOD_GLIAL_KIR41) return true;
        return false;
    };

    // Собрать ID глиальных сом
    std::vector<uint32_t> glial_soma_ids;
    std::map<int, std::vector<uint32_t>> glial_by_seg;
    std::map<int, std::vector<uint32_t>> glial_left, glial_right;

    for (auto& seg : model_.segments) {
        if (seg.type != SegmentType::SOMA) continue;
        if (!has_glial_mod(seg)) continue;
        glial_soma_ids.push_back(seg.id);
        int seg_idx = (int)(-seg.position.z / 150.0f + 0.5f);
        if (seg_idx < 0) seg_idx = 0;
        glial_by_seg[seg_idx].push_back(seg.id);
        if (seg.position.x < 0) glial_left[seg_idx].push_back(seg.id);
        else glial_right[seg_idx].push_back(seg.id);
    }

    if (glial_soma_ids.empty()) return 0;

    // ── Глия↔нейроны: EXTRA_ONLY связи (coupling_resistance=0) ──────
    for (auto& glia_seg : model_.segments) {
        if (glia_seg.type != SegmentType::SOMA || !has_glial_mod(glia_seg)) continue;

        int gseg = (int)(-glia_seg.position.z / 150.0f + 0.5f);
        if (gseg < 0) gseg = 0;

        for (auto& neuro_seg : model_.segments) {
            if (neuro_seg.type != SegmentType::SOMA) continue;
            if (neuro_seg.id == glia_seg.id || has_glial_mod(neuro_seg)) continue;

            int nseg = (int)(-neuro_seg.position.z / 150.0f + 0.5f);
            if (nseg < 0) nseg = 0;
            if (abs(nseg - gseg) > 1) continue;

            IntraConnection conn;
            conn.segment_a = glia_seg.id;
            conn.segment_b = neuro_seg.id;
            // Глия↔нейрон: R=100 для эффективной K⁺ буферизации (не шорт, но достаточно низкое)
            conn.is_intracellular = 1;
            model_.connections.push_back(conn);
            added++;
        }
    }

    // ── Глия↔глия: AXIAL связи (синцитий connexin-43) ──────────────
    for (auto& [seg_idx, ids] : glial_by_seg) {
        for (auto id_l : glial_left[seg_idx])
            for (auto id_r : glial_right[seg_idx]) {
                IntraConnection conn;
                conn.segment_a = id_l; conn.segment_b = id_r;
                conn.is_intracellular = 1;
                model_.connections.push_back(conn);
                added++;
            }

        if (glial_by_seg.count(seg_idx - 1)) {
            for (auto id_curr : ids) {
                for (auto id_prev : glial_by_seg[seg_idx - 1]) {
                    auto* s1 = model_.find_segment(id_curr);
                    auto* s2 = model_.find_segment(id_prev);
                    if (!s1 || !s2) continue;
                    if ((s1->position.x < 0) != (s2->position.x < 0)) continue;
                    IntraConnection conn;
                    conn.segment_a = id_curr; conn.segment_b = id_prev;
                    conn.is_intracellular = 1;
                    model_.connections.push_back(conn);
                    added++;
                }
            }
        }
    }

    // ── Глиальные модификаторы: Na/K-насос с α2-параметрами ─────────
    for (uint32_t gid : glial_soma_ids) {
        auto* seg = model_.find_segment(gid);
        if (!seg) continue;
        for (int j = 0; j < seg->modifier_count; j++) {
            if (seg->modifiers[j].mod_type() == ModifierType::MOD_GLIAL_NAK_PUMP) {
                seg->modifiers[j].state[0] = 0.08f;  // p_rate: α2-изоформа
            }
        }
    }

    printf("[Tadpole] Глия: %d связей (EXTRA_ONLY+синцитий), %zu клеток\n",
           added, glial_soma_ids.size());
    return added;
}