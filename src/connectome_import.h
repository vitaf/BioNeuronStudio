// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// connectome_import.h — импорт коннектома личинки Drosophila (Winding 2023) → NetworkModel.
// 2 таблицы: (1) матрица смежности all-all_connectivity_matrix.csv (header=skeleton id,
// клетки = число синапсов pre→post); (2) annotations.csv (left_id,right_id,celltype,
// additional_annotations,level_7_cluster). Импорт: skeleton id → сегмент (сома) + нейрон;
// ненулевая клетка матрицы → синапс.
// Фаза 6.1 (био-аннотация): тип клетки+модальность → blueprint (soma-моды, Single Source из
// neuron_library.h) + NT → рецептор (skeleton_nt.csv, Eckstein GT: ACh→nAChR, GABA→GABA_A,
// Glu→GluCl тормозный, DA→D1, 5HT→5HT1A, octopamine→Octβ1R). Тип NT выброса Core выводит
// сам из типа рецептора (nt_type_from_receptor_type) — поставить рецептор достаточно.

#pragma once
#include "data_model.h"
#include "neuron_library.h"
#include "blueprint_assembly.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <cmath>
#include <vector>
#include <unordered_map>
#include <string>

namespace ConnectomeImport {

// Парсит CSV-строку, вызывает cb(index, token) для каждого поля.
template <typename F>
static inline void split_csv(const char* line, F&& cb) {
    const char* p = line;
    int idx = 0;
    char tok[256];
    while (*p) {
        size_t n = 0;
        while (*p && *p != ',' && *p != '\n' && *p != '\r' && n < sizeof(tok) - 1) tok[n++] = *p++;
        tok[n] = '\0';
        cb(idx++, tok);
        if (*p == ',') p++;
        else if (*p == '\n' || *p == '\r' || *p == '\0') break;
    }
}

// ── NT → постсинаптический рецептор (личинка Drosophila, Eckstein 2020/2024) ──
// Критично: у дрозофилы центральный глутамат ТОРМОЗНЫЙ (GluClα Cl⁻-канал), НЕ AMPA/NMDA.
inline ModifierType nt_to_receptor(const char* nt) {
    if (!nt) return ModifierType::MOD_NT_RECEPTOR_NICOTINIC;
    if (!strcmp(nt, "acetylcholine")) return ModifierType::MOD_NT_RECEPTOR_NICOTINIC;
    if (!strcmp(nt, "gaba"))          return ModifierType::MOD_NT_RECEPTOR_GABAA;
    if (!strcmp(nt, "glutamate"))     return ModifierType::MOD_GLUCL;       // GluClα — тормозный Cl⁻
    if (!strcmp(nt, "dopamine"))      return ModifierType::MOD_NT_RECEPTOR_D1;
    if (!strcmp(nt, "serotonin"))     return ModifierType::MOD_NT_RECEPTOR_5HT1A;
    if (!strcmp(nt, "octopamine"))    return ModifierType::MOD_OCTB1R;
    if (!strcmp(nt, "histamine"))     return ModifierType::MOD_HISCL;        // HisCl — гистамин-Cl⁻ тормозный
    if (!strcmp(nt, "tyramine"))      return ModifierType::MOD_TYRR;         // TyrR — тирамин (гистамину сродствен)
    return ModifierType::MOD_NT_RECEPTOR_NICOTINIC;  // default ACh (для unknown)
}

// ── Тип клетки (+модальность) → blueprint (Single Source: Drosophila::* из neuron_library.h) ──
inline NeuronBlueprint celltype_blueprint(const char* celltype, const char* modality) {
    using namespace NeuronLibrary::Drosophila;
    if (celltype && !strcmp(celltype, "KC")) return kenyonCell();
    if (celltype && !strcmp(celltype, "sensory")) {
        if (modality && strstr(modality, "olfactory")) return olfactoryReceptorNeuron();
        if (modality && strstr(modality, "gustatory")) return gustatoryNeuron();
        if (modality && strstr(modality, "visual"))    return photoreceptor();
        if (modality && (strstr(modality, "mechano") || strstr(modality, "proprio")))
            return mechanosensoryNeuron();
        return mechanosensoryNeuron();  // прочие сенсорные (thermo/gut/noci) — базовый сенсорный состав
    }
    return localInterneuron();  // PN/LHN/LN/DN-*/CN/MBON/MBIN/... — спайковый интернейрон
}

// ── Загрузка skeleton→NT (skeleton_nt.csv: skeleton_id,name,celltype,neurotransmitter) ──
inline void load_skeleton_nt(const char* csv, std::unordered_map<uint32_t, std::string>& out) {
    FILE* f = fopen(csv, "rb");
    if (!f) return;
    char line[512];
    if (fgets(line, sizeof(line), f)) { /* header */ }
    while (fgets(line, sizeof(line), f)) {
        uint32_t sid = 0; char nt[64] = {};
        split_csv(line, [&](int i, const char* tok) {
            if (i == 0) sid = (uint32_t)strtoul(tok, nullptr, 10);
            else if (i == 3) strncpy(nt, tok, sizeof(nt) - 1);
        });
        if (sid) out[sid] = nt;
    }
    fclose(f);
}

// ── Загрузка skeleton→нейропептид (neuropeptide_map.tsv: skeleton_id \t name \t neuropeptide \t ...) ──
inline void load_neuropeptide_map(const char* tsv, std::unordered_map<uint32_t, std::string>& out) {
    FILE* f = fopen(tsv, "rb");
    if (!f) return;
    char line[512];
    if (fgets(line, sizeof(line), f)) { /* header */ }
    while (fgets(line, sizeof(line), f)) {
        uint32_t sid = 0; char pep[64] = {};
        const char* p = line; int idx = 0;
        char tok[256];
        while (*p) {
            size_t n = 0;
            while (*p && *p != '\t' && *p != '\n' && *p != '\r' && n < sizeof(tok) - 1) tok[n++] = *p++;
            tok[n] = '\0';
            if (idx == 0) sid = (uint32_t)strtoul(tok, nullptr, 10);
            else if (idx == 2) strncpy(pep, tok, sizeof(pep) - 1);
            idx++;
            if (*p == '\t') p++;
            else if (*p == '\n' || *p == '\r' || *p == '\0') break;
        }
        if (sid) out[sid] = pep;
    }
    fclose(f);
}

// ── Нейропептид → метаботропный GPCR-рецептор (личинка дрозофилы, #153) ──
// Возвращает -1, если пептид не опознан или его рецептор ещё не смоделирован (RTK/GC — Фазы 2/3).
inline ModifierType peptide_to_receptor(const char* pep) {
    if (!pep || !pep[0]) return (ModifierType)-1;
    if (strncmp(pep, "NPF", 3) == 0)           return ModifierType::MOD_NPFR;
    if (strncmp(pep, "Dms", 3) == 0)           return ModifierType::MOD_DMSR1;
    if (strncmp(pep, "Hugin-PK", 8) == 0)      return ModifierType::MOD_PK2R1;
    if (strncmp(pep, "CRZ", 3) == 0)           return ModifierType::MOD_CRZR;
    if (strncmp(pep, "CAPA", 4) == 0)          return ModifierType::MOD_CAPAR;
    if (strncmp(pep, "DH44", 4) == 0)          return ModifierType::MOD_DH44R1;
    if (strncmp(pep, "DH31", 4) == 0)          return ModifierType::MOD_DH31R;
    return (ModifierType)-1;  // DILP/PTTH/EH/ITP (RTK/GC) или unknown
}

// ── Сигнальные рецепторы (Gs/Gq — return 0, питают пул) — нужны СЕГМЕНТНЫМИ модами, не post_receptor ──
// (#162) Пул (camp_pka_step/plc_ip3_dag_step) читает ТОЛЬКО сегментные моды (seg_modifier), поэтому
// Gs/Gq-рецептор в post_receptors «мёртв». Gi-рецепторы (NPFR/DmsR/5HT1A) генерируют GIRK-ток — остаются post_receptors.
inline bool is_signal_only_receptor(ModifierType t) {
    uint16_t v = (uint16_t)t;
    return v == (uint16_t)ModifierType::MOD_NT_RECEPTOR_D1 || v == (uint16_t)ModifierType::MOD_OCTB1R ||
           v == (uint16_t)ModifierType::MOD_CRZR || v == (uint16_t)ModifierType::MOD_PK2R1 ||
           v == (uint16_t)ModifierType::MOD_PK2R2 || v == (uint16_t)ModifierType::MOD_CAPAR ||
           v == (uint16_t)ModifierType::MOD_DH44R1 || v == (uint16_t)ModifierType::MOD_DH44R2 ||
           v == (uint16_t)ModifierType::MOD_DH31R;
}

inline ModifierType signal_receptor_pool(ModifierType t) {
    uint16_t v = (uint16_t)t;
    if (v == (uint16_t)ModifierType::MOD_NT_RECEPTOR_D1 || v == (uint16_t)ModifierType::MOD_OCTB1R ||
        v == (uint16_t)ModifierType::MOD_DH44R1 || v == (uint16_t)ModifierType::MOD_DH44R2 ||
        v == (uint16_t)ModifierType::MOD_DH31R) return ModifierType::MOD_CAMP_PKA;
    return ModifierType::MOD_PLC_IP3_DAG;  // CrzR/PK2R1/PK2R2/CapaR
}

// ── Реальная морфология (L1EM SWC, редуцированная) ──
struct MorphSeg { int32_t type; float x, y, z, length, r; int32_t parent; };
struct Morphology { float soma[4]; std::vector<MorphSeg> segs; };

// Читает morph.bin (генератор: analiz/morph_to_bin.py) → skid → морфология.
inline bool load_morphology(const char* path, std::unordered_map<uint32_t, Morphology>& out) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    uint32_t n = 0;
    if (fread(&n, 4, 1, f) != 1) { fclose(f); return false; }
    for (uint32_t i = 0; i < n; i++) {
        uint32_t skid = 0; if (fread(&skid, 4, 1, f) != 1) break;
        Morphology m;
        if (fread(m.soma, 4, 4, f) != 4) break;
        uint32_t ns = 0; if (fread(&ns, 4, 1, f) != 1) break;
        m.segs.resize(ns);
        for (uint32_t j = 0; j < ns; j++) {
            MorphSeg& s = m.segs[j];
            fread(&s.type, 4, 1, f);
            fread(&s.x, 4, 1, f); fread(&s.y, 4, 1, f); fread(&s.z, 4, 1, f);
            fread(&s.length, 4, 1, f); fread(&s.r, 4, 1, f);
            fread(&s.parent, 4, 1, f);
        }
        out[skid] = std::move(m);
    }
    fclose(f);
    return !out.empty();
}

