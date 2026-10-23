// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include <gtest/gtest.h>
#include "update_api.h"
#include <cstdio>
#include <cstring>

// ── BuildCheckRequest ──────────────────────────────────────────────────

TEST(UpdateApi, BuildCheckRequest_ValidJson) {
    auto json = UpdateApi::BuildCheckRequest("0.34.1", "0.16.7", "0.1.0", "0.4.0", "linux-x86_64");
    EXPECT_NE(json.find("\"studio_version\": \"0.34.1\""), std::string::npos);
    EXPECT_NE(json.find("\"core_version\": \"0.16.7\""), std::string::npos);
    EXPECT_NE(json.find("\"sdk_version\": \"0.1.0\""), std::string::npos);
    EXPECT_NE(json.find("\"platform\": \"linux-x86_64\""), std::string::npos);
    EXPECT_NE(json.find("\"appimage\": true"), std::string::npos);
}

TEST(UpdateApi, BuildDownloadRequest_ValidJson) {
    auto json = UpdateApi::BuildDownloadRequest("studio-0.35.0-linux");
    EXPECT_NE(json.find("\"update_id\": \"studio-0.35.0-linux\""), std::string::npos);
}

// ── ParseCheckResponse ─────────────────────────────────────────────────

TEST(UpdateApi, ParseCheckResponse_Empty) {
    auto updates = UpdateApi::ParseCheckResponse("{\"updates\": []}");
    EXPECT_TRUE(updates.empty());
}

TEST(UpdateApi, ParseCheckResponse_NoUpdatesField) {
    auto updates = UpdateApi::ParseCheckResponse("{\"other\": 1}");
    EXPECT_TRUE(updates.empty());
}

TEST(UpdateApi, ParseCheckResponse_SingleUpdate) {
    const char* json = R"({
        "updates": [
            {
                "type": "studio",
                "package_type": "appimage",
                "version": "0.35.0",
                "size_bytes": 52428800,
                "changelog_ru": "- Fix X\n- Feature Y",
                "changelog_en": "- Fix X\n- Feature Y",
                "update_id": "studio-0.35.0-linux",
                "checksum_sha256": "abc123def456abc123def456abc123def456abc123def456abc123def456abc1"
            }
        ]
    })";
    auto updates = UpdateApi::ParseCheckResponse(json);
    ASSERT_EQ(updates.size(), 1u);
    EXPECT_EQ(updates[0].type, "studio");
    EXPECT_EQ(updates[0].package_type, "appimage");
    EXPECT_EQ(updates[0].version, "0.35.0");
    EXPECT_EQ(updates[0].size_bytes, 52428800ULL);
    EXPECT_EQ(updates[0].update_id, "studio-0.35.0-linux");
    EXPECT_EQ(updates[0].checksum_sha256, "abc123def456abc123def456abc123def456abc123def456abc123def456abc1");
}

TEST(UpdateApi, ParseCheckResponse_MultipleUpdates) {
    const char* json = R"({
        "updates": [
            {"type":"studio","package_type":"appimage","version":"0.35.0","size_bytes":100,"changelog_ru":"","changelog_en":"","update_id":"s1","checksum_sha256":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"},
            {"type":"core","package_type":"deb","version":"0.17.0","size_bytes":200,"changelog_ru":"","changelog_en":"","update_id":"c1","checksum_sha256":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"}
        ]
    })";
    auto updates = UpdateApi::ParseCheckResponse(json);
    ASSERT_EQ(updates.size(), 2u);
    EXPECT_EQ(updates[0].type, "studio");
    EXPECT_EQ(updates[1].type, "core");
    EXPECT_EQ(updates[1].package_type, "deb");
}

TEST(UpdateApi, ParseCheckResponse_MissingOptionalFields) {
    const char* json = R"({
        "updates": [
            {"type":"core","update_id":"core-0.17"}
        ]
    })";
    auto updates = UpdateApi::ParseCheckResponse(json);
    ASSERT_EQ(updates.size(), 1u);
    EXPECT_EQ(updates[0].type, "core");
    EXPECT_EQ(updates[0].update_id, "core-0.17");
    EXPECT_EQ(updates[0].size_bytes, 0u);
    EXPECT_TRUE(updates[0].version.empty());
}

TEST(UpdateApi, ParseCheckResponse_MalformedJson) {
    auto updates = UpdateApi::ParseCheckResponse("not json at all");
    EXPECT_TRUE(updates.empty());
}

// ── ParseDownloadResponse ──────────────────────────────────────────────

TEST(UpdateApi, ParseDownloadResponse_Valid) {
    const char* json = R"({"download_url": "https://example.com/file","token": "tok123","expires_at": 1718400000})";
    std::string url, token;
    EXPECT_TRUE(UpdateApi::ParseDownloadResponse(json, url, token));
    EXPECT_EQ(url, "https://example.com/file");
    EXPECT_EQ(token, "tok123");
}

TEST(UpdateApi, ParseDownloadResponse_MissingUrl) {
    const char* json = R"({"token": "tok123"})";
    std::string url, token;
    EXPECT_FALSE(UpdateApi::ParseDownloadResponse(json, url, token));
}

// ── AES-256-GCM Encrypt/Decrypt ────────────────────────────────────────

TEST(UpdateApi, EncryptDecrypt_RoundTrip) {
    unsigned char key[32] = {};
    for (int i = 0; i < 32; i++) key[i] = (unsigned char)(i + 1);

    std::string plain = "Hello, MindCopy update system!";
    std::string encrypted = UpdateApi::EncryptPayload(plain, key);
    EXPECT_FALSE(encrypted.empty());
    EXPECT_NE(encrypted, plain);  // должно отличаться

    std::string decrypted = UpdateApi::DecryptPayload(encrypted, key);
    EXPECT_EQ(decrypted, plain);
}

