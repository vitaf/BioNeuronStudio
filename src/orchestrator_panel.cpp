// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "orchestrator_panel.h"
#include "settings.h"
#include <imgui.h>
#include <cstdio>
#include <algorithm>

void OrchestratorPanel::loadSettings(const SettingsManager& s) {
    orchestrator_url = s.get(SettingsManager::KEY_ORCH_URL);
    if (orchestrator_url.empty()) orchestrator_url = "https://127.0.0.1:8090";
    api_key = s.get(SettingsManager::KEY_ORCH_API_KEY);
    tls_enabled = s.get_int(SettingsManager::KEY_ORCH_TLS_ENABLED, 1) != 0;
    tls_ca_file = s.get(SettingsManager::KEY_ORCH_TLS_CA_FILE);
    orch_auto_connect = s.get_bool(SettingsManager::KEY_ORCH_AUTO_CONNECT, false);
}

void OrchestratorPanel::saveSettings(SettingsManager& s) const {
    s.set(SettingsManager::KEY_ORCH_URL, orchestrator_url.c_str());
    s.set(SettingsManager::KEY_ORCH_API_KEY, api_key.c_str());
    s.set_int(SettingsManager::KEY_ORCH_TLS_ENABLED, tls_enabled ? 1 : 0);
    s.set(SettingsManager::KEY_ORCH_TLS_CA_FILE, tls_ca_file.c_str());
    s.set_bool(SettingsManager::KEY_ORCH_AUTO_CONNECT, orch_auto_connect);
}

void OrchestratorPanel::Render(bool* p_open) {
    if (!ImGui::Begin("Оркестратор", p_open)) {
        ImGui::End();
        return;
    }

    drawConnectionSettings();
    if (!connected_) { ImGui::End(); return; }

    // Периодический опрос (раз в 5 секунд)
    poll_timer_ += ImGui::GetIO().DeltaTime;
    if (first_render_ || poll_timer_ > 5.0f) {
        client_.poll();
        poll_timer_ = 0.0f;
        first_render_ = false;
    }

    ImGui::Spacing();
    drawQueueStatus();
    ImGui::Spacing();
    drawGpuTable();
    ImGui::Spacing();
    drawExperimentLauncher();

    ImGui::End();
}

bool OrchestratorPanel::launchExperiment(const char* bion_path, const char* params_json,
                                          uint32_t owner_id, uint32_t& task_id, std::string& error) {
    if (!connected_) { error = "Not connected"; return false; }
    return client_.createExperiment(bion_path, params_json, owner_id, task_id, error);
}

void OrchestratorPanel::autoConnect() {
    if (connected_) return;
    if (orchestrator_url.empty()) return;
    client_.setUrl(orchestrator_url);
    client_.setApiKey(api_key);
    client_.setTls(tls_enabled, tls_ca_file);
    connected_ = client_.testConnection(last_error_);
    // fprintf(stderr, "[ORCH-AUTO] url=%s tls=%d result=%d error=%s\n",
    //     orchestrator_url.c_str(), tls_enabled, connected_, last_error_.c_str());
    if (connected_) {
        client_.setStatusCallback([this](const OrchQueueStatus& qs,
                                          const std::vector<OrchGpuInfo>& gpus) {
            queue_status_ = qs;
            gpus_ = gpus;
        });
        client_.poll();
    }
}

void OrchestratorPanel::ensureConnected() {
    if (connected_) return;
    client_.setUrl(orchestrator_url);
    client_.setApiKey(api_key);
    client_.setTls(tls_enabled, tls_ca_file);
    connected_ = client_.testConnection(last_error_);
    if (connected_) {
        client_.setStatusCallback([this](const OrchQueueStatus& qs,
                                          const std::vector<OrchGpuInfo>& gpus) {
            queue_status_ = qs;
            gpus_ = gpus;
        });
        client_.poll();  // немедленно получить GPU-список (как в autoConnect)
    }
}

void OrchestratorPanel::drawConnectionSettings() {
    ImGui::TextColored(ImVec4(0.4f, 0.9f, 1.0f, 1.0f), "Подключение");
    ImGui::Separator();

    char url_buf[256];
    strncpy(url_buf, orchestrator_url.c_str(), sizeof(url_buf) - 1);
    url_buf[sizeof(url_buf) - 1] = '\0';
    ImGui::InputText("URL", url_buf, sizeof(url_buf));
    orchestrator_url = url_buf;

    char key_buf[128] = {};
    strncpy(key_buf, api_key.c_str(), sizeof(key_buf) - 1);
    ImGui::InputText("API Key", key_buf, sizeof(key_buf),
                      ImGuiInputTextFlags_Password);
    api_key = key_buf;

    ImGui::Checkbox("TLS", &tls_enabled);
    if (tls_enabled) {
        ImGui::SameLine();
        char ca_buf[256];
        strncpy(ca_buf, tls_ca_file.c_str(), sizeof(ca_buf) - 1);
        ca_buf[sizeof(ca_buf) - 1] = '\0';
        ImGui::InputText("CA File", ca_buf, sizeof(ca_buf));
        tls_ca_file = ca_buf;
    }

    ImGui::Checkbox("Авто-подключение при старте", &orch_auto_connect);

    if (ImGui::Button(connected_ ? "Переподключиться" : "Подключиться",
                      ImVec2(180, 24))) {
        connected_ = false;
        last_error_.clear();
        ensureConnected();
    }

    ImGui::SameLine();
    if (connected_) {
        ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f), "Подключено");
    } else if (!last_error_.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "Ошибка: %s",
                          last_error_.c_str());
    } else {
        ImGui::TextDisabled("Нажмите для подключения к оркестратору");
    }
    ImGui::TextDisabled("(?) Сервер оркестратора должен быть запущен: orchestrator-server orchestrator.conf");
}

