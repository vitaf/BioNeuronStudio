// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"
#include "simulation_core_api.h"
#include "ipc_bridge.h"
#include <vector>
#include <thread>
#include <atomic>
#include <mutex>
#include <string>

// Запас (headroom) capacity-pool при загрузке сети — для роста топологии отростков.
// сегменты/связи/синапсы могут прирастать (NEW_SEGMENT) внутри тика.
constexpr uint32_t kGrowthHeadroomSeg  = 4096;
constexpr uint32_t kGrowthHeadroomConn = 4096;
constexpr uint32_t kGrowthHeadroomSyn  = 4096;

using GpuDeviceInfo = IpcBridge::GpuDeviceInfo;

class SimulationBridge {
public:
    SimulationBridge();
    ~SimulationBridge();

    // ── Транспорт: локальный (static link) или удалённый (IPC) ──────────
    enum class Transport { STATIC, IPC };
    void setTransport(Transport t);
    Transport getTransport() const;
    IpcBridge& ipcBridge() { return ipc_bridge_; }

    // Подключиться к Core Daemon (только для IPC-транспорта)
    bool connectToDaemon();

    // ── Бэкенд CPU/GPU ──────────────────────────────────────────────────
    enum class Backend { CPU, GPU, GPU_ALL };
    static const char* backendName(Backend b);
    void setBackend(Backend b);
    void setBackendAsync(Backend b);  // non-blocking, UI stays responsive
    Backend getBackend() const;
    bool isBackendSwitchPending() const { return backend_switch_pending_; }
    Backend getPendingBackend() const { return pending_backend_; }
    bool isGpuAvailable() const;

    bool loadNetwork(const char* filename);
    void start();
    void pause();
    void stop();
    void step();
    void reset();
    bool isRunning() const;
    bool isPaused() const;
    bool isNetworkLoaded() const {
        if (transport_ == Transport::IPC) return ipc_bridge_.isNetworkLoaded();
        return simData_ != nullptr;
    }
    uint32_t getCurrentTick() const;
    // Скорость: target_tick_hz = 0 → multiplier-режим (float_multiplier).
    // Иначе — точное число тиков в секунду реального времени.
    void setSpeedMultiplier(float mult);    // 2.0=FAST, 1.0=NORMAL, 0.5=SLOW
    void setSpeedHz(float tick_hz);         // 2.0=2тик/с, 1.0=1тик/с, 0.5=1тик/2с, 0.2=1тик/5с
    void setHeadless(bool h);               // headless-тест: убрать адаптивный сон sim-потока
    void runTicksSync(uint32_t n);          // синхронный прогон n тиков (без потока/сна) — детерминированные тесты
    float getSpeedMultiplier() const;
    float getSpeedHz() const;
    void getSegmentsSnapshot(std::vector<SegmentSnapshot>& out);
    void getSynapsesSnapshot(std::vector<SynapseSnapshot>& out);
    float getSegmentVm(uint32_t id);  // прямое чтение V_m из Core (без snapshot-троттлинга)
    void enableSpikeCount();          // включить счётчик спайков (Core считает на фронте V_m)
    uint32_t getSpikeCount(uint32_t id);  // прочитать накопленный счётчик спайков сегмента
    void enableVmMax();               // включить трекер пика V_m (для coupling-коэффициента)
    float getVmMax(uint32_t id);      // прочитать накопленный пик V_m сегмента
    void enableDvdtMax();             // включить трекер rise-rate (max dV/dt)
    float getDvdtMax(uint32_t id);    // прочитать накопленный max dV/dt сегмента

    // Стимуляция (делегируется в Core через simulation_core_api)
    void addCurrentStimulus(uint32_t segment_id, float amplitude_pA,
                            float duration_ms, float delay_ms);
    void addVoltageClamp(uint32_t segment_id, float target_mV, float duration_ms);
    void addRampStimulus(uint32_t segment_id, float start_pA, float end_pA,
                          float duration_ms, float delay_ms = 0.0f);
    void addIonInjection(uint32_t segment_id, int ion_idx, float amount_mM,
                          bool extracellular = false);
    void addLigandInjection(uint32_t segment_id, int nt_idx, float amount,
                             bool intracellular = false);
    void clearAllStimuli();

    // Механо-стимул (task #46, вариант 2): значение → state[state_idx] модификатора
    // через отдельный канал стимула core_add_mechano_stimulus (буфер, применяется
    // детерминированно в начале тика в core_run_tick). Устраняет гонку GUI↔simThread
    // варианта 1 (прямая запись state[] из GUI-потока).
    void addMechanoStimulus(uint32_t segment_id, uint8_t mod_type, int state_idx, float value);

    bool saveCheckpoint(const char* filename);
    bool loadCheckpoint(const char* filename, uint32_t restore_tick);
    void setTickCounter(uint64_t tick);
    uint64_t getTickCounter() const;
    // Сброс генной экспрессии к исходному профилю клеточного типа
    void resetGeneExpression();
    // Ручное управление консолидацией
    void startConsolidation();
    void stopConsolidation();
    // Запись данных ядра (412 байт в формате Nucleus) для одного нейрона
    bool setNucleusSnapshot(uint32_t neuron_idx, const void* raw_nucleus);
    // Сброс одного нейрона к исходным значениям из initial_nuclei_
    bool resetSingleNucleus(uint32_t neuron_idx);

