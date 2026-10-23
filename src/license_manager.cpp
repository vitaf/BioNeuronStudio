// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "license_manager.h"
#include "net_util.h"
#include "update_api.h"
#include <openssl/evp.h>
#include <openssl/crypto.h>
#include <openssl/pem.h>
#include <openssl/bio.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/ptrace.h>

// ── Anti-debug ──────────────────────────────────────────────────────────
// Проверка, не подключён ли отладчик (ptrace). Вызывается при критических операциях.
static bool IsDebuggerPresent() {
    if (ptrace(PTRACE_TRACEME, 0, nullptr, nullptr) == -1)
        return true; // уже под отладкой
    ptrace(PTRACE_DETACH, 0, nullptr, nullptr);
    return false;
}

// Constant-time сравнение (защита от timing-атак)
static bool ConstantTimeEquals(const unsigned char* a, const unsigned char* b, size_t len) {
    return CRYPTO_memcmp(a, b, len) == 0;
}

// Публичный ключ ECDSA P-256 для проверки оффлайн-лицензий (вшит в бинарник)
static const char* OFFLINE_ECDSA_PUBLIC_KEY =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAELTT4lInHVuG1ScFu0LKybBawQWsW\n"
    "Hd4egAGgtt9lspSMR1WGaoYWGWzX0gZWK9QnnreQC1kp60CDTTshd1k6BA==\n"
    "-----END PUBLIC KEY-----";

static const char* API_BASE_DEFAULT = "https://mindcopy.ru/api/license/";
static const char* LICENSE_CACHE_DIR = "license";
static const char* LICENSE_CACHE_FILE = "license.dat";

// ── Хелпер: получить путь к кеш-файлу ──────────────────────────────────
static std::string GetCachePath() {
    std::string dir;
    const char* home = getenv("HOME");
    if (!home) home = "/tmp";
    dir = std::string(home) + "/.BioNeuronStudio/" + LICENSE_CACHE_DIR;
    mkdir(dir.c_str(), 0700);
    return dir + "/" + LICENSE_CACHE_FILE;
}

// ── Хелпер: прочитать файл в строку ────────────────────────────────────
static std::string ReadFileToString(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return "";
    std::string r;
    char buf[512];
    while (fgets(buf, sizeof(buf), f)) r += buf;
    fclose(f);
    return r;
}

// ── LicenseManager ──────────────────────────────────────────────────────

LicenseManager::LicenseManager() {
    hardware_key_ = GenerateHardwareKey();
}

LicenseManager::~LicenseManager() {
    Cancel();
    if (worker_.joinable()) worker_.join();
}

// ── Аппаратный ключ ─────────────────────────────────────────────────────

std::string LicenseManager::TrimNewline(const std::string& s) {
    std::string r = s;
    while (!r.empty() && (r.back() == '\n' || r.back() == '\r' || r.back() == ' '))
        r.pop_back();
    return r;
}

std::string LicenseManager::ReadBoardSerial() {
    const char* path = "/sys/class/dmi/id/board_serial";
    FILE* f = fopen(path, "r");
    if (!f) return "";
    char buf[256] = {};
    fgets(buf, sizeof(buf), f);
    fclose(f);
    std::string s = TrimNewline(buf);
    if (s.empty() || s == "Not Specified" || s == "To be filled by O.E.M.") return "";
    return s;
}

std::string LicenseManager::ReadDiskUUID() {
    // UUID корневой файловой системы — всегда один и тот же
    FILE* f = popen("findmnt -n -o UUID / 2>/dev/null", "r");
    if (!f) return "";
    char buf[256] = {};
    fgets(buf, sizeof(buf), f);
    pclose(f);
    std::string s = TrimNewline(buf);
    if (s.empty()) {
        // fallback: blkid для корневого раздела
        f = popen("blkid -s UUID -o value $(findmnt -n -o SOURCE / 2>/dev/null) 2>/dev/null", "r");
        if (!f) return "";
        buf[0] = 0;
        fgets(buf, sizeof(buf), f);
        pclose(f);
        s = TrimNewline(buf);
    }
    return s;
}

