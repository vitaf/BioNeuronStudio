// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include <cstdint>

// ── Формат .bion v9 — полная совместимость с BioNeuronCore ───────────────
// ВСЕ структуры упакованы (#pragma pack(1)) с явными padding-полями
// для точного бинарного соответствия.

constexpr uint32_t BION_MAGIC        = 0x42494F4E;  // "BION"
constexpr uint32_t BION_VERSION      = 15;
constexpr uint32_t BION_VERSION_MIN  = 3;
constexpr uint32_t BION_VERSION_MAX  = 15;

// Staged header reading (как в Core bion_format.h)
constexpr size_t BION_HDR_SIZE_V3  = 68;   // v3-v4 base (до num_nuclei)
constexpr size_t BION_HDR_SIZE_V5  = 84;   // v5-v9: +num_nuclei, nucleus_version, _reserved_hdr[2]
// BION_HDR_SIZE_V10 = sizeof(BionNetworkHeader) — определён ниже, после struct

// ── Режимы ───────────────────────────────────────────────────────────────
constexpr uint8_t MODE_BIOLOGICAL = 0;
constexpr uint8_t MODE_ARBITRARY  = 1;

// ── Типы диффузии ────────────────────────────────────────────────────────
constexpr uint8_t DIFFUSION_OFF    = 0;
constexpr uint8_t DIFFUSION_VOXEL  = 1;
constexpr uint8_t DIFFUSION_DIRECT = 2;

// ── Лимиты (уникальные для бинарного формата) ─────────────────────────
constexpr int MAX_STATE_VARS       = 8;
constexpr int MAX_INTRACONNECTIONS = 16;
constexpr int BUILD_ID_LEN         = 16;

// Константы генов (совпадают с Core types.h)
constexpr int GENE_COUNT_BION = 57;  // must match Core GENE_COUNT

// Проверка соответствия с data_model.h (должен быть включён ранее)
static_assert(MAX_MODIFIERS_PER_SEGMENT == 32, "Must match data_model.h");
static_assert(MAX_PRE_AUTORECEPTORS == 8, "Must match data_model.h");
static_assert(MAX_POST_RECEPTORS == 8, "Must match data_model.h");

#pragma pack(push, 1)

// ── Vec3 (12 байт) ──────────────────────────────────────────────────────
struct BionVec3 { float x, y, z; };

// ── Modifier (88 байт, BION v13: density/state double) ─────────────────
struct BionModifier {
    uint8_t  type;            // 0..62
    uint8_t  _pad[7];         // Выравнивание density (double) до offset 8
    double   density;
    double   state[8];        // 8 × 8 = 64 байта
    uint8_t  active_vars;
    uint8_t  flags;
    uint8_t  _reserved[6];    // хвост до 88 (кратность 8)
};

// ── Modifier v12 (44 байта, float) — заморожен для миграции v7-v12 ─────
struct BionModifierV12 {
    uint8_t  type;
    uint8_t  _pad[3];
    float    density;
    float    state[8];
    uint8_t  active_vars;
    uint8_t  flags;
    uint8_t  _reserved[2];
};

// ── Segment v11 (1728 байт, float ионы) — миграция v7-v11 ─────────────
struct BionSegmentV11 {
    uint32_t id;
    uint32_t neuron_id;
    BionVec3 position;                      // 12
    BionVec3 direction;                     // 12  (v4)
    float    length;
    float    radius;
    float    V_m;
    float    intra_ions[8];                 // 32 (float, v11)
    float    extra_ions[8];                 // 32 (float, v11)
    float    intra_nt[15];                  // 60
    float    neurotransmitter[15];          // 60
    BionModifierV12 modifiers[MAX_MODIFIERS_PER_SEGMENT]; // 32×44=1408 (v12 float density/state)
    uint8_t  modifier_count;
    uint8_t  segment_type;       // Тип сегмента (Studio-расширение)
    uint8_t  _reserved1[2];
    float    ATP_level;
    float    temperature;
    float    I_buffer;
    float    transcription_signal;          // 4  (v5)
    uint32_t intra_connection_ids[16];      // 64
    uint8_t  intra_connection_count;
    uint8_t  _reserved2[3];
    float    ER_Ca2;                        // 4  (v10: ER Ca²⁺ store, mM)
};

// ── Segment v12 (1792 байта, double ионы) ─────────────────────────────
struct BionSegment {
    uint32_t id;
    uint32_t neuron_id;
    BionVec3 position;                      // 12
    BionVec3 direction;                     // 12  (v4)
    double   length;
    double   radius;
    double   V_m;                           // 8   (v13: double, как Core)
    double   intra_ions[8];                 // 64  (v12: double)
    double   extra_ions[8];                 // 64  (v12: double)
    uint32_t nt_offset;                     // v16: смещение NT в SoA (intra+neuro)
    uint32_t mod_offset;                    // v16: смещение модов в SoA (g_mod_storage)
    uint8_t  modifier_count;
    uint8_t  segment_type;       // Тип сегмента (Studio-расширение)
    uint8_t  _reserved1[6];      // v14: +4 байта — выравнивание I_buffer (double) на 8 (CUDA err=716)
    double   ATP_level;
    double   temperature;
    double   I_buffer;                      // 8   (v13: double, как Core)
    double   transcription_signal;          // 8  (v5)
    uint32_t intra_connection_ids[16];      // 64
    uint8_t  intra_connection_count;
    uint8_t  _reserved2[7];                 // v14: +4 байта — sizeof кратен 8 (массивы double-выровнены)
    double   ER_Ca2;                        // 8  (v10: ER Ca²⁺ store, mM)
};

