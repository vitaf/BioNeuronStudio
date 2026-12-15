// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// blueprint_assembly.h — сборка CompartmentBlueprint → SegmentSnapshot (без ImGui).
// Вынесено из CellLibraryPanel для юнит-тестирования геометрии дендритов (ветвление/taper).

#pragma once
#include "data_model.h"
#include "neuron_library.h"
#include <cmath>
#include <functional>

// ── Профиль проксимально-дистального градиента ───────────────────────────
// t: 0=проксимально → 1=дистально; multiplier — дистальный множитель (1=равномерно).
inline float gradient_profile(float t, float multiplier, GradientForm form) {
    switch (form) {
        case GradientForm::EXPONENTIAL: return powf(multiplier, t);
        case GradientForm::SIGMOIDAL:   return 1.0f + (multiplier - 1.0f) / (1.0f + expf(-8.0f * (t - 0.5f)));
        case GradientForm::LINEAR:
        default:                        return 1.0f + (multiplier - 1.0f) * t;
    }
}

// ── Геометрия для ветвления дендритов (только 3D-раскладка, НЕ биофизика) ──
inline Vec3 v3_norm(Vec3 v) {
    float l = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (l < 1e-6f) return {0, 0, 1};
    return {v.x / l, v.y / l, v.z / l};
}
inline Vec3 v3_perp(Vec3 d) {
    // Единичный вектор, перпендикулярный d (для плоскости бифуркации).
    Vec3 ref = (fabsf(d.z) < 0.9f) ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
    Vec3 u = {d.y * ref.z - d.z * ref.y, d.z * ref.x - d.x * ref.z, d.x * ref.y - d.y * ref.x};
    return v3_norm(u);
}
inline Vec3 v3_rotate(Vec3 d, Vec3 axis, float ang) {
    // Поворот единичного d в плоскости (d, axis), axis ⊥ d, |axis|=1:
    // d' = d·cos(ang) + axis·sin(ang).
    float c = cosf(ang), s = sinf(ang);
    return {d.x * c + axis.x * s, d.y * c + axis.y * s, d.z * c + axis.z * s};
}

