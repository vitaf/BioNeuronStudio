// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "serialization.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <map>
#include <unordered_map>
#include <algorithm>

// Коллбэк для прокачки событий UI во время долгих операций
static void (*g_poll_ui_events)() = nullptr;
void SetSerializationPollCallback(void (*cb)()) { g_poll_ui_events = cb; }
static inline void poll_ui() { if (g_poll_ui_events) g_poll_ui_events(); }

// ── Проверка заголовка ──────────────────────────────────────────────────────
int studio_check_bion(const char* filename, BionNetworkHeader* header_out) {
    FILE* f = fopen(filename, "rb");
    if (!f) return -1;

    if (fread(header_out, sizeof(BionNetworkHeader), 1, f) != 1) {
        fclose(f);
        return -2;
    }
    fclose(f);

    if (header_out->magic != BION_MAGIC) return -3;
    return 0;
}

// ── Загрузка .bion ──────────────────────────────────────────────────────────
int studio_load_bion(const char* filename, NetworkModel* model, std::string& error_msg) {
    FILE* f = fopen(filename, "rb");
    if (!f) {
        error_msg = "Не удалось открыть файл";
        return -1;
    }

    // Определяем размер
    fseek(f, 0, SEEK_END);
    size_t file_size = ftell(f);
    rewind(f);

    if (file_size < sizeof(BionNetworkHeader)) {
        error_msg = "Файл повреждён (слишком мал)";
        fclose(f);
        return -2;
    }

    // Читаем заголовок: сначала BION_HDR_SIZE_V3 (68 байт), потом расширение
    // v5-v9: +16 байт (num_nuclei, nucleus_version, _reserved_hdr[2])
    // v10: +32 байта (+file_sz_* fields)
    BionNetworkHeader header = {};
    if (fread(&header, BION_HDR_SIZE_V3, 1, f) != 1) {
        error_msg = "Ошибка чтения заголовка";
        fclose(f);
        return -3;
    }

    if (header.magic != BION_MAGIC) {
        error_msg = "Неверная сигнатура файла (не .bion)";
        fclose(f);
        return -4;
    }

    // Читаем расширение заголовка: разный размер для v5-v9 и v10+
    if (header.version >= 5) {
        size_t ext_sz = (header.version >= 10)
            ? (BION_HDR_SIZE_V10 - BION_HDR_SIZE_V3)   // v10: +32 байта
            : (BION_HDR_SIZE_V5 - BION_HDR_SIZE_V3);    // v5-v9: +16 байт
        if (fread(((uint8_t*)&header) + BION_HDR_SIZE_V3, ext_sz, 1, f) != 1) {
            error_msg = "Ошибка чтения расширения заголовка";
            fclose(f);
            return -3;
        }
    }

    // Валидация размера для обратной совместимости
    size_t header_size = (header.version >= 10) ? BION_HDR_SIZE_V10
                       : (header.version >= 5)  ? BION_HDR_SIZE_V5
                       : BION_HDR_SIZE_V3;
    if (file_size < header_size) {
        error_msg = "Файл повреждён (слишком мал)";
        fclose(f);
        return -2;
    }

    // Загружаем весь файл в буфер для произвольного доступа
    uint8_t* buffer = new (std::nothrow) uint8_t[file_size];
    if (!buffer) {
        error_msg = "Недостаточно памяти для загрузки файла";
        fclose(f);
        return -5;
    }
    rewind(f);
    if (fread(buffer, 1, file_size, f) != file_size) {
        error_msg = "Ошибка чтения файла";
        delete[] buffer;
        fclose(f);
        return -6;
    }
    fclose(f);

    // Определяем количество ядер (v5: из заголовка, v3-4: по числу нейронов)
    uint32_t num_nuclei = (header.version >= 5) ? header.num_nuclei : header.num_neurons;
    if (header.version < 5) header.num_nuclei = header.num_neurons;

    // Размеры структур: v10+ использует self-describing file_sz_* поля,
    // иначе — версионная логика.
    constexpr size_t NUCLEUS_SIZE_V5 = 204;
    constexpr size_t NUCLEUS_SIZE_V6 = 332;
    constexpr size_t SEGMENT_SIZE_V6 = 988;
    constexpr size_t SEGMENT_SIZE_V7_V9 = 1692;  // v7-v9: 1692 bytes (pre-ER_Ca2)
    constexpr size_t SYNAPSE_SIZE_V6 = 824;
    constexpr size_t CONN_SIZE_V8 = 12;

    size_t nucleus_file_size = (header.version >= 10 && header.file_sz_nucleus > 0)
        ? header.file_sz_nucleus
        : (header.version <= 5) ? NUCLEUS_SIZE_V5
        : (header.version <= 6) ? NUCLEUS_SIZE_V6 : sizeof(BionNucleus);

    size_t segment_file_size = (header.version >= 10 && header.file_sz_segment > 0)
        ? header.file_sz_segment
        : (header.version <= 6) ? SEGMENT_SIZE_V6
        : (header.version <= 9) ? SEGMENT_SIZE_V7_V9 : sizeof(BionSegment);

    size_t synapse_file_size = (header.version >= 10 && header.file_sz_synapse > 0)
        ? header.file_sz_synapse
        : (header.version <= 6) ? SYNAPSE_SIZE_V6 : sizeof(BionSynapse);

    size_t connection_file_size = (header.version >= 10 && header.file_sz_intraconnection > 0)
        ? header.file_sz_intraconnection
        : (header.version <= 8) ? CONN_SIZE_V8 : sizeof(BionIntraConnection);

    size_t neuron_file_size = (header.version >= 10 && header.file_sz_neuron > 0)
        ? header.file_sz_neuron : sizeof(BionNeuron);

    size_t modifier_file_size = (header.version >= 10 && header.file_sz_modifier > 0)
        ? header.file_sz_modifier : sizeof(BionModifier);

    // Валидация: размер файла должен вмещать заявленные структуры
    size_t min_size = header_size
                    + header.num_neurons * neuron_file_size
                    + header.num_segments * segment_file_size
                    + header.num_intra_connections * connection_file_size
                    + header.num_synapses * synapse_file_size
                    + num_nuclei * nucleus_file_size;
    if (file_size < min_size && header.version >= 5) {
        error_msg = "Файл повреждён (несоответствие размера заголовку)";
        delete[] buffer;
        return -7;
    }

    // Смещения в буфере
    size_t off = header_size;
    BionNeuron*         neurons    = (BionNeuron*)(buffer + off);
    off += header.num_neurons * neuron_file_size;
    uint8_t*            segments_raw = buffer + off;
    off += header.num_segments * segment_file_size;
    uint8_t*            conns_raw  = buffer + off;
    off += header.num_intra_connections * connection_file_size;
    uint8_t*            synapses_raw = buffer + off;
    off += header.num_synapses * synapse_file_size;
    uint8_t*            nuclei_raw = (header.version >= 5) ? (buffer + off) : nullptr;

    // ── Очистка модели ─────────────────────────────────────────────────
    model->segments.clear();
    model->synapses.clear();
    model->connections.clear();
    model->neurons.clear();
    model->next_id = 1;

    // Предварительная аллокация — избегаем реаллокаций 1692-байтных структур
    model->segments.reserve(header.num_segments);
    model->connections.reserve(header.num_intra_connections);
    model->synapses.reserve(header.num_synapses);
    model->neurons.reserve(header.num_neurons);

    // ── Загрузка нейронов ──────────────────────────────────────────────
    for (uint32_t i = 0; i < header.num_neurons; ++i) {
        NeuronInfo ni;
        ni.id            = neurons[i].id;
        ni.segment_start = neurons[i].segment_start;
        ni.segment_count = neurons[i].segment_count;
        ni.soma_index    = neurons[i].soma_index;
        ni.threshold     = neurons[i].threshold;
        // Авто-имя если не задано
        char name_buf[64];
        snprintf(name_buf, sizeof(name_buf), "Нейрон %u", neurons[i].id);
        ni.name = name_buf;
        model->neurons.push_back(ni);
        if (ni.id >= model->next_id) model->next_id = ni.id + 1;
    }

    // ── Загрузка сегментов (лёгкие копии) ──────────────────────────────
    // Таблица перепривязки ID: file_id → model_id (нужна для соединений/синапсов)
    uint32_t* id_remap = new (std::nothrow) uint32_t[header.num_segments]();
    if (!id_remap) {
        error_msg = "Недостаточно памяти для загрузки ID-карты";
        delete[] buffer;
        return -9;
    }
    // ── V4-сегмент (988 байт, MAX_MODIFIERS=16, для v3-v6) ──
    #pragma pack(push, 1)
    struct V4BionSegment {
        uint32_t id; uint32_t neuron_id;
        float position[3]; float direction[3];
        float length; float radius; float V_m;
        float intra_ions[5]; float extra_ions[5];
        float intra_nt[14]; float neurotransmitter[14];
        BionModifierV12 modifiers[16];
        uint8_t modifier_count; uint8_t segment_type; uint8_t _reserved1[2];
        float ATP_level; float temperature; float I_buffer; float transcription_signal;
        uint32_t intra_connection_ids[16]; uint8_t intra_connection_count; uint8_t _reserved2[3];
    };
    #pragma pack(pop)

    for (uint32_t i = 0; i < header.num_segments; ++i) {
        SegmentSnapshot snap;
        uint32_t seg_id;
        if (header.version <= 6) {
            const V4BionSegment* v4 = (const V4BionSegment*)(segments_raw + i * segment_file_size);
            snap.id = v4->id;
            snap.neuron_id = v4->neuron_id;
            snap.type = (SegmentType)v4->segment_type;
            snap.position = {v4->position[0], v4->position[1], v4->position[2]};
            if (header.version >= 4)
                snap.direction = {v4->direction[0], v4->direction[1], v4->direction[2]};
            else snap.direction = {0, 1, 0};
            snap.length = v4->length; snap.radius = v4->radius; snap.V_m = v4->V_m;
            memcpy(snap.intra_ions, v4->intra_ions, sizeof(v4->intra_ions));
            memcpy(snap.extra_ions, v4->extra_ions, sizeof(v4->extra_ions));
            snap.intra_nt.resize(NT_COUNT);
            snap.neurotransmitters.resize(NT_COUNT);
            memcpy(snap.intra_nt.data(), v4->intra_nt, sizeof(v4->intra_nt));
            memcpy(snap.neurotransmitters.data(), v4->neurotransmitter, sizeof(v4->neurotransmitter));
            snap.modifier_count = v4->modifier_count;
            if (snap.modifier_count > MAX_MODIFIERS_PER_SEGMENT) snap.modifier_count = MAX_MODIFIERS_PER_SEGMENT;
            for (int j = 0; j < snap.modifier_count; ++j) {
                snap.modifiers[j].type = v4->modifiers[j].type;
                snap.modifiers[j].density = v4->modifiers[j].density;
                for (int k = 0; k < 8; k++) snap.modifiers[j].state[k] = (float)v4->modifiers[j].state[k];
                snap.modifiers[j].active_vars = v4->modifiers[j].active_vars;
                snap.modifiers[j].flags = v4->modifiers[j].flags;
            }
            seg_id = v4->id;
        } else if (header.version >= 12) {
            const BionSegment* seg = (const BionSegment*)(segments_raw + i * segment_file_size);
            snap.id = seg->id;
            snap.neuron_id = seg->neuron_id;
            snap.type = (SegmentType)seg->segment_type;
            snap.position = {seg->position.x, seg->position.y, seg->position.z};
            if (header.version >= 4)
                snap.direction = {seg->direction.x, seg->direction.y, seg->direction.z};
            else snap.direction = {0, 1, 0};
            snap.length = seg->length; snap.radius = seg->radius; snap.V_m = seg->V_m;
            for (int j = 0; j < ION_MAX; j++) snap.intra_ions[j] = (float)seg->intra_ions[j];
            for (int j = 0; j < ION_MAX; j++) snap.extra_ions[j] = (float)seg->extra_ions[j];
            snap.intra_nt.resize(NT_COUNT);
            snap.neurotransmitters.resize(NT_COUNT);  // NT из NT-блока (после nuclei)
            snap.modifier_count = seg->modifier_count;
            snap.modifiers.resize(snap.modifier_count);  // моды из моды-блока (после nuclei)
            snap.ATP_level = seg->ATP_level;
            snap.temperature = seg->temperature;
            snap.I_buffer = seg->I_buffer;
            snap.transcription_signal = seg->transcription_signal;
            snap.ER_Ca2 = seg->ER_Ca2;
            seg_id = seg->id;
        } else {
            const BionSegmentV11* seg = (const BionSegmentV11*)(segments_raw + i * segment_file_size);
            snap.id = seg->id;
            snap.neuron_id = seg->neuron_id;
            snap.type = (SegmentType)seg->segment_type;
            snap.position = {seg->position.x, seg->position.y, seg->position.z};
            if (header.version >= 4)
                snap.direction = {seg->direction.x, seg->direction.y, seg->direction.z};
            else snap.direction = {0, 1, 0};
            snap.length = seg->length; snap.radius = seg->radius; snap.V_m = seg->V_m;
            memcpy(snap.intra_ions, seg->intra_ions, sizeof(snap.intra_ions));
            memcpy(snap.extra_ions, seg->extra_ions, sizeof(snap.extra_ions));
            snap.intra_nt.resize(NT_COUNT);
            snap.neurotransmitters.resize(NT_COUNT);
            memcpy(snap.intra_nt.data(), seg->intra_nt, sizeof(snap.intra_nt));
            memcpy(snap.neurotransmitters.data(), seg->neurotransmitter, sizeof(snap.neurotransmitters));
            snap.modifier_count = seg->modifier_count;
            snap.modifiers.resize(snap.modifier_count);  // моды из моды-блока (после nuclei)
            snap.ATP_level = seg->ATP_level;
            snap.temperature = seg->temperature;
            snap.I_buffer = seg->I_buffer;
            snap.transcription_signal = seg->transcription_signal;
            snap.ER_Ca2 = (header.version >= 10) ? seg->ER_Ca2 : 0.5f;  // v10: ER Ca²⁺
            seg_id = seg->id;
        }
        snap.id = model->next_id++;
        id_remap[i] = snap.id;
        model->segments.push_back(snap);
    }

    // Построить карту: старый file_id → новый model_id
    constexpr int ID_MAP_SIZE = 65536;
    uint32_t* file_to_model = new uint32_t[ID_MAP_SIZE]();
    for (uint32_t i = 0; i < header.num_segments; ++i) {
        const V4BionSegment* v4 = (const V4BionSegment*)(segments_raw + i * segment_file_size);
        uint32_t fid = (header.version <= 6) ? v4->id :
            ((const BionSegment*)(segments_raw + i * segment_file_size))->id;
        if (fid < ID_MAP_SIZE) {
            file_to_model[fid] = id_remap[i];
        }
    }

    // ── Загрузка внутренних связей ─────────────────────────────────────
    // segment_a/b — это 0-based ИНДЕКСЫ в массиве segments, не ID
    for (uint32_t i = 0; i < header.num_intra_connections; ++i) {
        IntraConnection ic;
        ic.id = model->next_id++;
        // v3-v8: 12-byte connections (no _pad), v9+: 16-byte
        if (header.version <= 8) {
            struct OldConn { uint32_t segment_a; uint32_t segment_b; float coupling_resistance; };
            const auto* oc = (const OldConn*)(conns_raw + i * connection_file_size);
            ic.segment_a = (oc->segment_a < header.num_segments) ? id_remap[oc->segment_a] : 0;
            ic.segment_b = (oc->segment_b < header.num_segments) ? id_remap[oc->segment_b] : 0;
            ic.is_intracellular = (oc->coupling_resistance > 0.0f) ? 1 : 0;
        } else {
            const auto* nc = (const BionIntraConnection*)(conns_raw + i * connection_file_size);
            ic.segment_a = (nc->segment_a < header.num_segments) ? id_remap[nc->segment_a] : 0;
            ic.segment_b = (nc->segment_b < header.num_segments) ? id_remap[nc->segment_b] : 0;
            ic.is_intracellular = nc->is_intracellular;
        }
        model->connections.push_back(ic);
    }

    // ── Загрузка синапсов ──────────────────────────────────────────────
    for (uint32_t i = 0; i < header.num_synapses; ++i) {
        const BionSynapse* sf = (const BionSynapse*)(synapses_raw + i * synapse_file_size);
        SynapseSnapshot syn;
        syn.id       = sf->id;
        // pre_segment/post_segment — это 0-based ИНДЕКСЫ, не ID
        uint32_t idx_pre  = sf->pre_segment;
        uint32_t idx_post = sf->post_segment;
        syn.pre_id   = (idx_pre  < header.num_segments) ? id_remap[idx_pre]  : 0;
        syn.post_id  = (idx_post < header.num_segments) ? id_remap[idx_post] : 0;
        syn.type     = (SynapseType)sf->type;
        syn.weight   = sf->weight;
        syn.delay    = sf->delay;
        syn.pre_area = sf->pre_area;
        syn.post_area= sf->post_area;
        syn.cleft_nt.resize(NT_COUNT);  // cleft NT из NT-блока (после nuclei)

        // Пресинаптические ауторецепторы
        syn.pre_autoreceptor_count = sf->pre_autoreceptor_count;
        if (syn.pre_autoreceptor_count > MAX_PRE_AUTORECEPTORS)
            syn.pre_autoreceptor_count = MAX_PRE_AUTORECEPTORS;
        for (int j = 0; j < syn.pre_autoreceptor_count; ++j) {
            syn.pre_autoreceptors[j].type    = sf->pre_autoreceptors[j].type;
            syn.pre_autoreceptors[j].density = sf->pre_autoreceptors[j].density;
        }

        // Постсинаптические рецепторы
        syn.post_receptor_count = sf->post_receptor_count;
        if (syn.post_receptor_count > MAX_POST_RECEPTORS)
            syn.post_receptor_count = MAX_POST_RECEPTORS;
        for (int j = 0; j < syn.post_receptor_count; ++j) {
            syn.post_receptors[j].type    = sf->post_receptors[j].type;
            syn.post_receptors[j].density = sf->post_receptors[j].density;
        }

        syn.release_probability = sf->release_probability;
        syn.release_amount      = sf->release_amount;
        syn.facilitation        = sf->facilitation;
        syn.depression          = sf->depression;
        syn.tau_clearance       = sf->tau_clearance;
        syn.refractory          = sf->refractory;
        syn.RRP                 = (header.version >= 7) ? sf->RRP : 10.0f;
        syn.RRP_max             = (header.version >= 7) ? sf->RRP_max : 10.0f;
        syn.RRP_recovery        = (header.version >= 7) ? sf->RRP_recovery : 0.02f;

        // Позиции из соответствующих сегментов (по индексу: файл и модель идут в одном порядке — O(1))
        if (idx_pre  < model->segments.size()) syn.pre_pos  = model->segments[idx_pre].position;
        if (idx_post < model->segments.size()) syn.post_pos = model->segments[idx_post].position;

        model->synapses.push_back(syn);
        if (syn.id >= model->next_id) model->next_id = syn.id + 1;
    }

    // ── Установка режима ───────────────────────────────────────────────
    model->bion_mode     = header.mode;
    model->bion_filename = filename;
    model->selected_id   = (header.num_segments > 0) ? model->segments[0].id : 0;
    model->dirty         = false;

    // ── Чтение Studio-расширения (если есть в конце файла) ────────────
    size_t expected_size = sizeof(BionNetworkHeader)
                         + header.num_neurons * sizeof(BionNeuron)
                         + header.num_segments * segment_file_size
                         + header.num_intra_connections * connection_file_size
                         + header.num_synapses * synapse_file_size
                         + num_nuclei * nucleus_file_size;

    // ── v16: гены-блок (count-prefixed, 0 — Studio не хранит гены) — между nuclei и моды-блок ──
    {
        int32_t ng = 0;
        if (file_size >= expected_size + (ssize_t)sizeof(int32_t)) memcpy(&ng, buffer + expected_size, sizeof(int32_t));
        expected_size += sizeof(int32_t) + (size_t)ng * 12;  // Gene = 12 байт (id+activity+protein)
    }

    // ── v16: моды-блок (count-prefixed) — между nuclei и NT-блок ──
    {
        int32_t nm = 0;
        if (file_size >= expected_size + (ssize_t)sizeof(int32_t)) memcpy(&nm, buffer + expected_size, sizeof(int32_t));
        size_t mod_off = expected_size + sizeof(int32_t);
        expected_size = mod_off;
        if (nm > 0) {
            const Modifier* md = (const Modifier*)(buffer + mod_off);
            size_t midx = 0;
            for (uint32_t i = 0; i < header.num_segments && i < model->segments.size(); i++) {
                auto& m = model->segments[i].modifiers;
                m.resize(model->segments[i].modifier_count);
                for (size_t j = 0; j < m.size() && midx < (size_t)nm; j++, midx++) m[j] = md[midx];
            }
            expected_size += midx * sizeof(Modifier);
        }
    }

    // ── v16: NT-блок (count-prefixed) — между nuclei и StudioExtension ──
    {
        size_t nt_off = expected_size;
        int32_t nc = 0;
        if (file_size >= nt_off + (ssize_t)sizeof(int32_t)) {
            memcpy(&nc, buffer + nt_off, sizeof(int32_t));
            nt_off += sizeof(int32_t);
        }
        if (nc > 0 && nc <= NT_COUNT) {
            const float* nt_data = (const float*)(buffer + nt_off);
            size_t idx = 0;
            for (uint32_t i = 0; i < header.num_segments && i < model->segments.size(); i++) {
                model->segments[i].intra_nt.resize(nc);
                model->segments[i].neurotransmitters.resize(nc);
                for (int n = 0; n < nc; n++) model->segments[i].intra_nt[n] = nt_data[idx++];
                for (int n = 0; n < nc; n++) model->segments[i].neurotransmitters[n] = nt_data[idx++];
            }
            for (uint32_t i = 0; i < header.num_synapses && i < model->synapses.size(); i++) {
                model->synapses[i].cleft_nt.resize(nc);
                for (int n = 0; n < nc; n++) model->synapses[i].cleft_nt[n] = nt_data[idx++];
            }
            expected_size += sizeof(int32_t) + idx * sizeof(float);
        }
    }

    if (file_size >= expected_size + (ssize_t)sizeof(StudioExtension)) {
        StudioExtension* ext = (StudioExtension*)(buffer + expected_size);
        if (ext->magic == STUDIO_EXT_MAGIC) {
            model->visual_mode    = (VisualMode)ext->visual_mode;
            model->show_vm_heatmap = ext->show_vm_heatmap != 0;
            // Ионы: битовая маска (бит 0=Na, 1=K, 2=Ca, 3=Cl)
            // Обратная совместимость: если старая версия (show_ion_map=1, selected_ion=0..3)
            if (ext->show_ion_map && ext->selected_ion >= 0 && ext->selected_ion < ION_COUNT) {
                model->show_ions[ext->selected_ion] = true;
            }
            // Нейромедиаторы: битовая маска
            if (ext->show_nt_map && ext->selected_nt >= 0 && ext->selected_nt < NT_COUNT) {
                model->show_nts[ext->selected_nt] = true;
            }
            if (ext->selected_id != 0) model->selected_id = ext->selected_id;
        }
    }

    // ── Перестройка базового дерева нейронов ────────────────────────────
    rebuild_neuron_tree(*model);

    // ── JSON-расширение V2 (популяции, имена) ───────────────────────────
    size_t ext_v1_end = expected_size + sizeof(StudioExtension);
    if (file_size >= ext_v1_end + 8) {
        uint32_t* marker = (uint32_t*)(buffer + ext_v1_end);
        if (*marker == STUDIO_JSON_MARKER) {
            uint32_t json_len = *(marker + 1);
            if (file_size >= ext_v1_end + 8 + json_len) {
                std::string json((char*)(marker + 2), json_len);
                // Простейший парсер JSON (без зависимостей)
                auto js_str = [&](const char* key, size_t pos) -> std::string {
                    std::string search = std::string("\"") + key + "\":\"";
                    size_t k = json.find(search, pos);
                    if (k == std::string::npos) return "";
                    k += search.size();
                    size_t e = json.find('"', k);
                    if (e == std::string::npos) return "";
                    return json.substr(k, e - k);
                };
                auto js_uint = [&](const char* key, size_t pos) -> uint32_t {
                    std::string search = std::string("\"") + key + "\":";
                    size_t k = json.find(search, pos);
                    if (k == std::string::npos) return 0;
                    k += search.size();
                    return (uint32_t)strtoul(json.c_str() + k, nullptr, 10);
                };
                auto js_float = [&](const char* key, size_t pos) -> float {
                    std::string search = std::string("\"") + key + "\":";
                    size_t k = json.find(search, pos);
                    if (k == std::string::npos) return 0;
                    k += search.size();
                    return strtof(json.c_str() + k, nullptr);
                };

                // Парсим популяции
                size_t pp = json.find("\"pops\":[");
                if (pp != std::string::npos) {
                    pp += 7;
                    while (pp < json.size() && json[pp] != ']') {
                        if (json[pp] == '{') {
                            PopulationInfo pi;
                            pi.name = js_str("name", pp);
                            pi.component = js_str("comp", pp);
                            pi.size = js_uint("size", pp);
                            pi.neuron_start = js_uint("n_start", pp);
                            pi.neuron_count = js_uint("n_count", pp);
                            model->populations.push_back(pi);
                        }
                        pp = json.find_first_of("{}]", pp + 1);
                        if (pp == std::string::npos) break;
                        if (json[pp] == '}') pp++;
                    }
                }

                // Парсим нейроны (дополняем NeuronInfo после rebuild)
                size_t np = json.find("\"neurons\":[");
                if (np != std::string::npos) {
                    np += 11;
                    size_t ni = 0;
                    while (np < json.size() && json[np] != ']') {
                        if (json[np] == '{') {
                            if (ni < model->neurons.size()) {
                                auto& n = model->neurons[ni];
                                n.name = js_str("name", np);
                                n.population_name = js_str("pop", np);
                                n.component_id = js_str("comp", np);
                                n.instance_id = js_uint("inst", np);
                                n.cell_type = (uint8_t)js_uint("ctype", np);
                                // loc array
                                size_t la = json.find("\"loc\":[", np);
                                if (la != std::string::npos && la < json.find('}', np)) {
                                    la += 6;
                                    n.instance_location.x = strtof(json.c_str() + la, nullptr);
                                    auto c1 = json.find(',', la);
                                    if (c1 != std::string::npos) {
                                        n.instance_location.y = strtof(json.c_str() + c1 + 1, nullptr);
                                        auto c2 = json.find(',', c1 + 1);
                                        if (c2 != std::string::npos)
                                            n.instance_location.z = strtof(json.c_str() + c2 + 1, nullptr);
                                    }
                                }
                            }
                            ni++;
                        }
                        np = json.find_first_of("{}]", np + 1);
                        if (np == std::string::npos) break;
                        if (json[np] == '}') np++;
                    }
                }
            }
        }
    }

    // ── Перестройка популяций ───────────────────────────────────────────
    rebuild_population_tree(*model);

    delete[] id_remap;
    delete[] file_to_model;
    delete[] buffer;
    return 0;
}

