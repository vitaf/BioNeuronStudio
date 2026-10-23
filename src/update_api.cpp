// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "debug_log.h"
#include "update_api.h"
#include "json_utils.h"
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cctype>

namespace UpdateApi {

// ── JSON-хелперы (минимальные, без библиотек) ──────────────────────────
// Проект избегает внешних JSON-зависимостей. Формат прост и фиксирован.

static std::string json_escape(const std::string& s) {
    std::string r;
    r.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
        case '"':  r += "\\\""; break;
        case '\\': r += "\\\\"; break;
        case '\n': r += "\\n";  break;
        case '\r': r += "\\r";  break;
        case '\t': r += "\\t";  break;
        default:   r += c;
        }
    }
    return r;
}

static uint64_t json_get_uint64(const std::string& json, const char* key) {
    std::string search = "\"";
    search += key;
    search += "\":";
    size_t pos = json.find(search);
    if (pos == std::string::npos) return 0;
    pos += search.size();
    // Пропускаем пробел если есть
    while (pos < json.size() && json[pos] == ' ') pos++;
    uint64_t val = 0;
    while (pos < json.size() && json[pos] >= '0' && json[pos] <= '9') {
        val = val * 10 + (json[pos] - '0');
        pos++;
    }
    return val;
}

// Валидация строкового поля: не пустое, не длиннее max_len
static bool json_validate_string(const std::string& json, const char* key,
                                  std::string& out, const char** err_msg,
                                  size_t max_len = 512) {
    out = json_utils::get_string(json, key);
    if (out.empty()) {
        *err_msg = "missing or empty";
        return false;
    }
    if (out.size() > max_len) {
        *err_msg = "too long";
        return false;
    }
    return true;
}

// Валидация hex-строки (SHA-256 = 64 символа)
static bool json_validate_hex64(const std::string& json, const char* key,
                                 std::string& out, const char** err_msg) {
    out = json_utils::get_string(json, key);
    if (out.empty()) {
        *err_msg = "missing or empty";
        return false;
    }
    if (out.size() != 64) {
        *err_msg = "must be 64 hex chars (SHA-256)";
        return false;
    }
    for (char c : out) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
            *err_msg = "invalid hex character";
            return false;
        }
    }
    return true;
}

// ── Публичные функции ──────────────────────────────────────────────────

std::string BuildCheckRequest(const std::string& studio_ver,
                              const std::string& core_ver,
                              const std::string& sdk_ver,
                              const std::string& orch_ver,
                              const std::string& platform) {
    return "{"
        "\"studio_version\": \"" + json_escape(studio_ver) + "\", "
        "\"core_version\": \"" + json_escape(core_ver) + "\", "
        "\"sdk_version\": \"" + json_escape(sdk_ver) + "\", "
        "\"orch_version\": \"" + json_escape(orch_ver) + "\", "
        "\"platform\": \"" + json_escape(platform) + "\", "
        "\"appimage\": true"
    "}";
}

std::string BuildDownloadRequest(const std::string& update_id) {
    return "{\"update_id\": \"" + json_escape(update_id) + "\"}";
}

