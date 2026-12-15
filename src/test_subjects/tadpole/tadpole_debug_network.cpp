// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// ═══════════════════════════════════════════════════════════════════
// АРХИВ: отладочная сеть головастика v1 (64 нейрона, 12 типов, 4299 сегментов)
// Сохранена в git tag: archive/debug_network_v1 (2026-07-07)
// Заменена на CPG template (cpg_config.h) — ~38 нейронов, 6 сегментов.
//
// ПРИЧИНА ЗАМЕНЫ: debug_network не давала устойчивой L/R альтернации
// из-за избыточных feedback loops (dlc, aIN, RB, sOP). CPG template
// (половинный центральный осциллятор) даёт 50 switches @ 10 Hz.
//
// РЕАЛИЗАЦИЯ: Core POD-типы (Segment, Synapse) конфликтуют со Studio
// (SegmentSnapshot, SynapseSnapshot). Поэтому CPG строится через
// cpg::build_cpg() → save_bion() → LoadNetwork().
// ═══════════════════════════════════════════════════════════════════

#include "tadpole_debug_network.h"
#include "../../serialization.h"
#include "../../blueprint_assembly.h"
#include <cmath>
#include <cstdio>
#include <map>

// Изолированный мост в tadpole_cpg_bridge.cpp (включает только Core-заголовки)
extern int cpg_bridge_generate(const char* path);