    // Перезагрузка плагинов из указанной директории
    void reloadPlugins(const char* plugins_path = nullptr);

    // Инициализация GPU-бэкенда (вызывается после определения пути к Core)
    // Загрузка .so — асинхронная. UI появляется сразу, статус обновляется.
    void initGpuBackend(const char* core_build_path = nullptr);
    bool isGpuInitPending() const;  // true = ещё загружается
    bool isGpuInitDone()    const;  // true = загрузка завершена (успех или неудача)

    // ── Структура загруженного GPU-бекенда ──────────────────────────────
    struct GpuBackendLib {
        void* lib_handle = nullptr;
        void* sim_obj = nullptr;
        void* (*create_)() = nullptr;
        void* (*create_on_device_)(int) = nullptr;
        void  (*destroy_)(void*) = nullptr;
        int   (*load_bion_)(void*, const char*) = nullptr;
        void  (*run_tick_)(void*, float) = nullptr;
        void  (*upload_stimuli_)(void*, const void*) = nullptr;  // (sim, GpuStimulusData*)
        void* (*bion_data_)(void*) = nullptr;
        int   (*device_count_)() = nullptr;
        int   (*get_device_info_)(int, GpuDeviceInfo*) = nullptr;
        // Devices enumerated from this backend
        std::vector<GpuDeviceInfo> devices;
    };

    // Все обнаруженные GPU-устройства (плоский список)
    struct GpuEntry {
        GpuDeviceInfo info;
        GpuBackendLib* backend;
        int local_index;
    };
    std::vector<GpuEntry> gpu_entries_;   // заполняется в initGpuBackend()
    int gpuEntryCount() const;
    const GpuEntry* gpuEntry(int idx) const;

    // Для GPU_ALL: параллельные симуляции на всех GPU
    struct GpuAllSlot {
        void* sim_obj = nullptr;
        GpuBackendLib* backend = nullptr;
        CoreData bion_ptr = nullptr;  // указатель на USM-данные этого GPU
    };
    std::vector<GpuAllSlot> gpu_all_slots_;
    void mergeGpuAllSlots();  // мёрджит данные со всех GPU-слотов в simData_

private:
    void simulationLoop();
    void simulateOneTick();
    void copyToGuiBuffers();

    // Транспорт
    Transport transport_ = Transport::STATIC;
    IpcBridge ipc_bridge_;

    CoreData simData_ = nullptr;
    bool simDataFromGpu_ = false;  // true → USM-память, нельзя delete[]
    uint8_t simMode_ = 0;
    uint32_t simNumSegments_ = 0;
    uint32_t simNumConnections_ = 0;
    std::vector<uint32_t> spikeCount_;  // per-сегмент счётчик спайков (по индексу)
    std::vector<float> vmMax_;          // per-сегмент пик V_m (по индексу)
    std::vector<float> dvdtMax_;        // per-сегмент max dV/dt (по индексу)
    uint32_t simNumSynapses_ = 0;
    uint64_t simTickCounter_ = 0;  // счётчик тиков для Core (RNG seed)
    float    dt_ms_ = 0.1f;      // шаг интегрирования (мс) — синк с Core (0.1); 0.025 давал 0 switches с физическим аксоном
    float    target_tick_hz_ = 0.0f;  // 0=use multiplier, >0=fixed Hz
    float    speed_multiplier_ = 1.0f;// множитель когда target_tick_hz_==0
    bool     headless_ = false;       // true → sim-поток без адаптивного сна (тесты гоняют тики напрямую)

    // GPU backend (один .so, acpp generic SSCP — cuda/ocl/omp выбирается рантаймом)
    GpuBackendLib gpu_lib_;
    std::atomic<bool> gpu_available_{false};
    std::thread gpu_init_thread_;
    std::atomic<bool> gpu_init_pending_{false};
    std::atomic<bool> gpu_init_done_{false};
    GpuBackendLib* activeGpuBackend();

    // Async backend switch (non-blocking UI)
    std::thread backend_switch_thread_;
    std::atomic<bool> backend_switch_pending_{false};
    std::atomic<Backend> pending_backend_{Backend::CPU};

    std::atomic<Backend> backend_{Backend::CPU};

    std::thread simThread;
    std::atomic<bool> running{false};
    std::atomic<bool> paused{false};
    std::atomic<bool> stepRequested{false};
    // Скорость: управляется через speed_multiplier_ / target_tick_hz_
    std::atomic<uint32_t> currentTick{0};

    mutable std::mutex dataMutex;
    std::vector<SegmentSnapshot> segmentBuffer;
    std::vector<SynapseSnapshot> synapseBuffer;

    std::string lastLoadedFile;
    // Исходное состояние ядер для биологического сброса генов (STATIC-путь)
    std::vector<uint8_t> initial_nuclei_;
};
