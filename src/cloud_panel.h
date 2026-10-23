// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// cloud_panel.h — панель облачного хранилища BION-файлов и экспериментов

#pragma once
#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <thread>
#include <mutex>

struct CloudBionInfo {
    int id = 0;
    int user_id = 0;
    std::string original_name;
    std::string description;
    std::string author;
    std::string studio_version;
    std::string core_version;
    int bion_version = 9;
    int file_size = 0;
    int download_count = 0;
    bool is_public = false;
    std::string created_at;
};

struct CloudExperimentInfo {
    int id = 0;
    int user_id = 0;
    std::string original_name;
    std::string description;
    std::string author;
    int bion_file_id = 0;
    std::string studio_version;
    std::string core_version;
    std::string orch_version;
    int bion_version = 9;
    std::string experiment_version;
    int duration_ms = 0;
    int neuron_count = 0;
    int segment_count = 0;
    int synapse_count = 0;
    int file_size = 0;
    int download_count = 0;
    bool is_public = false;
    std::string created_at;
};

class CloudPanel {
public:
    void SetCredentials(const std::string& email, const std::string& api_key, const std::string& enc_key);
    void SetApiBaseUrl(const std::string& url);
    void SetVersions(const std::string& studio_ver, const std::string& core_ver,
                     const std::string& orch_ver, int bion_ver);
    void SetLicenseCheck(std::function<bool()> is_licensed);

    void Render(bool* p_open);

private:
    // Вкладки
    enum class Tab { BionFiles, Experiments };
    Tab active_tab_ = Tab::BionFiles;

    // Учётные данные
    std::string email_, api_key_, enc_key_, api_url_;
    std::string studio_ver_, core_ver_, orch_ver_;
    int bion_ver_ = 9;
    unsigned char enc_key_bytes_[32] = {};

    // Проверка лицензии
    std::function<bool()> is_licensed_;

    // Состояние списка
    std::vector<CloudBionInfo> bion_list_;
    std::vector<CloudExperimentInfo> experiment_list_;
    int total_bion_ = 0, total_exp_ = 0;
    int page_ = 1;
    char search_buf_[128] = {};
    bool my_only_ = true;

    // Состояние загрузки
    std::atomic<bool> loading_{false};
    std::atomic<bool> upload_active_{false};
    std::string status_msg_;
    bool status_error_ = false;

    // Фоновый поток
    std::thread worker_;
    std::mutex mutex_;

    // Диалог загрузки
    bool show_upload_dlg_ = false;
    char upload_name_[256] = {};
    char upload_desc_[512] = {};
    char upload_author_[128] = {};
    bool upload_public_ = false;
    int upload_progress_ = 0;

    void RefreshList();
    void RefreshThreadFunc();
    void UploadThreadFunc(const std::string& path, bool is_experiment);
    void DownloadFile(int id, bool is_experiment);
    void DeriveEncryptionKey();

    // Сеть
    std::string ApiCall(const std::string& method, const std::string& json_body);
    static std::string Base64Encode(const std::string& data);
    static std::string Base64Decode(const std::string& data);
};