std::vector<UpdateInfo> ParseCheckResponse(const std::string& json) {
    std::vector<UpdateInfo> result;
    // Ищем массив "updates":[{...}] или "updates": [{...}]
    size_t arr_start = json.find("\"updates\":");
    if (arr_start == std::string::npos) return result;
    arr_start = json.find('[', arr_start);
    if (arr_start == std::string::npos) return result;

    size_t pos = arr_start + 1;
    size_t arr_end = json.find(']', arr_start);
    while (pos < json.size() && pos < arr_end) {
        // Ищем начало объекта
        size_t obj_start = json.find('{', pos);
        if (obj_start == std::string::npos || obj_start >= arr_end) break;

        // Находим парную закрывающую скобку (с учётом вложенности)
        int depth = 0;
        size_t obj_end = std::string::npos;
        for (size_t i = obj_start; i < json.size(); i++) {
            if (json[i] == '{') depth++;
            else if (json[i] == '}') {
                depth--;
                if (depth == 0) { obj_end = i; break; }
            }
        }
        if (obj_end == std::string::npos) break;
        std::string obj = json.substr(obj_start, obj_end - obj_start + 1);

        UpdateInfo info;
        const char* val_err = nullptr;
        if (!json_validate_string(obj, "update_id", info.update_id, &val_err)) {
            LOG("warn", "[UpdateAPI] update_id: %s — skipping entry", val_err);
            pos = obj_end + 1; continue;
        }
        if (!json_validate_string(obj, "type", info.type, &val_err)) {
            LOG("warn", "[UpdateAPI] type: %s — skipping entry", val_err);
            pos = obj_end + 1; continue;
        }
        info.package_type  = json_utils::get_string(obj, "package_type");
        info.version       = json_utils::get_string(obj, "version");
        // version — warn but don't skip (старые клиенты могут не присылать)
        info.size_bytes    = json_get_uint64(obj, "size_bytes");
        info.changelog_ru  = json_utils::get_string(obj, "changelog_ru");
        info.changelog_en  = json_utils::get_string(obj, "changelog_en");
        if (!json_validate_hex64(obj, "checksum_sha256", info.checksum_sha256, &val_err)) {
            // checksum не фатален — пропускаем запись только при отсутствии update_id
            LOG("warn", "[UpdateAPI] checksum_sha256: %s (got %zu chars) — accepting without validation",
                    val_err, info.checksum_sha256.size());
            info.checksum_sha256.clear();  // пустой checksum — пропускаем проверку при скачивании
        }
        result.push_back(info);
        pos = obj_end + 1;
    }
    return result;
}

bool ParseDownloadResponse(const std::string& json,
                           std::string& download_url,
                           std::string& auth_token) {
    download_url = json_utils::get_string(json, "download_url");
    auth_token   = json_utils::get_string(json, "token");
    return !download_url.empty();
}

// ── AES-256-GCM ────────────────────────────────────────────────────────

static const int AES_KEY_BYTES = 32;
static const int IV_BYTES  = 12;
static const int TAG_BYTES = 16;

// Простой base64-энкодер (без библиотек)
static std::string base64_encode(const unsigned char* data, size_t len) {
    static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3) {
        uint32_t v = (uint32_t)data[i] << 16;
        if (i + 1 < len) v |= (uint32_t)data[i + 1] << 8;
        if (i + 2 < len) v |= data[i + 2];
        out += tbl[(v >> 18) & 0x3F];
        out += tbl[(v >> 12) & 0x3F];
        out += (i + 1 < len) ? tbl[(v >> 6) & 0x3F] : '=';
        out += (i + 2 < len) ? tbl[v & 0x3F] : '=';
    }
    return out;
}

static std::string base64_decode(const std::string& in) {
    static unsigned char tbl[128] = {0};
    static bool init = false;
    if (!init) {
        for (int i = 0; i < 64; i++)
            tbl[(unsigned char)"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"[i]] = (unsigned char)i;
        init = true;
    }
    std::string out;
    out.reserve((in.size() / 4) * 3);
    for (size_t i = 0; i + 3 < in.size(); i += 4) {
        int pad = 0;
        if (in[i+2] == '=') pad++;
        if (in[i+3] == '=') pad++;
        uint32_t v = (tbl[(unsigned char)in[i]] << 18)
                   | (tbl[(unsigned char)in[i+1]] << 12)
                   | ((in[i+2] != '=') ? (tbl[(unsigned char)in[i+2]] << 6) : 0)
                   | ((in[i+3] != '=') ?  tbl[(unsigned char)in[i+3]]       : 0);
        out += (char)(v >> 16);
        if (pad < 2) out += (char)(v >> 8);
        if (pad < 1) out += (char)v;
    }
    return out;
}