void generate_debug_tadpole_network(NetworkModel& model) {
    model = NetworkModel{};
    model.bion_mode = BION_MODE_BIOLOGICAL;
    model.bion_filename = "cpg_template.bion";
    model.show_network = true;

    printf("[CPG-Template] Generating 6-segment CPG network...\n");

    const char* tmp_path = "/tmp/cpg_template_generated.bion";
    int ret = cpg_bridge_generate(tmp_path);
    if (ret != 0) {
        fprintf(stderr, "[CPG-Template] ERROR: cpg_bridge_generate failed (%d)\n", ret);
        return;
    }

    std::string err;
    ret = studio_load_bion(tmp_path, &model, err);
    if (ret != 0) {
        fprintf(stderr, "[CPG-Template] ERROR: studio_load_bion failed (%d): %s\n", ret, err.c_str());
        return;
    }

    printf("[CPG-Template] Loaded: %zu segs, %zu conns, %zu syns, %zu neurons\n",
           model.segments.size(), model.connections.size(), model.synapses.size(), model.neurons.size());
    remove(tmp_path);
    // ═══════════════════════════════════════════════════════════════
    // #50: Core build_cpg УЖЕ содержит полную сеть (dIN физаксон + dlc + cIN/MN
    // дендриты + все синапсы). Дальнейшая обработка (дубль dlc через assembleNeuron +
    // make_chain-морфология) ломала alternation — убрана. DebugNetwork = прямой
    // потребитель Core-сети (морфология живёт в одном месте — в Core).
    // ═══════════════════════════════════════════════════════════════
    return;
    // ═══════════════════════════════════════════════════════════════
    // dlc_MHR НЕЙРОНЫ: 2 шт. (L/R) — полная морфология из blueprint
    // (сома + AIS + аксон + дендрит с градиентами через assembleNeuron, Single Source).
    // CPG template не содержит dlc — добавляем через NeuronLibrary::Tadpole::dlc_MHR().
    // ═══════════════════════════════════════════════════════════════
    {
        uint32_t dlc_first_neuron = (uint32_t)model.neurons.size();
        NeuronBlueprint dlc_bp = NeuronLibrary::Tadpole::dlc_MHR();
        assembleNeuron(model, dlc_bp, -20.0f);  // dlc L
        assembleNeuron(model, dlc_bp, +20.0f);  // dlc R

        // Позиционирование dlc (blueprint кладёт сому на {x,0,0}) → {x, 50, 250},
        // + state-инициализация (иначе гейты=0 → канал закрыт).
        for (uint32_t i = 0; i < (uint32_t)model.segments.size(); i++) {
            auto& s = model.segments[i];
            bool is_dlc = false;
            for (uint32_t n = dlc_first_neuron; n < (uint32_t)model.neurons.size(); n++)
                if (s.neuron_id == model.neurons[n].id) { is_dlc = true; break; }
            if (!is_dlc) continue;
            s.position.y += 50.0f;
            s.position.z += 250.0f;
            // Ионы как у головастикового dIN (build_cpg: Na 15, Cl 5, Mg 0.5 мМ).
            // assembleNeuron кладёт «средние» Na 10/Cl 10/Mg 1 — Cl=10 даёт сильный Cl-шунт → гиперполяризация.
            s.intra_ions[0] = 15.0f;    // Na
            s.intra_ions[1] = 140.0f;   // K
            s.intra_ions[2] = 0.0001f;  // Ca
            s.intra_ions[3] = 5.0f;     // Cl
            s.intra_ions[4] = 0.5f;     // Mg
            s.intra_ions[5] = 151.0f;   // A⁻ неподвижный макроанион (электронейтральность, как cpg)
            for (int m = 0; m < s.modifier_count; m++) {
                uint8_t t = s.modifiers[m].type;
                if (t == (uint8_t)ModifierType::MOD_NAP_CHANNEL) {
                    s.modifiers[m].state[0] = 0.1f;     // NaP m_inf
                } else if (t == (uint8_t)ModifierType::MOD_NAP_TADPOLE) {
                    s.modifiers[m].state[0] = 0.013f;   // nap_tad m_inf(-51), V½=−25
                } else if (t == (uint8_t)ModifierType::MOD_HCN1) {
                    s.modifiers[m].state[0] = 0.07f;    // Ih m = m_inf(−51), V½=−69 (завышал 0.3 → Ih ×4)
                } else if (t == (uint8_t)ModifierType::MOD_KV42) {
                    s.modifiers[m].state[0] = 0.05f;    // A-type m (закрыт)
                    s.modifiers[m].state[1] = 0.85f;    // A-type h (де-инактивирован)
                } else if (t == (uint8_t)ModifierType::MOD_AXON_NAV12) {
                    s.modifiers[m].state[0] = 0.002f;   // m_inf(rest)
                    s.modifiers[m].state[1] = 0.44f;    // h_inf(rest)
                } else if (t == (uint8_t)ModifierType::MOD_NAV12DEV) {
                    s.modifiers[m].state[0] = 0.002f;   // m_inf(rest)
                    s.modifiers[m].state[1] = 0.94f;    // h_inf(−51) при V½_инакт=−35
                } else if (t == (uint8_t)ModifierType::MOD_CAV21) {
                    s.modifiers[m].state[1] = 0.5f;     // Cav2.1 h-гейт доступен
                } else if (t == (uint8_t)ModifierType::MOD_PUMP_NAK) {
                    s.modifiers[m].state[3] = 6.0f;     // Na_Km (мМ)
                }
            }
        }
        // Сброс next_id от СЕГМЕНТОВ (иначе дрейф от neurons/synapses в serialization.cpp:201/374
        // даёт next_id 16000+ → make_chain выдаёт дендритам id 16050 → Core (a>=num_segments) пропускает
        // связь дендрит→сома).
        uint32_t max_id = 0;
        for (auto& seg : model.segments) if (seg.id > max_id) max_id = seg.id;
        model.next_id = max_id + 1;
        printf("[CPG-Template] Added 2 dlc_MHR via assembleNeuron (full morphology: soma+AIS+axon+dendrite)\n");
    }

    // ═══════════════════════════════════════════════════════════════
    // БИОЛОГИЧЕСКАЯ МОРФОЛОГИЯ: аксоны, дендриты, PRE/POST
    // ═══════════════════════════════════════════════════════════════
    uint32_t next_id = model.next_id;
    const float SEG_LEN = 40.0f;       // длина сегмента аксона (мкм)
    const float DENDRITE_LEN = 30.0f;  // длина сегмента дендрита (мкм)
    const float AXON_R = 0.6f;         // радиус аксона (мкм, био: 0.5-2)
    const float DEND_R = 1.0f;         // радиус дендрита (мкм)

    // Библиотека ионов для новых сегментов
    auto set_ions = [](SegmentSnapshot& s) {
        // мМ (как build_cpg cpg_config.h:269-272). Было 0.015/0.140 — в 1000× меньше →
        // дендриты/аксоны без заряда → электромиграция дендрит→сома не передаёт.
        s.intra_ions[0]=15.0f; s.intra_ions[1]=140.0f; s.intra_ions[2]=0.0001f; s.intra_ions[3]=5.0f; s.intra_ions[4]=0.5f;
        s.extra_ions[0]=140.0f; s.extra_ions[1]=5.0f; s.extra_ions[2]=1.2f; s.extra_ions[3]=130.0f; s.extra_ions[4]=2.0f;
    };

    // Цепочка сегментов: anchor → seg1 → seg2 → ... → segN
    // Если prev_id != 0 — стартует от сегмента с таким ID (продолжение предыдущей цепи)
    // Direction нормализуется; позиция каждого сегмента = его base (конец предыдущего)
    auto make_chain = [&](uint32_t anchor_idx, SegmentType st, float dx, float dy, float dz,
                           int n, float r, float len, float vm,
                           uint32_t prev_id = 0) -> std::vector<uint32_t> {
        auto& anchor = model.segments[anchor_idx];
        std::vector<uint32_t> ids;
        uint32_t nid = anchor.neuron_id;  // copy before push_back reallocates
        uint32_t prev = prev_id ? prev_id : anchor.id;
        float anchor_vm = anchor.V_m;     // copy before push_back reallocates (иначе dangling ref → segfault)

        // Нормализация направления — сегмент длиной ровно len, не |dir|*len
        float mag = std::sqrt(dx*dx + dy*dy + dz*dz);
        float nx = dx / mag, ny = dy / mag, nz = dz / mag;

        // Стартовая позиция (base первого сегмента):
        //   от сомы — поверхность сферы (центр + radius*dir)
        //   от prev_id — tip предыдущего сегмента (position + direction*length)
        float x, y, z;
        if (prev_id) {
            auto* ps = model.find_segment(prev_id);
            if (ps) {
                x = ps->position.x + ps->direction.x * ps->length;
                y = ps->position.y + ps->direction.y * ps->length;
                z = ps->position.z + ps->direction.z * ps->length;
            } else {
                x = anchor.position.x + nx * anchor.radius;
                y = anchor.position.y + ny * anchor.radius;
                z = anchor.position.z + nz * anchor.radius;
            }
        } else {
            x = anchor.position.x + nx * anchor.radius;
            y = anchor.position.y + ny * anchor.radius;
            z = anchor.position.z + nz * anchor.radius;
        }
        for (int i = 0; i < n; i++) {
            SegmentSnapshot seg;
            seg.id = next_id++; seg.neuron_id = nid; seg.type = st;
            seg.position = {x, y, z};              // base сегмента
            seg.direction = {nx, ny, nz};           // нормализовано
            seg.length = len; seg.radius = r; seg.V_m = anchor_vm; seg.prev_V_m = anchor_vm;
            set_ions(seg);
            if (st == SegmentType::AXON) {
                // Аксон: Nav1.2 dev (ПРОВЕДЕНИЕ ПД, density=2.03 как dIN_axon_mods cpg_config.h)
                // + Kv1.1 + насос. Было MOD_AXON_NAV12 500 (плотность AIS — баг, шунтировал).
                seg.add_modifier(ModifierType::MOD_NAV12DEV, 2.03f);
                seg.add_modifier(ModifierType::MOD_KV11, 6.0f);
                seg.add_modifier(ModifierType::MOD_PUMP_NAK, 1500.0f);
                for (int m = 0; m < seg.modifier_count; m++)
                    if (seg.modifiers[m].type == (uint8_t)ModifierType::MOD_NAV12DEV) {
                        seg.modifiers[m].state[0] = 0.002f; // m_inf(rest)
                        seg.modifiers[m].state[1] = 0.94f;  // h доступен (проведение, V½_ина=−35)
                    }
            } else if (st == SegmentType::DENDRITE) {
                // Дендрит: HCN1(Ih) + Kv4.2(A-type) + Ca-буфер/PMCA (NMDA-вход несёт Ca²⁺)
                seg.add_modifier(ModifierType::MOD_HCN1, 120.0f);
                seg.add_modifier(ModifierType::MOD_KV42, 0.4f);
                seg.add_modifier(ModifierType::MOD_CA_BUFFER, 0.5f);
                seg.add_modifier(ModifierType::MOD_PMCA, 300.0f);
                for (int m = 0; m < seg.modifier_count; m++) {
                    if (seg.modifiers[m].type == (uint8_t)ModifierType::MOD_HCN1)
                        seg.modifiers[m].state[0] = 0.082f;  // m_inf(−52, V½=−69) — 0.3 давал runaway/шунт
                    else if (seg.modifiers[m].type == (uint8_t)ModifierType::MOD_KV42) {
                        seg.modifiers[m].state[0] = 0.05f;
                        seg.modifiers[m].state[1] = 0.85f;
                    }
                }
            }
            uint32_t new_id = seg.id;
            model.segments.push_back(seg);
            IntraConnection c = {};
            c.id = (uint32_t)model.connections.size();
            c.segment_a = prev; c.segment_b = new_id;
            c.is_intracellular = 1;
            model.connections.push_back(c);
            prev = new_id; ids.push_back(new_id);
            // Следующий сегмент: base = текущий tip
            x += nx * len; y += ny * len; z += nz * len;
        }
        return ids;
    };

    // Карты: soma_id → аксонные терминали (для boutons)
    std::map<uint32_t, std::vector<uint32_t>> dIN_axons, cIN_axons, dlc_axons, mn_axons;
    std::map<uint32_t, std::vector<uint32_t>> dIN_dends, cIN_dends, mn_dends;

    // Классификация сом по DV-позиции (из cpg_config.h: dIN=70, cIN=45, MN=20)
    uint32_t orig_count = (uint32_t)model.segments.size();  // фиксируем до добавления отростков!
    for (uint32_t i = 0; i < orig_count; i++) {
        auto& s = model.segments[i];
        if (s.type != SegmentType::SOMA) continue;

        if (s.position.y >= 65.0f && s.position.y <= 76.0f) {
            // dIN: УНИПОЛЯРНЫЙ (Li 2001 «majority unipolar») — физический нисходящий аксон
            // теперь в build_cpg (cpg_config.h), дубль в make_chain УБРАН.
            dIN_dends[i];  // пустой ключ — пост-синапсы на сому (униполярный)
        } else if (s.position.y >= 40.0f && s.position.y <= 48.0f && s.position.z < 200.0f) {
            // cIN: перекрёст средней линии (2 сегм) + каудально (8×40=320мкм) + 1 дорсальный дендрит
            float lr_sign = (s.position.x < 0) ? 1.0f : -1.0f;
            auto cross = make_chain(i, SegmentType::AXON, lr_sign * 1.5f, 0.1f, 0, 2, AXON_R, SEG_LEN, -70.0f,
                                    model.segments[i+1].id);  // от AIS
            auto caudal = make_chain(i, SegmentType::AXON, 0, -0.2f, -0.95f, 8, AXON_R, SEG_LEN, -70.0f,
                                     cross.empty() ? 0 : cross.back());
            for (auto id : cross) cIN_axons[i].push_back(id);
            for (auto id : caudal) cIN_axons[i].push_back(id);
            auto dend = make_chain(i, SegmentType::DENDRITE, 0.1f, 0.3f, 0.2f, 1, DEND_R, DENDRITE_LEN, -67.0f);
            for (auto did : dend) cIN_dends[i].push_back(did);
        } else if (s.position.y >= 15.0f && s.position.y <= 25.0f) {
            // MN: вентральный выход в миотом (2 сегм) + вдоль миотома (6×40=240мкм) + 2 дорсальных дендрита
            auto exit = make_chain(i, SegmentType::AXON, 0, -0.9f, 0.4f, 2, AXON_R, SEG_LEN, -70.0f,
                                   model.segments[i+1].id);  // от AIS
            auto myo = make_chain(i, SegmentType::AXON, 0, -0.4f, -0.9f, 6, AXON_R, SEG_LEN, -70.0f,
                                  exit.empty() ? 0 : exit.back());
            for (auto id : exit) mn_axons[i].push_back(id);
            for (auto id : myo) mn_axons[i].push_back(id);
            // 2 дорсальных дендрита влево/вправо (не перекрываются)
            {auto dend = make_chain(i, SegmentType::DENDRITE,  0.25f, 0.60f, 0.15f, 1, DEND_R, DENDRITE_LEN, -67.0f);
             for (auto did : dend) mn_dends[i].push_back(did);}
            {auto dend = make_chain(i, SegmentType::DENDRITE, -0.15f, 0.70f, 0.10f, 1, DEND_R, DENDRITE_LEN, -67.0f);
             for (auto did : dend) mn_dends[i].push_back(did);}
        } else if (s.position.y >= 48.0f && s.position.y <= 55.0f && s.position.z > 200.0f) {
            // dlc_MHR: аксон/AIS уже из blueprint (assembleNeuron). Заполняем dlc_axons
            // (аксонные сегменты dlc) для синапсов dlc→dIN/→cIN (терминаль = back()).
            for (uint32_t k = 0; k < (uint32_t)model.segments.size(); k++) {
                if (model.segments[k].neuron_id == s.neuron_id &&
                    model.segments[k].type == SegmentType::AXON)
                    dlc_axons[i].push_back(model.segments[k].id);
            }
        }
    }

    // ═══════════════════════════════════════════════════════════════
    // АКСО-ДЕНДРИТНЫЕ СИНАПСЫ: post=soma → post=dendrite
    // Биологично (Xenopus CPG, Roberts/Li/Soffe 2010): пресинапс = аксонная
    // терминаль с Cav2.1 (build_cpg уже ставит pre=axon, выброс через bouton_Ca
    // микродомен), постсинапс = проксимальный дендрит (глицин/AMPA/NMDA рецепторы).
    // Отдельные PRE/POST V_m-компартменты НЕ создаём — они не биологичны:
    // бутон = микродомен Ca²⁺ в аксонной терминали, а не отдельный сегмент.
    // ═══════════════════════════════════════════════════════════════
    int rewired = 0;
    for (auto& syn : model.synapses) {
        if (syn.type != SynapseType::CHEMICAL) continue;

        uint32_t post_soma = syn.post_id;
        auto* post_seg = model.find_segment(post_soma);
        if (!post_seg || post_seg->type != SegmentType::SOMA) continue;

        int post_idx = -1;
        for (uint32_t j = 0; j < (uint32_t)model.segments.size(); j++) {
            if (model.segments[j].id == post_soma) { post_idx = (int)j; break; }
        }
        if (post_idx < 0) continue;

        std::vector<uint32_t>* post_dends = nullptr;
        if (post_seg->position.y >= 65.0f && post_seg->position.y <= 76.0f)
            post_dends = &dIN_dends[post_idx];
        else if (post_seg->position.y >= 40.0f && post_seg->position.y <= 48.0f)
            post_dends = &cIN_dends[post_idx];
        else if (post_seg->position.y >= 15.0f && post_seg->position.y <= 25.0f)
            post_dends = &mn_dends[post_idx];
        if (!post_dends || post_dends->empty()) continue;

        syn.post_id = post_dends->front();  // проксимальный дендрит (аксо-дендритный контакт)
        rewired++;
    }
    printf("[CPG-Template] Rewired: %d synapses soma→dendrite\n", rewired);

    // ═══════════════════════════════════════════════════════════════
    // dlc_MHR → dIN/cIN: нисходящий глутаматергический драйв (ствол → CPG)
    // Биологично (Roberts/Li/Soffe 2010): dlc_MHR (нисходящий ствол) возбуждает
    // dIN/cIN (AMPA+NMDA), аксо-дендритный, ипсилатерально.
    // ═══════════════════════════════════════════════════════════════
    auto make_exc = [&](uint32_t pre_ax, uint32_t post_dend) {
        SynapseSnapshot s;
        s.id = (uint32_t)model.synapses.size();
        s.pre_id = pre_ax;
        s.post_id = post_dend;
        s.type = SynapseType::CHEMICAL;
        s.weight = 4.0f; s.release_probability = 0.6f;
        s.release_amount = 1.0f; s.tau_clearance = 5.0f;
        s.pre_area = 1.5f; s.post_area = 1.5f;
        s.RRP = 25.0f; s.RRP_max = 25.0f; s.RRP_recovery = 0.06f;
        s.post_receptor_count = 2;
        s.post_receptors[0].type = (uint8_t)ModifierType::MOD_NT_RECEPTOR_AMPA;
        s.post_receptors[0].density = 40.0f;   // AMPA_R
        s.post_receptors[1].type = (uint8_t)ModifierType::MOD_NT_RECEPTOR_NMDA;
        s.post_receptors[1].density = 12.0f;   // NMDA_R
        model.synapses.push_back(s);
    };
    int dlc_syns = 0;
    for (auto& [dlc_idx, dlc_ax] : dlc_axons) {
        if (dlc_ax.empty() || dlc_idx >= (uint32_t)model.segments.size()) continue;
        bool dlc_left = (model.segments[dlc_idx].position.x < 0);
        uint32_t pre = dlc_ax.back();  // дистальная аксонная терминаль dlc (с Cav2.1)
        for (auto& [din_idx, din_dends] : dIN_dends) {
            if (din_idx >= (uint32_t)model.segments.size()) continue;
            if ((model.segments[din_idx].position.x < 0) != dlc_left) continue;
            uint32_t post = din_dends.empty() ? model.segments[din_idx].id : din_dends.front();
            make_exc(pre, post);  // униполярный dIN → пост = сома
            dlc_syns++;
        }
        for (auto& [cin_idx, cin_dends] : cIN_dends) {
            if (cin_dends.empty() || cin_idx >= (uint32_t)model.segments.size()) continue;
            if ((model.segments[cin_idx].position.x < 0) != dlc_left) continue;
            make_exc(pre, cin_dends.front());
            dlc_syns++;
        }
    }
    printf("[CPG-Template] dlc→CPG synapses: %d\n", dlc_syns);

    // ═══════════════════════════════════════════════════════════
    // cIN → dlc: контралатеральное глицинергическое торможение (Soffe 2009).
    // Реципрокное торможение держит dlc тонически гиперполяризованным → Ih активен → ребаунд.
    // ═══════════════════════════════════════════════════════════
    std::map<uint32_t, uint32_t> dlc_dend;  // dlc soma idx → дендрит idx
    for (auto& [dlc_idx, dlc_ax] : dlc_axons) {
        uint32_t nid = model.segments[dlc_idx].neuron_id;
        for (auto& seg : model.segments)
            if (seg.type == SegmentType::DENDRITE && seg.neuron_id == nid) { dlc_dend[dlc_idx] = seg.id; break; }
    }
    auto make_inh = [&](uint32_t pre_ax, uint32_t post_dend) {
        SynapseSnapshot s;
        s.id = (uint32_t)model.synapses.size();
        s.pre_id = pre_ax; s.post_id = post_dend;
        s.type = SynapseType::CHEMICAL;
        s.weight = 40.0f; s.release_probability = 0.7f;
        s.release_amount = 1.2f; s.tau_clearance = 10.0f;
        s.pre_area = 1.5f; s.post_area = 1.5f;
        s.RRP = 20.0f; s.RRP_max = 20.0f; s.RRP_recovery = 0.2f;
        s.post_receptor_count = 1;
        s.post_receptors[0].type = (uint8_t)ModifierType::MOD_NT_RECEPTOR_GLYCINE;
        s.post_receptors[0].density = 160.0f;  // GLY_REC (γ=60пС, Core канон cpg_config.h — глубокая Cl-гиперполяризация)
        model.synapses.push_back(s);
    };
    int cin_dlc_syns = 0;
    for (auto& [cin_idx, cin_ax] : cIN_axons) {
        if (cin_ax.empty()) continue;
        bool cin_left = (model.segments[cin_idx].position.x < 0);
        uint32_t pre = cin_ax.back();  // аксонная терминаль cIN
        for (auto& [dlc_idx, dlc_d] : dlc_dend) {
            if (dlc_d == 0) continue;
            bool dlc_left = (model.segments[dlc_idx].position.x < 0);
            if (dlc_left == cin_left) continue;  // контралатерально
            make_inh(pre, dlc_d);
            cin_dlc_syns++;
        }
    }
    printf("[CPG-Template] cIN→dlc synapses: %d\n", cin_dlc_syns);

    // Обновляем нейронные записи (добавились отростки + PRE/POST)
    for (uint32_t i = 0; i < (uint32_t)model.segments.size(); i++) {
        NeuronInfo ni;
        ni.id = model.segments[i].neuron_id;
        for (uint32_t j = 0; j <= i; j++)
            if (model.segments[j].neuron_id == ni.id) { ni.segment_start = j; break; }
        ni.segment_count = 0; ni.soma_index = 0;
        for (uint32_t j = 0; j < (uint32_t)model.segments.size(); j++) {
            if (model.segments[j].neuron_id == ni.id) {
                ni.segment_count++;
                if (model.segments[j].type == SegmentType::SOMA)
                    ni.soma_index = (uint16_t)(j - ni.segment_start);
            }
        }
        bool exists = false;
        for (auto& e : model.neurons) if (e.id == ni.id) { exists = true; break; }
        if (!exists) model.neurons.push_back(ni);
    }
    printf("[CPG-Template] Final: %zu segs, %zu conns, %zu syns, %zu neurons\n",
           model.segments.size(), model.connections.size(), model.synapses.size(), model.neurons.size());
}