// ── Neuron (24 байта) ───────────────────────────────────────────────────
struct BionNeuron {
    uint32_t id;
    uint32_t segment_start;
    uint32_t segment_count;
    uint32_t soma_index;
    float    threshold;
    uint8_t  type;
    uint8_t  _reserved[3];
};

// ── Nucleus (412 байт, v9) ─────────────────────────────────────────────
struct BionGene { uint32_t id; float activity; float protein; };
struct BionNucleus {
    uint32_t neuron_id;
    uint8_t  enabled;
    uint8_t  consolidation_mode;
    uint8_t  _pad0[2];
    uint32_t consolidation_interval_ticks;
    uint32_t last_consolidation_tick;
    uint32_t gene_offset;       // v16: смещение генов в SoA g_gene_storage
    uint16_t gene_count;
    uint8_t  _pad1[2];
    float    protein_synthesis_rate;
    float    pcreb_level;
    float    erk_level;
    float    nfkb_level;
    float    mtorc1_level;
    float    amino_acid_level;
    uint8_t  _reserved[4];
};

// ── IntraConnection (16 байт, v9: +_pad) ───────────────────────────────
struct BionIntraConnection {
    uint32_t segment_a;
    uint32_t segment_b;
    uint8_t  is_intracellular;  // 1 = внутриклеточная, 0 = EXTRA_ONLY (глия)
    uint8_t  reserved[3];
    uint32_t _pad;  // v9: 16-byte alignment
};

// ── Synapse (836 байт, NT_COUNT=14) ────────────────────────────────────
struct BionSynapse {
    uint32_t id;
    uint32_t pre_segment;
    uint32_t post_segment;
    uint8_t  type;
    uint8_t  _reserved1[3];
    float    weight;
    float    delay;
    float    pre_area;
    float    post_area;
    BionModifier pre_autoreceptors[8];      // 8 × 88 = 704
    uint8_t  pre_autoreceptor_count;
    uint8_t  _reserved2[7];                 // v14: +4 байта — выравнивание post_receptors на 8 (CUDA err=716)
    BionModifier post_receptors[8];         // 8 × 88 = 704
    uint8_t  post_receptor_count;
    uint8_t  _reserved3[3];
    float    release_probability;
    float    release_amount;
    uint32_t nt_offset;                     // v16: смещение NT в SoA (cleft)
    float    facilitation;
    float    depression;
    float    tau_clearance;
    uint8_t  refractory;
    uint8_t  _reserved4[7];                 // v14: +4 байта — sizeof кратен 8
    // ── Vesicle dynamics (BION v7, must match Core Synapse) ──
    float    RRP;
    float    RRP_max;
    float    RRP_recovery;
    float    bouton_Ca;                     // v11: [Ca²⁺] микродомена пресинаптического бутона (mM)
    float    spine_Ca;                      // v12: [Ca²⁺] микродомена постсинаптического шипика (mM)
    float    spine_camkii;                  // v12: CaMKII-активность в шипике (0..1)
    float    spine_calcineurin;             // v12: кальциневрин-активность в шипике (0..1)
};

// ── NetworkHeader (84 байта, v5) ─────────────────────────────────────────
struct BionNetworkHeader {
    uint32_t magic;
    uint32_t version;
    uint8_t  mode;
    uint8_t  diffusion_type;
    uint8_t  _reserved[2];
    uint32_t num_neurons;
    uint32_t num_segments;
    uint32_t num_intra_connections;
    uint32_t num_synapses;
    uint32_t grid_dim_x;
    uint32_t grid_dim_y;
    uint32_t grid_dim_z;
    float    voxel_size;
    uint64_t timestamp;
    char     build_id[16];
    uint32_t num_nuclei;          // v5
    uint32_t nucleus_version;     // v5
    // v10: size-based self-describing format
    uint32_t file_sz_segment;
    uint32_t file_sz_synapse;
    uint32_t file_sz_nucleus;
    uint32_t file_sz_intraconnection;
    uint32_t file_sz_neuron;
    uint32_t file_sz_modifier;
};

#pragma pack(pop)

// ── Проверки размеров (compile-time) ─────────────────────────────────────
static_assert(sizeof(BionModifier)        == 88,  "BionModifier must be 88 bytes (v13: density/state double)");
static_assert(sizeof(BionSegmentV11)      == 1728, "BionSegmentV11 must be 1728 bytes (v11: float ions)");
static_assert(sizeof(BionSegment)         == 312,  "BionSegment must be 312 bytes (v16: NT+моды → offset; length/radius/ATP/temp/transcription/ER_Ca2 double)");
static_assert(sizeof(BionNeuron)          == 24,  "BionNeuron must be 24 bytes");
static_assert(sizeof(BionNucleus)         == 52,   "BionNucleus must be 52 bytes (v16: гены → gene_offset)");
static_assert(sizeof(BionIntraConnection) == 16,  "BionIntraConnection must be 16 bytes (v9: +_pad)");
static_assert(sizeof(BionSynapse)         == 1512, "BionSynapse must be 1512 bytes (v16: NT → nt_offset)");
static_assert(sizeof(BionNetworkHeader)   == 100, "BionNetworkHeader must be 100 bytes (v10: +file_sz fields)");
constexpr size_t BION_HDR_SIZE_V10 = sizeof(BionNetworkHeader);  // v10+: +file_sz_* fields