TEST(UpdateApi, EncryptDecrypt_WrongKey) {
    unsigned char key1[32] = {}, key2[32] = {};
    for (int i = 0; i < 32; i++) { key1[i] = (unsigned char)i; key2[i] = (unsigned char)(i ^ 0xFF); }

    std::string encrypted = UpdateApi::EncryptPayload("test data", key1);
    EXPECT_FALSE(encrypted.empty());

    std::string decrypted = UpdateApi::DecryptPayload(encrypted, key2);
    EXPECT_TRUE(decrypted.empty());  // wrong key — fail
}

TEST(UpdateApi, EncryptDecrypt_EmptyString) {
    unsigned char key[32] = {};
    std::string encrypted = UpdateApi::EncryptPayload("", key);
    EXPECT_FALSE(encrypted.empty());

    std::string decrypted = UpdateApi::DecryptPayload(encrypted, key);
    EXPECT_EQ(decrypted, "");
}

TEST(UpdateApi, EncryptDecrypt_LongString) {
    unsigned char key[32] = {};
    for (int i = 0; i < 32; i++) key[i] = 0x42;

    std::string plain(10000, 'X');
    std::string encrypted = UpdateApi::EncryptPayload(plain, key);
    EXPECT_FALSE(encrypted.empty());

    std::string decrypted = UpdateApi::DecryptPayload(encrypted, key);
    EXPECT_EQ(decrypted, plain);
}

TEST(UpdateApi, DecryptPayload_Garbage) {
    unsigned char key[32] = {};
    std::string decrypted = UpdateApi::DecryptPayload("!@#$%not-base64!!!", key);
    EXPECT_TRUE(decrypted.empty());
}

TEST(UpdateApi, DecryptPayload_TooShort) {
    unsigned char key[32] = {};
    std::string decrypted = UpdateApi::DecryptPayload("YQ==", key);  // too short for IV+tag
    EXPECT_TRUE(decrypted.empty());
}

// ── DeriveKey ──────────────────────────────────────────────────────────

TEST(UpdateApi, DeriveKey_Deterministic) {
    unsigned char salt[16] = {};
    for (int i = 0; i < 16; i++) salt[i] = (unsigned char)i;

    unsigned char key1[32], key2[32];
    UpdateApi::DeriveKey("password123", salt, key1);
    UpdateApi::DeriveKey("password123", salt, key2);

    EXPECT_EQ(memcmp(key1, key2, 32), 0);  // одинаковый пароль + соль = одинаковый ключ
}

TEST(UpdateApi, DeriveKey_DifferentPassword) {
    unsigned char salt[16] = {};
    unsigned char key1[32], key2[32];
    UpdateApi::DeriveKey("password1", salt, key1);
    UpdateApi::DeriveKey("password2", salt, key2);

    EXPECT_NE(memcmp(key1, key2, 32), 0);  // разные пароли = разные ключи
}

TEST(UpdateApi, DeriveKey_DifferentSalt) {
    unsigned char salt1[16] = {}, salt2[16] = {};
    salt2[0] = 1;
    unsigned char key1[32], key2[32];
    UpdateApi::DeriveKey("password", salt1, key1);
    UpdateApi::DeriveKey("password", salt2, key2);

    EXPECT_NE(memcmp(key1, key2, 32), 0);  // разные соли = разные ключи
}

// ── GenerateSaltHex ────────────────────────────────────────────────────

TEST(UpdateApi, GenerateSaltHex_Length) {
    std::string salt = UpdateApi::GenerateSaltHex();
    EXPECT_EQ(salt.size(), 32u);  // 16 bytes = 32 hex chars
}

TEST(UpdateApi, GenerateSaltHex_Random) {
    std::string s1 = UpdateApi::GenerateSaltHex();
    std::string s2 = UpdateApi::GenerateSaltHex();
    EXPECT_NE(s1, s2);  // соли должны быть разными
}

// ── ComputeFileSHA256 ──────────────────────────────────────────────────

TEST(UpdateApi, ComputeFileSHA256_KnownContent) {
    const char* path = "/tmp/test_sha256_known.txt";
    FILE* f = fopen(path, "w");
    ASSERT_TRUE(f);
    fputs("Hello, World!", f);
    fclose(f);

    std::string sha = UpdateApi::ComputeFileSHA256(path);
    EXPECT_EQ(sha.size(), 64u);
    // SHA256("Hello, World!") = dffd6021bb2bd5b0af676290809ec3a53191dd81c7f70a4b28688a362182986f
    EXPECT_EQ(sha, "dffd6021bb2bd5b0af676290809ec3a53191dd81c7f70a4b28688a362182986f");
    unlink(path);
}

TEST(UpdateApi, ComputeFileSHA256_EmptyFile) {
    const char* path = "/tmp/test_sha256_empty.txt";
    FILE* f = fopen(path, "w");
    ASSERT_TRUE(f);
    fclose(f);

    std::string sha = UpdateApi::ComputeFileSHA256(path);
    EXPECT_EQ(sha.size(), 64u);
    // SHA256("") = e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855
    EXPECT_EQ(sha, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    unlink(path);
}

TEST(UpdateApi, ComputeFileSHA256_NonexistentFile) {
    std::string sha = UpdateApi::ComputeFileSHA256("/tmp/nonexistent_sha256_test.xyz");
    EXPECT_TRUE(sha.empty());
}
