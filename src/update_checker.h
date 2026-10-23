// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "update_api.h"
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class UpdateChecker {
public:
    enum class State {
        Idle,
        Checking,
        UpdateAvailable,
        NoUpdate,
        Downloading,
        ReadyToInstall,   // скачан, проверен, можно ставить
        Installing,
        Done,
        Error
    };

    UpdateChecker();
    ~UpdateChecker();

    // ── Конфигурация (заполняется из settings) ──────────────────────────
    void SetCredentials(const std::string& email,
                        const std::string& api_key,
                        const std::string& enc_passphrase);
    bool HasCredentials() const;

    void SetVersions(const std::string& studio_ver,
                     const std::string& core_ver,
                     const std::string& sdk_ver,
                     const std::string& orch_ver = "");
    void SetCertPath(const std::string& cert_path);
    void SetApiBaseUrl(const std::string& url);
    void SetDownloadDir(const std::string& dir);
    void SetSkipSslVerify(bool skip) { skip_ssl_verify_ = skip; }

    // ── Действия (неблокирующие — запускают фоновый поток) ──────────────
    void StartBackgroundCheck();
    void StartDownload(size_t update_index);

    // ── Применить обновление (блокирует ненадолго для disk I/O) ─────────
    // Вызывается из GUI-потока после ReadyToInstall
    bool ApplyUpdate(size_t update_index);

    // ── Установка из локального файла (без API) ───────────────────────
    // Определяет тип пакета по расширению и вызывает соответствующий инсталлер.
    bool InstallLocalFile(const std::string& path);

    // ── Отмена ──────────────────────────────────────────────────────────
    void Cancel();

    // ── Опрос состояния (GUI-поток, каждый кадр) ────────────────────────
    State GetState() const;
    const std::vector<UpdateApi::UpdateInfo>& GetUpdates() const;
    const std::string& GetError() const;
    int  GetProgressPercent() const;

private:
    void CheckThreadFunc();
    void DownloadThreadFunc(size_t idx);
    bool InstallDeb(const std::string& path);
    bool InstallRpm(const std::string& path);
    bool InstallAppImage(const std::string& path);
    bool InstallSoModule(const std::string& path);
    bool InstallTarGz(const std::string& path, const std::string& target_dir);

    // Ключ шифрования (PBKDF2 из passphrase + email)
    void DeriveEncryptionKey();
    bool EncryptAndSend(const std::string& url, const std::string& plain_body,
                        std::string& response, std::string& error);
    std::string DecryptResponse(const std::string& encrypted_b64);

    // ── Данные ──────────────────────────────────────────────────────────
    std::string email_;
    std::string api_key_;
    std::string enc_passphrase_;
    unsigned char enc_key_[32] = {};

    std::string studio_ver_;
    std::string core_ver_;
    std::string sdk_ver_;
    std::string orch_ver_;
    std::string platform_ = "linux-x86_64";
    std::string api_base_url_ = "https://mindcopy.ru/api/updates";
    std::string cert_path_;     // PEM-файл самоподписного сертификата
    std::string download_dir_;
    bool skip_ssl_verify_ = false;  // для .local с самоподписными сертификатами

    // ── Состояние ───────────────────────────────────────────────────────
    std::atomic<State> state_{State::Idle};
    std::atomic<int>  progress_{0};
    std::vector<UpdateApi::UpdateInfo> updates_;
    std::string error_msg_;

    mutable std::mutex mutex_;
    std::thread worker_;
    std::atomic<bool> cancel_{false};

    std::string downloaded_file_; // путь к скачанному файлу
    size_t downloading_index_ = 0;

    // Временно: ответ сервера для расшифровки (DecryptResponse)
    std::string last_encrypted_response_;
};
