// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "update_checker.h"
#include "net_util.h"
#include "debug_log.h"
#include <openssl/evp.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <sys/stat.h>

static const char* API_BASE_DEFAULT = "https://mindcopy.ru/api/updates";

// ── UpdateChecker ──────────────────────────────────────────────────────

UpdateChecker::UpdateChecker() {
    // download_dir по умолчанию — /tmp
    download_dir_ = "/tmp";
}

UpdateChecker::~UpdateChecker() {
    Cancel();
    if (worker_.joinable()) worker_.join();
}

void UpdateChecker::SetCredentials(const std::string& email,
                                    const std::string& api_key,
                                    const std::string& enc_passphrase) {
    email_ = email;
    api_key_ = api_key;
    enc_passphrase_ = enc_passphrase;
    if (!enc_passphrase_.empty()) DeriveEncryptionKey();
}

bool UpdateChecker::HasCredentials() const {
    return !email_.empty() && !api_key_.empty() && !enc_passphrase_.empty();
}

void UpdateChecker::SetVersions(const std::string& studio_ver,
                                 const std::string& core_ver,
                                 const std::string& sdk_ver,
                                 const std::string& orch_ver) {
    studio_ver_ = studio_ver;
    core_ver_ = core_ver;
    sdk_ver_ = sdk_ver;
    orch_ver_ = orch_ver;
}

void UpdateChecker::SetCertPath(const std::string& cert_path) {
    cert_path_ = cert_path;
}

void UpdateChecker::SetApiBaseUrl(const std::string& url) {
    api_base_url_ = url.empty() ? API_BASE_DEFAULT : url;
}

void UpdateChecker::SetDownloadDir(const std::string& dir) {
    download_dir_ = dir;
}

