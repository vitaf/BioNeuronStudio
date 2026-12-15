// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "simulation_bridge.h"
#include "simulation_core_api.h"
#include "debug_log.h"

// Локальный GpuStimulusData, совместимый по раскладке с Core types.h.
// Не включаем types.h напрямую — конфликт Vec3/Modifier с data_model.h.
#define GPU_MAX_STIMULI 256
#pragma pack(push, 1)
struct LocalStimulusData {
    uint32_t current_stim_count;
    uint32_t vclamp_count;
    uint32_t ramp_count;
    uint32_t ion_inj_count;
    uint32_t lig_inj_count;
    uint64_t current_tick;
    struct { uint32_t seg_id; float amp_pA; float dur_ms; uint64_t start_tick; } current_stim[256];
    struct { uint32_t seg_id; float target_mV; uint64_t start_tick; uint64_t end_tick; } vclamps[256];
    struct { uint32_t seg_id; float start_pA; float end_pA; uint64_t start_tick; uint64_t end_tick; } ramps[256];
    struct { uint32_t seg_id; int32_t ion_idx; float amount_mM; uint8_t extracellular; uint8_t _pad[3]; } ion_inj[256];
    struct { uint32_t seg_id; int32_t nt_idx; float amount; uint8_t intracellular; uint8_t _pad2[3]; } lig_inj[256];
};
#pragma pack(pop)
#include <chrono>
#include <cmath>
#include <cstring>
#include <dlfcn.h>

// Размер Core Synapse берём из Core через core_synapse_size() (sizeof(Synapse)=856),
// чтобы не рассинхронизироваться с types.h при изменении структуры (см. баг #46 heap corruption).

// ── Конвертация Core-сегмента (через accessors) в Studio SegmentSnapshot ──
static void coreToSnapshot(CoreData data, uint32_t idx, SegmentSnapshot& snap) {
    void* seg = (char*)core_segments_ptr(data) + idx * core_seg_size();
    snap.id          = core_seg_id(seg);
    snap.neuron_id   = core_seg_neuron_id(seg);
    snap.type        = static_cast<SegmentType>(core_seg_segtype(seg));
    snap.position    = {core_seg_pos_x(seg), core_seg_pos_y(seg), core_seg_pos_z(seg)};
    snap.direction   = {core_seg_dir_x(seg), core_seg_dir_y(seg), core_seg_dir_z(seg)};
    snap.length      = core_seg_length(seg);
    snap.radius      = core_seg_radius(seg);
    snap.V_m         = core_seg_vm(seg);
    double* ions = core_seg_intra_ions(seg);
    for (int i = 0; i < ION_COUNT; i++)  snap.intra_ions[i] = (float)ions[i];
    double* extra = core_seg_extra_ions(seg);
    for (int i = 0; i < ION_COUNT; i++)  snap.extra_ions[i] = (float)extra[i];
    float* intra_nt = core_seg_intra_nt(seg);
    for (int i = 0; i < NT_COUNT;  i++)  snap.intra_nt[i] = intra_nt[i];
    float* nts  = core_seg_nt_ptr(seg);
    for (int i = 0; i < NT_COUNT;  i++)  snap.neurotransmitters[i] = nts[i];
    snap.modifier_count = core_seg_modcount(seg);
    if (snap.modifier_count > MAX_MODIFIERS_PER_SEGMENT)
        snap.modifier_count = MAX_MODIFIERS_PER_SEGMENT;
    for (int i = 0; i < snap.modifier_count; i++) {
        void* mod = core_seg_modifier(seg, i);
        snap.modifiers[i].type    = core_mod_type(mod);
        snap.modifiers[i].density = core_mod_density(mod);
        double* st = core_mod_state(mod);
        if (st) for (int k = 0; k < 8; k++) snap.modifiers[i].state[k] = (float)st[k];
        snap.modifiers[i].active_vars = core_mod_active_vars(mod);
        snap.modifiers[i].flags       = core_mod_flags(mod);
    }
    // ATP/температура/I_buffer/транскрипция — через accessor'ы (без хардкод-смещения, v12 double-ионы)
    snap.ATP_level            = core_seg_atp(seg);
    snap.temperature          = core_seg_temperature(seg);
    snap.I_buffer             = core_seg_ibuffer(seg);
    snap.transcription_signal = core_seg_transcription(seg);
}

// ── Конвертация Core-синапса в Studio SynapseSnapshot ──────────────────
static void coreToSnapshot(CoreData data, uint32_t idx, SynapseSnapshot& snap) {
    void* syn = (char*)core_synapses_ptr(data) + idx * core_synapse_size();
    snap.id       = core_syn_id(syn);
    snap.pre_id   = core_syn_pre(syn);
    snap.post_id  = core_syn_post(syn);
    snap.type     = static_cast<SynapseType>(core_syn_type(syn));
    snap.weight   = core_syn_weight(syn);
    snap.delay    = core_syn_delay(syn);
    snap.pre_area = core_syn_pre_area(syn);
    snap.post_area = core_syn_post_area(syn);
    float* cleft = core_syn_cleft_nt(syn);
    for (int i = 0; i < NT_COUNT; i++) snap.cleft_nt[i] = cleft[i];
    snap.pre_autoreceptor_count = core_syn_pre_ar_count(syn);
    for (int i = 0; i < snap.pre_autoreceptor_count; i++) {
        void* mod = core_syn_pre_ar(syn, i);
        snap.pre_autoreceptors[i].type    = core_mod_type(mod);
        snap.pre_autoreceptors[i].density = core_mod_density(mod);
        double* st = core_mod_state(mod);
        if (st) for (int k = 0; k < 8; k++) snap.pre_autoreceptors[i].state[k] = (float)st[k];
        snap.pre_autoreceptors[i].active_vars = core_mod_active_vars(mod);
        snap.pre_autoreceptors[i].flags       = core_mod_flags(mod);
    }
    snap.post_receptor_count = core_syn_post_r_count(syn);
    for (int i = 0; i < snap.post_receptor_count; i++) {
        void* mod = core_syn_post_r(syn, i);
        snap.post_receptors[i].type    = core_mod_type(mod);
        snap.post_receptors[i].density = core_mod_density(mod);
        double* st = core_mod_state(mod);
        if (st) for (int k = 0; k < 8; k++) snap.post_receptors[i].state[k] = (float)st[k];
        snap.post_receptors[i].active_vars = core_mod_active_vars(mod);
        snap.post_receptors[i].flags       = core_mod_flags(mod);
    }
    snap.release_probability = core_syn_rel_prob(syn);
    snap.release_amount      = core_syn_rel_amount(syn);
    snap.facilitation        = core_syn_facilitation(syn);
    snap.depression          = core_syn_depression(syn);
    snap.tau_clearance       = core_syn_tau_clearance(syn);
    snap.refractory          = core_syn_refractory(syn);
}

