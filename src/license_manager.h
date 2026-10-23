// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Информация о фиче лицензии
struct LicenseFeature {
    std::string code;
    std::string name;
    int         bit_position = 0;
    bool        enabled = false;
};

// Состояние лицензии
enum class LicenseState {
    NoLicense,      // лицензия не вводилась
    Activating,     // идёт активация (фоновый поток)
    Active,         // лицензия активна
    Expired,        // срок истёк
    Revoked,        // отозвана сервером
    Error           // ошибка связи/проверки
};

// Константы фич (биты в feature_mask)
namespace LicenseFeatures {
    constexpr int UNIFIED_CONFIG = 0;  // настройки оркестратора (теперь всегда доступны)
    constexpr int CLOUD_STORAGE  = 1;  // облачное хранилище BION/экспериментов (лицензия)
    // биты 2-31 зарезервированы под будущие платные фичи
}

class LicenseManager {
public:
    LicenseManager();
    ~LicenseManager();

    // ── Аппаратный ключ ─────────────────────────────────────────────
    static std::string GenerateHardwareKey();

    // ── Загрузка лицензии (из строки или файла) ─────────────────────
    bool LoadLicenseString(const std::string& license_string);
    bool LoadLicenseFile(const std::string& filepath);

    // ── Оффлайн-активация (из .mindcopy-license файла) ──────────────
    bool ActivateOffline(const std::string& filepath);

    // ── Хеширование ──────────────────────────────────────────────────
    static std::string Sha256(const std::string& data);
    static std::string Sha256Hex(const std::string& data);

    // ── Активация (отправка на сервер, фоновый поток) ──────────────
    void StartActivation();

    // ── Локальная проверка (без сервера, по кешированным данным) ────
    bool IsLicenseValid() const;
    bool IsFeatureEnabled(int bit_position) const;
    bool IsPerpetual() const;
    int  DaysLeft() const;

    // ── Периодическая реверификация ──────────────────────────────────
    bool NeedsReverification() const;
    void StartReverification();

    // ── Состояние ───────────────────────────────────────────────────
    LicenseState GetState() const;
    const std::string& GetStatusText() const;
    const std::string& GetErrorText() const;
    const std::string& GetHardwareKey() const;
    const std::string& GetLicenseString() const;
    const std::vector<LicenseFeature>& GetFeatures() const;
    uint32_t GetFeatureMask() const;
    int GetLicenseId() const;
    const std::string& GetCompanyName() const;

    // ── Конфигурация ────────────────────────────────────────────────
    void SetCredentials(const std::string& email,
                        const std::string& api_key,
                        const std::string& enc_passphrase);
    bool HasCredentials() const;
    void SetApiBaseUrl(const std::string& url);
    void SetCertPath(const std::string& cert_path);
    void SetSkipSslVerify(bool skip);

    // ── Сохранение/загрузка локального кеша ─────────────────────────
    bool SaveToCache();
    bool LoadFromCache();

    // ── Отмена ──────────────────────────────────────────────────────
    void Cancel();

private:
    // Сбор информации о железе
    static std::string ReadBoardSerial();
    static std::string ReadDiskUUID();
    static std::string ReadMACAddress();
    static std::string ReadCPUModel();
    static std::string TrimNewline(const std::string& s);

    // Сетевые операции
    void ActivationThreadFunc();
    void ReverificationThreadFunc();
    bool EncryptAndSend(const std::string& method,
                        const std::string& params_json,
                        std::string& response,
                        std::string& error);
    bool ParseActivationResponse(const std::string& json);
    bool ParseVerificationResponse(const std::string& json);

    // Оффлайн-верификация
    bool VerifyEcdsaSignature(const std::string& payload,
                              const std::string& signature_b64);
    bool DecryptOfflineFile(const std::string& encrypted_b64,
                            std::string& plain_json,
                            std::string& error);
    bool ParseOfflineLicense(const std::string& json, std::string& error);

    // Ключ шифрования (из passphrase + email, как в UpdateChecker)
    void DeriveEncryptionKey();
    unsigned char enc_key_[32] = {};

    // Учётные данные
    std::string email_;
    std::string api_key_;
    std::string enc_passphrase_;
    std::string api_base_url_ = "https://mindcopy.ru/api/license/";
    std::string cert_path_;
    bool skip_ssl_verify_ = false;

    // Аппаратный ключ
    std::string hardware_key_;

    // Лицензия
    std::string license_string_;       // исходная строка (введённая пользователем)
    std::string local_token_;          // токен для верификации

    // Распарсенные данные
    std::atomic<LicenseState> state_{LicenseState::NoLicense};
    int         license_id_ = 0;
    int         license_type_ = 0;     // 1=trial, 2=commercial
    uint32_t    feature_mask_ = 0;
    int64_t     issued_ts_ = 0;
    int64_t     expiry_ts_ = 0;
    int64_t     last_verify_ts_ = 0;
    std::string company_name_;

    // Список фич
    std::vector<LicenseFeature> features_;

    // Текст ошибки/статуса
    std::string status_text_;
    std::string error_text_;

    // Потокобезопасность
    mutable std::mutex mutex_;
    std::thread worker_;
    std::atomic<bool> cancel_{false};

    // Расшифрованный ответ для парсинга (между EncryptAndSend и Parse*)
    std::string last_response_;
};