void UpdateChecker::DeriveEncryptionKey() {
    // salt = первые 16 байт SHA256(email)
    unsigned char email_hash[32];
    unsigned int hash_len = 0;
    EVP_MD_CTX* mdctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(mdctx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(mdctx, email_.c_str(), email_.size());
    EVP_DigestFinal_ex(mdctx, email_hash, &hash_len);
    EVP_MD_CTX_free(mdctx);
    UpdateApi::DeriveKey(enc_passphrase_, email_hash, enc_key_);
}

bool UpdateChecker::EncryptAndSend(const std::string& url,
                                    const std::string& plain_body,
                                    std::string& response,
                                    std::string& error) {
    // 1. Шифруем тело
    std::string encrypted_b64 = UpdateApi::EncryptPayload(plain_body, enc_key_);
    if (encrypted_b64.empty()) { error = "Encryption failed"; return false; }

    // 2. Оборачиваем в JSON: {"encrypted":true, "payload":"<b64>"}
    std::string body = "{\"encrypted\":true,\"payload\":\"" + encrypted_b64 + "\"}";

    // 3. Отправляем
    std::string auth = "X-Api-Key: " + api_key_;
    std::string resp_body;
    const char* cert = cert_path_.empty() ? nullptr : cert_path_.c_str();
    int code = NetUtil::HttpsPost(url, auth, body, resp_body, error, cert, 5, 10, skip_ssl_verify_);

    if (code < 200 || code >= 300) {
        if (error.empty()) error = "HTTP " + std::to_string(code);
        return false;
    }

    // 4. Расшифровываем ответ
    last_encrypted_response_ = resp_body;
    response = DecryptResponse(resp_body);
    if (response.empty()) { error = "Decryption failed"; return false; }
    return true;
}

std::string UpdateChecker::DecryptResponse(const std::string& encrypted_json) {
    // Парсим {"encrypted":true,"payload":"<b64>"} или "payload": "<b64>"
    size_t p = encrypted_json.find("\"payload\":");
    if (p == std::string::npos) return encrypted_json;
    p += 10; // за "payload":
    while (p < encrypted_json.size() && encrypted_json[p] == ' ') p++;
    if (p >= encrypted_json.size() || encrypted_json[p] != '"') return "";
    p++;
    size_t end = encrypted_json.find('"', p);
    if (end == std::string::npos) return "";
    std::string b64 = encrypted_json.substr(p, end - p);
    // PHP json_encode экранирует / как \/ — убираем
    for (size_t i = 0; i + 1 < b64.size(); i++) {
        if (b64[i] == '\\' && b64[i + 1] == '/') { b64.erase(i, 1); }
    }
    return UpdateApi::DecryptPayload(b64, enc_key_);
}

// ── Фоновые операции ───────────────────────────────────────────────────

void UpdateChecker::StartBackgroundCheck() {
    Cancel();
    cancel_.store(false);
    state_.store(State::Checking, std::memory_order_release);
    worker_ = std::thread(&UpdateChecker::CheckThreadFunc, this);
}

void UpdateChecker::CheckThreadFunc() {
    std::string error;
    std::string response;
    std::string url = api_base_url_ + "/check";

    LOG("info", "[UpdateCheck] url=%s email=%s api_key_len=%zu",
        url.c_str(), email_.c_str(), api_key_.size());

    std::string request = UpdateApi::BuildCheckRequest(
        studio_ver_, core_ver_, sdk_ver_, orch_ver_, platform_);

    if (!EncryptAndSend(url, request, response, error)) {
        LOG("error", "[UpdateCheck] FAIL: %s", error.c_str());
        std::lock_guard<std::mutex> lock(mutex_);
        error_msg_ = url + ": " + error;
        state_.store(State::Error, std::memory_order_release);
        return;
    }

    LOG("info", "[UpdateCheck] OK response=%zu bytes", response.size());

    auto updates = UpdateApi::ParseCheckResponse(response);
    std::lock_guard<std::mutex> lock(mutex_);
    if (updates.empty()) {
        state_.store(State::NoUpdate, std::memory_order_release);
    } else {
        updates_ = std::move(updates);
        state_.store(State::UpdateAvailable, std::memory_order_release);
    }
}

void UpdateChecker::StartDownload(size_t update_index) {
    if (update_index >= updates_.size()) return;
    Cancel();  // join предыдущий тред (иначе std::terminate)
    cancel_.store(false);
    downloading_index_ = update_index;
    progress_.store(0, std::memory_order_release);
    state_.store(State::Downloading, std::memory_order_release);
    worker_ = std::thread(&UpdateChecker::DownloadThreadFunc, this, update_index);
}

void UpdateChecker::DownloadThreadFunc(size_t idx) {
    std::string error;
    // 1. Получаем URL загрузки
    std::string req = UpdateApi::BuildDownloadRequest(updates_[idx].update_id);
    std::string response;
    std::string url = api_base_url_ + "/download";

    if (!EncryptAndSend(url, req, response, error)) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_msg_ = error;
        state_.store(State::Error, std::memory_order_release);
        return;
    }

    std::string download_url, token;
    if (!UpdateApi::ParseDownloadResponse(response, download_url, token)) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_msg_ = "Invalid download response";
        state_.store(State::Error, std::memory_order_release);
        return;
    }

    // 2. Качаем файл
    std::string filename = updates_[idx].update_id;
    // Определяем расширение по типу пакета
    if (updates_[idx].package_type == "deb")      filename += ".deb";
    else if (updates_[idx].package_type == "rpm") filename += ".rpm";
    else if (updates_[idx].package_type == "appimage") filename += ".AppImage";
    else if (updates_[idx].package_type == "so")  filename += ".so";
    else filename += ".tar.gz";

    std::string dest = download_dir_ + "/" + filename;

    std::string auth = "X-Api-Key: " + api_key_;
    const char* cert = cert_path_.empty() ? nullptr : cert_path_.c_str();
    int code = NetUtil::HttpsDownload(download_url + "?token=" + token,
                                       auth, dest, progress_,
                                       updates_[idx].size_bytes, error, cert,
                                       5, 600, skip_ssl_verify_); // загрузка до 10 минут

    if (code < 200 || code >= 300 || !error.empty()) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_msg_ = error.empty() ? ("HTTP " + std::to_string(code)) : error;
        state_.store(State::Error, std::memory_order_release);
        return;
    }

    // 3. Проверяем SHA256
    std::string sha = UpdateApi::ComputeFileSHA256(dest);
    if (sha != updates_[idx].checksum_sha256) {
        unlink(dest.c_str());
        std::lock_guard<std::mutex> lock(mutex_);
        error_msg_ = "SHA256 mismatch: got " + sha.substr(0,16) + "...";
        state_.store(State::Error, std::memory_order_release);
        return;
    }

    // 4. Готово
    std::lock_guard<std::mutex> lock(mutex_);
    downloaded_file_ = dest;
    state_.store(State::ReadyToInstall, std::memory_order_release);
}