// ── Transport ──────────────────────────────────────────────────────────────
void SimulationBridge::setTransport(Transport t) {
    if (t == Transport::IPC && !ipc_bridge_.isConnected()) {
        ipc_bridge_.connect();
    }
    transport_ = t;
}

SimulationBridge::Transport SimulationBridge::getTransport() const { return transport_; }

bool SimulationBridge::connectToDaemon() {
    return ipc_bridge_.connect();
}

SimulationBridge::SimulationBridge() {
    running = false;
    paused = false;
    speed_multiplier_ = 1.0f;
    target_tick_hz_ = 0.0f;
    currentTick = 0;
    simTickCounter_ = 0;
    core_init_libraries();
    // GPU-бэкенд загружается позже через initGpuBackend()
}

// Загрузка одного GPU-бекенда по имени .so
static bool loadGpuBackendLib(SimulationBridge::GpuBackendLib& lib, const char* so_name,
                               const char* const* search_paths, int npaths) {
    if (lib.lib_handle) return true;  // уже загружен
    for (int i = 0; i < npaths; i++) {
        char full[640];
        if (search_paths[i][0]) {
            snprintf(full, sizeof(full), "%s/%s", search_paths[i], so_name);
        } else {
            snprintf(full, sizeof(full), "%s", so_name);
        }
        lib.lib_handle = dlopen(full, RTLD_NOW | RTLD_DEEPBIND);
        if (lib.lib_handle) {
            lib.create_          = (decltype(lib.create_))          dlsym(lib.lib_handle, "gpu_backend_create");
            lib.create_on_device_ = (decltype(lib.create_on_device_)) dlsym(lib.lib_handle, "gpu_backend_create_on_device");
            lib.destroy_         = (decltype(lib.destroy_))         dlsym(lib.lib_handle, "gpu_backend_destroy");
            lib.load_bion_       = (decltype(lib.load_bion_))       dlsym(lib.lib_handle, "gpu_backend_load_bion");
            lib.run_tick_        = (decltype(lib.run_tick_))        dlsym(lib.lib_handle, "gpu_backend_run_tick");
            lib.upload_stimuli_  = (decltype(lib.upload_stimuli_))  dlsym(lib.lib_handle, "gpu_backend_upload_stimuli");
            lib.bion_data_       = (decltype(lib.bion_data_))       dlsym(lib.lib_handle, "gpu_backend_bion_data");
            lib.device_count_    = (decltype(lib.device_count_))    dlsym(lib.lib_handle, "gpu_backend_device_count");
            lib.get_device_info_ = (decltype(lib.get_device_info_)) dlsym(lib.lib_handle, "gpu_backend_get_device_info");
            if (lib.create_ && lib.destroy_ && lib.load_bion_ && lib.run_tick_ && lib.bion_data_) {
                LOG("info", "GPU backend loaded: %s", full);
                CONSOLE("[studio] GPU backend loaded: %s", full);
                return true;
            }
            dlclose(lib.lib_handle);
            lib.lib_handle = nullptr;
        }
    }
    return false;
}

// ── Статическое GPU-состояние (один раз на процесс) ─────────────────
// Все экземпляры SimulationBridge разделяют GPU-бекенды.
// Это предотвращает повторную загрузку .so и гонки между тестами.
static SimulationBridge::GpuBackendLib s_gpu_lib;
static std::vector<SimulationBridge::GpuEntry> s_gpu_entries;
static std::atomic<bool> s_gpu_available{false};
static std::atomic<bool> s_gpu_init_done{false};
static std::once_flag s_gpu_init_once;

void SimulationBridge::initGpuBackend(const char* core_build_path) {
    // Статическая one-time инициализация GPU на весь процесс
    std::call_once(s_gpu_init_once, [&]() {
        std::string path_copy = core_build_path ? core_build_path : "";
        gpu_init_pending_ = true;

        gpu_init_thread_ = std::thread([path_copy]() {
            const char* search_paths[8];
            int npaths = 0;

            if (!path_copy.empty()) {
                static thread_local std::string s_path;
                s_path = path_copy;
                search_paths[npaths++] = s_path.c_str();
            }
            search_paths[npaths++] = ".";
            search_paths[npaths++] = "../BioNeuronCore/build";
            search_paths[npaths++] = "/opt/mindcopy/lib";  // installed package
            search_paths[npaths++] = "";

            s_gpu_available = loadGpuBackendLib(s_gpu_lib, "libbiocore_gpu_backend.so",
                                                search_paths, npaths);

            s_gpu_entries.clear();
            if (s_gpu_available) {
                auto& lib = s_gpu_lib;
                if (lib.device_count_ && lib.get_device_info_) {
                    int ndev = lib.device_count_();
                    for (int i = 0; i < ndev; i++) {
                        GpuDeviceInfo info; memset(&info, 0, sizeof(info));
                        if (lib.get_device_info_(i, &info) == 0 && !info.is_cpu) {
                            s_gpu_entries.push_back({info, &lib, i});
                        }
                    }
                }
            }

            LOG("info", "GPU init complete: available=%s devices=%d",
                s_gpu_available.load() ? "YES" : "NO",
                (int)s_gpu_entries.size());
            CONSOLE("[studio] GPU: available=%s (%d devices)",
                s_gpu_available.load() ? "YES" : "NO",
                (int)s_gpu_entries.size());

            s_gpu_init_done = true;
        });
        // НЕ detach — деструктор первого bridge дождётся завершения через join()
    });

    // Копируем статические результаты в этот экземпляр
    gpu_init_done_ = s_gpu_init_done.load();
    gpu_init_pending_ = false;
    if (gpu_init_done_) {
        gpu_lib_ = s_gpu_lib;
        gpu_entries_ = s_gpu_entries;
        gpu_available_ = s_gpu_available.load();
    }
}

bool SimulationBridge::isGpuInitPending() const { return gpu_init_pending_; }
bool SimulationBridge::isGpuAvailable() const { return s_gpu_available; }
bool SimulationBridge::isGpuInitDone()    const { return s_gpu_init_done.load(); }
int  SimulationBridge::gpuEntryCount()    const { return (int)s_gpu_entries.size(); }

const char* SimulationBridge::backendName(Backend b) {
    switch (b) {
        case Backend::GPU:     return "GPU";
        case Backend::GPU_ALL: return "GPU (All)";
        default:               return "CPU";
    }
}

SimulationBridge::GpuBackendLib* SimulationBridge::activeGpuBackend() {
    switch (backend_.load()) {
        case Backend::GPU:
        case Backend::GPU_ALL:
            // возвращаем первый доступный (для simData_ pointer)
            if (!s_gpu_entries.empty()) return s_gpu_entries[0].backend;
            return s_gpu_available.load() ? &s_gpu_lib : nullptr;
        default: return nullptr;
    }
}