std::string LicenseManager::ReadMACAddress() {
    // MAC первого ethernet-интерфейса (сортируем для детерминизма)
    FILE* f = popen("cat /sys/class/net/enp*/address /sys/class/net/eth*/address 2>/dev/null | sort | head -1", "r");
    if (!f) return "";
    char buf[128] = {};
    fgets(buf, sizeof(buf), f);
    pclose(f);
    std::string s = TrimNewline(buf);
    // Убираем двоеточия и приводим к нижнему регистру
    std::string clean;
    for (char c : s) if (c != ':' && c != ' ') clean += (char)tolower(c);
    return clean;
}

std::string LicenseManager::ReadCPUModel() {
    // model name из /proc/cpuinfo
    FILE* f = fopen("/proc/cpuinfo", "r");
    if (!f) return "";
    char buf[256];
    while (fgets(buf, sizeof(buf), f)) {
        if (strncmp(buf, "model name", 10) == 0) {
            fclose(f);
            const char* colon = strchr(buf, ':');
            if (colon) return TrimNewline(colon + 1);
            return TrimNewline(buf);
        }
    }
    fclose(f);
    return "";
}

std::string LicenseManager::GenerateHardwareKey() {
    std::string raw;

    std::string board = ReadBoardSerial();
    if (!board.empty()) raw += "B:" + board + "\n";

    std::string disk = ReadDiskUUID();
    if (!disk.empty()) raw += "D:" + disk + "\n";

    std::string mac = ReadMACAddress();
    if (!mac.empty()) raw += "M:" + mac + "\n";

    std::string cpu = ReadCPUModel();
    if (!cpu.empty()) raw += "C:" + cpu + "\n";

    int sources = (!board.empty()) + (!disk.empty()) + (!mac.empty()) + (!cpu.empty());
    if (sources < 2) return "";

    // SHA256
    unsigned char hash[32] = {};
    EVP_MD_CTX* mdctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(mdctx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(mdctx, raw.c_str(), raw.size());
    EVP_DigestFinal_ex(mdctx, hash, nullptr);
    EVP_MD_CTX_free(mdctx);

    char buf[20];
    snprintf(buf, sizeof(buf), "%02x%02x-%02x%02x-%02x%02x-%02x%02x",
             hash[0], hash[1], hash[2], hash[3],
             hash[4], hash[5], hash[6], hash[7]);
    return std::string(buf);
}

// ── Загрузка лицензии ────────────────────────────────────────────────────

bool LicenseManager::LoadLicenseString(const std::string& license_string) {
    if (license_string.size() < 50) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    license_string_ = license_string;
    return true;
}

bool LicenseManager::LoadLicenseFile(const std::string& filepath) {
    std::string content = ReadFileToString(filepath.c_str());
    if (content.empty()) return false;
    // Убираем пробельные символы
    while (!content.empty() && (content.back() == '\n' || content.back() == '\r' || content.back() == ' '))
        content.pop_back();
    return LoadLicenseString(content);
}

// ── Активация ────────────────────────────────────────────────────────────

void LicenseManager::DeriveEncryptionKey() {
    unsigned char email_hash[32];
    unsigned int hash_len = 0;
    EVP_MD_CTX* mdctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(mdctx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(mdctx, email_.c_str(), email_.size());
    EVP_DigestFinal_ex(mdctx, email_hash, &hash_len);
    EVP_MD_CTX_free(mdctx);
    UpdateApi::DeriveKey(enc_passphrase_, email_hash, enc_key_);
}

void LicenseManager::SetCredentials(const std::string& email,
                                    const std::string& api_key,
                                    const std::string& enc_passphrase) {
    email_ = email;
    api_key_ = api_key;
    enc_passphrase_ = enc_passphrase;
    if (!enc_passphrase_.empty()) DeriveEncryptionKey();
}

bool LicenseManager::HasCredentials() const {
    return !email_.empty() && !api_key_.empty() && !enc_passphrase_.empty();
}

void LicenseManager::SetApiBaseUrl(const std::string& url) {
    api_base_url_ = url.empty() ? API_BASE_DEFAULT : url;
}

void LicenseManager::SetCertPath(const std::string& cert_path) {
    cert_path_ = cert_path;
}

void LicenseManager::SetSkipSslVerify(bool skip) {
    skip_ssl_verify_ = skip;
}

void LicenseManager::StartActivation() {
    if (license_string_.empty()) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_text_ = "No license string loaded";
        state_ = LicenseState::Error;
        return;
    }
    Cancel();
    cancel_.store(false);
    state_.store(LicenseState::Activating, std::memory_order_release);
    status_text_ = "Активация...";
    worker_ = std::thread(&LicenseManager::ActivationThreadFunc, this);
}

void LicenseManager::ActivationThreadFunc() {
    std::string error;

    // Построить JSON запроса
    std::string req = "{"
        "\"method\":\"license.activate\","
        "\"params\":{"
            "\"license_string\":\"" + license_string_ + "\","
            "\"hardware_key\":\"" + hardware_key_ + "\","
            "\"machine_name\":\"\","
            "\"studio_version\":\"\""
        "},"
        "\"request_id\":\"lic_act_" + std::to_string(time(nullptr)) + "\""
    "}";

    std::string response;
    if (!EncryptAndSend("license.activate", req, response, error)) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_text_ = error;
        state_.store(LicenseState::Error, std::memory_order_release);
        return;
    }

    if (!ParseActivationResponse(response)) {
        std::lock_guard<std::mutex> lock(mutex_);
        // error_text_ уже установлен в Parse
        state_.store(LicenseState::Error, std::memory_order_release);
        return;
    }

    // Успех — данные уже распарсены в ParseActivationResponse
    SaveToCache();
    std::lock_guard<std::mutex> lock(mutex_);
    state_.store(LicenseState::Active, std::memory_order_release);
    status_text_ = "Активна";
}

