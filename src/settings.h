// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// settings.h — менеджер бинарного конфигурационного файла Studio.
// Формат: magic(4) + version(4) + entry_count(4) + entries... + crc32(4)
// Entry: key_len(2) + key + value_len(4) + value

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <unordered_map>

#define SETTINGS_MAGIC        0x53544B38  // "STK8"
#define SETTINGS_VERSION      1
#define SETTINGS_FILENAME     "studio_config.bin"

class SettingsManager {
public:
    SettingsManager();

    // Загрузка/сохранение бинарного конфига
    bool load(const char* path = nullptr);
    bool save(const char* path = nullptr);

    // Доступ к значениям
    bool        has(const char* key) const;
    const char* get(const char* key, const char* default_val = "") const;
    int32_t     get_int(const char* key, int32_t default_val = 0) const;
    float       get_float(const char* key, float default_val = 0.0f) const;

    void set(const char* key, const char* value);
    void set_int(const char* key, int32_t value);
    void set_float(const char* key, float value);
    bool get_bool(const char* key, bool default_val = false) const {
        return get_int(key, default_val ? 1 : 0) != 0;
    }
    void set_bool(const char* key, bool value) {
        set_int(key, value ? 1 : 0);
    }

    // Путь к файлу конфига
    const std::string& path() const { return filePath_; }

    // Стандартные ключи
    static constexpr const char* KEY_CORE_PATH         = "core_path";
    static constexpr const char* KEY_PLUGINS_PATH      = "plugins_path";
    static constexpr const char* KEY_UTILITIES_PATH     = "utilities_path";
    static constexpr const char* KEY_LAST_FILE          = "last_file";
    static constexpr const char* KEY_DEFAULT_MODE       = "default_mode";
    static constexpr const char* KEY_SIM_SPEED          = "sim_speed";
    static constexpr const char* KEY_WINDOW_X           = "window_x";
    static constexpr const char* KEY_WINDOW_Y           = "window_y";
    static constexpr const char* KEY_WINDOW_W           = "window_w";
    static constexpr const char* KEY_WINDOW_H           = "window_h";
    static constexpr const char* KEY_SIM_BACKEND        = "sim_backend";
    static constexpr const char* KEY_SDK_PATH           = "sdk_path";
    static constexpr const char* KEY_SHOW_PLOT_WINDOW     = "show_plot_window";
    static constexpr const char* KEY_SHOW_PROBE_PANEL     = "show_probe_panel";
    static constexpr const char* KEY_SHOW_PROBE_GRAPH     = "show_probe_graph";
    static constexpr const char* KEY_SHOW_DETECTION_PANEL  = "show_detection_panel";
    static constexpr const char* KEY_SHOW_EXPERIMENT_PANEL = "show_experiment_panel";
    static constexpr const char* KEY_SHOW_EXPERIMENT_PLAYER = "show_experiment_player";
    static constexpr const char* KEY_SHOW_TEXT_LOG        = "show_text_log";
    static constexpr const char* KEY_SHOW_SYCL_CONSOLE    = "show_sycl_console";
    static constexpr const char* KEY_SHOW_EXTERNAL_INTERFACES = "show_external_interfaces";
    static constexpr const char* KEY_SHOW_CONVERTER       = "show_converter";
    static constexpr const char* KEY_SHOW_NETWORK_TREE   = "show_network_tree";
    static constexpr const char* KEY_SHOW_BUILD_PANEL    = "show_build_panel";
    static constexpr const char* KEY_SHOW_PROPERTY_PANEL = "show_property_panel";
    static constexpr const char* KEY_LOG_MAX_SIZE         = "log_max_size";
    static constexpr const char* KEY_LOG_MAX_FILES        = "log_max_files";
    static constexpr const char* KEY_HISTOLOGY_MODE  = "histology_mode";
    static constexpr const char* KEY_ACTIVITY_STEP_MV = "activity_step_mv";
    static constexpr const char* KEY_ACTIVITY_SOURCE   = "activity_source";
    static constexpr const char* KEY_VISUAL_MODE       = "visual_mode";
    static constexpr const char* KEY_SHOW_NETWORK      = "show_network";
    static constexpr const char* KEY_SHOW_TADPOLE_BODY = "show_tadpole_body";
    static constexpr const char* KEY_SHOW_TADPOLE_HABITAT = "show_tadpole_habitat";
    static constexpr const char* KEY_SHOW_VM_HEATMAP    = "show_vm_heatmap";
    static constexpr const char* KEY_HISTOLOGY_ACTIVITY = "histology_activity";
    static constexpr const char* KEY_VIDEO_OUTPUT_DIR   = "video_output_dir";
    static constexpr const char* KEY_EXPERIMENT_OUTPUT_DIR = "experiment_output_dir";
    static constexpr const char* KEY_LANGUAGE           = "language";
    static constexpr const char* KEY_UPDATE_EMAIL       = "update_email";
    static constexpr const char* KEY_UPDATE_API_KEY     = "update_api_key";
    static constexpr const char* KEY_UPDATE_ENC_KEY     = "update_enc_key";
    static constexpr const char* KEY_UPDATE_AUTO_CHECK  = "update_auto_check";
    static constexpr const char* KEY_UPDATE_LAST_CHECK  = "update_last_check";
    static constexpr const char* KEY_UPDATE_API_URL     = "update_api_url";
    static constexpr const char* KEY_LICENSE_API_URL    = "license_api_url";
    static constexpr const char* KEY_ORCH_URL           = "orch_url";
    static constexpr const char* KEY_ORCH_API_KEY       = "orch_api_key";
    static constexpr const char* KEY_ORCH_TLS_ENABLED   = "orch_tls_enabled";
    static constexpr const char* KEY_ORCH_TLS_CA_FILE   = "orch_tls_ca_file";
    static constexpr const char* KEY_SHOW_ORCH_PANEL    = "show_orch_panel";
    static constexpr const char* KEY_ORCH_AUTO_CONNECT = "orch_auto_connect";