SimulationBridge::~SimulationBridge() {
    stop();
    core_clear_stimuli();  // очистка статических буферов между тестами
    core_disable_spike_tracking();  // сброс dangling-указателей Core (use-after-free)
    // Дожидаемся завершения асинхронного переключения бекенда
    if (backend_switch_thread_.joinable()) backend_switch_thread_.join();
    if (simData_) {
        if (simDataFromGpu_) {
            simData_ = nullptr;  // USM-память освободит bk->destroy_ в GpuBackendLib
        } else {
            core_unload_bion(simData_);
            simData_ = nullptr;
        }
    }
    // ── GPU cleanup: sim objects + .so (safe leak, OS reaps on exit) ──
    // Intel SYCL + NVIDIA CUDA драйверы регистрируют atexit-обработчики.
    // Вызов destroy_() → delete Simulation → sycl::free() → SEGFAULT при выходе.
    // .so тоже не выгружаем (dlclose) по той же причине.
    // Все GPU-ресурсы будут освобождены ОС при завершении процесса.
    for (auto& slot : gpu_all_slots_) {
        slot.sim_obj = nullptr;  // leak — OS cleanup
    }
    gpu_all_slots_.clear();
    if (gpu_init_thread_.joinable()) gpu_init_thread_.join();
    gpu_lib_.sim_obj = nullptr;  // leak — OS cleanup
}

bool SimulationBridge::loadNetwork(const char* filename) {
    LOG("info", "sim_bridge: loadNetwork '%s'", filename ? filename : "(null)");
    stop();
    core_clear_stimuli();  // очистка статических буферов между тестами
    core_disable_spike_tracking();  // сброс dangling-указателей Core перед сменой сети

    // IPC-путь: делегируем загрузку демону
    if (transport_ == Transport::IPC) {
        if (!ipc_bridge_.isConnected()) {
            LOG("error", "sim_bridge: IPC not connected");
            return false;
        }
        bool ok = ipc_bridge_.loadBion(filename);
        if (ok) {
            simNumSegments_ = ipc_bridge_.numSegments();
            simNumSynapses_ = ipc_bridge_.numSynapses();
            lastLoadedFile = filename;
            // Заполняем GUI-буферы начальным состоянием
            simData_ = nullptr; // simData_ не используется в IPC
            copyToGuiBuffers();
        }
        return ok;
    }

    // STATIC/Gpu путь (без изменений)
    if (simData_) {
        if (!simDataFromGpu_) core_unload_bion(simData_);
        simData_ = nullptr;
        simDataFromGpu_ = false;
    }

    // Проверка существования файла перед загрузкой
    {
        FILE* test = fopen(filename, "rb");
        if (!test) {
            LOG("error", "sim_bridge: file not found '%s'", filename);
            return false;
        }
        fclose(test);
    }

    // Очищаем предыдущие GPU_ALL слоты (leak — OS cleanup, избегаем SYCL SEGFAULT)
    for (auto& slot : gpu_all_slots_) {
        slot.sim_obj = nullptr;
    }
    gpu_all_slots_.clear();

    CoreData data = nullptr;

    auto* bk = activeGpuBackend();
    bool use_all_gpus = (backend_ == Backend::GPU_ALL && !s_gpu_entries.empty());

    if (bk) {
        // GPU путь: загрузка через активный GPU backend (USM-аллокация)
        if (use_all_gpus) {
            // GPU_ALL: загружаем на ВСЕ доступные GPU параллельно
            LOG("info", "sim_bridge: GPU_ALL — loading on %d devices", (int)s_gpu_entries.size());
            for (size_t i = 0; i < s_gpu_entries.size(); i++) {
                auto& entry = s_gpu_entries[i];
                GpuAllSlot slot;
                slot.backend = entry.backend;
                if (entry.backend->create_on_device_)
                    slot.sim_obj = entry.backend->create_on_device_(entry.local_index);
                else
                    slot.sim_obj = entry.backend->create_();
                if (!slot.sim_obj) {
                    LOG("error", "sim_bridge: GPU_ALL — create failed for device %d", (int)i);
                    continue;
                }
                int ret = entry.backend->load_bion_(slot.sim_obj, filename);
                if (ret != 0) {
                    LOG("error", "sim_bridge: GPU_ALL — load_bion failed for device %d", (int)i);
                    slot.sim_obj = nullptr;  // leak — OS cleanup
                    continue;
                }
                slot.bion_ptr = (CoreData)entry.backend->bion_data_(slot.sim_obj);
                gpu_all_slots_.push_back(slot);
            }
            if (gpu_all_slots_.empty()) {
                LOG("error", "sim_bridge: GPU_ALL — no devices loaded");
                return false;
            }
            // Первый GPU — основной для отображения
            data = gpu_all_slots_[0].bion_ptr;
            simDataFromGpu_ = true;
            LOG("info", "sim_bridge: GPU_ALL — %d GPUs loaded", (int)gpu_all_slots_.size());
        } else {
            // Один GPU
            if (bk->sim_obj) { bk->sim_obj = nullptr; }  // leak — OS cleanup
            bk->sim_obj = bk->create_();
            if (!bk->sim_obj) {
                LOG("error", "sim_bridge: gpu_backend_create failed");
                return false;
            }
            int ret = bk->load_bion_(bk->sim_obj, filename);
            if (ret != 0) {
                LOG("error", "sim_bridge: gpu_backend_load_bion failed (%d)", ret);
                bk->sim_obj = nullptr;  // leak — OS cleanup
                return false;
            }
            data = (CoreData)bk->bion_data_(bk->sim_obj);
            simDataFromGpu_ = true;
        }
    } else {
        // CPU путь — с запасом (capacity-pool) для роста топологии отростков.
        data = core_load_bion_capacity(filename, kGrowthHeadroomSeg, kGrowthHeadroomConn, kGrowthHeadroomSyn);
        simDataFromGpu_ = false;
    }

    if (!data) {
        LOG("error", "sim_bridge: load bion returned null for '%s'", filename);
        return false;
    }

    simData_ = data;
    simMode_ = core_mode(data);
    simNumSegments_ = core_num_segments(data);
    simNumConnections_ = core_num_connections(data);
    simNumSynapses_ = core_num_synapses(data);
    // GPU-прогрев: первый kernel запуск включает JIT-компиляцию (>100ms).
    // run_tick без перезагрузки — симуляция уже в правильном состоянии.
    if (use_all_gpus) {
        for (auto& slot : gpu_all_slots_) {
            if (slot.sim_obj && slot.backend && slot.backend->run_tick_)
                slot.backend->run_tick_(slot.sim_obj, dt_ms_);
        }
    } else if (bk && bk->sim_obj) {
        bk->run_tick_(bk->sim_obj, dt_ms_);
    }
    simTickCounter_ = 0;
    currentTick = 0;
    lastLoadedFile = filename;

    if (simMode_ == 0) { // MODE_BIOLOGICAL
        core_set_bio_mode();
    } else {
        core_set_arb_mode();
    }

    // Инициализация консолидации: передаём нейроны и создаём ядра по умолчанию
    {
        uint32_t num_neurons = core_num_neurons(data);
        void* neurons_ptr = core_neurons_ptr(data);
        // Ядра создаются в Core через API — временно аллоцируем на хосте.
        // Смещения полей синхронизированы с struct Nucleus (types.h) и NucleusToSnapshot (nucleus_converter.h).
        // sizeof(Nucleus) = 52 (v15 sparse: gene_offset/gene_count, гены в SoA g_gene_storage).
        static std::vector<uint8_t> nuclei_buf;
        nuclei_buf.resize(num_neurons * core_nucleus_size());
        memset(nuclei_buf.data(), 0, nuclei_buf.size());
        // Инициализируем ядра значениями по умолчанию
        for (uint32_t i = 0; i < num_neurons; i++) {
            uint8_t* nuc = nuclei_buf.data() + i * core_nucleus_size();
            *(uint32_t*)(nuc + 0)  = i;     // neuron_id (используем индекс)
            *(uint8_t*)(nuc + 4)   = 1;     // enabled
            *(uint8_t*)(nuc + 5)   = 3;     // consolidation_mode = both
            *(float*)(nuc + 44)    = 0.5f;  // amino_acid_level (offset 44 в sparse Nucleus 52б)
        }
        core_init_consolidation(neurons_ptr, num_neurons,
                                nuclei_buf.data(), num_neurons);

        // Сохраняем исходное состояние ядер для сброса генов (sizeof(Nucleus)=52, v15 sparse)
        initial_nuclei_.resize(num_neurons * core_nucleus_size());
        memcpy(initial_nuclei_.data(), nuclei_buf.data(), num_neurons * core_nucleus_size());
    }

    copyToGuiBuffers();
    return true;
}