bool LicenseManager::EncryptAndSend(const std::string& method,
                                    const std::string& params_json,
                                    std::string& response,
                                    std::string& error) {
    // Шифруем тело так же как UpdateChecker
    std::string encrypted_b64 = UpdateApi::EncryptPayload(params_json, enc_key_);
    if (encrypted_b64.empty()) { error = "Encryption failed"; return false; }

    // Внешний конверт для API v1: {data, hmac, api_key}
    // Но для license.* мы используем тот же API-ключ что и для updates
    std::string body = "{\"encrypted\":true,\"payload\":\"" + encrypted_b64 + "\"}";

    std::string auth = "X-Api-Key: " + api_key_;
    std::string resp_body;
    const char* cert = cert_path_.empty() ? nullptr : cert_path_.c_str();
    int code = NetUtil::HttpsPost(api_base_url_, auth, body, resp_body, error,
                                   cert, 5, 10, skip_ssl_verify_);

    if (code < 200 || code >= 300) {
        if (error.empty()) error = "HTTP " + std::to_string(code);
        return false;
    }

    // Расшифровываем ответ (используем логику из UpdateChecker::DecryptResponse)
    size_t p = resp_body.find("\"payload\":");
    if (p == std::string::npos) {
        response = resp_body; // незашифрованный ответ
        return true;
    }
    p += 10;
    while (p < resp_body.size() && resp_body[p] == ' ') p++;
    if (p >= resp_body.size() || resp_body[p] != '"') {
        response = resp_body; return true;
    }
    p++;
    size_t end = resp_body.find('"', p);
    if (end == std::string::npos) { response = resp_body; return true; }
    std::string b64 = resp_body.substr(p, end - p);
    for (size_t i = 0; i + 1 < b64.size(); i++) {
        if (b64[i] == '\\' && b64[i + 1] == '/') { b64.erase(i, 1); }
    }

    response = UpdateApi::DecryptPayload(b64, enc_key_);
    if (response.empty()) { error = "Decryption failed"; return false; }
    return true;
}