// ── Сборка дендритного дерева (ветвление Rall 3/2 + tapering) ────────────
// Генерирует из CompartmentBlueprint бинарное дерево сегментов DENDRITE:
//   · branch_order — глубина бифуркаций (0 = одна ветвь). Радиус дочерней ветви —
//     по закону Rall 3/2 (Rall 1959): d_child = d_parent · 2^(−2/3) ≈ 0.63.
//   · taper_ratio/taper_form — убывание радиуса вдоль каждой ветви (r_prox → r_dist).
//   · Градиент модификаторов — по пути от сомы (непрерывный проксимально-дистальный).
// Для branch_order=0 и taper_ratio=1.0 геометрия и градиент полностью совпадают с прежней
// плоской сборкой (без регрессий).
inline void buildDendriteTree(NetworkModel& model, const NeuronBlueprint& bp,
                              const CompartmentBlueprint& dd,
                              Vec3 soma_pos, uint32_t neuron_id, uint32_t soma_id,
                              const float intra_ions[ION_COUNT]) {
    if (dd.count <= 0) return;
    float sr = bp.soma_radius_um;
    Vec3 dir = {dd.dir_x, dd.dir_y, dd.dir_z};   // сырое направление (для первичной ветви — как прежде)
    Vec3 dn_start = {soma_pos.x + dir.x * sr,
                     soma_pos.y + dir.y * sr,
                     soma_pos.z + dir.z * sr};

    int levels = dd.branch_order;
    float seg_len = dd.length_um;
    float branch_len = seg_len * dd.count;
    float total_path = branch_len * (levels + 1);
    if (total_path < 1e-6f) total_path = 1.0f;

    std::function<void(Vec3, Vec3, float, float, int, float, uint32_t)> buildBranch;
    buildBranch = [&](Vec3 start, Vec3 bdir, float r_prox, float r_dist,
                      int level, float path_base, uint32_t prev_id) {
        uint32_t prev = prev_id;
        for (int i = 0; i < dd.count; i++) {
            SegmentSnapshot dn;
            dn.id = 1;
            for (auto& seg : model.segments) if (seg.id >= dn.id) dn.id = seg.id + 1;
            dn.type = SegmentType::DENDRITE;
            float t = (dd.count > 1) ? (float)i / (float)(dd.count - 1) : 0.0f;
            // Радиус: tapering r_prox → r_dist вдоль ветви.
            float r = (dd.taper_form == GradientForm::EXPONENTIAL && r_prox > 1e-6f)
                ? r_prox * powf(r_dist / r_prox, t)
                : r_prox + (r_dist - r_prox) * t;
            dn.radius = r;
            dn.length = seg_len;
            dn.position = {start.x + bdir.x * seg_len * i,
                           start.y + bdir.y * seg_len * i,
                           start.z + bdir.z * seg_len * i};
            dn.direction = {bdir.x, bdir.y, bdir.z};
            dn.V_m = bp.resting_V_m; dn.prev_V_m = bp.resting_V_m;
            dn.neuron_id = neuron_id;
            for (int j = 0; j < ION_COUNT; j++) dn.intra_ions[j] = intra_ions[j];
            // Градиент: плоский дендрит — прежняя формула (без регрессий); дерево — по пути от сомы.
            float norm = (levels == 0) ? t
                : (path_base + (i + 1) * seg_len) / total_path;
            if (norm > 1.0f) norm = 1.0f;
            for (int j = 0; j < dd.modifier_count; j++) {
                dn.add_modifier(dd.modifiers[j].type,
                                dd.modifiers[j].density * gradient_profile(norm, dd.modifiers[j].gradient, dd.modifiers[j].form));
            }
            model.segments.push_back(dn);
            IntraConnection conn; conn.id = model.connections.size() + 1;
            conn.segment_a = prev; conn.segment_b = dn.id;
            model.connections.push_back(conn);
            prev = dn.id;
        }
        // Бифуркация: 2 дочерние ветви, радиус × 2^(−2/3) (Rall 3/2), угол ±branch_angle.
        if (level < levels) {
            Vec3 end_pos = {start.x + bdir.x * branch_len,
                            start.y + bdir.y * branch_len,
                            start.z + bdir.z * branch_len};
            float child_r_prox = r_dist * dd.bifurcation_ratio;
            float child_r_dist = child_r_prox * dd.taper_ratio;
            Vec3 udir = v3_norm(bdir);
            Vec3 axis = v3_perp(udir);
            float ang = dd.branch_angle_deg * 3.14159265358979f / 180.0f;
            Vec3 c1 = v3_rotate(udir, axis, +ang);
            Vec3 c2 = v3_rotate(udir, axis, -ang);
            float child_path_base = path_base + branch_len;
            buildBranch(end_pos, c1, child_r_prox, child_r_dist, level + 1, child_path_base, prev);
            buildBranch(end_pos, c2, child_r_prox, child_r_dist, level + 1, child_path_base, prev);
        } else if (dd.tuft_fanout > 0) {
            // ── Дистальный туфт/кисть (апикальный туфт, unipolar brush, арбор биполяра) ──
            // Веер коротких тонких веточек из конца терминальной ветви. Длина 0.3×, радиус 0.7× —
            // приближение (точные per-type из реконструкций; см. DENDRITE_MORPHOLOGY.md).
            Vec3 end_pos = {start.x + bdir.x * branch_len,
                            start.y + bdir.y * branch_len,
                            start.z + bdir.z * branch_len};
            Vec3 udir = v3_norm(bdir);
            Vec3 axis = v3_perp(udir);
            float tlen = seg_len * 0.3f;
            float trad = r_dist * 0.7f;
            for (int k = 0; k < dd.tuft_fanout; k++) {
                float frac = (dd.tuft_fanout > 1) ? (float)k / (float)(dd.tuft_fanout - 1) : 0.0f;
                float ang = (frac - 0.5f) * 1.5707963f;  // ±45° веер
                Vec3 tdir = v3_rotate(udir, axis, ang);
                SegmentSnapshot tn;
                tn.id = 1;
                for (auto& seg : model.segments) if (seg.id >= tn.id) tn.id = seg.id + 1;
                tn.type = SegmentType::DENDRITE;
                tn.position = {end_pos.x, end_pos.y, end_pos.z};  // туфт исходит из конца родительской ветви (без зазора tlen)
                tn.radius = trad;
                tn.length = tlen;
                tn.direction = {tdir.x, tdir.y, tdir.z};
                tn.V_m = bp.resting_V_m; tn.prev_V_m = bp.resting_V_m;
                tn.neuron_id = neuron_id;
                for (int j = 0; j < ION_COUNT; j++) tn.intra_ions[j] = intra_ions[j];
                for (int j = 0; j < dd.modifier_count; j++) {
                    tn.add_modifier(dd.modifiers[j].type,
                                    dd.modifiers[j].density * gradient_profile(1.0f, dd.modifiers[j].gradient, dd.modifiers[j].form));
                }
                model.segments.push_back(tn);
                IntraConnection conn; conn.id = model.connections.size() + 1;
                conn.segment_a = prev; conn.segment_b = tn.id;
                model.connections.push_back(conn);
            }
        }
    };

    buildBranch(dn_start, dir, dd.radius_um, dd.radius_um * dd.taper_ratio, 0, 0.0f, soma_id);
}