void SimulationBridge::reset() {
    simTickCounter_ = 0;
    currentTick = 0;
    if (transport_ == Transport::IPC) {
        // Для IPC — перезагружаем сеть на демоне
        if (!lastLoadedFile.empty()) {
            ipc_bridge_.loadBion(lastLoadedFile.c_str());
        }
    } else {
        if (!lastLoadedFile.empty()) loadNetwork(lastLoadedFile.c_str());
    }
}

void SimulationBridge::start() {
    // IPC-путь: делегируем запуск демону
    if (transport_ == Transport::IPC) {
        if (!ipc_bridge_.isConnected() || !ipc_bridge_.isNetworkLoaded()) return;
        if (running) { if (paused) paused = false; return; }
        running = true;
        paused = false;
        stepRequested = false;
        LOG("info", "KERNEL START: backend=IPC");
        simThread = std::thread(&SimulationBridge::simulationLoop, this);
        return;
    }

    // STATIC-путь (без изменений)
    if (!simData_ || simNumSegments_ == 0) return;
    if (running) { if (paused) paused = false; return; }
    running = true;
    paused = false;
    stepRequested = false;
    const char* backend_name = backendName(backend_);
    LOG("info", "KERNEL START: backend=%s segments=%u synapses=%u", backend_name, simNumSegments_, simNumSynapses_);

    // Запуск консолидации (CPU + GPU)
    // USM-память доступна с CPU — consolidation-поток читает modifier state между тиками.
    // GPU-ядро завершается до q.wait(), гонки с consolidation-сканом нет.
    core_start_consolidation_growing(core_segments_ptr(simData_), &simNumSegments_, core_seg_capacity(simData_),
                              core_connections_ptr(simData_), &simNumConnections_, core_conn_capacity(simData_),
                              core_synapses_ptr(simData_), &simNumSynapses_, core_syn_capacity(simData_),
                              &simTickCounter_);

    simThread = std::thread(&SimulationBridge::simulationLoop, this);
}

void SimulationBridge::pause() {
    if (running && !paused) paused = true;
    else if (running && paused) paused = false;
}

void SimulationBridge::stop() {
    if (running) {
        LOG("info", "KERNEL STOP: tick=%u", (uint32_t)simTickCounter_);
    }
    running = false;
    paused = false;
    if (simThread.joinable()) simThread.join();

    if (transport_ == Transport::IPC) {
        // Останавливаем симуляцию на демоне
        uint64_t tick;
        ipc_bridge_.stopSim(tick);
        ipc_bridge_.unsubscribeState();
    } else {
        core_stop_consolidation();
    }
}

void SimulationBridge::step() {
    // IPC-путь: делегируем шаг демону
    if (transport_ == Transport::IPC) {
        if (!ipc_bridge_.isConnected() || !ipc_bridge_.isNetworkLoaded()) return;
        if (!running) {
            running = true; stepRequested = true;
            simThread = std::thread(&SimulationBridge::simulationLoop, this);
        } else if (paused) {
            stepRequested = true;
        }
        return;
    }

    // STATIC-путь
    if (!simData_ || simNumSegments_ == 0) return;
    if (!running) {
        running = true; stepRequested = true;
        simThread = std::thread(&SimulationBridge::simulationLoop, this);
    } else if (paused) {
        stepRequested = true;
    }
}

bool SimulationBridge::isRunning() const { return running; }
bool SimulationBridge::isPaused() const { return paused; }
uint32_t SimulationBridge::getCurrentTick() const { return currentTick; }
void SimulationBridge::setSpeedMultiplier(float mult) {
    target_tick_hz_ = 0.0f;  // multiplier mode
    speed_multiplier_ = mult;
}
void SimulationBridge::setSpeedHz(float tick_hz) {
    target_tick_hz_ = tick_hz;  // fixed-Hz mode
}
void SimulationBridge::setHeadless(bool h) {
    headless_ = h;  // headless-тест: sim-поток крутит тики без адаптивного сна
}
void SimulationBridge::runTicksSync(uint32_t n) {
    // Синхронный прогон n тиков напрямую (без sim-потока и адаптивного сна).
    // Для детерминированных тестов (test_cpg_template): стимулы применяются внутри
    // core_run_tick по simTickCounter_, читать V_m можно сразу после.
    if (!simData_ || simNumSegments_ == 0) return;
    for (uint32_t t = 0; t < n; t++) {
        simulateOneTick();
    }
    currentTick.store((uint32_t)simTickCounter_);
}
float SimulationBridge::getSpeedMultiplier() const {
    return target_tick_hz_ > 0.0f ? target_tick_hz_ / 960.0f : speed_multiplier_;
}
float SimulationBridge::getSpeedHz() const { return target_tick_hz_; }

