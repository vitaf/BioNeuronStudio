// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orchestrator_panel.h — панель управления оркестратором в Studio
#include "orchestrator_client.h"
#include <string>
#include <vector>

class SettingsManager;  // forward

class OrchestratorPanel {
public:
    OrchestratorPanel() = default;

    void Render(bool* p_open = nullptr);

    // Загрузка/сохранение настроек подключения
    void loadSettings(const class SettingsManager& s);
    void saveSettings(class SettingsManager& s) const;

    // Настройки подключения (сохраняются в SettingsManager)
    std::string orchestrator_url;
    std::string api_key;
    bool        tls_enabled = false;
    std::string tls_ca_file;
    bool        orch_auto_connect = false;  // авто-подключение при старте

    // Коллбэк: запросить обновление UI после получения данных
    void (*on_refresh)() = nullptr;

    // Доступ из тулбара (GPU All через оркестратор)
    bool isConnected() const { return connected_; }
    const std::vector<OrchGpuInfo>& getGpus() const { return gpus_; }
    const OrchQueueStatus& getQueueStatus() const { return queue_status_; }
    void autoConnect();  // авто-подключение при старте (если URL сохранён)
    // Запуск эксперимента из тулбара GPU All
    bool launchExperiment(const char* bion_path, const char* params_json,
                          uint32_t owner_id, uint32_t& task_id, std::string& error);

    // Настройки подключения (вызывается из главного диалога настроек)
    void drawConnectionSettings();

private:
    OrchestratorClient client_;
    bool connected_ = false;
    std::string last_error_;

    // Кэш данных
    std::vector<OrchGpuInfo> gpus_;
    OrchQueueStatus queue_status_;
    float poll_timer_ = 0.0f;
    bool first_render_ = true;

    // Поля ввода
    char bion_url_buf_[256] = {};
    char params_buf_[1024] = "{\"duration_ticks\":10000}";
    int  owner_id_ = 0;

    void ensureConnected();
    void drawGpuTable();
    void drawQueueStatus();
    void drawExperimentLauncher();
};