// ── Миелин-блокировка типов (зеркало Core kernel_dispatch.h is_myelin_blocked) ──
// Миелин (MOD_MYELIN) блокирует мембранные каналы на интерноде, НО не насосы/транспортёры/внутриклеточные.
inline bool myelin_blocks_type(ModifierType type) {
    if ((int)type <= (int)ModifierType::MOD_IONOTROPIC_CL) return true;  // IONOTROPIC_NAK(0)/CAV13(1)/IONOTROPIC_CL(2)
    switch (type) {
        case ModifierType::MOD_K2P_LEAK:
        case ModifierType::MOD_TASK:
        case ModifierType::MOD_CAN:
        case ModifierType::MOD_PKD2L1:
        case ModifierType::MOD_NALCN:
        case ModifierType::MOD_KV42:
        case ModifierType::MOD_KV31:
        case ModifierType::MOD_KV7_MCURRENT:
        case ModifierType::MOD_KV_DELAYED_RECTIFIER:
        case ModifierType::MOD_KNA_CHANNEL:
        case ModifierType::MOD_NAP_CHANNEL:
        case ModifierType::MOD_CA_L_TYPE:
        case ModifierType::MOD_PIR_TTYPE_CALCIUM:
        case ModifierType::MOD_CAV21:
        case ModifierType::MOD_HCN1:
        case ModifierType::MOD_HCN2:
        case ModifierType::MOD_HCN3:
        case ModifierType::MOD_HCN4:
        case ModifierType::MOD_SK_CHANNEL:
        case ModifierType::MOD_BK_CHANNEL:
            return true;
        default:
            return false;  // насосы/транспортёры/внутриклеточные — НЕ блокируются
    }
}

// Длина узла Ранвье (немиелинизированная щель между интернодами) — литература 1–2 мкм.
static const float NODE_RANVIER_LEN_UM = 1.5f;