void SimulationBridge::setBackend(Backend b) {
    if (b == backend_) return;
    // Проверка доступности
    if (b != Backend::CPU && !s_gpu_available.load()) return;
    if (b == Backend::GPU_ALL && s_gpu_entries.empty()) return;
    LOG("info", "BACKEND SWITCH: %s -> %s", backendName(backend_.load()), backendName(b));
    CONSOLE("[studio] BACKEND SWITCH: %s -> %s", backendName(backend_.load()), backendName(b));
    bool was_running = running;
    stop();
    backend_ = b;
    if (!lastLoadedFile.empty()) {
        loadNetwork(lastLoadedFile.c_str());
        if (was_running) start();
    }
}
SimulationBridge::Backend SimulationBridge::getBackend() const { return backend_; }
const SimulationBridge::GpuEntry* SimulationBridge::gpuEntry(int idx) const {
    if (idx < 0 || idx >= (int)s_gpu_entries.size()) return nullptr;
    return &s_gpu_entries[idx];
}

void SimulationBridge::setBackendAsync(Backend b) {
    if (backend_switch_pending_) return; // уже переключаемся
    Backend target = b;
    // GPU_ALL: остаётся как есть — activeGpuBackend() резолвит при тике
    if (target == backend_) return;
    if (target != Backend::CPU && !s_gpu_available) return;
    if (target == Backend::GPU_ALL   && s_gpu_entries.empty()) return;

    pending_backend_ = target;
    backend_switch_pending_ = true;

    // Копируем lastLoadedFile до запуска потока — избегаем data race с UI
    std::string file_to_load = lastLoadedFile;

    if (backend_switch_thread_.joinable()) backend_switch_thread_.join();
    backend_switch_thread_ = std::thread([this, target, file_to_load]() {
        LOG("info", "BACKEND SWITCH ASYNC: %s -> %s", backendName(backend_.load()), backendName(target));
        CONSOLE("[studio] BACKEND SWITCH: %s -> %s", backendName(backend_.load()), backendName(target));

        bool was_running = running;
        stop();
        backend_ = target;
        if (!file_to_load.empty()) {
            loadNetwork(file_to_load.c_str());
            if (was_running) start();
        }
        backend_switch_pending_ = false;
    });
}

void SimulationBridge::getSegmentsSnapshot(std::vector<SegmentSnapshot>& out) {
    std::lock_guard<std::mutex> lock(dataMutex);
    out = segmentBuffer;
}

void SimulationBridge::getSynapsesSnapshot(std::vector<SynapseSnapshot>& out) {
    std::lock_guard<std::mutex> lock(dataMutex);
    out = synapseBuffer;
}

float SimulationBridge::getSegmentVm(uint32_t id) {
    std::lock_guard<std::mutex> lock(dataMutex);
    if (!simData_ || simNumSegments_ == 0) return 0.0f;
    void* segs = core_segments_ptr(simData_);
    size_t seg_sz = core_seg_size();
    for (uint32_t i = 0; i < simNumSegments_; i++) {
        void* seg = (char*)segs + i * seg_sz;
        if (core_seg_id(seg) == id) return core_seg_vm(seg);
    }
    return 0.0f;
}

void SimulationBridge::enableSpikeCount() {
    if (!simData_ || simNumSegments_ == 0) return;
    uint32_t cap = core_seg_capacity(simData_);  // запас для роста топологии
    spikeCount_.assign(cap, 0);
    core_enable_spike_count(spikeCount_.data(), cap);
}

uint32_t SimulationBridge::getSpikeCount(uint32_t id) {
    std::lock_guard<std::mutex> lock(dataMutex);
    if (!simData_ || simNumSegments_ == 0 || spikeCount_.size() < simNumSegments_) return 0;
    void* segs = core_segments_ptr(simData_);
    size_t seg_sz = core_seg_size();
    for (uint32_t i = 0; i < simNumSegments_; i++) {
        void* seg = (char*)segs + i * seg_sz;
        if (core_seg_id(seg) == id) return spikeCount_[i];
    }
    return 0;
}

void SimulationBridge::enableVmMax() {
    if (!simData_ || simNumSegments_ == 0) return;
    uint32_t cap = core_seg_capacity(simData_);
    vmMax_.assign(cap, -200.0f);
    core_enable_vm_max(vmMax_.data(), cap);
}

float SimulationBridge::getVmMax(uint32_t id) {
    std::lock_guard<std::mutex> lock(dataMutex);
    if (!simData_ || simNumSegments_ == 0 || vmMax_.size() < simNumSegments_) return -200.0f;
    void* segs = core_segments_ptr(simData_);
    size_t seg_sz = core_seg_size();
    for (uint32_t i = 0; i < simNumSegments_; i++) {
        void* seg = (char*)segs + i * seg_sz;
        if (core_seg_id(seg) == id) return vmMax_[i];
    }
    return -200.0f;
}

void SimulationBridge::enableDvdtMax() {
    if (!simData_ || simNumSegments_ == 0) return;
    uint32_t cap = core_seg_capacity(simData_);
    dvdtMax_.assign(cap, 0.0f);
    core_enable_dvdt_max(dvdtMax_.data(), cap);
}

float SimulationBridge::getDvdtMax(uint32_t id) {
    std::lock_guard<std::mutex> lock(dataMutex);
    if (!simData_ || simNumSegments_ == 0 || dvdtMax_.size() < simNumSegments_) return 0.0f;
    void* segs = core_segments_ptr(simData_);
    size_t seg_sz = core_seg_size();
    for (uint32_t i = 0; i < simNumSegments_; i++) {
        void* seg = (char*)segs + i * seg_sz;
        if (core_seg_id(seg) == id) return dvdtMax_[i];
    }
    return 0.0f;
}

void SimulationBridge::reloadPlugins(const char* plugins_path) {
    if (!plugins_path) plugins_path = "plugins/";
    core_plugin_load_directory(plugins_path);
    // Загружаем .info справочные файлы из той же директории
    int n_info = core_load_info_files(plugins_path);
    if (n_info > 0) {
        LOG("info", "загружено %d .info справочных файлов", n_info);
    }
    // Загружаем genes.info (3 языка) — файл в plugins/builtin/ (или plugins/)
    char genes_path[640];
    snprintf(genes_path, sizeof(genes_path), "%s/builtin/genes.info", plugins_path);
    int n_genes = core_load_genes_info(genes_path);
    if (n_genes <= 0) {
        snprintf(genes_path, sizeof(genes_path), "%s/genes.info", plugins_path);
        n_genes = core_load_genes_info(genes_path);
    }
    if (n_genes > 0) {
        LOG("info", "загружено %d генов из genes.info", n_genes);
    }
}

void SimulationBridge::addCurrentStimulus(uint32_t segment_id,
                                             float amplitude_pA,
                                             float duration_ms,
                                             float delay_ms) {
    if (transport_ == Transport::IPC) {
        ipc_bridge_.addCurrentStimulus(segment_id, amplitude_pA, duration_ms, delay_ms);
        return;
    }
    uint64_t start = simTickCounter_ + (uint64_t)(delay_ms / dt_ms_);
    core_add_current_stimulus(segment_id, amplitude_pA, duration_ms, start);
}