bool LicenseManager::ParseActivationResponse(const std::string& json) {
    // Простой парсер JSON без библиотек
    // Ищем "success":true или "error":"
    if (json.find("\"success\":true") == std::string::npos &&
        json.find("\"success\": true") == std::string::npos) {
        // Извлекаем ошибку
        size_t ep = json.find("\"error\":\"");
        if (ep != std::string::npos) {
            ep += 9;
            size_t ee = json.find('"', ep);
            error_text_ = json.substr(ep, ee - ep);
        } else {
            error_text_ = "Activation failed";
        }
        return false;
    }

    // Извлекаем ключевые поля
    auto extractStr = [&](const std::string& key) -> std::string {
        std::string k = "\"" + key + "\":\"";
        size_t p = json.find(k);
        if (p == std::string::npos) return "";
        p += k.size();
        size_t e = json.find('"', p);
        if (e == std::string::npos) return "";
        return json.substr(p, e - p);
    };

    auto extractInt = [&](const std::string& key) -> int64_t {
        std::string k = "\"" + key + "\":";
        size_t p = json.find(k);
        if (p == std::string::npos) return 0;
        p += k.size();
        while (p < json.size() && json[p] == ' ') p++;
        return strtoll(json.c_str() + p, nullptr, 10);
    };

    license_id_ = (int)extractInt("license_id");
    feature_mask_ = (uint32_t)extractInt("feature_mask");
    issued_ts_ = extractInt("issued_ts");
    expiry_ts_ = extractInt("expiry_ts");
    company_name_ = extractStr("company_name");
    local_token_ = extractStr("local_token");
    last_verify_ts_ = time(nullptr);

    // Парсим features
    features_.clear();
    size_t fp = json.find("\"features\":[");
    if (fp != std::string::npos) {
        fp += 12;
        size_t fe = json.find(']', fp);
        std::string flist = json.substr(fp, fe - fp);
        // Каждый объект фичи: {code, name, bit_position, enabled}
        size_t pos = 0;
        while ((pos = flist.find("\"code\":\"", pos)) != std::string::npos) {
            pos += 8;
            size_t ce = flist.find('"', pos);
            std::string code = flist.substr(pos, ce - pos);

            size_t np = flist.find("\"name_ru\":\"", ce);
            std::string name;
            if (np != std::string::npos && np < flist.find('}', ce)) {
                np += 11;
                size_t ne = flist.find('"', np);
                name = flist.substr(np, ne - np);
            }
            if (name.empty()) name = code;

            size_t bp = flist.find("\"bit_position\":", ce);
            int bit = 0;
            if (bp != std::string::npos && bp < flist.find('}', ce)) {
                bp += 15;
                bit = (int)strtol(flist.c_str() + bp, nullptr, 10);
            }

            size_t ep = flist.find("\"enabled\":", ce);
            bool en = false;
            if (ep != std::string::npos && ep < flist.find('}', ce)) {
                ep += 10;
                en = flist.substr(ep, 4).find("true") != std::string::npos;
            }

            features_.push_back({code, name, bit, en});
            pos = ce + 1;
        }
    }

    return true;
}

// ── Локальная проверка ───────────────────────────────────────────────────

bool LicenseManager::IsLicenseValid() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != LicenseState::Active) return false;
    if (expiry_ts_ > 0 && time(nullptr) > expiry_ts_) {
        return false;
    }
    return true;
}

bool LicenseManager::IsFeatureEnabled(int bit_position) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != LicenseState::Active) return false;
    if (expiry_ts_ > 0 && time(nullptr) > expiry_ts_) return false;
    return (feature_mask_ & (1u << bit_position)) != 0;
}

bool LicenseManager::IsPerpetual() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return expiry_ts_ == 0;
}

int LicenseManager::DaysLeft() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (expiry_ts_ == 0) return -1; // perpetual
    int64_t left = expiry_ts_ - time(nullptr);
    return (int)(left / 86400);
}

// ── Реверификация ────────────────────────────────────────────────────────

bool LicenseManager::NeedsReverification() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != LicenseState::Active) return false;
    // Оффлайн-лицензии не требуют реверификации
    if (local_token_.empty()) return false;
    return (time(nullptr) - last_verify_ts_) > 7 * 86400;
}

