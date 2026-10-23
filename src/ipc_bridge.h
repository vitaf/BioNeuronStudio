// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// ipc_bridge.h — high-level API mirroring simulation_core_api over IPC.
#include "ipc_client.h"
#include "data_model.h"
#include <string>
#include <vector>
#include <atomic>
#include <thread>
#include <mutex>

class IpcBridge {
public:
    IpcBridge();
    ~IpcBridge();

    // ── Connection ──────────────────────────────────────────────────────
    bool connect();
    void disconnect();
    bool isConnected() const { return client_.isConnected(); }
    IpcClient::Transport transport() const { return client_.transport(); }

    // ── Network I/O ─────────────────────────────────────────────────────
    bool loadBion(const char* filename);
    bool saveBion(const char* filename);
    void unloadBion();
    bool isNetworkLoaded() const { return network_loaded_; }
    uint32_t numSegments() const { return num_segments_; }
    uint32_t numSynapses() const { return num_synapses_; }

    // ── Simulation control ──────────────────────────────────────────────
    bool startSim(float multiplier = 1.0f, float target_hz = 0.0f);
    bool stopSim(uint64_t& out_tick);
    bool pauseSim();
    bool stepSim(uint32_t num_ticks = 1, uint64_t* out_tick = nullptr);
    bool setSpeed(float multiplier, float target_hz);
    bool setBackend(bool gpu);

    // ── State streaming ─────────────────────────────────────────────────
    bool subscribeState(uint32_t interval_ticks = 10);
    bool unsubscribeState();
    bool receiveStateFrame(std::vector<SegmentSnapshot>& out_segments,
                           std::vector<SynapseSnapshot>& out_synapses,
                           uint64_t& out_tick, int timeout_ms = 200);

    // ── Stimuli ─────────────────────────────────────────────────────────
    bool addCurrentStimulus(uint32_t seg_id, float amp_pA, float dur_ms, float delay_ms);
    bool addVoltageClamp(uint32_t seg_id, float target_mV, uint64_t start_tick, uint64_t end_tick);
    bool addRampStimulus(uint32_t seg_id, float start_pA, float end_pA, uint64_t start_tick, uint64_t end_tick);
    bool addIonInjection(uint32_t seg_id, int ion_idx, float amount, bool extracellular);
    bool addLigandInjection(uint32_t seg_id, int nt_idx, float amount, bool intracellular);
    bool clearStimuli();

    // ── Checkpoint ──────────────────────────────────────────────────────
    bool saveCheckpoint(const char* filename);
    bool loadCheckpoint(const char* filename, uint64_t restore_tick);

    // ── Plugin queries ──────────────────────────────────────────────────
    bool reloadPlugins(const char* dir_path);
    struct PluginModInfo {
        uint8_t id;
        std::string name;
        std::string category;
        std::string description;
    };
    struct PluginInfo {
        std::string name;
        int modifier_count;
        std::vector<PluginModInfo> modifiers;
    };
    bool listPlugins(std::vector<PluginInfo>& out);

    // ── Version ─────────────────────────────────────────────────────────
    struct Version {
        uint32_t major, minor, patch;
    };
    Version getVersion();

    // ── Consolidation ───────────────────────────────────────────────────
    bool setConsolidationInterval(uint32_t ticks);
    bool getConsolidationStatus(uint32_t& interval, uint32_t& pending, bool& running);
    bool getNucleusSnapshot(uint32_t neuron_idx, std::vector<uint8_t>& out_raw);
    bool resetGeneExpression();

    // ── Modifier info ───────────────────────────────────────────────────
    bool queryModifierInfo(uint8_t mod_type, std::string& out_name,
                           std::string& out_category, std::string& out_desc);

    // ── Session management ───────────────────────────────────────────────
#pragma pack(push, 1)
    struct GpuDeviceInfo {
        char     name[128];
        uint32_t vendor_id;
        uint8_t  is_cpu;
        uint64_t global_mem_bytes;
        uint32_t max_compute_units;
        int32_t  device_index;
        char     backend_type[16];   // "intel" или "cuda" — матчит Core types.h
    };
#pragma pack(pop)
    bool createSession(int gpu_device_index, uint32_t& out_session_id);
    bool destroySession(uint32_t session_id);
    bool listDevices(std::vector<GpuDeviceInfo>& out_devices);
    bool listSessions(std::vector<uint32_t>& out_session_ids);
    uint32_t sessionId() const;  // текущая сессия этого bridge

    // ── Connection settings (configurable) ──────────────────────────────
    std::string unix_path = "/tmp/biocore.sock";
    std::string tcp_host = "127.0.0.1";
    uint16_t    tcp_port = 6789;

private:
    IpcClient client_;
    bool network_loaded_ = false;
    uint32_t num_segments_ = 0;
    uint32_t num_synapses_ = 0;

    // ── Helpers ─────────────────────────────────────────────────────────
    bool sendSimple(uint32_t type);
    bool sendSimpleRequest(uint32_t type, uint32_t expected_response);
    bool parseStateFrame(const std::vector<uint8_t>& payload,
                         std::vector<SegmentSnapshot>& out_segments,
                         std::vector<SynapseSnapshot>& out_synapses,
                         uint64_t& out_tick);
};