void SimulationBridge::addVoltageClamp(uint32_t segment_id,
                                         float target_mV, float duration_ms) {
    if (transport_ == Transport::IPC) {
        uint64_t start = simTickCounter_;
        uint64_t end = start + (uint64_t)(duration_ms / dt_ms_);
        ipc_bridge_.addVoltageClamp(segment_id, target_mV, start, end);
        return;
    }
    uint64_t start = simTickCounter_;
    uint64_t end = start + (uint64_t)(duration_ms);
    core_add_voltage_clamp(segment_id, target_mV, start, end);
}

void SimulationBridge::addRampStimulus(uint32_t segment_id,
                                         float start_pA, float end_pA,
                                         float duration_ms, float delay_ms) {
    if (transport_ == Transport::IPC) {
        uint64_t start = simTickCounter_ + (uint64_t)(delay_ms / dt_ms_);
        uint64_t end = start + (uint64_t)(duration_ms / dt_ms_);
        ipc_bridge_.addRampStimulus(segment_id, start_pA, end_pA, start, end);
        return;
    }
    uint64_t start = simTickCounter_ + (uint64_t)(delay_ms / dt_ms_);
    uint64_t end = start + (uint64_t)(duration_ms);
    core_add_ramp_stimulus(segment_id, start_pA, end_pA, start, end);
}

void SimulationBridge::addIonInjection(uint32_t segment_id, int ion_idx,
                                         float amount_mM, bool extracellular) {
    if (transport_ == Transport::IPC) {
        ipc_bridge_.addIonInjection(segment_id, ion_idx, amount_mM, extracellular);
        return;
    }
    core_add_ion_injection(segment_id, ion_idx, amount_mM, extracellular ? 1 : 0);
}

void SimulationBridge::addLigandInjection(uint32_t segment_id, int nt_idx,
                                            float amount, bool intracellular) {
    if (transport_ == Transport::IPC) {
        ipc_bridge_.addLigandInjection(segment_id, nt_idx, amount, intracellular);
        return;
    }
    core_add_ligand_injection(segment_id, nt_idx, amount, intracellular ? 1 : 0);
}

void SimulationBridge::clearAllStimuli() {
    if (transport_ == Transport::IPC) {
        ipc_bridge_.clearStimuli();
        return;
    }
    core_clear_stimuli();
}

void SimulationBridge::addMechanoStimulus(uint32_t segment_id, uint8_t mod_type,
                                          int state_idx, float value) {
    // ВАРИАНТ 2 (task #46): значение → буфер механо-стимулов. GUI-поток только
    // добавляет в потокобезопасный буфер; simThread применяет его детерминированно
    // в начале core_run_tick (шаг 1) — прямая запись state[] из GUI-потока устранена.
    if (transport_ == Transport::IPC) {
        // IPC: механо-стимулы через демон пока не поддержаны (нет канала в протоколе).
        return;
    }
    core_add_mechano_stimulus(segment_id, mod_type, state_idx, value);
}

bool SimulationBridge::saveCheckpoint(const char* filename) {
    if (transport_ == Transport::IPC) {
        return ipc_bridge_.saveCheckpoint(filename);
    }
    // Не держим dataMutex во время файлового I/O (10-500ms).
    // simData_ — USM-указатель, dataMutex защищает только GUI-буферы.
    if (!simData_) return false;
    return core_save_bion(filename, simData_) == 0;
}

bool SimulationBridge::loadCheckpoint(const char* filename, uint32_t restore_tick) {
    if (transport_ == Transport::IPC) {
        return ipc_bridge_.loadCheckpoint(filename, restore_tick);
    }
    if (!loadNetwork(filename)) return false;
    simTickCounter_ = restore_tick;
    currentTick = restore_tick;
    LOG("info", "sim_bridge: checkpoint loaded tick=%u", restore_tick);
    return true;
}

void SimulationBridge::setTickCounter(uint64_t tick) {
    simTickCounter_ = tick;
    currentTick = (uint32_t)tick;
}

uint64_t SimulationBridge::getTickCounter() const {
    return simTickCounter_;
}

void SimulationBridge::resetGeneExpression() {
    if (transport_ == Transport::IPC) {
        ipc_bridge_.resetGeneExpression();
        return;
    }
    // STATIC-путь: восстанавливаем исходное состояние ядер
    if (initial_nuclei_.empty() || !simData_) return;
    uint32_t num_neurons = core_num_neurons(simData_);
    void* neurons_ptr = core_neurons_ptr(simData_);
    if (!neurons_ptr || num_neurons == 0) return;
    // Сбрасываем консолидацию
    core_stop_consolidation();
    // Восстанавливаем ядра из исходного состояния
    core_init_consolidation(neurons_ptr, num_neurons,
                            initial_nuclei_.data(), num_neurons);
}

bool SimulationBridge::setNucleusSnapshot(uint32_t neuron_idx, const void* raw_nucleus) {
    if (!raw_nucleus) return false;
    // IPC-путь пока не поддерживает запись ядер
    if (transport_ == Transport::IPC) return false;
    if (!simData_) return false;
    return core_set_nucleus(neuron_idx, raw_nucleus) != 0;
}

bool SimulationBridge::resetSingleNucleus(uint32_t neuron_idx) {
    if (initial_nuclei_.empty()) return false;
    size_t nuc_sz = core_nucleus_size();
    if (neuron_idx * nuc_sz >= initial_nuclei_.size()) return false;
    if (transport_ == Transport::IPC) return false;
    if (!simData_) return false;
    return core_set_nucleus(neuron_idx, initial_nuclei_.data() + neuron_idx * nuc_sz) != 0;
}

void SimulationBridge::startConsolidation() {
    if (!simData_) return;
    if (transport_ == Transport::IPC) return;
    uint32_t num_neurons = core_num_neurons(simData_);
    if (num_neurons == 0 || initial_nuclei_.empty()) return;
    void* segments = core_segments_ptr(simData_);
    void* connections = core_connections_ptr(simData_);
    void* synapses = core_synapses_ptr(simData_);
    void* neurons = core_neurons_ptr(simData_);
    core_init_consolidation(neurons, num_neurons, initial_nuclei_.data(), num_neurons);
    // Growing-версия: счётчики по указателю + capacity (рост топологии).
    core_start_consolidation_growing(segments, &simNumSegments_, core_seg_capacity(simData_),
                              connections, &simNumConnections_, core_conn_capacity(simData_),
                              synapses, &simNumSynapses_, core_syn_capacity(simData_),
                              &simTickCounter_);
}

void SimulationBridge::stopConsolidation() {
    core_stop_consolidation();
}

