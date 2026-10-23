// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "orchestrator_client.h"
#include "json_utils.h"
#include <curl/curl.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>

static size_t curlWriteCb(void* ptr, size_t size, size_t nmemb, void* userdata) {
    size_t total = size * nmemb;
    static_cast<std::string*>(userdata)->append((char*)ptr, total);
    return total;
}

// ── HTTP ───────────────────────────────────────────────────────────────
std::string OrchestratorClient::httpPost(const std::string& path,
                                           const std::string& body) {
    CURL* curl = curl_easy_init();
    if (!curl) return "{}";
    std::string url = orchestrator_url_ + path, response;

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    if (!api_key_.empty()) {
        headers = curl_slist_append(headers,
            ("Authorization: Bearer " + api_key_).c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)body.size());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    // TLS: пропускаем проверку сертификата для localhost (самоподписанный)
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    if (tls_enabled_) {
        curl_easy_setopt(curl, CURLOPT_USE_SSL, CURLUSESSL_ALL);
        if (!tls_ca_file_.empty())
            curl_easy_setopt(curl, CURLOPT_CAINFO, tls_ca_file_.c_str());
    }

    curl_easy_perform(curl);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return response;
}

std::string OrchestratorClient::httpGet(const std::string& path) {
    CURL* curl = curl_easy_init();
    if (!curl) return "{}";
    std::string url = orchestrator_url_ + path, response;

    struct curl_slist* headers = nullptr;
    if (!api_key_.empty()) {
        headers = curl_slist_append(headers,
            ("Authorization: Bearer " + api_key_).c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    // TLS: пропускаем проверку сертификата для localhost (самоподписанный)
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    if (tls_enabled_) {
        curl_easy_setopt(curl, CURLOPT_USE_SSL, CURLUSESSL_ALL);
        if (!tls_ca_file_.empty())
            curl_easy_setopt(curl, CURLOPT_CAINFO, tls_ca_file_.c_str());
    }

    curl_easy_perform(curl);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return response;
}

// ── Public API ─────────────────────────────────────────────────────────
bool OrchestratorClient::testConnection(std::string& error) {
    std::string resp = httpGet("/api/v1/gpu/status");
    if (resp.empty() || resp == "{}") {
        error = "No response from orchestrator";
        return false;
    }
    if (resp.find("\"gpus\"") == std::string::npos) {
        error = "Unexpected response: " + resp.substr(0, 128);
        return false;
    }
    return true;
}

bool OrchestratorClient::getGpuStatus(std::vector<OrchGpuInfo>& gpus,
                                        std::string& error) {
    gpus.clear();
    std::string resp = httpGet("/api/v1/gpu/status");
    if (resp.empty() || resp == "{}") return true; // нет данных — не ошибка

    const char* p = resp.c_str();
    while (*p) {
        while (*p && *p != '{') p++;
        if (!*p) break;
        const char* start = p;
        int depth = 0;
        while (*p && (depth > 0 || *p != '}')) {
            if (*p == '{') depth++; else if (*p == '}') depth--;
            p++;
        }
        if (!*p) break;
        std::string obj(start, p - start + 1);

        OrchGpuInfo g;
        g.id = (uint32_t)json_utils::get_int(obj, "id");
        g.node_id = (uint32_t)json_utils::get_int(obj, "node_id");
        g.node_name = json_utils::get_string(obj, "node");
        g.device_name = json_utils::get_string(obj, "name");
        g.backend_type = json_utils::get_string(obj, "backend");
        g.vram_mb = (uint64_t)json_utils::get_int(obj, "vram_mb");
        g.compute_units = (uint32_t)json_utils::get_int(obj, "compute_units");
        g.status = json_utils::get_string(obj, "status");
        g.error_count = json_utils::get_int(obj, "error_count");
        g.current_task_id = (uint32_t)json_utils::get_int(obj, "task_id");
        gpus.push_back(g);
        p++;
    }
    return true;
}

bool OrchestratorClient::getQueueStatus(OrchQueueStatus& s, std::string& error) {
    memset(&s, 0, sizeof(s));
    std::string resp = httpPost("/api/v1/task/heartbeat", "{}");
    s.pending_tasks = json_utils::get_int(resp, "pending_tasks", 0);
    return true;
}

bool OrchestratorClient::getTaskStatus(uint32_t task_id, OrchTaskInfo& info,
                                         std::string& error) {
    std::string path = "/api/v1/task/status/" + std::to_string(task_id);
    std::string resp = httpGet(path);
    info.id = task_id;
    info.status = json_utils::get_string(resp, "status");
    info.progress_pct = json_utils::get_int(resp, "progress", -1);
    return true;
}

bool OrchestratorClient::createExperiment(const std::string& bion_url,
                                            const std::string& params_json,
                                            uint32_t owner_id,
                                            uint32_t& task_id, std::string& error) {
    std::string body = "{"
        "\"owner_id\":" + std::to_string(owner_id) + ","
        "\"bion_url\":\"" + bion_url + "\","
        "\"params\":" + params_json + ","
        "\"task_type\":0,\"redundancy\":1,\"timeout_s\":3600"
        "}";
    std::string resp = httpPost("/api/v1/task/create_experiment", body);
    task_id = (uint32_t)json_utils::get_int(resp, "task_id", 0);
    if (task_id == 0) {
        error = "Failed to create task: " + resp.substr(0, 200);
        return false;
    }
    return true;
}

void OrchestratorClient::poll() {
    if (!status_cb_) return;
    OrchQueueStatus qs; std::string err;
    std::vector<OrchGpuInfo> gpus;
    getQueueStatus(qs, err);
    getGpuStatus(gpus, err);
    qs.total_gpus = (int)gpus.size();
    qs.idle_gpus = 0;
    for (auto& g : gpus) if (g.status == "idle") qs.idle_gpus++;
    status_cb_(qs, gpus);
}