// ── Валидация пакета по magic bytes ────────────────────────────────────

static bool ValidatePackageMagic(const std::string& path, const std::string& pkg_type) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    unsigned char magic[8] = {};
    size_t n = fread(magic, 1, sizeof(magic), f);
    fclose(f);
    if (n < 4) return false;

    if (pkg_type == "appimage" || pkg_type == "so") {
        // ELF: 0x7F 'E' 'L' 'F'
        return magic[0] == 0x7F && magic[1] == 'E' && magic[2] == 'L' && magic[3] == 'F';
    }
    if (pkg_type == "deb") {
        // .deb = ar archive: "!<arch>\n"
        return memcmp(magic, "!<arch>\n", 8) == 0;
    }
    if (pkg_type == "rpm") {
        // RPM: 0xED 0xAB 0xEE 0xDB
        return magic[0] == 0xED && magic[1] == 0xAB && magic[2] == 0xEE && magic[3] == 0xDB;
    }
    if (pkg_type == "targz") {
        // gzip: 0x1F 0x8B
        return magic[0] == 0x1F && magic[1] == 0x8B;
    }
    return true; // неизвестный тип — пропускаем
}

// ── Применение обновлений ──────────────────────────────────────────────

bool UpdateChecker::ApplyUpdate(size_t update_index) {
    if (update_index >= updates_.size()) return false;
    if (downloaded_file_.empty()) return false;

    // Валидация файла перед установкой
    struct stat st;
    if (stat(downloaded_file_.c_str(), &st) != 0 || st.st_size == 0) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_msg_ = "Файл обновления не найден или пуст";
        state_.store(State::Error, std::memory_order_release);
        return false;
    }

    const auto& pkg = updates_[update_index].package_type;
    const auto& expected_sha = updates_[update_index].checksum_sha256;

    // Проверка SHA256 (повторная, на случай модификации после скачивания)
    std::string actual_sha = UpdateApi::ComputeFileSHA256(downloaded_file_);
    if (!expected_sha.empty() && actual_sha != expected_sha) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_msg_ = "Нарушена целостность файла (SHA256 не совпадает)";
        state_.store(State::Error, std::memory_order_release);
        return false;
    }

    // Проверка magic bytes по типу пакета
    if (!ValidatePackageMagic(downloaded_file_, pkg)) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_msg_ = "Файл не является валидным пакетом " + pkg;
        state_.store(State::Error, std::memory_order_release);
        return false;
    }

    state_.store(State::Installing, std::memory_order_release);
    bool ok = false;

    if (pkg == "deb")      ok = InstallDeb(downloaded_file_);
    else if (pkg == "rpm") ok = InstallRpm(downloaded_file_);
    else if (pkg == "appimage") ok = InstallAppImage(downloaded_file_);
    else if (pkg == "so")  ok = InstallSoModule(downloaded_file_);
    else if (pkg == "targz") ok = InstallTarGz(downloaded_file_, "");

    if (ok) {
        state_.store(State::Done, std::memory_order_release);
    } else {
        std::lock_guard<std::mutex> lock(mutex_);
        if (error_msg_.empty()) error_msg_ = "Установка не удалась";
        state_.store(State::Error, std::memory_order_release);
    }
    return ok;
}

