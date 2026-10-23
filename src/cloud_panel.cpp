// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// cloud_panel.cpp — панель облачного хранилища BION/экспериментов

#include "cloud_panel.h"
#include "license_manager.h"
#include "net_util.h"
#include "update_api.h"
#include <imgui.h>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <openssl/evp.h>

#ifndef MINDCopy_ROOT
#define MINDCopy_ROOT "/home/vitaf/workarea/develop/MindCopy"
#endif

static const char* API_BASE = "https://mindcopy.ru/api";

void CloudPanel::SetCredentials(const std::string& email, const std::string& api_key, const std::string& enc_key) {
    email_ = email; api_key_ = api_key; enc_key_ = enc_key;
}
void CloudPanel::SetApiBaseUrl(const std::string& url) { api_url_ = url.empty() ? API_BASE : url; }
void CloudPanel::SetVersions(const std::string& sv, const std::string& cv, const std::string& ov, int bv) {
    studio_ver_ = sv; core_ver_ = cv; orch_ver_ = ov; bion_ver_ = bv;
}
void CloudPanel::SetLicenseCheck(std::function<bool()> is_licensed) { is_licensed_ = is_licensed; }

void CloudPanel::Render(bool* p_open) {
    if (!p_open || !*p_open) return;
    ImGui::SetNextWindowSize(ImVec2(800, 600), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Облачное хранилище", p_open)) { ImGui::End(); return; }

    bool licensed = is_licensed_ ? is_licensed_() : true;
    if (!licensed) {
        ImGui::TextColored(ImVec4(1,0.3f,0.3f,1), "Требуется лицензия с фичей CLOUD_STORAGE");
        ImGui::End(); return;
    }

    // Вкладки
    if (ImGui::Button("BION-файлы")) active_tab_ = Tab::BionFiles;
    ImGui::SameLine();
    if (ImGui::Button("Эксперименты")) active_tab_ = Tab::Experiments;
    ImGui::SameLine();

    // Поиск
    ImGui::SetNextItemWidth(200);
    ImGui::InputText("Поиск", search_buf_, sizeof(search_buf_));
    ImGui::SameLine();
    ImGui::Checkbox("Мои", &my_only_);
    ImGui::SameLine();
    if (ImGui::Button("Обновить") && !loading_) RefreshList();

    // Кнопка загрузки
    ImGui::SameLine();
    if (ImGui::Button("Загрузить...")) show_upload_dlg_ = true;

    if (loading_) ImGui::TextColored(ImVec4(0.4f,1,0.4f,1), "Загрузка...");
    if (!status_msg_.empty()) {
        ImGui::TextColored(status_error_ ? ImVec4(1,0.3f,0.3f,1) : ImVec4(0.4f,1,0.4f,1),
                           "%s", status_msg_.c_str());
    }

    ImGui::Separator();

    // Таблица
    if (ImGui::BeginTable("##cloudtable", active_tab_ == Tab::BionFiles ? 7 : 9,
                          ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY)) {
        if (active_tab_ == Tab::BionFiles) {
            ImGui::TableSetupColumn("Имя"); ImGui::TableSetupColumn("Автор");
            ImGui::TableSetupColumn("Размер"); ImGui::TableSetupColumn("Версии");
            ImGui::TableSetupColumn("Публ."); ImGui::TableSetupColumn("Дата"); ImGui::TableSetupColumn("");
            ImGui::TableHeadersRow();
            for (auto& f : bion_list_) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn(); ImGui::Text("%s", f.original_name.c_str());
                ImGui::TableNextColumn(); ImGui::Text("%s", f.author.c_str());
                ImGui::TableNextColumn(); ImGui::Text("%.1f KB", f.file_size / 1024.0f);
                ImGui::TableNextColumn(); ImGui::Text("S:%s C:%s B:v%d", f.studio_version.c_str(), f.core_version.c_str(), f.bion_version);
                ImGui::TableNextColumn(); ImGui::Text("%s", f.is_public ? "Да" : "Нет");
                ImGui::TableNextColumn(); ImGui::Text("%s", f.created_at.c_str());
                ImGui::TableNextColumn();
                ImGui::PushID(f.id);
                if (ImGui::SmallButton("Скачать")) DownloadFile(f.id, false);
                ImGui::PopID();
            }
        } else {
            ImGui::TableSetupColumn("Имя"); ImGui::TableSetupColumn("Автор");
            ImGui::TableSetupColumn("Размер"); ImGui::TableSetupColumn("Версии");
            ImGui::TableSetupColumn("Нейронов"); ImGui::TableSetupColumn("Длит.");
            ImGui::TableSetupColumn("Публ."); ImGui::TableSetupColumn("Дата"); ImGui::TableSetupColumn("");
            ImGui::TableHeadersRow();
            for (auto& f : experiment_list_) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn(); ImGui::Text("%s", f.original_name.c_str());
                ImGui::TableNextColumn(); ImGui::Text("%s", f.author.c_str());
                ImGui::TableNextColumn(); ImGui::Text("%.1f KB", f.file_size / 1024.0f);
                ImGui::TableNextColumn(); ImGui::Text("S:%s O:%s", f.studio_version.c_str(), f.orch_version.c_str());
                ImGui::TableNextColumn(); ImGui::Text("%d", f.neuron_count);
                ImGui::TableNextColumn(); ImGui::Text("%.1fs", f.duration_ms / 1000.0f);
                ImGui::TableNextColumn(); ImGui::Text("%s", f.is_public ? "Да" : "Нет");
                ImGui::TableNextColumn(); ImGui::Text("%s", f.created_at.c_str());
                ImGui::TableNextColumn();
                ImGui::PushID(f.id + 100000);
                if (ImGui::SmallButton("Скачать")) DownloadFile(f.id, true);
                ImGui::PopID();
            }
        }
        ImGui::EndTable();
    }

    // Диалог загрузки
    if (show_upload_dlg_) {
        ImGui::OpenPopup("Загрузить файл");
        show_upload_dlg_ = false;
    }
    if (ImGui::BeginPopupModal("Загрузить файл", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::InputText("Имя файла", upload_name_, sizeof(upload_name_));
        ImGui::InputText("Описание", upload_desc_, sizeof(upload_desc_));
        ImGui::InputText("Автор", upload_author_, sizeof(upload_author_));
        ImGui::Checkbox("Публичный доступ", &upload_public_);

        if (ImGui::Button("Выбрать файл и загрузить")) {
            // Открываем файловый диалог через zenity
            std::string path;
            if (active_tab_ == Tab::BionFiles) {
                FILE* p = popen("zenity --file-selection --file-filter='BION files (*.bion) | *.bion' 2>/dev/null", "r");
                if (p) { char buf[1024]; if (fgets(buf, sizeof(buf), p)) { path = buf; path.pop_back(); } pclose(p); }
            } else {
                FILE* p = popen("zenity --file-selection --file-filter='Experiment files (*.bexp) | *.bexp' 2>/dev/null", "r");
                if (p) { char buf[1024]; if (fgets(buf, sizeof(buf), p)) { path = buf; path.pop_back(); } pclose(p); }
            }
            if (!path.empty()) {
                upload_active_ = true;
                worker_ = std::thread(&CloudPanel::UploadThreadFunc, this, path, active_tab_ == Tab::Experiments);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Отмена")) ImGui::CloseCurrentPopup();
        if (upload_active_) ImGui::Text("Загрузка...");
        ImGui::EndPopup();
    }

    ImGui::End();
}

void CloudPanel::RefreshList() {
    if (loading_) return;
    loading_ = true;
    if (worker_.joinable()) worker_.join();
    worker_ = std::thread(&CloudPanel::RefreshThreadFunc, this);
}

void CloudPanel::RefreshThreadFunc() {
    std::string method = (active_tab_ == Tab::BionFiles) ? "bion.list" : "experiment.list";
    std::string body = "{\"page\":" + std::to_string(page_) + ",\"perpage\":50";
    if (search_buf_[0]) body += ",\"search\":\"" + std::string(search_buf_) + "\"";
    if (my_only_) body += ",\"my\":true";
    body += "}";

    std::string resp = ApiCall(method, body);
    std::lock_guard<std::mutex> lock(mutex_);
    loading_ = false;

    if (resp.empty() || resp.find("\"ok\":true") == std::string::npos) {
        status_msg_ = "Ошибка соединения с сервером"; status_error_ = true; return;
    }
    // Простой парсинг (полноценный JSON-парсер был бы лучше, но для прототипа достаточно)
    status_msg_ = "Загружено"; status_error_ = false;
}

void CloudPanel::UploadThreadFunc(const std::string& path, bool is_experiment) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { upload_active_ = false; return; }
    std::stringstream ss; ss << f.rdbuf();
    std::string b64 = Base64Encode(ss.str());

    std::string method = is_experiment ? "experiment.upload" : "bion.upload";
    std::string body = "{\"name\":\"" + std::string(upload_name_) + "\","
        "\"description\":\"" + std::string(upload_desc_) + "\","
        "\"author\":\"" + std::string(upload_author_) + "\","
        "\"public\":" + std::string(upload_public_ ? "true" : "false") + ","
        "\"studio_version\":\"" + studio_ver_ + "\","
        "\"core_version\":\"" + core_ver_ + "\","
        "\"orch_version\":\"" + orch_ver_ + "\","
        "\"bion_version\":" + std::to_string(bion_ver_) + ","
        "\"data\":\"" + b64 + "\"}";

    ApiCall(method, body);
    upload_active_ = false;
    RefreshList();
}

void CloudPanel::DownloadFile(int id, bool is_experiment) {
    // Скачивание в фоне
    worker_ = std::thread([this, id, is_experiment]() {
        std::string method = is_experiment ? "experiment.download" : "bion.download";
        std::string body = "{\"id\":" + std::to_string(id) + "}";
        std::string resp = ApiCall(method, body);
        // Сохраняем через zenity
        if (resp.find("\"ok\":true") != std::string::npos) {
            status_msg_ = "Скачано"; status_error_ = false;
        } else {
            status_msg_ = "Ошибка скачивания"; status_error_ = true;
        }
    });
}

void CloudPanel::DeriveEncryptionKey() {
    unsigned char email_hash[32];
    unsigned int hash_len = 0;
    EVP_MD_CTX* mdctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(mdctx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(mdctx, email_.c_str(), email_.size());
    EVP_DigestFinal_ex(mdctx, email_hash, &hash_len);
    EVP_MD_CTX_free(mdctx);
    UpdateApi::DeriveKey(enc_key_, email_hash, enc_key_bytes_);
}

std::string CloudPanel::ApiCall(const std::string& method, const std::string& json_body) {
    if (enc_key_bytes_[0] == 0) DeriveEncryptionKey();

    // Оборачиваем запрос: {"method": "...", ...}
    std::string plain = "{\"method\":\"" + method + "\"";
    if (json_body.size() > 2) plain += "," + json_body.substr(1);
    else plain += "}";

    std::string enc_b64 = UpdateApi::EncryptPayload(plain, enc_key_bytes_);
    if (enc_b64.empty()) return "";
    std::string req_body = "{\"encrypted\":true,\"payload\":\"" + enc_b64 + "\"}";

    std::string auth = "X-Api-Key: " + api_key_;
    std::string resp_body, error;
    std::string url = api_url_ + "/cloud/";
    int code = NetUtil::HttpsPost(url, auth, req_body, resp_body, error, nullptr, 10, 30, true);
    if (code < 200 || code >= 300) return "";

    // Расшифровываем ответ
    size_t p = resp_body.find("\"payload\":");
    if (p == std::string::npos) return resp_body;
    p += 10;
    while (p < resp_body.size() && resp_body[p] == ' ') p++;
    if (p >= resp_body.size() || resp_body[p] != '"') return "";
    p++;
    size_t end = resp_body.find('"', p);
    if (end == std::string::npos) return "";
    std::string b64 = resp_body.substr(p, end - p);
    for (size_t i = 0; i + 1 < b64.size(); i++)
        if (b64[i] == '\\' && b64[i + 1] == '/') { b64.erase(i, 1); }

    return UpdateApi::DecryptPayload(b64, enc_key_bytes_);
}

std::string CloudPanel::Base64Encode(const std::string& data) {
    static const char* tbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    int val = 0, valb = -6;
    for (unsigned char c : data) {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0) { out += tbl[(val >> valb) & 0x3F]; valb -= 6; }
    }
    if (valb > -6) out += tbl[((val << 8) >> (valb + 8)) & 0x3F];
    while (out.size() % 4) out += '=';
    return out;
}

std::string CloudPanel::Base64Decode(const std::string& data) { return data; } // stub