void OrchestratorPanel::drawQueueStatus() {
    ImGui::TextColored(ImVec4(0.4f, 0.9f, 1.0f, 1.0f), "Очередь задач");
    ImGui::Separator();

    ImGui::Text("Задач в очереди: %d", queue_status_.pending_tasks);
    ImGui::SameLine(200);
    ImGui::Text("Узлов онлайн: %d", queue_status_.online_nodes);
    ImGui::SameLine(380);
    ImGui::Text("GPU всего: %d", queue_status_.total_gpus);
    ImGui::SameLine(540);
    ImGui::Text("GPU свободно: %d", queue_status_.idle_gpus);
}

void OrchestratorPanel::drawGpuTable() {
    ImGui::TextColored(ImVec4(0.4f, 0.9f, 1.0f, 1.0f), "GPU Fleet");
    ImGui::Separator();

    if (gpus_.empty()) {
        ImGui::TextDisabled("Нет данных о GPU. Подключитесь к оркестратору с активными агентами.");
        return;
    }

    if (!ImGui::BeginTable("GPU", 7,
            ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
            ImGuiTableFlags_ScrollY, ImVec2(0, ImGui::GetTextLineHeightWithSpacing() * 12))) return;

    ImGui::TableSetupColumn("Узел");
    ImGui::TableSetupColumn("GPU");
    ImGui::TableSetupColumn("Бэкенд");
    ImGui::TableSetupColumn("VRAM (MB)");
    ImGui::TableSetupColumn("CU");
    ImGui::TableSetupColumn("Статус");
    ImGui::TableSetupColumn("Ошибок");
    ImGui::TableHeadersRow();

    for (auto& g : gpus_) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0); ImGui::Text("%s", g.node_name.c_str());
        ImGui::TableSetColumnIndex(1); ImGui::Text("%s", g.device_name.c_str());
        ImGui::TableSetColumnIndex(2); ImGui::Text("%s", g.backend_type.c_str());
        ImGui::TableSetColumnIndex(3); ImGui::Text("%lu", (unsigned long)g.vram_mb);
        ImGui::TableSetColumnIndex(4); ImGui::Text("%u", g.compute_units);

        ImGui::TableSetColumnIndex(5);
        ImVec4 color;
        if (g.status == "idle")      color = ImVec4(0.3f, 1.0f, 0.3f, 1.0f);
        else if (g.status == "busy")  color = ImVec4(1.0f, 1.0f, 0.3f, 1.0f);
        else if (g.status == "error") color = ImVec4(1.0f, 0.3f, 0.3f, 1.0f);
        else                          color = ImVec4(0.5f, 0.5f, 0.5f, 1.0f);
        ImGui::TextColored(color, "%s", g.status.c_str());

        ImGui::TableSetColumnIndex(6);
        if (g.error_count > 0)
            ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.2f, 1.0f), "%d", g.error_count);
        else
            ImGui::Text("0");
    }
    ImGui::EndTable();
}

void OrchestratorPanel::drawExperimentLauncher() {
    ImGui::TextColored(ImVec4(0.4f, 0.9f, 1.0f, 1.0f), "Запуск эксперимента");
    ImGui::Separator();

    ImGui::InputText("BION URL", bion_url_buf_, sizeof(bion_url_buf_));
    ImGui::InputText("Параметры (JSON)", params_buf_, sizeof(params_buf_));
    ImGui::InputInt("Owner ID", &owner_id_);

    if (ImGui::Button("Запустить на кластере", ImVec2(220, 28))) {
        uint32_t task_id = 0;
        std::string error;
        if (client_.createExperiment(bion_url_buf_, params_buf_,
                                      (uint32_t)owner_id_, task_id, error)) {
            snprintf(bion_url_buf_, sizeof(bion_url_buf_),
                     "OK: task #%u создана", task_id);
        } else {
            snprintf(bion_url_buf_, sizeof(bion_url_buf_),
                     "Ошибка: %s", error.c_str());
        }
    }
}