// Импорт коннектома личинки Winding 2023. Возвращает число синапсов.
// nt_csv — путь к skeleton_nt.csv (Eckstein NT-аннотация); nullptr → все синапсы AMPA (легаси).
inline uint32_t import_larva(NetworkModel& model, const char* matrix_csv, const char* annotations_csv,
                             const char* nt_csv = nullptr, const char* neuropeptide_csv = nullptr) {
    // ── 0. NT-аннотация (Eckstein GT) ──
    std::unordered_map<uint32_t, std::string> skeleton_nt;
    if (nt_csv) load_skeleton_nt(nt_csv, skeleton_nt);

    // ── 0.5. Нейропептидная карта (neuropeptide_map.tsv: skeleton → конкретный пептид) ──
    std::unordered_map<uint32_t, std::string> peptide_by_id;
    if (neuropeptide_csv) load_neuropeptide_map(neuropeptide_csv, peptide_by_id);

    // ── 1. Аннотации: skeleton_id → celltype + additional_annotations (модальность) ──
    std::unordered_map<uint32_t, std::string> celltype_by_id;
    std::unordered_map<uint32_t, std::string> modality_by_id;
    {
        FILE* f = fopen(annotations_csv, "rb");
        if (!f) return 0;
        char line[4096];
        fgets(line, sizeof(line), f);  // header
        while (fgets(line, sizeof(line), f)) {
            uint32_t l = 0, r = 0;
            char ct[256] = {};
            char mod[512] = {};
            split_csv(line, [&](int i, const char* tok) {
                if (i == 0) { if (strcmp(tok, "no pair") != 0) l = (uint32_t)strtoul(tok, nullptr, 10); }
                else if (i == 1) { if (strcmp(tok, "no pair") != 0) r = (uint32_t)strtoul(tok, nullptr, 10); }
                else if (i == 2) strncpy(ct, tok, sizeof(ct) - 1);
                else if (i == 3) strncpy(mod, tok, sizeof(mod) - 1);
            });
            if (l) { celltype_by_id[l] = ct; modality_by_id[l] = mod; }
            if (r) { celltype_by_id[r] = ct; modality_by_id[r] = mod; }
        }
        fclose(f);
    }

    // ── 2. Матрица смежности: skeleton id колонок + рёбра ──
    std::vector<uint32_t> col_ids;   // skeleton id для каждого столбца (→ индекс сегмента)
    std::unordered_map<uint32_t, uint32_t> seg_index;  // skeleton id → индекс сегмента
    uint32_t n = 0;
    {
        FILE* f = fopen(matrix_csv, "rb");
        if (!f) return 0;
        char line[65536];
        if (!fgets(line, sizeof(line), f)) { fclose(f); return 0; }
        split_csv(line, [&](int i, const char* tok) {
            if (i == 0) return;  // пустая ячейка угла
            uint32_t id = (uint32_t)strtoul(tok, nullptr, 10);
            if (!seg_index.count(id)) { seg_index[id] = n++; col_ids.push_back(id); }
        });
        // ── Строим реальную морфологию (сома + дендриты + аксон) из morph.bin ──
        struct CompartmentIds { uint32_t soma_id = 0, dendrite_id = 0, axon_terminal_id = 0; };
        std::vector<CompartmentIds> compartment_by_neuron(col_ids.size());
        std::unordered_map<uint32_t, Morphology> morph;
        const char* morph_path = getenv("DROSOPHILA_MORPH_BIN");
        if (!morph_path) morph_path = "/home/vitaf/workarea/develop/MindCopy/analiz/l1em_swc/morph.bin";
        bool have_morph = load_morphology(morph_path, morph);
        model.segments.clear();
        model.neurons.clear();
        model.synapses.clear();
        model.connections.clear();
        uint32_t next_seg_id = 1;
        for (uint32_t k = 0; k < col_ids.size(); k++) {
            uint32_t id = col_ids[k];
            const char* ct = celltype_by_id.count(id) ? celltype_by_id[id].c_str() : "";
            const char* mod = modality_by_id.count(id) ? modality_by_id[id].c_str() : "";
            NeuronBlueprint bp = celltype_blueprint(ct, mod);
            uint32_t neuron_id = k + 1;
            size_t before = model.segments.size();

            auto mit = have_morph ? morph.find(id) : morph.end();
            if (mit == morph.end()) {
                // fallback: универсальная 3-компартментная (нет реального скелета)
                float ang = (float)k * 2.39996323f;
                float rad = 20.0f * sqrtf((float)k + 1.0f);
                Vec3 pos = {rad * cosf(ang), 0.0f, rad * sinf(ang)};
                assembleNeuronAt(model, bp, pos);
            } else {
                Morphology& m = mit->second;
                SegmentSnapshot soma;
                soma.id = next_seg_id++;
                soma.type = SegmentType::SOMA;
                soma.position = {m.soma[0], m.soma[1], m.soma[2]};
                soma.radius = m.soma[3] > 0.0f ? m.soma[3] : bp.soma_radius_um;
                soma.length = 2.0f * soma.radius;
                soma.direction = {0, 1, 0};
                soma.V_m = bp.resting_V_m; soma.prev_V_m = bp.resting_V_m;
                soma.neuron_id = neuron_id;
                soma.intra_ions[0]=10; soma.intra_ions[1]=140; soma.intra_ions[2]=0.0001f; soma.intra_ions[3]=10; soma.intra_ions[4]=1;
                soma.extra_ions[0]=140; soma.extra_ions[1]=5; soma.extra_ions[2]=1.2f; soma.extra_ions[3]=130; soma.extra_ions[4]=2;
                for (int j = 0; j < bp.soma_modifier_count; j++)
                    soma.add_modifier(bp.soma_modifiers[j].type, bp.soma_modifiers[j].density);
                model.segments.push_back(soma);
                uint32_t soma_id = soma.id;

                std::vector<uint32_t> seg_id(m.segs.size());
                uint32_t last_axon = 0;
                for (size_t j = 0; j < m.segs.size(); j++) {
                    MorphSeg& ms = m.segs[j];
                    SegmentSnapshot s;
                    s.id = next_seg_id++;
                    s.type = (ms.type == 2) ? SegmentType::AXON : SegmentType::DENDRITE;
                    s.position = {ms.x, ms.y, ms.z};
                    s.radius = ms.r > 0.0f ? ms.r : 0.5f;
                    s.length = ms.length > 0.0f ? ms.length : 1.0f;
                    s.direction = {0, 0, -1};
                    s.V_m = bp.resting_V_m; s.prev_V_m = bp.resting_V_m;
                    s.neuron_id = neuron_id;
                    for (int ii = 0; ii < ION_COUNT; ii++) { s.intra_ions[ii] = soma.intra_ions[ii]; s.extra_ions[ii] = soma.extra_ions[ii]; }
                    if (ms.type == 2) {
                        for (int jj = 0; jj < bp.axon.modifier_count; jj++)
                            s.add_modifier(bp.axon.modifiers[jj].type, bp.axon.modifiers[jj].density);
                    } else if (bp.dendrite_count > 0) {
                        for (int jj = 0; jj < bp.dendrites[0].modifier_count; jj++)
                            s.add_modifier(bp.dendrites[0].modifiers[jj].type, bp.dendrites[0].modifiers[jj].density);
                    }
                    // Fallback: сегмент без модов (униполярный нейрон без дендритов, или аксон без каналов)
                    // → сома-моды (пассивный leak + каналы), иначе компартмент «мёртвый» (нет RMP).
                    if (s.modifiers.empty()) {
                        for (int jj = 0; jj < bp.soma_modifier_count; jj++)
                            s.add_modifier(bp.soma_modifiers[jj].type, bp.soma_modifiers[jj].density);
                    }
                    model.segments.push_back(s);
                    seg_id[j] = s.id;
                    if (ms.type == 2) last_axon = s.id;
                    IntraConnection conn; conn.id = (uint32_t)model.connections.size() + 1;
                    conn.segment_a = (ms.parent == -1) ? soma_id : seg_id[ms.parent];
                    conn.segment_b = s.id;
                    model.connections.push_back(conn);
                }
                if (last_axon) {
                    for (auto& seg : model.segments)
                        if (seg.id == last_axon)
                            for (int jj = 0; jj < bp.axon.terminal_modifier_count; jj++)
                                seg.add_modifier(bp.axon.terminal_modifiers[jj].type, bp.axon.terminal_modifiers[jj].density);
                }
                // NeuronInfo для ручной сборки
                NeuronInfo ni; ni.id = neuron_id;
                model.neurons.push_back(ni);
            }

            // Найти компартменты среди новых сегментов.
            CompartmentIds cid;
            for (size_t i = before; i < model.segments.size(); i++) {
                SegmentSnapshot& s = model.segments[i];
                if (s.type == SegmentType::SOMA && !cid.soma_id) cid.soma_id = s.id;
                if (s.type == SegmentType::DENDRITE && !cid.dendrite_id) cid.dendrite_id = s.id;
                if (s.type == SegmentType::AXON) cid.axon_terminal_id = s.id;  // последний аксон = терминаль
            }
            if (!cid.dendrite_id) cid.dendrite_id = cid.soma_id;
            if (!cid.axon_terminal_id) cid.axon_terminal_id = cid.soma_id;
            compartment_by_neuron[k] = cid;
            NeuronInfo& ni = model.neurons.back();
            ni.name = std::to_string(id) + " " + celltype_by_id[id];
            ni.segment_start = (uint32_t)before;
            ni.segment_count = (uint32_t)(model.segments.size() - before);
            ni.soma_index = 0;
        }

        // ── map segment_id → индекс (для сегментных модов сигнальных рецепторов, #162) ──
        std::unordered_map<uint32_t, uint32_t> seg_id_to_index;
        seg_id_to_index.reserve(model.segments.size());
        for (uint32_t i = 0; i < model.segments.size(); i++)
            seg_id_to_index[model.segments[i].id] = i;
        std::unordered_map<uint32_t, ModifierType> segment_pool;   // segment_id → пул (dedup)
        std::unordered_map<uint64_t, float> receptor_density;       // (idx<<16|receptor) → Σ плотность

        // #162: сигнальный рецептор → сегментный мод на пост-дендрите (пул читает только сегментные).
        auto accumulate_signal = [&](ModifierType rt, uint32_t post_idx, float w) {
            if (!is_signal_only_receptor(rt)) return;
            uint32_t pseg = compartment_by_neuron[post_idx].dendrite_id;
            auto sit = seg_id_to_index.find(pseg);
            if (sit == seg_id_to_index.end()) return;
            segment_pool[pseg] = signal_receptor_pool(rt);
            receptor_density[((uint64_t)sit->second << 16) | (uint16_t)rt] += 1000.0f * w;
        };

        // ── Рёбра: строки = pre, столбцы = post ──
        uint32_t syn_count_total = 0;
        while (fgets(line, sizeof(line), f)) {
            uint32_t pre_id = 0;
            uint32_t pre_idx = 0;
            bool first = true;
            split_csv(line, [&](int i, const char* tok) {
                if (i == 0) { pre_id = (uint32_t)strtoul(tok, nullptr, 10); pre_idx = seg_index.count(pre_id) ? seg_index[pre_id] : (uint32_t)-1; return; }
                uint32_t post_idx = i - 1;
                if (post_idx >= col_ids.size() || pre_idx == (uint32_t)-1) return;
                float w = strtof(tok, nullptr);
                if (w <= 0.0f) return;
                SynapseSnapshot sy;
                sy.id = (uint32_t)model.synapses.size() + 1;
                sy.pre_id = compartment_by_neuron[pre_idx].axon_terminal_id;
                sy.post_id = compartment_by_neuron[post_idx].dendrite_id;
                sy.type = SynapseType::CHEMICAL;
                sy.weight = w;
                // ── NT → рецептор: по NT пресинаптического нейрона (Eckstein) ──
                const char* nt = skeleton_nt.count(pre_id) ? skeleton_nt[pre_id].c_str() : "acetylcholine";
                if (strcmp(nt, "peptidergic") == 0) {
                    // Нейропептидный синапс (#153): конкретный пептид → метаботропный GPCR-рецептор.
                    ModifierType pr = peptide_by_id.count(pre_id)
                        ? peptide_to_receptor(peptide_by_id[pre_id].c_str()) : (ModifierType)-1;
                    if (pr != (ModifierType)-1) {
                        sy.release_amount = 200.0f;   // пептид в щель (DCV-выброс — Syt7, медленнее; квант для первого прохода)
                        sy.post_receptor_count = 1;
                        sy.post_receptors[0].type = (uint8_t)pr;
                        sy.post_receptors[0].density = 1000.0f * w;
                        accumulate_signal(pr, post_idx, w);
                    } else {
                        // неопознанный пептид или RTK/GC-рецептор (DILP/PTTH/EH/ITP — Фазы 2/3) — пока без рецептора
                        sy.release_amount = 0.0f;
                        sy.post_receptor_count = 0;
                    }
                } else {
                    sy.release_amount = 200.0f;   // квант NT ~1 мМ в щели (Kuffler & Yoshikami 1975)
                    sy.post_receptor_count = 1;
                    ModifierType rt = nt_to_receptor(nt);
                    sy.post_receptors[0].type = (uint8_t)rt;
                    sy.post_receptors[0].density = 1000.0f * w;   // ~100 каналов/контакт × w контактов (конвергенция)
                    accumulate_signal(rt, post_idx, w);
                }
                model.synapses.push_back(sy);
                syn_count_total++;
            });
        }
        fclose(f);

        // #162: сигнальные рецепторы → сегментные моды (пул один раз + рецептор с агрегированной плотностью)
        for (auto& kv : receptor_density) {
            uint32_t idx = (uint32_t)(kv.first >> 16);
            ModifierType rt = (ModifierType)(uint16_t)(kv.first & 0xFFFF);
            model.segments[idx].add_modifier(rt, kv.second);
        }
        for (auto& kv : segment_pool) {
            auto sit = seg_id_to_index.find(kv.first);
            if (sit != seg_id_to_index.end())
                model.segments[sit->second].add_modifier(kv.second, 1.0f);
        }

        model.next_id = model.segments.empty() ? 1 : model.segments.back().id + 1;
        return syn_count_total;
    }
}

}  // namespace ConnectomeImport