    // Core connection (IPC)
    static constexpr const char* KEY_CORE_CONNECTION    = "core_connection";    // "static"|"unix"|"tcp"
    static constexpr const char* KEY_CORE_UNIX_PATH     = "core_unix_path";
    static constexpr const char* KEY_CORE_TCP_HOST      = "core_tcp_host";
    static constexpr const char* KEY_CORE_TCP_PORT      = "core_tcp_port";

    // Компоненты (платная фича UNIFIED_CONFIG)
    static constexpr const char* KEY_ORCH_HOST         = "orch_host";
    static constexpr const char* KEY_ORCH_PORT         = "orch_port";

    // Список нод (серверов). Нода = Daemon и/или Agent на одном хосте.
    // Ключи формируются как "node_N_field", например "node_0_host", "node_1_name".
    // N — индекс ноды (0..node_count-1).
    static constexpr const char* KEY_NODE_COUNT        = "node_count";
    // Поля ноды: name, host, active, has_daemon, daemon_port,
    //             daemon_max_sessions, daemon_idle_timeout,
    //             has_agent, agent_work_dir, agent_heartbeat

    // Умолчания для новых нод
    static constexpr const char* KEY_DAEMON_DEFAULT_PORT         = "daemon_def_port";
    static constexpr const char* KEY_DAEMON_DEFAULT_SESSIONS     = "daemon_def_sessions";
    static constexpr const char* KEY_DAEMON_DEFAULT_IDLE_TIMEOUT = "daemon_def_idle";
    static constexpr const char* KEY_AGENT_DEFAULT_WORK_DIR      = "agent_def_work_dir";
    static constexpr const char* KEY_AGENT_DEFAULT_HEARTBEAT     = "agent_def_heartbeat";

    // Значения по умолчанию
    static constexpr const char* DEFAULT_PLUGINS_PATH   = "";  // пусто = авто из Core
    static constexpr const char* DEFAULT_UTILITIES_PATH  = "utilities/";

private:
    uint32_t computeCRC32() const;
    std::string filePath_;
    std::unordered_map<std::string, std::string> data_;
};

// ── Конфигурация одной ноды (для внешнего кода) ─────────────────────
struct NodeConfig {
    int  index = -1;
    bool active = true;
    char name[128] = {};
    char host[128] = {};
    bool has_daemon = true;
    int  daemon_port = 9876;
    int  daemon_max_sessions = 8;
    int  daemon_idle_timeout = 300;
    bool has_agent = true;
    char agent_work_dir[256] = {};
    int  agent_heartbeat = 30;

    // Чтение одной ноды из SettingsManager
    static NodeConfig Load(const SettingsManager& s, int idx) {
        NodeConfig c;
        c.index = idx;
        auto key = [](int i, const char* f, char* b, size_t bs) {
            snprintf(b, bs, "node_%d_%s", i, f);
        };
        char k[64];
        auto gi = [&](const char* f, int d) -> int {
            key(idx, f, k, sizeof(k)); return s.get_int(k, d);
        };
        auto gs = [&](const char* f, const char* d, char* out, size_t sz) {
            key(idx, f, k, sizeof(k));
            const char* v = s.get(k, d);
            strncpy(out, v, sz - 1); out[sz - 1] = '\0';
        };
        c.active = gi("active", 1) != 0;
        gs("name", "", c.name, sizeof(c.name));
        gs("host", "127.0.0.1", c.host, sizeof(c.host));
        c.has_daemon = gi("has_daemon", 1) != 0;
        c.daemon_port = gi("daemon_port", 9876);
        c.daemon_max_sessions = gi("daemon_max_sessions", 8);
        c.daemon_idle_timeout = gi("daemon_idle_timeout", 300);
        c.has_agent = gi("has_agent", 1) != 0;
        gs("agent_work_dir", "/var/tmp/mindcopy-agent", c.agent_work_dir, sizeof(c.agent_work_dir));
        c.agent_heartbeat = gi("agent_heartbeat", 30);
        return c;
    }

    // Загрузка всех активных нод
    static std::vector<NodeConfig> LoadAll(const SettingsManager& s) {
        std::vector<NodeConfig> nodes;
        int count = s.get_int(SettingsManager::KEY_NODE_COUNT, 0);
        for (int i = 0; i < count; i++) {
            NodeConfig c = Load(s, i);
            if (c.active) nodes.push_back(c);
        }
        return nodes;
    }
};
