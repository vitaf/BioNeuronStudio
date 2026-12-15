// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// simulation_core_api.h — opaque C API to BioNeuronCore.
// All Core types are hidden behind void* to avoid conflicts with Studio types.
#include <cstdint>
#include <cstddef>

extern "C" {

// Opaque handle to loaded BION data
typedef struct CoreData_Opaque* CoreData;

// ── BION I/O ──────────────────────────────────────────────────────────
CoreData core_load_bion(const char* filename);
CoreData core_load_bion_capacity(const char* filename,
                                 uint32_t seg_headroom, uint32_t conn_headroom, uint32_t syn_headroom);
void     core_unload_bion(CoreData data);
int      core_save_bion(const char* filename, CoreData data);

// ── Counts ────────────────────────────────────────────────────────────
uint32_t core_num_segments(CoreData d);
uint32_t core_num_synapses(CoreData d);
uint32_t core_num_connections(CoreData d);
uint32_t core_num_neurons(CoreData d);
uint32_t core_seg_capacity(CoreData d);   // >= num_segments (запас для роста)
uint32_t core_conn_capacity(CoreData d);  // >= num_connections
uint32_t core_syn_capacity(CoreData d);   // >= num_synapses
uint8_t  core_mode(CoreData d);
int      core_synapse_size();       // sizeof(Synapse) — для pointer arithmetic

// ── Array pointers (opaque, cast to appropriate type via accessors) ────
void* core_segments_ptr(CoreData d);
void* core_synapses_ptr(CoreData d);
void* core_connections_ptr(CoreData d);
void* core_neurons_ptr(CoreData d);

// ── Libraries ─────────────────────────────────────────────────────────
void core_init_libraries();
void core_set_bio_mode();
void core_set_arb_mode();

// ── Spike counting (опциональный, nullptr = выключен) ─────────────────
void core_enable_spike_count(uint32_t* buf, uint32_t num_segments);
void core_enable_vm_max(float* buf, uint32_t num_segments);
void core_enable_dvdt_max(float* buf, uint32_t num_segments);
void core_disable_spike_tracking();

// ── Dispatch ──────────────────────────────────────────────────────────
float core_modifier_current(uint8_t mode, uint8_t type, void* mod, void* seg, float dt);
float core_release_modulator(uint8_t mode, uint8_t type, void* mod, float* cleft_nt, float dt);
int   core_has_myelin(void* seg);
int   core_is_ionotropic(uint8_t type);

// ── Segment field accessors ───────────────────────────────────────────
int      core_seg_size();          // sizeof(Segment) — для pointer arithmetic
uint32_t core_seg_id(void* seg);
float    core_seg_vm(void* seg);
void     core_seg_set_vm(void* seg, float v);
void     core_seg_add_vm(void* seg, float v);
float    core_seg_ibuffer(void* seg);
void     core_seg_set_ibuffer(void* seg, float v);
void     core_seg_add_ibuffer(void* seg, float v);
float    core_seg_atp(void* seg);
float    core_seg_temperature(void* seg);
float    core_seg_transcription(void* seg);
uint8_t  core_seg_modcount(void* seg);
uint8_t  core_seg_modtype(void* seg, int idx);
void*    core_seg_modifier(void* seg, int idx);
float    core_seg_pos_x(void* seg);
float    core_seg_pos_y(void* seg);
float    core_seg_pos_z(void* seg);
float    core_seg_dir_x(void* seg);
float    core_seg_dir_y(void* seg);
float    core_seg_dir_z(void* seg);
float    core_seg_length(void* seg);
float    core_seg_radius(void* seg);
uint32_t core_seg_neuron_id(void* seg);
uint8_t  core_seg_segtype(void* seg);
uint8_t  core_seg_deleted(void* seg);   // tombstone (reserved1[0]=1) — элиминация отростка
double*  core_seg_intra_ions(void* seg);
double*  core_seg_extra_ions(void* seg);
float*   core_seg_intra_nt(void* seg);
float*   core_seg_nt_ptr(void* seg);

// ── Synapse field accessors ───────────────────────────────────────────
uint32_t core_syn_id(void* syn);
uint32_t core_syn_pre(void* syn);
uint32_t core_syn_post(void* syn);
uint8_t  core_syn_type(void* syn);
float    core_syn_weight(void* syn);
float    core_syn_delay(void* syn);
float    core_syn_pre_area(void* syn);
float    core_syn_post_area(void* syn);
float*   core_syn_cleft_nt(void* syn);
uint8_t  core_syn_pre_ar_count(void* syn);
uint8_t  core_syn_post_r_count(void* syn);
void*    core_syn_pre_ar(void* syn, int idx);
void*    core_syn_post_r(void* syn, int idx);
float    core_syn_rel_prob(void* syn);
void     core_syn_set_rel_prob(void* syn, float v);
float    core_syn_rel_amount(void* syn);
float    core_syn_facilitation(void* syn);
void     core_syn_set_facilitation(void* syn, float v);
float    core_syn_depression(void* syn);
void     core_syn_set_depression(void* syn, float v);
float    core_syn_tau_clearance(void* syn);
uint8_t  core_syn_refractory(void* syn);
void     core_syn_set_refractory(void* syn, uint8_t v);

// ── Connection accessors ──────────────────────────────────────────────
uint32_t core_conn_seg_a(void* conn);
uint32_t core_conn_seg_b(void* conn);
uint8_t  core_conn_is_intracellular(void* conn);

// ── Modifier field accessors ──────────────────────────────────────────
uint8_t  core_mod_type(void* mod);
double   core_mod_density(void* mod);
double*  core_mod_state(void* mod);
uint8_t  core_mod_active_vars(void* mod);
uint8_t  core_mod_flags(void* mod);
int      core_ion_count();

// ── Stimulus management ─────────────────────────────────────────────
void core_add_current_stimulus(uint32_t seg_id, float amp_pA, float dur_ms, uint64_t start_tick);
void core_add_voltage_clamp(uint32_t seg_id, float target_mV, uint64_t start_tick, uint64_t end_tick);
void core_add_ramp_stimulus(uint32_t seg_id, float start_pA, float end_pA, uint64_t start_tick, uint64_t end_tick);
void core_add_ion_injection(uint32_t seg_id, int ion_idx, float amount_mM, int extracellular);
void core_add_ligand_injection(uint32_t seg_id, int nt_idx, float amount, int intracellular);
void core_add_mechano_stimulus(uint32_t seg_id, uint8_t mod_type, int state_idx, float value);
void core_clear_stimuli();
void core_get_stimulus_buffers(void** stimuli, void** stimulus_count,
                                void** vclamps, void** vclamp_count,
                                void** ramps, void** ramp_count,
                                void** ion_inj, void** ion_inj_count,
                                void** lig_inj, void** lig_inj_count,
                                void** mechano, void** mechano_count);

// ── Consolidation API (v0.10.0) ───────────────────────────────────────
void     core_init_consolidation(void* neurons, uint32_t num_neurons,
                                  void* nuclei, uint32_t num_nuclei);
void     core_start_consolidation(void* segments, uint32_t num_segments,
                                   void* synapses, uint32_t* num_synapses_ptr,
                                   uint32_t max_synapses, uint64_t* tick_counter);
void     core_start_consolidation_growing(void* segments, uint32_t* num_segments, uint32_t max_segments,
                                   void* connections, uint32_t* num_connections, uint32_t max_connections,
                                   void* synapses, uint32_t* num_synapses, uint32_t max_synapses,
                                   uint64_t* tick_counter);
void     core_stop_consolidation();
void     core_set_consolidation_interval(uint32_t ticks);
uint32_t core_get_consolidation_interval();
int      core_get_pending_consolidation_events();
int      core_get_nucleus_snapshot(uint32_t neuron_idx, void* out);
int      core_set_nucleus(uint32_t neuron_idx, const void* data);  // запись ядра
size_t   core_nucleus_size();

// ── Simulation tick (CPU, делегирован в Core) ───────────────────────────
void core_run_tick(void* segments, uint32_t num_segments,
                   void* connections, uint32_t num_connections,
                   void* synapses, uint32_t num_synapses,
                   uint8_t mode, uint64_t* tick_count, float dt,
                   void* stimuli, void* stimulus_count,
                   void* vclamps, void* vclamp_count,
                   void* ramps, void* ramp_count,
                   void* ion_inj, void* ion_inj_count,
                   void* lig_inj, void* lig_inj_count,
                   void* mechano, void* mechano_count);

// Рост топологии (v0.40+): счётчики по указателю + capacity — сегменты/связи/синапсы
// могут прирастать (NEW_SEGMENT) и tombstone (REMOVE_SEGMENT) внутри тика.
void core_run_tick_growing(void* segments, uint32_t* num_segments, uint32_t max_segments,
                           void* connections, uint32_t* num_connections, uint32_t max_connections,
                           void* synapses, uint32_t* num_synapses, uint32_t max_synapses,
                           uint8_t mode, uint64_t* tick_count, float dt,
                           void* stimuli, void* stimulus_count,
                           void* vclamps, void* vclamp_count,
                           void* ramps, void* ramp_count,
                           void* ion_inj, void* ion_inj_count,
                           void* lig_inj, void* lig_inj_count,
                           void* mechano, void* mechano_count);

// ── Core version ───────────────────────────────────────────────────────
const char* core_version_string();
uint32_t    core_version_major();
uint32_t    core_version_minor();
uint32_t    core_version_patch();

// ── Plugin manager ───────────────────────────────────────────────────
void     core_plugin_manager_init();
int      core_plugin_load(const char* so_path);
int      core_plugin_load_directory(const char* dir_path);
int      core_plugin_count();                            // количество загруженных плагинов
const char* core_plugin_name(int idx);                   // имя плагина
int      core_plugin_modifier_count(int idx);            // количество модификаторов в плагине
uint8_t  core_plugin_modifier_id(int plugin_idx, int mod_idx);      // ID модификатора
const char* core_plugin_modifier_name(int plugin_idx, int mod_idx); // имя модификатора
const char* core_plugin_modifier_category(int plugin_idx, int mod_idx);
const char* core_plugin_modifier_description(int plugin_idx, int mod_idx);
const char* core_modifier_name_by_id(uint8_t id);        // имя по ID (системные из .info + плагины)
const char* core_modifier_name_en_by_id(uint8_t id);     // английское имя (fallback на русское)
const char* core_modifier_name_zh_by_id(uint8_t id);     // китайское имя (fallback на русское)
const char* core_modifier_category_by_id(uint8_t id);
const char* core_modifier_description_by_id(uint8_t id);
const char* core_modifier_description_en_by_id(uint8_t id);
const char* core_modifier_description_zh_by_id(uint8_t id);
int       core_modifier_type_count();                    // количество типов (MOD_TYPE_COUNT)
int       core_load_genes_info(const char* path);        // загрузка genes.info (3 языка)
const char* core_gene_name_by_id(uint8_t id, uint8_t lang);      // lang: 0=ru,1=en,2=zh
const char* core_gene_description_by_id(uint8_t id, uint8_t lang);
const char* core_gene_category_by_id(uint8_t id, uint8_t lang);
int       core_gene_count();

// ── .info справочник ──────────────────────────────────────────────────
// Загрузить все .info файлы из директории. Возвращает количество загруженных.
int  core_load_info_files(const char* dir_path);
// Получить сырой JSON .info для заданного ID модификатора. nullptr если не загружен.
const char* core_get_modifier_info(uint8_t id);

} // extern "C"