void LicenseManager::StartReverification() {
    Cancel();
    cancel_.store(false);
    worker_ = std::thread(&LicenseManager::ReverificationThreadFunc, this);
}

void LicenseManager::ReverificationThreadFunc() {
    std::string error;

    std::string req = "{"
        "\"method\":\"license.verify\","
        "\"params\":{"
            "\"local_token\":\"" + local_token_ + "\","
            "\"hardware_key\":\"" + hardware_key_ + "\""
        "},"
        "\"request_id\":\"lic_ver_" + std::to_string(time(nullptr)) + "\""
    "}";

    std::string response;
    if (!EncryptAndSend("license.verify", req, response, error)) {
        // Сетевая ошибка — не инвалидируем лицензию, пробуем позже
        std::lock_guard<std::mutex> lock(mutex_);
        error_text_ = error;
        return;
    }

    if (!ParseVerificationResponse(response)) {
        std::lock_guard<std::mutex> lock(mutex_);
        state_.store(LicenseState::Revoked, std::memory_order_release);
        status_text_ = "Отозвана";
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    last_verify_ts_ = time(nullptr);
    status_text_ = "Активна";
}

bool LicenseManager::ParseVerificationResponse(const std::string& json) {
    if (json.find("\"valid\":true") == std::string::npos &&
        json.find("\"valid\": true") == std::string::npos) {
        error_text_ = "License verification failed";
        return false;
    }

    // Обновляем local_token
    auto extractStr = [&](const std::string& key) -> std::string {
        std::string k = "\"" + key + "\":\"";
        size_t p = json.find(k);
        if (p == std::string::npos) return "";
        p += k.size();
        size_t e = json.find('"', p);
        if (e == std::string::npos) return "";
        return json.substr(p, e - p);
    };

    std::string new_token = extractStr("new_local_token");
    if (!new_token.empty()) local_token_ = new_token;

    return true;
}

// ── Кеширование ──────────────────────────────────────────────────────────

bool LicenseManager::SaveToCache() {
    std::string path = GetCachePath();
    FILE* f = fopen(path.c_str(), "w");
    if (!f) return false;

    std::lock_guard<std::mutex> lock(mutex_);
    // Простой формат: ключ=значение, по строке на поле
    fprintf(f, "version=1\n");
    fprintf(f, "license_id=%d\n", license_id_);
    fprintf(f, "license_type=%d\n", license_type_);
    fprintf(f, "feature_mask=%u\n", feature_mask_);
    fprintf(f, "issued_ts=%ld\n", (long)issued_ts_);
    fprintf(f, "expiry_ts=%ld\n", (long)expiry_ts_);
    fprintf(f, "local_token=%s\n", local_token_.c_str());
    fprintf(f, "company_name=%s\n", company_name_.c_str());
    fprintf(f, "last_verify_ts=%ld\n", (long)last_verify_ts_);
    fprintf(f, "license_string=%s\n", license_string_.c_str());
    fclose(f);
    chmod(path.c_str(), 0600);
    return true;
}

bool LicenseManager::LoadFromCache() {
    std::string path = GetCachePath();
    std::string content = ReadFileToString(path.c_str());
    if (content.empty()) return false;

    std::lock_guard<std::mutex> lock(mutex_);

    // Парсим key=value
    auto getVal = [&](const std::string& key) -> std::string {
        size_t p = content.find(key + "=");
        if (p == std::string::npos) return "";
        p += key.size() + 1;
        size_t e = content.find('\n', p);
        if (e == std::string::npos) return content.substr(p);
        return content.substr(p, e - p);
    };

    license_id_ = atoi(getVal("license_id").c_str());
    license_type_ = atoi(getVal("license_type").c_str());
    feature_mask_ = (uint32_t)strtoul(getVal("feature_mask").c_str(), nullptr, 10);
    issued_ts_ = strtoll(getVal("issued_ts").c_str(), nullptr, 10);
    expiry_ts_ = strtoll(getVal("expiry_ts").c_str(), nullptr, 10);
    local_token_ = getVal("local_token");
    company_name_ = getVal("company_name");
    last_verify_ts_ = strtoll(getVal("last_verify_ts").c_str(), nullptr, 10);
    license_string_ = getVal("license_string");

    if (license_id_ == 0) return false;

    // Проверяем срок
    if (expiry_ts_ > 0 && (int64_t)time(nullptr) > expiry_ts_) {
        state_ = LicenseState::Expired;
        status_text_ = "Истекла";
        return false;
    }

    state_ = LicenseState::Active;
    status_text_ = "Активна";
    return true;
}

// ── Геттеры состояния ────────────────────────────────────────────────────

LicenseState LicenseManager::GetState() const {
    return state_.load(std::memory_order_acquire);
}

const std::string& LicenseManager::GetStatusText() const {
    return status_text_;
}

const std::string& LicenseManager::GetErrorText() const {
    return error_text_;
}

const std::string& LicenseManager::GetHardwareKey() const {
    return hardware_key_;
}

const std::string& LicenseManager::GetLicenseString() const {
    return license_string_;
}

const std::vector<LicenseFeature>& LicenseManager::GetFeatures() const {
    return features_;
}

uint32_t LicenseManager::GetFeatureMask() const {
    return feature_mask_;
}

int LicenseManager::GetLicenseId() const {
    return license_id_;
}

const std::string& LicenseManager::GetCompanyName() const {
    return company_name_;
}

// ── SHA256 ──────────────────────────────────────────────────────────────────

static std::string Sha256Raw(const unsigned char* data, size_t len) {
    unsigned char hash[32] = {};
    EVP_MD_CTX* mdctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(mdctx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(mdctx, data, len);
    EVP_DigestFinal_ex(mdctx, hash, nullptr);
    EVP_MD_CTX_free(mdctx);
    return std::string(reinterpret_cast<const char*>(hash), 32);
}

std::string LicenseManager::Sha256(const std::string& data) {
    return Sha256Raw(reinterpret_cast<const unsigned char*>(data.c_str()), data.size());
}

std::string LicenseManager::Sha256Hex(const std::string& data) {
    std::string raw = Sha256(data);
    char buf[65];
    for (size_t i = 0; i < 32; i++) {
        snprintf(buf + i * 2, 3, "%02x", (unsigned char)raw[i]);
    }
    return std::string(buf, 64);
}

// ── Base64 decode ───────────────────────────────────────────────────────────

static std::string Base64Decode(const std::string& in) {
    // OpenSSL BIO base64
    BIO* bio = BIO_new_mem_buf(in.data(), (int)in.size());
    BIO* b64 = BIO_new(BIO_f_base64());
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
    bio = BIO_push(b64, bio);

    std::string out(in.size(), '\0');
    int len = BIO_read(bio, &out[0], (int)in.size());
    BIO_free_all(bio);

    if (len <= 0) return "";
    out.resize((size_t)len);
    return out;
}

// ── ECDSA-верификация ──────────────────────────────────────────────────────

bool LicenseManager::VerifyEcdsaSignature(const std::string& payload,
                                           const std::string& signature_b64) {
    // Декодировать base64 подпись (64 байта raw r||s для P-256)
    std::string sig_raw = Base64Decode(signature_b64);
    if (sig_raw.size() != 64) return false;

    // Загрузить публичный ключ из PEM
    BIO* bio = BIO_new_mem_buf(OFFLINE_ECDSA_PUBLIC_KEY, -1);
    if (!bio) return false;
    EVP_PKEY* pubkey = PEM_read_bio_PUBKEY(bio, nullptr, nullptr, nullptr);
    BIO_free(bio);
    if (!pubkey) return false;

    // ECDSA raw (r||s) → DER для OpenSSL
    // r = sig_raw[0..31], s = sig_raw[32..63]
    auto buildDer = [](const unsigned char* r, const unsigned char* s, int len) -> std::string {
        // Убрать leading zeros
        int r_start = 0, s_start = 0;
        while (r_start < len && r[r_start] == 0) r_start++;
        while (s_start < len && s[s_start] == 0) s_start++;
        int r_len = len - r_start;
        int s_len = len - s_start;

        // Если старший бит установлен — добавить 0x00 (чтобы не интерпретировалось как отрицательное)
        bool r_pad = (r_len > 0 && (r[r_start] & 0x80));
        bool s_pad = (s_len > 0 && (s[s_start] & 0x80));

        int total = 2 + (r_len + (r_pad ? 1 : 0)) + 2 + (s_len + (s_pad ? 1 : 0));
        std::string der;
        der += (char)0x30;
        der += (char)(total);
        der += (char)0x02;
        der += (char)(r_len + (r_pad ? 1 : 0));
        if (r_pad) der += '\x00';
        der.append(reinterpret_cast<const char*>(r + r_start), r_len);
        der += (char)0x02;
        der += (char)(s_len + (s_pad ? 1 : 0));
        if (s_pad) der += '\x00';
        der.append(reinterpret_cast<const char*>(s + s_start), s_len);
        return der;
    };

    std::string der_sig = buildDer(
        reinterpret_cast<const unsigned char*>(sig_raw.data()),
        reinterpret_cast<const unsigned char*>(sig_raw.data() + 32), 32);

    // Верифицировать
    EVP_MD_CTX* mdctx = EVP_MD_CTX_new();
    bool ok = false;
    if (EVP_DigestVerifyInit(mdctx, nullptr, EVP_sha256(), nullptr, pubkey) == 1) {
        if (EVP_DigestVerify(mdctx,
                             reinterpret_cast<const unsigned char*>(der_sig.data()),
                             der_sig.size(),
                             reinterpret_cast<const unsigned char*>(payload.data()),
                             payload.size()) == 1) {
            ok = true;
        }
    }

    EVP_MD_CTX_free(mdctx);
    EVP_PKEY_free(pubkey);
    return ok;
}

// ── Оффлайн-расшифровка ────────────────────────────────────────────────────

bool LicenseManager::DecryptOfflineFile(const std::string& encrypted_b64,
                                         std::string& plain_json,
                                         std::string& error) {
    if (!HasCredentials()) {
        error = "Не заданы учётные данные (email, encryption key)";
        return false;
    }

    // Используем тот же дешифратор что и UpdateApi — derived key из email+enc_key
    plain_json = UpdateApi::DecryptPayload(encrypted_b64, enc_key_);
    if (plain_json.empty()) {
        error = "Не удалось расшифровать файл. Проверьте email и encryption key.";
        return false;
    }
    return true;
}

// ── Парсинг оффлайн-лицензии ────────────────────────────────────────────────

bool LicenseManager::ParseOfflineLicense(const std::string& json, std::string& error) {
    // Простой парсер JSON без библиотек
    auto extractStr = [&](const std::string& key) -> std::string {
        std::string k = "\"" + key + "\":\"";
        size_t p = json.find(k);
        if (p == std::string::npos) return "";
        p += k.size();
        size_t e = json.find('"', p);
        if (e == std::string::npos) return "";
        return json.substr(p, e - p);
    };

    auto extractInt = [&](const std::string& key) -> int64_t {
        std::string k = "\"" + key + "\":";
        size_t p = json.find(k);
        if (p == std::string::npos) return 0;
        p += k.size();
        while (p < json.size() && (json[p] == ' ' || json[p] == '\n')) p++;
        return strtoll(json.c_str() + p, nullptr, 10);
    };

    // Извлечь и проверить HWK
    std::string hwk_sha256_hex = extractStr("hwk_sha256");
    if (hwk_sha256_hex.empty()) { error = "hwk_sha256 not found in license file"; return false; }

    std::string expected_hwk_hash = Sha256Hex(hardware_key_);
    // Сравнение без учёта регистра (hex)
    std::string hwk_lower = hwk_sha256_hex;
    for (auto& c : hwk_lower) c = (char)tolower(c);
    if (expected_hwk_hash != hwk_lower) {
        error = "Аппаратный ключ не совпадает. Лицензия привязана к другой машине.";
        return false;
    }

    // Проверить подпись
    std::string signature = extractStr("signature");
    if (signature.empty()) { error = "signature not found in license file"; return false; }

    int64_t license_id = extractInt("license_id");
    uint32_t feature_mask = (uint32_t)extractInt("feature_mask");
    int64_t expiry_ts = extractInt("expiry_ts");

    // Построить payload для проверки подписи
    char payload_buf[256];
    snprintf(payload_buf, sizeof(payload_buf), "%lld|%s|%u|%lld",
             (long long)license_id, hwk_lower.c_str(), feature_mask, (long long)expiry_ts);
    std::string payload = payload_buf;

    if (!VerifyEcdsaSignature(payload, signature)) {
        error = "Подпись лицензии недействительна. Файл повреждён или подделан.";
        return false;
    }

    // Проверить срок
    if (expiry_ts > 0 && (int64_t)time(nullptr) > expiry_ts) {
        error = "Срок лицензии истёк.";
        return false;
    }

    // Заполнить поля
    license_id_ = (int)license_id;
    feature_mask_ = feature_mask;
    issued_ts_ = extractInt("issued_ts");
    expiry_ts_ = expiry_ts;
    company_name_ = extractStr("company_name");
    last_verify_ts_ = time(nullptr);

    // Парсим features
    features_.clear();
    size_t fp = json.find("\"features\":[");
    if (fp != std::string::npos) {
        fp += 12;
        size_t fe = json.find(']', fp);
        std::string flist = json.substr(fp, fe - fp);
        size_t pos = 0;
        while ((pos = flist.find("\"code\":\"", pos)) != std::string::npos) {
            pos += 8;
            size_t ce = flist.find('"', pos);
            std::string code = flist.substr(pos, ce - pos);

            size_t np = flist.find("\"name_ru\":\"", ce);
            std::string name;
            if (np != std::string::npos && np < flist.find('}', ce)) {
                np += 11;
                size_t ne = flist.find('"', np);
                name = flist.substr(np, ne - np);
            }
            if (name.empty()) name = code;

            size_t bp = flist.find("\"bit_position\":", ce);
            int bit = 0;
            if (bp != std::string::npos && bp < flist.find('}', ce)) {
                bp += 15;
                bit = (int)strtol(flist.c_str() + bp, nullptr, 10);
            }

            size_t ep = flist.find("\"enabled\":", ce);
            bool en = false;
            if (ep != std::string::npos && ep < flist.find('}', ce)) {
                ep += 10;
                en = flist.substr(ep, 4).find("true") != std::string::npos;
            }

            features_.push_back({code, name, bit, en});
            pos = ce + 1;
        }
    }

    return true;
}

// ── ActivateOffline ─────────────────────────────────────────────────────────

bool LicenseManager::ActivateOffline(const std::string& filepath) {
    std::string encrypted_b64 = ReadFileToString(filepath.c_str());
    if (encrypted_b64.empty()) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_text_ = "Не удалось прочитать файл: " + filepath;
        state_.store(LicenseState::Error, std::memory_order_release);
        return false;
    }

    // Убрать пробельные символы
    while (!encrypted_b64.empty() &&
           (encrypted_b64.back() == '\n' || encrypted_b64.back() == '\r' || encrypted_b64.back() == ' '))
        encrypted_b64.pop_back();

    std::string plain_json, error;
    if (!DecryptOfflineFile(encrypted_b64, plain_json, error)) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_text_ = error;
        state_.store(LicenseState::Error, std::memory_order_release);
        return false;
    }

    if (!ParseOfflineLicense(plain_json, error)) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_text_ = error;
        state_.store(LicenseState::Error, std::memory_order_release);
        return false;
    }

    // Успех
    SaveToCache();
    std::lock_guard<std::mutex> lock(mutex_);
    state_.store(LicenseState::Active, std::memory_order_release);
    status_text_ = "Активна (оффлайн)";
    return true;
}

// ── Отмена ────────────────────────────────────────────────────────────────

void LicenseManager::Cancel() {
    cancel_.store(true, std::memory_order_release);
    if (worker_.joinable()) worker_.join();
    cancel_.store(false, std::memory_order_release);
}