std::string EncryptPayload(const std::string& plaintext, const unsigned char* key_32b) {
    unsigned char iv[IV_BYTES];
    if (!RAND_bytes(iv, IV_BYTES)) return "";

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return "";

    std::string ciphertext(plaintext.size() + 32, '\0'); // +32 для Final (GCM padding)
    int outlen = 0, tmplen = 0;

    EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, key_32b, iv);
    EVP_EncryptUpdate(ctx, (unsigned char*)ciphertext.data(), &outlen,
                      (const unsigned char*)plaintext.data(), (int)plaintext.size());

    EVP_EncryptFinal_ex(ctx, (unsigned char*)ciphertext.data() + outlen, &tmplen);
    outlen += tmplen;
    ciphertext.resize(outlen);

    unsigned char tag[TAG_BYTES];
    EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, TAG_BYTES, tag);
    EVP_CIPHER_CTX_free(ctx);

    // Упаковка: IV + ciphertext + tag → base64
    std::string packed((const char*)iv, IV_BYTES);
    packed += ciphertext;
    packed.append((const char*)tag, TAG_BYTES);
    return base64_encode((const unsigned char*)packed.data(), packed.size());
}

std::string DecryptPayload(const std::string& b64_ciphertext, const unsigned char* key_32b) {
    std::string packed = base64_decode(b64_ciphertext);
    if (packed.size() < IV_BYTES + TAG_BYTES) return "";

    const unsigned char* iv   = (const unsigned char*)packed.data();
    const unsigned char* tag  = (const unsigned char*)(packed.data() + packed.size() - TAG_BYTES);
    size_t ct_len = packed.size() - IV_BYTES - TAG_BYTES;
    const unsigned char* ct  = iv + IV_BYTES;

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return "";

    std::string plaintext(ct_len + 32, '\0');
    int outlen = 0, tmplen = 0;

    EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, key_32b, iv);
    EVP_DecryptUpdate(ctx, (unsigned char*)plaintext.data(), &outlen, ct, (int)ct_len);
    EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, TAG_BYTES, (void*)tag);

    int ret = EVP_DecryptFinal_ex(ctx, (unsigned char*)plaintext.data() + outlen, &tmplen);
    EVP_CIPHER_CTX_free(ctx);

    if (ret <= 0) return ""; // тег не совпал — данные повреждены
    outlen += tmplen;
    plaintext.resize(outlen);
    return plaintext;
}

void DeriveKey(const std::string& password, const unsigned char* salt_16b,
               unsigned char key_out[32]) {
    PKCS5_PBKDF2_HMAC(password.c_str(), (int)password.size(),
                      salt_16b, 16, 100000, EVP_sha256(), 32, key_out);
}

std::string GenerateSaltHex() {
    unsigned char salt[16];
    RAND_bytes(salt, 16);
    static const char hex[] = "0123456789abcdef";
    std::string out(32, '0');
    for (int i = 0; i < 16; i++) {
        out[i * 2]     = hex[salt[i] >> 4];
        out[i * 2 + 1] = hex[salt[i] & 0x0F];
    }
    return out;
}

// ── SHA256 ──────────────────────────────────────────────────────────────

std::string ComputeFileSHA256(const std::string& filepath) {
    FILE* f = fopen(filepath.c_str(), "rb");
    if (!f) return "";

    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (!ctx) { fclose(f); return ""; }
    EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr);

    unsigned char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        EVP_DigestUpdate(ctx, buf, n);
    }
    fclose(f);

    unsigned char hash[32];
    unsigned int hash_len = 0;
    EVP_DigestFinal_ex(ctx, hash, &hash_len);
    EVP_MD_CTX_free(ctx);

    static const char hex[] = "0123456789abcdef";
    std::string out(64, '0');
    for (int i = 0; i < 32; i++) {
        out[i * 2]     = hex[hash[i] >> 4];
        out[i * 2 + 1] = hex[hash[i] & 0x0F];
    }
    return out;
}

} // namespace UpdateApi
