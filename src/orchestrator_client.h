// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orchestrator_client.h — Studio HTTP client для оркестратора
#include <string>
#include <vector>
#include <cstdint>
#include <functional>

struct OrchGpuInfo {
    uint32_t    id;
    uint32_t    node_id;
    std::string node_name;
    std::string device_name;
    std::string backend_type;
    uint64_t    vram_mb;
    uint32_t    compute_units;
    std::string status;      // "idle", "busy", "error", "offline"
    int         error_count;
    uint32_t    current_task_id;
};

struct OrchTaskInfo {
    uint32_t    id;
    std::string type;
    std::string status;
    int         progress_pct;
};

struct OrchQueueStatus {
    int pending_tasks;
    int online_nodes;
    int busy_nodes;
    int total_gpus;
    int idle_gpus;
};

class OrchestratorClient {
public:
    OrchestratorClient() = default;

    // Настройка подключения
    void setUrl(const std::string& url) { orchestrator_url_ = url; }
    void setApiKey(const std::string& key) { api_key_ = key; }
    void setTls(bool enabled, const std::string& ca_file = "") {
        tls_enabled_ = enabled; tls_ca_file_ = ca_file;
    }

    // Проверка соединения
    bool testConnection(std::string& error);

    // GPU fleet status
    bool getGpuStatus(std::vector<OrchGpuInfo>& gpus, std::string& error);

    // Статус очереди
    bool getQueueStatus(OrchQueueStatus& status, std::string& error);

    // Статус задачи
    bool getTaskStatus(uint32_t task_id, OrchTaskInfo& info, std::string& error);

    // Запуск эксперимента
    bool createExperiment(const std::string& bion_url,
                          const std::string& params_json,
                          uint32_t owner_id,
                          uint32_t& task_id, std::string& error);

    // Коллбэк для асинхронного получения данных (вызывается из UI-потока)
    using StatusCallback = std::function<void(const OrchQueueStatus&, const std::vector<OrchGpuInfo>&)>;
    void setStatusCallback(StatusCallback cb) { status_cb_ = std::move(cb); }

    // Периодический опрос (вызывать из UI-таймера)
    void poll();

private:
    std::string orchestrator_url_;
    std::string api_key_;
    bool        tls_enabled_ = false;
    std::string tls_ca_file_;

    StatusCallback status_cb_;

    std::string httpPost(const std::string& path, const std::string& body);
    std::string httpGet(const std::string& path);
};
