// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "version_compare.h"
#include <cstdint>
#include <string>
#include <vector>

namespace UpdateApi {

// Информация об одном обновлении
struct UpdateInfo {
    std::string type;           // "studio", "core", "sdk"
    std::string package_type;   // "deb", "rpm", "appimage", "so", "targz"
    std::string version;        // "0.35.0"
    uint64_t    size_bytes = 0;
    std::string changelog_ru;
    std::string changelog_en;
    std::string update_id;
    std::string checksum_sha256;
};

// ── Построение JSON-запросов ───────────────────────────────────────────

// {studio_ver, core_ver, sdk_ver, platform, appimage}
std::string BuildCheckRequest(const std::string& studio_ver,
                              const std::string& core_ver,
                              const std::string& sdk_ver,
                              const std::string& orch_ver,
                              const std::string& platform);

// {update_id}
std::string BuildDownloadRequest(const std::string& update_id);

// ── Парсинг JSON-ответов ───────────────────────────────────────────────

// Возвращает список доступных обновлений (пустой = нет обновлений)
std::vector<UpdateInfo> ParseCheckResponse(const std::string& json);

// Извлекает download_url и токен. true = успех.
bool ParseDownloadResponse(const std::string& json,
                           std::string& download_url,
                           std::string& auth_token);

// ── AES-256-GCM шифрование (OpenSSL EVP) ────────────────────────────────

// Шифрует plaintext ключом key (32 байта).
// Возвращает base64-строку: IV(12b) + ciphertext + tag(16b).
std::string EncryptPayload(const std::string& plaintext, const unsigned char* key_32b);

// Расшифровывает base64-строку. key должен быть 32 байта.
// При ошибке возвращает пустую строку.
std::string DecryptPayload(const std::string& b64_ciphertext, const unsigned char* key_32b);

// PBKDF2-SHA256: из пароля и соли получает 256-битный ключ.
void DeriveKey(const std::string& password, const unsigned char* salt_16b,
               unsigned char key_out[32]);

// Генерирует случайную 16-байтную соль (hex-строка).
std::string GenerateSaltHex();

// ── SHA256 ──────────────────────────────────────────────────────────────

// Вычисляет SHA256 файла. Возвращает hex-строку (64 символа).
// При ошибке возвращает пустую строку.
std::string ComputeFileSHA256(const std::string& filepath);

} // namespace UpdateApi