void SimulationBridge::copyToGuiBuffers() {
    if (transport_ == Transport::IPC) return; // буферы заполняются из STATE_FRAME в simulationLoop
    if (!simData_) return;
    std::lock_guard<std::mutex> lock(dataMutex);

    // Пропускаем tombstone-сегменты (элиминация, reserved1[0]=1) — компакт по живым.
    segmentBuffer.clear();
    segmentBuffer.reserve(simNumSegments_);
    for (uint32_t i = 0; i < simNumSegments_; i++) {
        void* seg = (char*)core_segments_ptr(simData_) + i * core_seg_size();
        if (core_seg_deleted(seg)) continue;
        SegmentSnapshot snap;
        coreToSnapshot(simData_, i, snap);
        segmentBuffer.push_back(snap);
    }

    synapseBuffer.resize(simNumSynapses_);
    for (uint32_t i = 0; i < simNumSynapses_; i++) {
        coreToSnapshot(simData_, i, synapseBuffer[i]);
    }
}

// ── Главный цикл симуляции ──────────────────────────────────────────────
void SimulationBridge::simulationLoop() {
    // ── IPC-путь: симуляция идёт на демоне, мы получаем STATE_FRAME ──────
    if (transport_ == Transport::IPC) {
        ipc_bridge_.startSim(speed_multiplier_, target_tick_hz_);
        ipc_bridge_.subscribeState(10); // кадры каждые 10 тиков

        while (running) {
            if (paused && !stepRequested) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }

            // Принимаем STATE_FRAME от демона
            std::vector<SegmentSnapshot> segs;
            std::vector<SynapseSnapshot> syns;
            uint64_t tick = 0;
            if (ipc_bridge_.receiveStateFrame(segs, syns, tick, 200)) {
                std::lock_guard<std::mutex> lock(dataMutex);
                segmentBuffer = std::move(segs);
                synapseBuffer = std::move(syns);
                currentTick = (uint32_t)tick;
                simTickCounter_ = tick;
            }

            stepRequested = false;

            // Адаптивный сон для IPC-пути
            int sleep_ms;
            if (target_tick_hz_ > 0.0f) {
                sleep_ms = (int)(1000.0f / target_tick_hz_);
                if (sleep_ms < 33) sleep_ms = 33;
                if (sleep_ms > 5000) sleep_ms = 5000;
            } else {
                sleep_ms = 33;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
        }
        running = false;
        LOG("info", "KERNEL THREAD EXIT (IPC): tick=%u", (uint32_t)simTickCounter_);
        return;
    }

    // ── STATIC-путь ───────────────────────────────────────────────────────
    auto lastTime = std::chrono::steady_clock::now();
    auto lastGuiUpdate = lastTime;
    constexpr auto gui_update_interval = std::chrono::milliseconds(33);  // ~30 fps

    while (running) {
        if (paused && !stepRequested) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            lastTime = std::chrono::steady_clock::now();
            lastGuiUpdate = lastTime;
            continue;
        }

        auto now = std::chrono::steady_clock::now();

        float hz = target_tick_hz_;
        float mult = speed_multiplier_;

        int ticksToRun;
        if (stepRequested) {
            ticksToRun = 1;
        } else if (hz > 0.0f) {
            ticksToRun = 1;
        } else {
            float elapsed = std::chrono::duration<float, std::milli>(now - lastTime).count();
            ticksToRun = (int)(elapsed * mult);
            if (ticksToRun < 1) ticksToRun = 1;
            if (ticksToRun > 100) ticksToRun = 100;
        }

        auto tick_start = std::chrono::steady_clock::now();
        for (int t = 0; t < ticksToRun; t++) {
            simulateOneTick();
        }
        auto tick_end = std::chrono::steady_clock::now();
        int work_ms = (int)std::chrono::duration_cast<std::chrono::milliseconds>(tick_end - tick_start).count();

        // Троттлинг GUI-обновлений: не чаще 30 fps (снижение lock contention)
        auto gui_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastGuiUpdate);
        if (ticksToRun > 0 && (stepRequested || gui_elapsed >= gui_update_interval)) {
            copyToGuiBuffers();
            currentTick.store((uint32_t)simTickCounter_);
            lastGuiUpdate = tick_end;
        }
        stepRequested = false;
        lastTime = tick_end;

        // Адаптивный сон: не менее 50% duty cycle для sim-потока (U7 fix).
        // Headless-тест (test_cpg_template) гоняет тики напрямую — сон убираем,
        // иначе sim-поток ~60 тиков/с не успевает дойти до спайка (tick 180) за окно теста.
        if (!headless_) {
            int sleep_ms;
            if (hz > 0.0f) {
                int target_frame_ms = (int)(1000.0f / hz);
                sleep_ms = target_frame_ms - work_ms;
                if (sleep_ms < 10) sleep_ms = 10;
                if (sleep_ms > 5000) sleep_ms = 5000;
            } else {
                sleep_ms = work_ms;  // sleep = work_time → 50% CPU max
                if (sleep_ms < 16) sleep_ms = 16;
                if (sleep_ms > 500) sleep_ms = 500;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
        }
    }
    running = false;
    LOG("info", "KERNEL THREAD EXIT: tick=%u", (uint32_t)simTickCounter_);
}