bool UpdateChecker::InstallDeb(const std::string& path) {
    // pkexec для графического запроса пароля
    std::string cmd = "pkexec dpkg -i " + path;
    return system(cmd.c_str()) == 0;
}

bool UpdateChecker::InstallRpm(const std::string& path) {
    std::string cmd = "pkexec rpm -i " + path;
    return system(cmd.c_str()) == 0;
}

bool UpdateChecker::InstallAppImage(const std::string& path) {
    // Текущий исполняемый файл
    char self[4096] = {};
    ssize_t len = readlink("/proc/self/exe", self, sizeof(self) - 1);
    if (len <= 0) return false;
    std::string current(self, len);
    std::string backup = current + ".old";

    // Бэкап, замена, права
    rename(current.c_str(), backup.c_str());
    if (rename(path.c_str(), current.c_str()) != 0) {
        rename(backup.c_str(), current.c_str()); // восстанавливаем
        return false;
    }
    chmod(current.c_str(), 0755);
    return true;
}

bool UpdateChecker::InstallSoModule(const std::string& path) {
    // Копируем в plugins/ директорию
    // Путь к плагинам определяется из app, здесь — минимальная реализация
    std::string filename = path;
    size_t slash = filename.rfind('/');
    if (slash != std::string::npos) filename = filename.substr(slash + 1);

    std::string dest = download_dir_ + "/plugins/";
    mkdir(dest.c_str(), 0755);
    dest += filename;

    // Бэкап старого, если есть
    std::string backup = dest + ".bak";
    rename(dest.c_str(), backup.c_str());

    if (rename(path.c_str(), dest.c_str()) != 0) {
        rename(backup.c_str(), dest.c_str());
        return false;
    }
    return true;
}

bool UpdateChecker::InstallTarGz(const std::string& path, const std::string& target_dir) {
    std::string cmd = "tar -xzf " + path + " -C " + target_dir;
    return system(cmd.c_str()) == 0;
}

// ── Установка из локального файла ──────────────────────────────────────

bool UpdateChecker::InstallLocalFile(const std::string& path) {
    const char* ext = strrchr(path.c_str(), '.');
    if (!ext) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            error_msg_ = "Unknown file format (no extension)";
            state_.store(State::Error);
        }
        return false;
    }

    bool ok = false;
    if (strcasecmp(ext, ".deb") == 0) {
        ok = InstallDeb(path);
    } else if (strcasecmp(ext, ".rpm") == 0) {
        ok = InstallRpm(path);
    } else if (strcasestr(path.c_str(), ".AppImage") != nullptr) {
        ok = InstallAppImage(path);
    } else if (strcasecmp(ext, ".so") == 0) {
        ok = InstallSoModule(path);
    } else if (strstr(path.c_str(), ".tar.gz") != nullptr ||
               strstr(path.c_str(), ".tgz") != nullptr) {
        ok = InstallTarGz(path, download_dir_);
    } else {
        std::lock_guard<std::mutex> lock(mutex_);
        error_msg_ = std::string("Unsupported file format: ") + ext;
        state_.store(State::Error);
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        state_.store(ok ? State::Done : State::Error);
        if (!ok) error_msg_ = "Installation failed";
    }
    return ok;
}

// ── Отмена ──────────────────────────────────────────────────────────────

void UpdateChecker::Cancel() {
    cancel_.store(true, std::memory_order_release);
    if (worker_.joinable()) worker_.join();
    cancel_.store(false, std::memory_order_release);
}

// ── Геттеры состояния ──────────────────────────────────────────────────

UpdateChecker::State UpdateChecker::GetState() const {
    return state_.load(std::memory_order_acquire);
}

const std::vector<UpdateApi::UpdateInfo>& UpdateChecker::GetUpdates() const {
    return updates_;
}

const std::string& UpdateChecker::GetError() const {
    return error_msg_;
}

int UpdateChecker::GetProgressPercent() const {
    return progress_.load(std::memory_order_relaxed);
}
