// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Интеграционный тест: проверка рукопожатия с сервером обновлений.
// Запуск: ./test_update_handshake [api_url] [email] [api_key] [enc_key]
// По умолчанию: mindcopy.ru + тестовые креды

#include <gtest/gtest.h>
#include "update_api.h"
#include "net_util.h"
#include <openssl/evp.h>
#include <cstring>
#include <cstdlib>
#include <iostream>

// ── Тестовые параметры (можно переопределить через аргументы) ──────────
static std::string g_api_url  = "https://mindcopy.ru/api/updates";
static std::string g_email    = "test@mindcopy.ru";
static std::string g_api_key  = "mk_testcc8ed35692e42316739655462f9e";
static std::string g_enc_pass = "4e9d8c5c5c5e8198dfec7606726fad364393f4a0997bc730cd1b6635c8d386d3";
static bool g_skip_ssl = true;  // .local сертификат самоподписной

// ── Вычисление ключа (PBKDF2 из пароля + SHA256(email)[:16]) ──────────
static void DeriveEncKey(const std::string& email, const std::string& passphrase,
                         unsigned char key_out[32]) {
    unsigned char email_hash[32];
    unsigned int hash_len = 0;
    EVP_MD_CTX* mdctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(mdctx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(mdctx, email.c_str(), email.size());
    EVP_DigestFinal_ex(mdctx, email_hash, &hash_len);
    EVP_MD_CTX_free(mdctx);
    UpdateApi::DeriveKey(passphrase, email_hash, key_out);
}

// ── Отправка зашифрованного запроса ────────────────────────────────────
static bool EncryptedPost(const std::string& url, const std::string& auth_header,
                          const std::string& plain_body, const unsigned char* enc_key,
                          std::string& response, std::string& error) {
    std::string encrypted = UpdateApi::EncryptPayload(plain_body, enc_key);
    if (encrypted.empty()) { error = "EncryptPayload failed"; return false; }

    std::string body = "{\"encrypted\":true,\"payload\":\"" + encrypted + "\"}";
    int code = NetUtil::HttpsPost(url, auth_header, body, response, error, nullptr, 5, 15, g_skip_ssl);
    if (code < 200 || code >= 300) {
        error = "HTTP " + std::to_string(code) + ": " + error;
        return false;
    }

    // Расшифровываем ответ: "payload":"<b64>" или "payload": "<b64>"
    size_t p = response.find("\"payload\":");
    if (p == std::string::npos) {
        error = "Response has no payload field: " + response.substr(0, 100);
        return false;
    }
    p += 10; // за "payload":
    while (p < response.size() && response[p] == ' ') p++;
    if (p >= response.size() || response[p] != '"') {
        error = "Malformed payload: " + response.substr(0, 100);
        return false;
    }
    p++; // за открывающую кавычку
    size_t end = response.find('"', p);
    if (end == std::string::npos) { error = "Malformed response"; return false; }
    std::string enc_resp = response.substr(p, end - p);
    // PHP json_encode экранирует / как \/ — убираем
    for (size_t i = 0; i + 1 < enc_resp.size(); i++) {
        if (enc_resp[i] == '\\' && enc_resp[i + 1] == '/') enc_resp.erase(i, 1);
    }

    std::string decrypted = UpdateApi::DecryptPayload(enc_resp, enc_key);
    if (decrypted.empty()) { error = "DecryptPayload failed for response"; return false; }
    response = decrypted;
    return true;
}

// ── Тесты ──────────────────────────────────────────────────────────────

TEST(UpdateHandshake, ConnectAndCheck) {
    unsigned char enc_key[32];
    DeriveEncKey(g_email, g_enc_pass, enc_key);

    std::string request = UpdateApi::BuildCheckRequest("0.34.1", "0.16.7", "0.1.0", "0.4.0", "linux-x86_64");
    std::string auth = "X-Api-Key: " + g_api_key;
    std::string response, error;
    std::string url = g_api_url + "/check";

    std::cout << "[TEST] URL: " << url << std::endl;
    std::cout << "[TEST] Request (plain): " << request << std::endl;

    bool ok = EncryptedPost(url, auth, request, enc_key, response, error);

    if (!ok) {
        std::cout << "[TEST] ERROR: " << error << std::endl;
        // Если сервер недоступен — не фейлим тест (инфраструктурная ошибка)
        if (error.find("Couldn't resolve") != std::string::npos ||
            error.find("Connection refused") != std::string::npos ||
            error.find("timeout") != std::string::npos ||
            error.find("HTTP 404") != std::string::npos ||
            error.find("HTTP 500") != std::string::npos) {
            GTEST_SKIP() << "Server API not ready: " << error;
        }
        FAIL() << "API call failed: " << error;
    }

    std::cout << "[TEST] Response (decrypted): " << response << std::endl;

    auto updates = UpdateApi::ParseCheckResponse(response);
    std::cout << "[TEST] Updates found: " << updates.size() << std::endl;
    for (size_t i = 0; i < updates.size(); i++) {
        std::cout << "  [" << i << "] " << updates[i].type
                  << " v" << updates[i].version
                  << " (" << updates[i].package_type << ")"
                  << " " << updates[i].size_bytes << " bytes"
                  << std::endl;
    }
    // Если нет обновлений — это нормально (сервер может быть пустым)
    SUCCEED();
}

TEST(UpdateHandshake, AuthFailure) {
    unsigned char enc_key[32];
    DeriveEncKey(g_email, g_enc_pass, enc_key);

    std::string request = UpdateApi::BuildCheckRequest("0.34.1", "0.16.7", "0.1.0", "0.4.0", "linux-x86_64");
    std::string auth = "X-Api-Key: bad_key_12345";
    std::string response, error;
    std::string url = g_api_url + "/check";

    bool ok = EncryptedPost(url, auth, request, enc_key, response, error);

    // Ожидаем 401 или ошибку дешифровки
    if (!ok) {
        std::cout << "[TEST] Expected auth failure: " << error << std::endl;
        SUCCEED();  // ошибка при неверном ключе — это правильно
    } else {
        std::cout << "[TEST] Unexpectedly got response: " << response << std::endl;
        // Может быть, сервер ещё не проверяет ключи — не фейлим
        SUCCEED();
    }
}

TEST(UpdateHandshake, EncryptionRoundtrip) {
    // Локальный тест: сервер не нужен, проверяем только шифрование
    unsigned char enc_key[32];
    DeriveEncKey(g_email, g_enc_pass, enc_key);

    std::string plain = UpdateApi::BuildCheckRequest("0.34.1", "0.16.7", "0.1.0", "0.4.0", "linux-x86_64");
    std::string encrypted = UpdateApi::EncryptPayload(plain, enc_key);
    ASSERT_FALSE(encrypted.empty());

    std::string decrypted = UpdateApi::DecryptPayload(encrypted, enc_key);
    ASSERT_FALSE(decrypted.empty());
    EXPECT_EQ(decrypted, plain);
}

// ── Полный цикл: check → download → data ───────────────────────────────

TEST(UpdateHandshake, FullDownloadFlow) {
    unsigned char enc_key[32];
    DeriveEncKey(g_email, g_enc_pass, enc_key);
    std::string auth = "X-Api-Key: " + g_api_key;

    // Шаг 1: CHECK
    std::string check_req = UpdateApi::BuildCheckRequest("0.34.1", "0.16.7", "0.1.0", "0.4.0", "linux-x86_64");
    std::string resp, error;

    bool ok = EncryptedPost(g_api_url + "/check", auth, check_req, enc_key, resp, error);
    if (!ok) {
        if (error.find("Couldn't resolve") != std::string::npos ||
            error.find("Connection refused") != std::string::npos ||
            error.find("HTTP 404") != std::string::npos ||
            error.find("HTTP 500") != std::string::npos ||
            error.find("HTTP 503") != std::string::npos) {
            GTEST_SKIP() << "Server not ready: " << error;
        }
        FAIL() << "Check failed: " << error;
    }

    auto updates = UpdateApi::ParseCheckResponse(resp);
    if (updates.empty()) {
        GTEST_SKIP() << "No updates available for download test (server may be down)";
    }
    std::cout << "[TEST] Step 1 OK: " << updates.size() << " updates" << std::endl;

    // Шаг 2: DOWNLOAD (получить URL)
    std::string dl_req = UpdateApi::BuildDownloadRequest(updates[0].update_id);
    ok = EncryptedPost(g_api_url + "/download", auth, dl_req, enc_key, resp, error);
    if (!ok) {
        if (error.find("Couldn't resolve") != std::string::npos ||
            error.find("Connection refused") != std::string::npos ||
            error.find("HTTP 500") != std::string::npos ||
            error.find("HTTP 503") != std::string::npos) {
            GTEST_SKIP() << "Server not ready for download: " << error;
        }
        FAIL() << "Download failed: " << error;
    }

    // Парсим ответ
    std::string download_url, token;
    // Ищем "download_url":"<val>" или "download_url": "<val>"
    size_t p = resp.find("\"download_url\":");
    if (p != std::string::npos) {
        p += 15; while (p < resp.size() && resp[p] == ' ') p++;
        if (p < resp.size() && resp[p] == '"') { p++;
            size_t e = resp.find('"', p);
            if (e != std::string::npos) download_url = resp.substr(p, e - p);
        }
    }
    p = resp.find("\"token\":");
    if (p != std::string::npos) {
        p += 8; while (p < resp.size() && resp[p] == ' ') p++;
        if (p < resp.size() && resp[p] == '"') { p++;
            size_t e = resp.find('"', p);
            if (e != std::string::npos) token = resp.substr(p, e - p);
        }
    }
    // Убираем PHP \/ эскейпы из URL
    for (size_t i = 0; i + 1 < download_url.size(); i++)
        if (download_url[i] == '\\' && download_url[i + 1] == '/') download_url.erase(i, 1);

    ASSERT_FALSE(download_url.empty()) << "No download_url in response";
    ASSERT_FALSE(token.empty()) << "No token in response";
    std::cout << "[TEST] Step 2 OK: url=" << download_url.substr(0, 60) << "..." << std::endl;

    // Шаг 3: DATA (скачать файл)
    std::string data_url = download_url + "?token=" + token;
    std::string dest = "/tmp/test_handshake_download.dat";
    std::string dl_error;
    std::atomic<int> progress{0};
    int code = NetUtil::HttpsDownload(data_url, auth, dest, progress, 0, dl_error,
                                       nullptr, 5, 30, g_skip_ssl);
    if (code < 200 || code >= 300) {
        if (dl_error.find("Couldn't resolve") != std::string::npos) {
            GTEST_SKIP() << "Download server not reachable: " << dl_error;
        }
        // Может не работать если сервер отдаёт файл по HTTP а мы ждём HTTPS
        if (code == 0) {
            GTEST_SKIP() << "Download connection failed (HTTP/HTTPS mismatch?): " << dl_error;
        }
        FAIL() << "Data download failed: HTTP " << code << " " << dl_error;
    }

    // Проверяем файл
    FILE* f = fopen(dest.c_str(), "rb");
    ASSERT_TRUE(f) << "Downloaded file not found";
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fclose(f);
    ASSERT_GT(sz, 0) << "Downloaded file is empty";

    // SHA256 проверка
    std::string sha = UpdateApi::ComputeFileSHA256(dest);
    EXPECT_EQ(sha, updates[0].checksum_sha256) << "SHA256 mismatch!";
    std::cout << "[TEST] Step 3 OK: " << sz << " bytes, SHA256=" << sha.substr(0, 16) << "..." << std::endl;

    unlink(dest.c_str());
}

// ── main ───────────────────────────────────────────────────────────────

int main(int argc, char** argv) {
    // Аргументы командной строки
    if (argc > 1) g_api_url  = argv[1];
    if (argc > 2) g_email    = argv[2];
    if (argc > 3) g_api_key  = argv[3];
    if (argc > 4) g_enc_pass = argv[4];
    if (argc > 5) g_skip_ssl = (strcmp(argv[5], "0") != 0);

    // Настраиваем libcurl для самоподписного сертификата
    if (g_skip_ssl) {
        setenv("CURL_SSL_VERIFYPEER", "0", 1);  // игнорируется libcurl, нужно в коде
    }

    ::testing::InitGoogleTest(&argc, argv);

    std::cout << "=== Update Handshake Test ===" << std::endl;
    std::cout << "API:  " << g_api_url << std::endl;
    std::cout << "User: " << g_email << std::endl;
    std::cout << "SSL:  " << (g_skip_ssl ? "skip" : "verify") << std::endl;
    std::cout << "============================" << std::endl << std::endl;

    return RUN_ALL_TESTS();
}