// ── Один тик симуляции ──────────────────────────────────────────────────
void SimulationBridge::simulateOneTick() {
    if (!simData_) return;
    const float dt = dt_ms_;
    auto* bk = activeGpuBackend();
    bool use_gpu_all = (backend_ == Backend::GPU_ALL && !gpu_all_slots_.empty());
    if ((bk && bk->sim_obj) || use_gpu_all) {
        // ── GPU-путь: загружаем стимулы в USM, кернел применяет сам ──
        void *stim, *stim_cnt, *vcl, *vcl_cnt, *rmp, *rmp_cnt, *ion, *ion_cnt, *lig, *lig_cnt, *mech, *mech_cnt;
        core_get_stimulus_buffers(&stim, &stim_cnt, &vcl, &vcl_cnt, &rmp, &rmp_cnt,
                                   &ion, &ion_cnt, &lig, &lig_cnt, &mech, &mech_cnt);

        // Собираем локальный буфер стимулов (раскладка совместима с Core GpuStimulusData)
        LocalStimulusData gpu_stim;
        memset(&gpu_stim, 0, sizeof(gpu_stim));
        gpu_stim.current_tick = simTickCounter_;

        uint32_t sc_n = stim_cnt ? *(uint32_t*)stim_cnt : 0;
        uint32_t vc_n = vcl_cnt ? *(uint32_t*)vcl_cnt : 0;
        uint32_t rm_n = rmp_cnt ? *(uint32_t*)rmp_cnt : 0;
        uint32_t io_n = ion_cnt ? *(uint32_t*)ion_cnt : 0;
        uint32_t lg_n = lig_cnt ? *(uint32_t*)lig_cnt : 0;

        if (sc_n > GPU_MAX_STIMULI) sc_n = GPU_MAX_STIMULI;
        if (vc_n > GPU_MAX_STIMULI) vc_n = GPU_MAX_STIMULI;
        if (rm_n > GPU_MAX_STIMULI) rm_n = GPU_MAX_STIMULI;
        if (io_n > GPU_MAX_STIMULI) io_n = GPU_MAX_STIMULI;
        if (lg_n > GPU_MAX_STIMULI) lg_n = GPU_MAX_STIMULI;

        gpu_stim.current_stim_count = sc_n;
        gpu_stim.vclamp_count = vc_n;
        gpu_stim.ramp_count = rm_n;
        gpu_stim.ion_inj_count = io_n;
        gpu_stim.lig_inj_count = lg_n;

        // Размеры элементов совпадают с Core типами (packed, одинаковые поля)
        constexpr size_t sz_cs = sizeof(gpu_stim.current_stim[0]);  // 20: id+amp+dur+start
        constexpr size_t sz_vc = sizeof(gpu_stim.vclamps[0]);       // 24
        constexpr size_t sz_rm = sizeof(gpu_stim.ramps[0]);         // 28
        constexpr size_t sz_io = sizeof(gpu_stim.ion_inj[0]);       // 16
        constexpr size_t sz_lg = sizeof(gpu_stim.lig_inj[0]);       // 16
        if (sc_n) memcpy(gpu_stim.current_stim, stim, sc_n * sz_cs);
        if (vc_n) memcpy(gpu_stim.vclamps, vcl, vc_n * sz_vc);
        if (rm_n) memcpy(gpu_stim.ramps, rmp, rm_n * sz_rm);
        if (io_n) memcpy(gpu_stim.ion_inj, ion, io_n * sz_io);
        if (lg_n) memcpy(gpu_stim.lig_inj, lig, lg_n * sz_lg);

        // Сброс одноразовых инжекций (как CPU-путь)
        if (io_n) *(uint32_t*)ion_cnt = 0;
        if (lg_n) *(uint32_t*)lig_cnt = 0;
        // Механо-стимулы (task #46) GPU-кернел пока не применяет — сбрасываем,
        // чтобы не копить буфер (вариант 2 реализован для CPU-пути).
        if (mech_cnt) *(uint32_t*)mech_cnt = 0;

        // Загружаем стимулы в GPU USM
        if (use_gpu_all) {
            for (auto& slot : gpu_all_slots_) {
                if (slot.backend && slot.backend->upload_stimuli_)
                    slot.backend->upload_stimuli_(slot.sim_obj, &gpu_stim);
            }
        } else if (bk->upload_stimuli_) {
            bk->upload_stimuli_(bk->sim_obj, &gpu_stim);
        }
        // Если upload_stimuli_ отсутствует (старое .so) — стимулы не применяются.
        // Пользователь получит предупреждение через GPU-статус.

        // ── Запуск GPU-тиков ─────────────────────────────────────────
        if (use_gpu_all) {
            for (size_t i = 0; i < gpu_all_slots_.size(); i++) {
                auto& slot = gpu_all_slots_[i];
                if (slot.sim_obj && slot.backend && slot.backend->run_tick_)
                    slot.backend->run_tick_(slot.sim_obj, dt);
            }
            mergeGpuAllSlots();
        } else {
            bk->run_tick_(bk->sim_obj, dt);
        }
        simTickCounter_++;
    } else {
        void *stim, *stim_cnt, *vcl, *vcl_cnt, *rmp, *rmp_cnt, *ion, *ion_cnt, *lig, *lig_cnt, *mech, *mech_cnt;
        core_get_stimulus_buffers(&stim, &stim_cnt, &vcl, &vcl_cnt, &rmp, &rmp_cnt,
                                   &ion, &ion_cnt, &lig, &lig_cnt, &mech, &mech_cnt);
        core_run_tick_growing(core_segments_ptr(simData_), &simNumSegments_, core_seg_capacity(simData_),
                      core_connections_ptr(simData_), &simNumConnections_, core_conn_capacity(simData_),
                      core_synapses_ptr(simData_), &simNumSynapses_, core_syn_capacity(simData_),
                      simMode_, &simTickCounter_, dt,
                      stim, stim_cnt, vcl, vcl_cnt, rmp, rmp_cnt,
                      ion, ion_cnt, lig, lig_cnt, mech, mech_cnt);
        static int cvlog=0; int cvt=(int)simTickCounter_;
        int cdo=(cvt<10&&cvt%2==0)||(cvt>=48&&cvt<=55)||(cvt>=98&&cvt<=105)||(cvt>=298&&cvt<=305)||(cvt>=398&&cvt<=405);
/*DEBUG-VMLOG-CPU*/
    }

    // currentTick обновляется в simulationLoop после copyToGuiBuffers()
    // во избежание гонки с главным потоком.
}

void SimulationBridge::mergeGpuAllSlots() {
    // Redundant mode: проверка консистентности V_m между слотами GPU_ALL.
    // bion_ptr — это BionData* (не Segment*). Извлекаем segments[]
    // через core_segments_ptr() которая знает правильную структуру.
    // Каждый GPU-бэкенд синхронизирует USM через q.wait() внутри run_tick()
    // (Core simulation.cpp:182,188,331,406,411) → данные доступны с CPU.
    if (gpu_all_slots_.size() <= 1) return;

    int seg_sz = core_seg_size();
    char* segs0 = (char*)core_segments_ptr((CoreData)gpu_all_slots_[0].bion_ptr);
    if (!segs0 || !simData_) return;
    uint32_t n_check = core_num_segments((CoreData)gpu_all_slots_[0].bion_ptr);
    if (n_check == 0 || n_check > 1000000) return;

    uint32_t mismatch_count = 0;
    for (size_t slot_idx = 1; slot_idx < gpu_all_slots_.size(); slot_idx++) {
        char* segs_n = (char*)core_segments_ptr((CoreData)gpu_all_slots_[slot_idx].bion_ptr);
        if (!segs_n) continue;
        uint32_t n_slot = core_num_segments((CoreData)gpu_all_slots_[slot_idx].bion_ptr);
        if (n_slot != n_check) {
            LOG("warn", "GPU_ALL merge: segment count mismatch slot[0]=%u slot[%zu]=%u",
                n_check, slot_idx, n_slot);
            continue;
        }

        for (uint32_t seg_i = 0; seg_i < n_check; seg_i++) {
            float vm0 = *(float*)(segs0 + seg_i * seg_sz + 40);
            float vmn = *(float*)(segs_n + seg_i * seg_sz + 40);
            if (vm0 != vm0 || vmn != vmn) continue;  // NaN guard
            if (fabsf(vm0 - vmn) > 0.01f && fabsf(vm0) < 1000.0f && fabsf(vmn) < 1000.0f) {
                mismatch_count++;
                if (mismatch_count <= 5) {
                    LOG("warn", "GPU_ALL merge: V_m mismatch seg[%u] slot[0]=%.4f slot[%zu]=%.4f",
                        seg_i, vm0, slot_idx, vmn);
                }
            }
        }
    }
    if (mismatch_count > 0) {
        LOG("warn", "GPU_ALL merge: %u V_m mismatches across slots (max 5 shown)", mismatch_count);
    }
}
