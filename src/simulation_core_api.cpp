// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// simulation_core_api.cpp — isolated Core bridge.
// Compiled with Core headers only (no Studio headers) to avoid type conflicts.
#include "types.h"
#include "bion_loader.h"
#include "modifier_helpers.h"
#include "modifier_interface.h"
#include "kernel_dispatch.h"
#include "plugin_manager.h"

extern "C" {

// ── BION I/O ──────────────────────────────────────────────────────────

BionData* core_load_bion(const char* filename) {
    BionData* data = new BionData;
    int ret = bion_load_host(filename, data);
    if (ret != 0) { delete data; return nullptr; }
    return data;
}

BionData* core_load_bion_capacity(const char* filename,
                                  uint32_t seg_headroom, uint32_t conn_headroom, uint32_t syn_headroom) {
    BionData* data = new BionData;
    int ret = bion_load_host_capacity(filename, data, seg_headroom, conn_headroom, syn_headroom);
    if (ret != 0) { delete data; return nullptr; }
    return data;
}

void core_unload_bion(BionData* data) {
    if (data) {
        bion_unload_host(data);
        delete data;
    }
}

int core_save_bion(const char* filename, BionData* data) {
    return bion_save(filename, data);
}

// ── Accessors ─────────────────────────────────────────────────────────

uint32_t core_num_segments(BionData* d)    { return d->num_segments; }
uint32_t core_num_synapses(BionData* d)    { return d->num_synapses; }
int      core_synapse_size()               { return (int)sizeof(Synapse); }
uint32_t core_num_connections(BionData* d) { return d->num_connections; }
uint32_t core_num_neurons(BionData* d)     { return d->num_neurons; }
uint32_t core_seg_capacity(BionData* d)    { return d->seg_capacity; }
uint32_t core_conn_capacity(BionData* d)   { return d->conn_capacity; }
uint32_t core_syn_capacity(BionData* d)    { return d->syn_capacity; }
uint8_t  core_mode(BionData* d)            { return d->header.mode; }

Segment*          core_segments_ptr(BionData* d)    { return d->segments; }
Synapse*          core_synapses_ptr(BionData* d)    { return d->synapses; }
IntraConnection*  core_connections_ptr(BionData* d) { return d->connections; }
Neuron*           core_neurons_ptr(BionData* d)     { return d->neurons; }

// ── Segment field accessors ───────────────────────────────────────────

int core_seg_size() { return (int)sizeof(Segment); }

uint32_t core_seg_id(Segment* s)          { return s->id; }
float    core_seg_vm(Segment* s)           { return s->V_m; }
void     core_seg_set_vm(Segment* s, float v) { s->V_m = v; }
void     core_seg_add_vm(Segment* s, float v) { s->V_m += v; }
float    core_seg_ibuffer(Segment* s)      { return s->I_buffer; }
void     core_seg_set_ibuffer(Segment* s, float v) { s->I_buffer = v; }
void     core_seg_add_ibuffer(Segment* s, float v) { s->I_buffer += v; }
float    core_seg_atp(Segment* s)          { return s->ATP_level; }
float    core_seg_temperature(Segment* s)  { return s->temperature; }
float    core_seg_transcription(Segment* s){ return s->transcription_signal; }
uint8_t  core_seg_modcount(Segment* s)     { return s->modifier_count; }
uint8_t  core_seg_modtype(Segment* s, int idx) { return seg_modifier(s, idx).type; }
Modifier* core_seg_modifier(Segment* s, int idx) { return &seg_modifier(s, idx); }
float    core_seg_pos_x(Segment* s)          { return s->position.x; }
float    core_seg_pos_y(Segment* s)          { return s->position.y; }
float    core_seg_pos_z(Segment* s)          { return s->position.z; }
float    core_seg_dir_x(Segment* s)          { return s->direction.x; }
float    core_seg_dir_y(Segment* s)          { return s->direction.y; }
float    core_seg_dir_z(Segment* s)          { return s->direction.z; }
float    core_seg_length(Segment* s)        { return s->length; }
float    core_seg_radius(Segment* s)        { return s->radius; }
uint32_t core_seg_neuron_id(Segment* s)    { return s->neuron_id; }
uint8_t  core_seg_segtype(Segment* s)      { return s->segment_type; }
uint8_t  core_seg_deleted(Segment* s)      { return s->reserved1[0]; }  // tombstone
double*  core_seg_intra_ions(Segment* s)   { return s->intra_ions; }
double*  core_seg_extra_ions(Segment* s)   { return s->extra_ions; }
float*   core_seg_intra_nt(Segment* s)     { return g_nt_storage + s->nt_offset; }
float*   core_seg_nt_ptr(Segment* s)           { return g_nt_storage + s->nt_offset + g_nt_count; }

// ── Synapse field accessors ───────────────────────────────────────────

uint32_t core_syn_id(Synapse* s)           { return s->id; }
uint32_t core_syn_pre(Synapse* s)          { return s->pre_segment; }
uint32_t core_syn_post(Synapse* s)         { return s->post_segment; }
uint8_t  core_syn_type(Synapse* s)         { return s->type; }
float    core_syn_weight(Synapse* s)       { return s->weight; }
float    core_syn_delay(Synapse* s)        { return s->delay; }
float    core_syn_pre_area(Synapse* s)     { return s->pre_area; }
float    core_syn_post_area(Synapse* s)    { return s->post_area; }
float*   core_syn_cleft_nt(Synapse* s)     { return g_nt_storage + s->nt_offset; }
uint8_t  core_syn_pre_ar_count(Synapse* s) { return s->pre_autoreceptor_count; }
uint8_t  core_syn_post_r_count(Synapse* s) { return s->post_receptor_count; }
Modifier* core_syn_pre_ar(Synapse* s, int idx)  { return &s->pre_autoreceptors[idx]; }
Modifier* core_syn_post_r(Synapse* s, int idx)  { return &s->post_receptors[idx]; }
float    core_syn_rel_prob(Synapse* s)     { return s->release_probability; }
void     core_syn_set_rel_prob(Synapse* s, float v) { s->release_probability = v; }
float    core_syn_rel_amount(Synapse* s)   { return s->release_amount; }
float    core_syn_facilitation(Synapse* s)  { return s->facilitation; }
void     core_syn_set_facilitation(Synapse* s, float v) { s->facilitation = v; }
float    core_syn_depression(Synapse* s)    { return s->depression; }
void     core_syn_set_depression(Synapse* s, float v) { s->depression = v; }
float    core_syn_tau_clearance(Synapse* s) { return s->tau_clearance; }
uint8_t  core_syn_refractory(Synapse* s)    { return s->refractory; }
void     core_syn_set_refractory(Synapse* s, uint8_t v) { s->refractory = v; }

// ── Connection field accessors ────────────────────────────────────────

uint32_t core_conn_seg_a(IntraConnection* c) { return c->segment_a; }
uint32_t core_conn_seg_b(IntraConnection* c) { return c->segment_b; }
uint8_t  core_conn_is_intracellular(IntraConnection* c) { return c->is_intracellular; }

// ── Libraries ─────────────────────────────────────────────────────────

void core_init_libraries() {
    init_biological_library();
    init_arbitrary_library();
    plugin_manager_init();
    active_library = biological_library;
    active_modulators = biological_modulators;
}

void core_set_bio_mode() {
    active_library = biological_library;
    active_modulators = biological_modulators;
}

void core_set_arb_mode() {
    active_library = reinterpret_cast<ModifierFuncCtx*>(arbitrary_library);
    active_modulators = arbitrary_modulators;
}

// ── Dispatch ──────────────────────────────────────────────────────────

float core_modifier_current(uint8_t mode, uint8_t type, Modifier* mod, Segment* seg, float dt) {
    (void)mode;
    return (float)dispatch_modifier_current(type, mod, seg, dt, &g_soa);
}

float core_release_modulator(uint8_t mode, uint8_t type, Modifier* mod, float* cleft_nt, float dt) {
    (void)mode;
    return dispatch_release_modulator(type, mod, cleft_nt, dt);
}

int core_has_myelin(Segment* seg) {
    return segment_has_myelin(seg) ? 1 : 0;
}

int core_is_ionotropic(uint8_t type) {
    return is_ionotropic_type(type) ? 1 : 0;
}

// ── Modifier field accessors ──────────────────────────────────────────

uint8_t  core_mod_type(void* mod)     { return ((Modifier*)mod)->type; }
double   core_mod_density(void* mod)  { return ((Modifier*)mod)->density; }

// ── Consolidation / Nucleus ──────────────────────────────────────────────

// core_get_nucleus_snapshot и др. consolidation-функции уже в libbiocore_gcc.a.
// Их сигнатуры с extern "C" автоматически разрешаются через opaque API (void* ↔ типизированные указатели).

// Хелпер: размер Nucleus для выделения буфера (GENE_COUNT=57 → 500 байт)
size_t core_nucleus_size() {
    return sizeof(Nucleus);  // 500 байт, verified by static_assert в types.h
}

// core_set_nucleus определена в libbiocore_gcc.a (simulation_host.cpp) — линкуется напрямую

// ── Simulation tick ──────────────────────────────────────────────────────

// Декларация из simulation_host.cpp (Core, линкуется через libbiocore_gcc.a)
extern "C" void core_run_tick(Segment* segments, uint32_t num_segments,
                               IntraConnection* connections, uint32_t num_connections,
                               Synapse* synapses, uint32_t num_synapses,
                               uint8_t mode, uint64_t* tick_count, float dt,
                               CurrentStimulus* stimuli, uint32_t* stimulus_count,
                               VoltageClamp* vclamps, uint32_t* vclamp_count,
                               RampStimulus* ramps, uint32_t* ramp_count,
                               IonInjection* ion_inj, uint32_t* ion_inj_count,
                               LigandInjection* lig_inj, uint32_t* lig_inj_count,
                               MechanoStimulus* mechano, uint32_t* mechano_count);

// Рост топологии — счётчики по указателю + capacity (ликуется из simulation_host.cpp).
extern "C" void core_run_tick_growing(Segment* segments, uint32_t* num_segments, uint32_t max_segments,
                               IntraConnection* connections, uint32_t* num_connections, uint32_t max_connections,
                               Synapse* synapses, uint32_t* num_synapses, uint32_t max_synapses,
                               uint8_t mode, uint64_t* tick_count, float dt,
                               CurrentStimulus* stimuli, uint32_t* stimulus_count,
                               VoltageClamp* vclamps, uint32_t* vclamp_count,
                               RampStimulus* ramps, uint32_t* ramp_count,
                               IonInjection* ion_inj, uint32_t* ion_inj_count,
                               LigandInjection* lig_inj, uint32_t* lig_inj_count,
                               MechanoStimulus* mechano, uint32_t* mechano_count);

// ── Stimulus management (Studio → Core) ─────────────────────────────────

// Стимульные буферы (выделяются один раз, живут всё время симуляции)
static CurrentStimulus s_stimuli[MAX_PENDING_STIMULI];
static uint32_t        s_stimulus_count = 0;
static VoltageClamp    s_vclamps[MAX_PENDING_STIMULI];
static uint32_t        s_vclamp_count = 0;
static RampStimulus    s_ramps[MAX_PENDING_STIMULI];
static uint32_t        s_ramp_count = 0;
static IonInjection    s_ion_inj[MAX_PENDING_STIMULI];
static uint32_t        s_ion_inj_count = 0;
static LigandInjection s_lig_inj[MAX_PENDING_STIMULI];
static uint32_t        s_lig_inj_count = 0;
static MechanoStimulus s_mechano[MAX_PENDING_STIMULI];
static uint32_t        s_mechano_count = 0;

void core_add_current_stimulus(uint32_t seg_id, float amp_pA, float dur_ms, uint64_t start_tick) {
    if (s_stimulus_count < MAX_PENDING_STIMULI) {
        s_stimuli[s_stimulus_count++] = {seg_id, amp_pA, dur_ms, start_tick};
    }
}

void core_add_voltage_clamp(uint32_t seg_id, float target_mV, uint64_t start_tick, uint64_t end_tick) {
    if (s_vclamp_count < MAX_PENDING_STIMULI) {
        s_vclamps[s_vclamp_count++] = {seg_id, target_mV, start_tick, end_tick};
    }
}

void core_add_ramp_stimulus(uint32_t seg_id, float start_pA, float end_pA,
                              uint64_t start_tick, uint64_t end_tick) {
    if (s_ramp_count < MAX_PENDING_STIMULI) {
        s_ramps[s_ramp_count++] = {seg_id, start_pA, end_pA, start_tick, end_tick};
    }
}

void core_add_ion_injection(uint32_t seg_id, int ion_idx, float amount_mM, int extracellular) {
    if (s_ion_inj_count < MAX_PENDING_STIMULI) {
        s_ion_inj[s_ion_inj_count++] = {seg_id, ion_idx, amount_mM, (uint8_t)extracellular, {}};
    }
}

void core_add_ligand_injection(uint32_t seg_id, int nt_idx, float amount, int intracellular) {
    if (s_lig_inj_count < MAX_PENDING_STIMULI) {
        s_lig_inj[s_lig_inj_count++] = {seg_id, nt_idx, amount, (uint8_t)intracellular, {}};
    }
}

void core_add_mechano_stimulus(uint32_t seg_id, uint8_t mod_type, int state_idx, float value) {
    if (s_mechano_count < MAX_PENDING_STIMULI) {
        s_mechano[s_mechano_count++] = {seg_id, mod_type, state_idx, value};
    }
}

void core_clear_stimuli() {
    s_stimulus_count = 0;
    s_vclamp_count = 0;
    s_ramp_count = 0;
    s_ion_inj_count = 0;
    s_lig_inj_count = 0;
    s_mechano_count = 0;
}

void core_get_stimulus_buffers(CurrentStimulus** stimuli, uint32_t** stimulus_count,
                                VoltageClamp** vclamps, uint32_t** vclamp_count,
                                RampStimulus** ramps, uint32_t** ramp_count,
                                IonInjection** ion_inj, uint32_t** ion_inj_count,
                                LigandInjection** lig_inj, uint32_t** lig_inj_count,
                                MechanoStimulus** mechano, uint32_t** mechano_count) {
    *stimuli = s_stimuli; *stimulus_count = &s_stimulus_count;
    *vclamps = s_vclamps; *vclamp_count = &s_vclamp_count;
    *ramps = s_ramps; *ramp_count = &s_ramp_count;
    *ion_inj = s_ion_inj; *ion_inj_count = &s_ion_inj_count;
    *lig_inj = s_lig_inj; *lig_inj_count = &s_lig_inj_count;
    *mechano = s_mechano; *mechano_count = &s_mechano_count;
}

// ── Modifier state accessors (для параметрических каналов) ──────────────

double*  core_mod_state(void* mod)      { return ((Modifier*)mod)->state; }
uint8_t core_mod_active_vars(void* mod) { return ((Modifier*)mod)->active_vars; }
uint8_t core_mod_flags(void* mod)       { return ((Modifier*)mod)->flags; }
int     core_ion_count()                { return ION_COUNT; }

// ── Core version ─────────────────────────────────────────────────────────

extern "C" const char* core_version_string();
extern "C" uint32_t core_version_major();
extern "C" uint32_t core_version_minor();
extern "C" uint32_t core_version_patch();

// ── Plugin manager ───────────────────────────────────────────────────

void core_plugin_manager_init() {
    plugin_manager_init();
}

int core_plugin_load(const char* so_path) {
    return plugin_load(so_path);
}

int core_plugin_load_directory(const char* dir_path) {
    return plugin_load_directory(dir_path);
}

int core_plugin_count() {
    return plugin_get_count();
}

const char* core_plugin_name(int idx) {
    const PluginInfo* p = plugin_get(idx);
    return p ? p->name : nullptr;
}

int core_plugin_modifier_count(int idx) {
    const PluginInfo* p = plugin_get(idx);
    return p ? p->modifier_count : 0;
}

uint8_t core_plugin_modifier_id(int plugin_idx, int mod_idx) {
    const PluginInfo* p = plugin_get(plugin_idx);
    if (!p || mod_idx < 0 || mod_idx >= p->modifier_count) return 0;
    return p->modifiers[mod_idx].id;
}

const char* core_plugin_modifier_name(int plugin_idx, int mod_idx) {
    const PluginInfo* p = plugin_get(plugin_idx);
    if (!p || mod_idx < 0 || mod_idx >= p->modifier_count) return nullptr;
    return p->modifiers[mod_idx].name;
}

const char* core_plugin_modifier_category(int plugin_idx, int mod_idx) {
    const PluginInfo* p = plugin_get(plugin_idx);
    if (!p || mod_idx < 0 || mod_idx >= p->modifier_count) return nullptr;
    return p->modifiers[mod_idx].category;
}

const char* core_plugin_modifier_description(int plugin_idx, int mod_idx) {
    const PluginInfo* p = plugin_get(plugin_idx);
    if (!p || mod_idx < 0 || mod_idx >= p->modifier_count) return nullptr;
    return p->modifiers[mod_idx].description;
}

const char* core_modifier_name_by_id(uint8_t id) {
    const char* n = plugin_info_name(id);
    return n ? n : plugin_modifier_name(id);
}

const char* core_modifier_name_en_by_id(uint8_t id) {
    const char* n = plugin_info_name_en(id);
    if (n) return n;
    n = plugin_info_name(id);          // fallback на русское из .info
    return n ? n : plugin_modifier_name(id);
}

const char* core_modifier_name_zh_by_id(uint8_t id) {
    const char* n = plugin_info_name_zh(id);
    if (n) return n;
    n = plugin_info_name(id);          // fallback на русское из .info
    return n ? n : plugin_modifier_name(id);
}

const char* core_modifier_category_by_id(uint8_t id) {
    const char* c = plugin_info_category(id);
    return c ? c : plugin_modifier_category(id);
}

const char* core_modifier_description_by_id(uint8_t id) {
    const char* d = plugin_info_description(id);
    return d ? d : plugin_modifier_description(id);
}

const char* core_modifier_description_en_by_id(uint8_t id) {
    const char* d = plugin_info_description_en(id);
    if (d) return d;
    d = plugin_info_description(id);   // fallback на русское
    return d ? d : plugin_modifier_description(id);
}

const char* core_modifier_description_zh_by_id(uint8_t id) {
    const char* d = plugin_info_description_zh(id);
    if (d) return d;
    d = plugin_info_description(id);   // fallback на русское
    return d ? d : plugin_modifier_description(id);
}

int core_modifier_type_count() {
    return MOD_TYPE_COUNT;
}

int core_load_genes_info(const char* path) { return plugin_load_genes_info(path); }
const char* core_gene_name_by_id(uint8_t id, uint8_t lang) { return plugin_gene_name(id, lang); }
const char* core_gene_description_by_id(uint8_t id, uint8_t lang) { return plugin_gene_description(id, lang); }
const char* core_gene_category_by_id(uint8_t id, uint8_t lang) { return plugin_gene_category(id, lang); }
int core_gene_count() { return plugin_gene_count(); }

// ── .info справочник ──────────────────────────────────────────────────

int core_load_info_files(const char* dir_path) {
    return plugin_load_info_directory(dir_path);
}

const char* core_get_modifier_info(uint8_t id) {
    return plugin_get_info_json(id);
}

} // extern "C"