// ── Сохранение .bion ────────────────────────────────────────────────────────
int studio_save_bion(const char* filename, const NetworkModel* model,
                     ProgressCb progress) {
    FILE* f = fopen(filename, "wb");
    if (!f) return -1;

    auto total_segs = model->segments.size();
    auto total_conns = model->connections.size();
    auto total_syns = model->synapses.size();

    if (progress) progress(0, "Сохранение...");

    // ── Формируем заголовок ────────────────────────────────────────────
    BionNetworkHeader header = {};
    header.magic               = BION_MAGIC;
    header.version             = BION_VERSION;
    header.mode                = model->bion_mode;
    header.diffusion_type      = DIFFUSION_VOXEL;   // По умолчанию
    header.num_neurons         = (uint32_t)model->neurons.size();
    header.num_segments        = (uint32_t)model->segments.size();
    header.num_intra_connections = (uint32_t)model->connections.size();
    header.num_synapses        = (uint32_t)model->synapses.size();
    header.grid_dim_x          = 0;  // Не используется в Studio
    header.grid_dim_y          = 0;
    header.grid_dim_z          = 0;
    header.voxel_size          = 0.0f;
    header.timestamp           = (uint64_t)time(nullptr);
    strncpy(header.build_id, "BioNeuronStudio", BUILD_ID_LEN);
    header.num_nuclei          = (uint32_t)model->neurons.size();
    header.nucleus_version     = 1;
    // v10: size-based self-describing fields
    header.file_sz_segment     = sizeof(BionSegment);
    header.file_sz_synapse     = sizeof(BionSynapse);
    header.file_sz_nucleus     = sizeof(BionNucleus);
    header.file_sz_intraconnection = sizeof(BionIntraConnection);
    header.file_sz_neuron      = sizeof(BionNeuron);
    header.file_sz_modifier    = sizeof(BionModifier);

    fwrite(&header, sizeof(header), 1, f);

    // ── Нейроны ────────────────────────────────────────────────────────
    for (const auto& ni : model->neurons) {
        BionNeuron n = {};
        n.id            = ni.id;
        n.segment_start = ni.segment_start;
        n.segment_count = ni.segment_count;
        n.soma_index    = ni.soma_index;
        n.threshold     = ni.threshold;
        fwrite(&n, sizeof(n), 1, f);
    }
    if (progress) progress(5, "Сегменты...");

    // ── Сегменты ───────────────────────────────────────────────────────
    uint32_t seg_idx = 0;
    for (const auto& seg : model->segments) {
        BionSegment s = {};
        s.id = seg.id;
        s.neuron_id = seg.neuron_id;
        s.position = {seg.position.x, seg.position.y, seg.position.z};
        s.direction = {seg.direction.x, seg.direction.y, seg.direction.z};
        s.length = seg.length;
        s.radius = seg.radius;
        s.V_m = seg.V_m;
        s.ATP_level = seg.ATP_level;
        s.temperature = seg.temperature;
        s.I_buffer = seg.I_buffer;
        s.transcription_signal = seg.transcription_signal;
        s.ER_Ca2 = seg.ER_Ca2;  // v10: ER Ca²⁺ store
        for (int j = 0; j < ION_MAX; j++) s.intra_ions[j] = (double)seg.intra_ions[j];
        for (int j = 0; j < ION_MAX; j++) s.extra_ions[j] = (double)seg.extra_ions[j];
        s.nt_offset = seg_idx * 2 * NT_COUNT;  // NT вынесены в SoA (NT-блок пишется отдельно)
        s.segment_type = (uint8_t)seg.type;
        s.modifier_count = seg.modifier_count;  // моды в моды-блок (после nuclei)
        fwrite(&s, sizeof(s), 1, f);
        seg_idx++;
    }
    if (progress) progress(40, "Связи...");

    // ── Карта ID→индекс (один раз, O(n)) ────────────────────────────────
    std::unordered_map<uint32_t, uint32_t> id_to_idx;
    for (uint32_t j = 0; j < model->segments.size(); j++)
        id_to_idx[model->segments[j].id] = j;

    // ── Внутренние связи ───────────────────────────────────────────────
    for (const auto& conn : model->connections) {
        BionIntraConnection c = {};
        c.is_intracellular = conn.is_intracellular;
        auto it_a = id_to_idx.find(conn.segment_a);
        auto it_b = id_to_idx.find(conn.segment_b);
        c.segment_a = (it_a != id_to_idx.end()) ? it_a->second : 0;
        c.segment_b = (it_b != id_to_idx.end()) ? it_b->second : 0;
        fwrite(&c, sizeof(c), 1, f);
    }
    if (progress) progress(60, "Синапсы...");

    // ── Синапсы ────────────────────────────────────────────────────────
    uint32_t syn_idx = 0;
    for (const auto& syn : model->synapses) {
        BionSynapse bs = {};
        bs.id           = syn.id;
        auto it_pre  = id_to_idx.find(syn.pre_id);
        auto it_post = id_to_idx.find(syn.post_id);
        bs.pre_segment  = (it_pre  != id_to_idx.end()) ? it_pre->second  : 0;
        bs.post_segment = (it_post != id_to_idx.end()) ? it_post->second : 0;
        bs.type         = (uint8_t)syn.type;
        bs.weight       = syn.weight;
        bs.delay        = syn.delay;
        bs.pre_area     = syn.pre_area;
        bs.post_area    = syn.post_area;
        bs.nt_offset = model->segments.size() * 2 * NT_COUNT + syn_idx * NT_COUNT;  // NT в SoA

        bs.pre_autoreceptor_count = syn.pre_autoreceptor_count;
        if (bs.pre_autoreceptor_count > MAX_PRE_AUTORECEPTORS)
            bs.pre_autoreceptor_count = MAX_PRE_AUTORECEPTORS;
        for (int j = 0; j < bs.pre_autoreceptor_count; ++j) {
            bs.pre_autoreceptors[j].type    = (uint8_t)syn.pre_autoreceptors[j].type;
            bs.pre_autoreceptors[j].density = syn.pre_autoreceptors[j].density;
        }

        bs.post_receptor_count = syn.post_receptor_count;
        if (bs.post_receptor_count > MAX_POST_RECEPTORS)
            bs.post_receptor_count = MAX_POST_RECEPTORS;
        for (int j = 0; j < bs.post_receptor_count; ++j) {
            bs.post_receptors[j].type    = (uint8_t)syn.post_receptors[j].type;
            bs.post_receptors[j].density = syn.post_receptors[j].density;
        }

        bs.release_probability = syn.release_probability;
        bs.release_amount      = syn.release_amount;
        bs.facilitation        = syn.facilitation;
        bs.depression          = syn.depression;
        bs.tau_clearance       = syn.tau_clearance;
        bs.refractory          = syn.refractory;
        bs.RRP                 = syn.RRP;
        bs.RRP_max             = syn.RRP_max;
        bs.RRP_recovery        = syn.RRP_recovery;

        fwrite(&bs, sizeof(bs), 1, f);
        syn_idx++;
    }
    if (progress) progress(90, "Ядра...");

    // ── Ядра (v5) ─────────────────────────────────────────────────────
    for (const auto& ni : model->neurons) {
        BionNucleus nuc = {};
        nuc.neuron_id = ni.id;
        nuc.enabled = 1;
        nuc.consolidation_mode = 3;
        nuc.consolidation_interval_ticks = 0;
        nuc.amino_acid_level = 0.5f;
        fwrite(&nuc, sizeof(nuc), 1, f);
    }

    // ── v16: гены-блок (0 — Studio не хранит гены) — после ядер, до моды-блок ──
    { int32_t ng = 0; fwrite(&ng, sizeof(int32_t), 1, f); }

    // ── v16: моды-блок (count-prefixed) — после ядер, до NT-блок ──
    {
        size_t total_mods = 0;
        for (const auto& seg : model->segments) total_mods += seg.modifiers.size();
        int32_t nm = (int32_t)total_mods;
        fwrite(&nm, sizeof(int32_t), 1, f);
        // Studio Modifier (44 байта, float) → BionModifier (88 байт, double), как в Core.
        for (const auto& seg : model->segments)
            for (const auto& m : seg.modifiers) {
                BionModifier bm = {};
                bm.type = m.type;
                bm.density = (double)m.density;
                for (int k = 0; k < 8; k++) bm.state[k] = (double)m.state[k];
                bm.active_vars = m.active_vars;
                bm.flags = m.flags;
                fwrite(&bm, sizeof(BionModifier), 1, f);
            }
    }

    // ── v16: NT-блок (count-prefixed) — после ядер, до Studio-расширения ──
    {
        int32_t nc = NT_COUNT;
        fwrite(&nc, sizeof(int32_t), 1, f);
        for (const auto& seg : model->segments) {
            for (int n = 0; n < NT_COUNT; n++) {
                float v = (n < (int)seg.intra_nt.size()) ? seg.intra_nt[n] : 0.0f;
                fwrite(&v, sizeof(float), 1, f);
            }
            for (int n = 0; n < NT_COUNT; n++) {
                float v = (n < (int)seg.neurotransmitters.size()) ? seg.neurotransmitters[n] : 0.0f;
                fwrite(&v, sizeof(float), 1, f);
            }
        }
        for (const auto& syn : model->synapses) {
            for (int n = 0; n < NT_COUNT; n++) {
                float v = (n < (int)syn.cleft_nt.size()) ? syn.cleft_nt[n] : 0.0f;
                fwrite(&v, sizeof(float), 1, f);
            }
        }
    }

    // ── Studio-расширение (визуальные настройки) ──────────────────────
    StudioExtension ext = {};
    ext.magic          = STUDIO_EXT_MAGIC;
    ext.version        = STUDIO_EXT_VERSION;
    ext.visual_mode    = (uint8_t)model->visual_mode;
    ext.show_vm_heatmap = model->show_vm_heatmap ? 1 : 0;
    // Сохраняем первый активный ион в selected_ion (для обратной совместимости)
    ext.show_ion_map   = 0;
    ext.selected_ion   = -1;
    for (int i = 0; i < ION_COUNT; i++) {
        if (model->show_ions[i]) { ext.show_ion_map = 1; ext.selected_ion = i; break; }
    }
    ext.show_nt_map    = 0;
    ext.selected_nt    = -1;
    for (int i = 0; i < NT_COUNT; i++) {
        if (model->show_nts[i]) { ext.show_nt_map = 1; ext.selected_nt = i; break; }
    }
    ext.selected_id    = model->selected_id;
    fwrite(&ext, sizeof(ext), 1, f);

    // ── JSON-расширение V2: популяции, имена нейронов ──────────────────
    {
        std::string json = "{\"pops\":[";
        bool first_pop = true;
        for (auto& p : model->populations) {
            if (!first_pop) json += ",";
            first_pop = false;
            char buf[512];
            snprintf(buf, sizeof(buf),
                "{\"name\":\"%s\",\"comp\":\"%s\",\"size\":%u,\"n_start\":%u,\"n_count\":%u}",
                p.name.c_str(), p.component.c_str(), p.size, p.neuron_start, p.neuron_count);
            json += buf;
        }
        json += "],\"neurons\":[";
        bool first_n = true;
        for (auto& n : model->neurons) {
            if (!first_n) json += ",";
            first_n = false;
            char buf[512];
            std::string esc_name = n.name;
            for (size_t i = 0; i < esc_name.size(); i++)
                if (esc_name[i] == '"' || esc_name[i] == '\\') { esc_name.insert(i, "\\"); i++; }
            std::string esc_pop = n.population_name;
            for (size_t i = 0; i < esc_pop.size(); i++)
                if (esc_pop[i] == '"' || esc_pop[i] == '\\') { esc_pop.insert(i, "\\"); i++; }
            std::string esc_comp = n.component_id;
            for (size_t i = 0; i < esc_comp.size(); i++)
                if (esc_comp[i] == '"' || esc_comp[i] == '\\') { esc_comp.insert(i, "\\"); i++; }
            snprintf(buf, sizeof(buf),
                "{\"name\":\"%s\",\"pop\":\"%s\",\"comp\":\"%s\",\"inst\":%u,\"loc\":[%.4g,%.4g,%.4g],\"ctype\":%u}",
                esc_name.c_str(), esc_pop.c_str(), esc_comp.c_str(),
                n.instance_id,
                n.instance_location.x, n.instance_location.y, n.instance_location.z,
                n.cell_type);
            json += buf;
        }
        json += "]}";

        uint32_t marker = STUDIO_JSON_MARKER;
        uint32_t json_len = (uint32_t)json.size();
        fwrite(&marker, 1, 4, f);
        fwrite(&json_len, 1, 4, f);
        fwrite(json.c_str(), 1, json_len, f);
    }

    fclose(f);
    return 0;
}