// ── Сборка полного нейрона (сома + AIS + аксон + дендриты) из NeuronBlueprint ──
// Единая реализация для панели клеток и юнит-тестов. position — положение сомы.
inline void assembleNeuronAt(NetworkModel& model, const NeuronBlueprint& bp, const Vec3& position) {
    // Сома
    SegmentSnapshot soma;
    soma.id = 1;
    for (auto& seg : model.segments) if (seg.id >= soma.id) soma.id = seg.id + 1;
    soma.type = SegmentType::SOMA;
    soma.position = position;
    soma.radius = bp.soma_radius_um;
    soma.length = bp.soma_radius_um * 2.0f;
    soma.direction = {0, 1, 0};
    soma.V_m = bp.resting_V_m; soma.prev_V_m = bp.resting_V_m;
    soma.neuron_id = 1;
    for (auto& n : model.neurons) {
        if (n.id >= 0xFFFFFF00u) continue;  // резерв: глия (0xFFFFFFFE), СМЖ (0xFFFFFFFD), астроцит (0xFFFFFFFF) — не считать за нейрон
        if (n.id >= soma.neuron_id) soma.neuron_id = n.id + 1;
    }
    soma.intra_ions[0] = 10;    // Na+
    soma.intra_ions[1] = 140;   // K+
    soma.intra_ions[2] = 0.0001f; // Ca2+
    soma.intra_ions[3] = 10;    // Cl-
    soma.intra_ions[4] = 1;     // Mg2+ (внутриклеточный ~1 мМ)
    soma.extra_ions[0] = 140;   // Na+ (внеклеточный ~140 мМ)
    soma.extra_ions[1] = 5;     // K+ (внеклеточный ~5 мМ)
    soma.extra_ions[2] = 1.2;   // Ca2+ (внеклеточный ~1.2 мМ)
    soma.extra_ions[3] = 130;   // Cl- (внеклеточный ~130 мМ)
    soma.extra_ions[4] = 2;     // Mg2+ (внеклеточный ~2 мМ)
    for (int i = 0; i < bp.soma_modifier_count; i++)
        soma.add_modifier(bp.soma_modifiers[i].type, bp.soma_modifiers[i].density);
    model.segments.push_back(soma);
    uint32_t soma_id = soma.id;
    uint32_t prev_seg = soma_id;   // сома → AIS (если есть) → аксон

    // AIS (аксонный холмик) — место инициации ПД, высокий Na. Тонкий, коллинеарен аксону.
    if (bp.ais.count > 0) {
        float sr = bp.soma_radius_um;
        Vec3 ais_start = {soma.position.x + bp.ais.dir_x * sr,
                          soma.position.y + bp.ais.dir_y * sr,
                          soma.position.z + bp.ais.dir_z * sr};
        for (int i = 0; i < bp.ais.count; i++) {
            SegmentSnapshot ais;
            ais.id = 1;
            for (auto& seg : model.segments) if (seg.id >= ais.id) ais.id = seg.id + 1;
            ais.type = SegmentType::AXON;
            ais.position = {ais_start.x + bp.ais.dir_x * bp.ais.length_um * i,
                            ais_start.y + bp.ais.dir_y * bp.ais.length_um * i,
                            ais_start.z + bp.ais.dir_z * bp.ais.length_um * i};
            ais.radius = bp.ais.radius_um;
            ais.length = bp.ais.length_um;
            ais.direction = {bp.ais.dir_x, bp.ais.dir_y, bp.ais.dir_z};
            ais.V_m = bp.resting_V_m; ais.prev_V_m = bp.resting_V_m;
            ais.neuron_id = soma.neuron_id;
            for (int j = 0; j < ION_COUNT; j++) ais.intra_ions[j] = soma.intra_ions[j];
            for (int j = 0; j < bp.ais.modifier_count; j++) {
                float norm = (bp.ais.count > 1) ? (float)i / (float)(bp.ais.count - 1) : 0.0f;
                ais.add_modifier(bp.ais.modifiers[j].type,
                                 bp.ais.modifiers[j].density * gradient_profile(norm, bp.ais.modifiers[j].gradient, bp.ais.modifiers[j].form));
            }
            if (i == bp.ais.count - 1) {  // дистальный AIS-сегмент: Nav1.6 + β4 + Ankyrin-G (Hu 2009/Tian 2014)
                for (int j = 0; j < bp.ais.distal_modifier_count; j++)
                    ais.add_modifier(bp.ais.distal_modifiers[j].type, bp.ais.distal_modifiers[j].density);
            }
            model.segments.push_back(ais);
            IntraConnection conn; conn.id = model.connections.size() + 1;
            conn.segment_a = prev_seg; conn.segment_b = ais.id;
            model.connections.push_back(conn);
            prev_seg = ais.id;
        }
    }

    // Аксон (от AIS или поверхности сомы)
    if (bp.axon.count > 0) {
        float step_len = bp.axon.length_um;
        float sr = bp.soma_radius_um;
        float ais_offset = bp.ais.length_um * bp.ais.count;  // аксон начинается после AIS
        Vec3 ax_start = {soma.position.x + bp.axon.dir_x * (sr + ais_offset),
                         soma.position.y + bp.axon.dir_y * (sr + ais_offset),
                         soma.position.z + bp.axon.dir_z * (sr + ais_offset)};
        uint32_t prev = prev_seg;
        int myelin_spacing = 2;
        if (bp.axon.myelinated) {
            float diameter = 2.0f * bp.axon.radius_um;
            myelin_spacing = (int)(100.0f * diameter / bp.axon.length_um);
            if (myelin_spacing < 2) myelin_spacing = 2;
        }
        if (bp.axon.t_ascend_um > 0) {
            // ── T-аксон (гранула мозжечка, Ramón y Cajal / Eccles 1967) ──
            Vec3 up = {0.0f, 1.0f, 0.0f};
            Vec3 bif_pos = {ax_start.x + up.x * bp.axon.t_ascend_um,
                            ax_start.y + up.y * bp.axon.t_ascend_um,
                            ax_start.z + up.z * bp.axon.t_ascend_um};
            auto push_axon = [&](Vec3 pos, Vec3 dir, float len, uint32_t from_id) -> uint32_t {
                SegmentSnapshot ax;
                ax.id = 1;
                for (auto& seg : model.segments) if (seg.id >= ax.id) ax.id = seg.id + 1;
                ax.type = SegmentType::AXON;
                ax.position = pos; ax.radius = bp.axon.radius_um; ax.length = len; ax.direction = dir;
                ax.V_m = bp.resting_V_m; ax.prev_V_m = bp.resting_V_m; ax.neuron_id = soma.neuron_id;
                for (int j = 0; j < ION_COUNT; j++) ax.intra_ions[j] = soma.intra_ions[j];
                for (int j = 0; j < bp.axon.modifier_count; j++)
                    ax.add_modifier(bp.axon.modifiers[j].type, bp.axon.modifiers[j].density);
                model.segments.push_back(ax);
                IntraConnection conn; conn.id = model.connections.size() + 1;
                conn.segment_a = from_id; conn.segment_b = ax.id;
                model.connections.push_back(conn);
                return ax.id;
            };
            uint32_t asc_id = push_axon(ax_start, up, bp.axon.t_ascend_um, prev);
            for (int side = 0; side < 2; side++) {
                float sign = (side == 0) ? 1.0f : -1.0f;
                Vec3 bdir = {bp.axon.dir_x * sign, bp.axon.dir_y * sign, bp.axon.dir_z * sign};
                uint32_t bprev = asc_id;
                for (int i = 0; i < bp.axon.count; i++) {
                    Vec3 pos = {bif_pos.x + bdir.x * step_len * i,
                                bif_pos.y + bdir.y * step_len * i,
                                bif_pos.z + bdir.z * step_len * i};
                    bprev = push_axon(pos, bdir, step_len, bprev);
                }
            }
        } else {
            float ax_dist = 0.0f;
            for (int i = 0; i < bp.axon.count; i++) {
                bool is_node = bp.axon.myelinated && (i % myelin_spacing == 0);
                SegmentSnapshot ax;
                ax.id = 1;
                for (auto& seg : model.segments) if (seg.id >= ax.id) ax.id = seg.id + 1;
                ax.type = SegmentType::AXON;
                ax.position = {ax_start.x + bp.axon.dir_x * ax_dist,
                               ax_start.y + bp.axon.dir_y * ax_dist,
                               ax_start.z + bp.axon.dir_z * ax_dist};
                ax.radius = bp.axon.radius_um;
                ax.length = is_node ? NODE_RANVIER_LEN_UM : step_len;
                ax.direction = {bp.axon.dir_x, bp.axon.dir_y, bp.axon.dir_z};
                ax.V_m = bp.resting_V_m; ax.prev_V_m = bp.resting_V_m;
                ax.neuron_id = soma.neuron_id;
                for (int j = 0; j < ION_COUNT; j++) ax.intra_ions[j] = soma.intra_ions[j];
                for (int j = 0; j < bp.axon.modifier_count; j++) {
                    if (bp.axon.myelinated && !is_node && myelin_blocks_type(bp.axon.modifiers[j].type)) continue;
                    float norm = (bp.axon.count > 1) ? (float)i / (float)(bp.axon.count - 1) : 0.0f;
                    ax.add_modifier(bp.axon.modifiers[j].type,
                                    bp.axon.modifiers[j].density * gradient_profile(norm, bp.axon.modifiers[j].gradient, bp.axon.modifiers[j].form));
                }
                if (i == bp.axon.count - 1) {  // терминаль (пресинаптический бутон): Cav2.1 и др. — только здесь
                    for (int j = 0; j < bp.axon.terminal_modifier_count; j++)
                        ax.add_modifier(bp.axon.terminal_modifiers[j].type, bp.axon.terminal_modifiers[j].density);
                }
                if (bp.axon.myelinated && !is_node) {
                    ax.add_modifier(ModifierType::MOD_MYELIN, 1.0f);
                    for (int j = 0; j < ax.modifier_count; j++)  // state[0] = g_ratio (толщина миелина → Core C_m factor)
                        if (ax.modifiers[j].mod_type() == ModifierType::MOD_MYELIN) ax.modifiers[j].state[0] = bp.axon.g_ratio;
                }
                ax_dist += ax.length;
                model.segments.push_back(ax);
                IntraConnection conn; conn.id = model.connections.size() + 1;
                conn.segment_a = prev; conn.segment_b = ax.id;
                model.connections.push_back(conn);
                prev = ax.id;
            }
        }
    }

    // Дендриты (от поверхности сомы) — ветвление (Rall 3/2) + tapering.
    for (int d = 0; d < bp.dendrite_count; d++) {
        buildDendriteTree(model, bp, bp.dendrites[d],
                          soma.position, soma.neuron_id, soma_id, soma.intra_ions);
    }

    // Нейрон
    NeuronInfo neuron; neuron.id = soma.neuron_id;
    model.neurons.push_back(neuron);
}

// Обёртка: размещение рядом по X (легаси-сигнатура).
inline void assembleNeuron(NetworkModel& model, const NeuronBlueprint& bp, float x_offset) {
    assembleNeuronAt(model, bp, Vec3{x_offset, 0.0f, 0.0f});
}