// ── Обратно-совместимые обёртки ─────────────────────────────────────────────
bool SaveNetwork(const NetworkModel& model, const std::string& path,
                 ProgressCb progress) {
    int ret = studio_save_bion(path.c_str(), &model, progress);
    if (progress) progress(100, "Готово");
    return ret == 0;
}

bool LoadNetwork(NetworkModel& model, const std::string& path) {
    poll_ui();
    std::string err;
    bool ok = studio_load_bion(path.c_str(), &model, err) == 0;
    poll_ui();
    return ok;
}

// ── Перестройка дерева нейронов ─────────────────────────────────────────────
void rebuild_neuron_tree(NetworkModel& model) {
    model.neurons.clear();

    // Группируем сегменты по neuron_id за O(n) через unordered_map
    std::unordered_map<uint32_t, NeuronInfo> ni_map;
    for (size_t i = 0; i < model.segments.size(); ++i) {
        uint32_t nid = model.segments[i].neuron_id;
        auto& ni = ni_map[nid];
        if (ni.segment_count == 0) {
            ni.id = nid;
            ni.threshold = -40.0f;
            ni.segment_start = (uint32_t)i;
            char name_buf[64];
            snprintf(name_buf, sizeof(name_buf), "Нейрон %u", nid);
            ni.name = name_buf;
        }
        ni.segment_count++;
        if (model.segments[i].type == SegmentType::SOMA)
            ni.soma_index = (uint32_t)i - ni.segment_start;
    }

    // Конвертируем в вектор, сохраняя порядок neuron_id
    std::vector<uint32_t> nids;
    for (auto& [nid, _] : ni_map) nids.push_back(nid);
    std::sort(nids.begin(), nids.end());
    model.neurons.reserve(nids.size());
    for (uint32_t nid : nids)
        model.neurons.push_back(std::move(ni_map[nid]));
}

// ── Восстановление популяций ────────────────────────────────────────────────
void rebuild_population_tree(NetworkModel& model) {
    model.populations.clear();
    if (model.neurons.empty()) return;

    // Группируем нейроны по population_name
    std::map<std::string, std::vector<uint32_t>> groups;
    for (uint32_t i = 0; i < (uint32_t)model.neurons.size(); i++) {
        const auto& n = model.neurons[i];
        const char* key = n.population_name.empty() ? "default" : n.population_name.c_str();
        groups[key].push_back(i);
    }

    for (auto& [name, indices] : groups) {
        PopulationInfo pi;
        pi.name = (name == "default") ? "" : name;
        pi.size = (uint32_t)indices.size();
        pi.neuron_start = indices.front();
        pi.neuron_count = (uint32_t)indices.size();
        if (!indices.empty())
            pi.component = model.neurons[indices[0]].component_id;
        model.populations.push_back(pi);
    }
}

// ── Имя режима ──────────────────────────────────────────────────────────────
const char* bion_mode_name(uint8_t mode) {
    return (mode == MODE_BIOLOGICAL) ? "BIOLOGICAL" : "ARBITRARY";
}
