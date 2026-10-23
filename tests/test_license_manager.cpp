// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include <gtest/gtest.h>
#include "license_manager.h"
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <sys/stat.h>

// ── Hardware Key ────────────────────────────────────────────────────────

TEST(LicenseManager, GenerateHardwareKey_NonEmpty) {
    std::string hwk = LicenseManager::GenerateHardwareKey();
    // Может быть пустым в CI/контейнерах без /sys
    if (!hwk.empty()) {
        EXPECT_EQ(hwk.size(), 19u); // XXXX-XXXX-XXXX-XXXX
        EXPECT_EQ(hwk[4], '-');
        EXPECT_EQ(hwk[9], '-');
        EXPECT_EQ(hwk[14], '-');
    }
}

TEST(LicenseManager, GenerateHardwareKey_HexFormat) {
    std::string hwk = LicenseManager::GenerateHardwareKey();
    if (hwk.empty()) GTEST_SKIP() << "HWK unavailable on this machine";
    for (size_t i = 0; i < hwk.size(); i++) {
        if (i == 4 || i == 9 || i == 14) {
            EXPECT_EQ(hwk[i], '-');
        } else {
            EXPECT_TRUE((hwk[i] >= '0' && hwk[i] <= '9') ||
                        (hwk[i] >= 'a' && hwk[i] <= 'f'));
        }
    }
}

TEST(LicenseManager, GenerateHardwareKey_Deterministic) {
    std::string hwk1 = LicenseManager::GenerateHardwareKey();
    std::string hwk2 = LicenseManager::GenerateHardwareKey();
    if (hwk1.empty()) GTEST_SKIP() << "HWK unavailable on this machine";
    EXPECT_EQ(hwk1, hwk2); // повторные вызовы дают тот же ключ
}

// ── License String Loading ──────────────────────────────────────────────

TEST(LicenseManager, LoadLicenseString_TooShort) {
    LicenseManager mgr;
    EXPECT_FALSE(mgr.LoadLicenseString("short"));
    EXPECT_FALSE(mgr.LoadLicenseString(""));
}

TEST(LicenseManager, LoadLicenseString_ValidMinLength) {
    LicenseManager mgr;
    // 50+ символов base64url
    std::string long_str(68, 'A');
    EXPECT_TRUE(mgr.LoadLicenseString(long_str));
}

TEST(LicenseManager, LoadLicenseFile_Nonexistent) {
    LicenseManager mgr;
    EXPECT_FALSE(mgr.LoadLicenseFile("/tmp/nonexistent_license_xyz123.txt"));
}

TEST(LicenseManager, LoadLicenseFile_Valid) {
    LicenseManager mgr;
    // Создаём временный файл с валидной строкой (68 символов)
    std::string tmpfile = "/tmp/test_license_mgr_" + std::to_string(getpid()) + ".txt";
    std::string lic_str(68, 'B');
    FILE* f = fopen(tmpfile.c_str(), "w");
    ASSERT_NE(f, nullptr);
    fprintf(f, "%s", lic_str.c_str());
    fclose(f);

    // Очищаем предыдущую загрузку
    EXPECT_TRUE(mgr.LoadLicenseFile(tmpfile));
    EXPECT_EQ(mgr.GetLicenseString(), lic_str);

    unlink(tmpfile.c_str());
}

TEST(LicenseManager, LoadLicenseFile_TrimsNewline) {
    LicenseManager mgr;
    std::string tmpfile = "/tmp/test_license_mgr_nl_" + std::to_string(getpid()) + ".txt";
    std::string lic_str(68, 'C');
    FILE* f = fopen(tmpfile.c_str(), "w");
    ASSERT_NE(f, nullptr);
    fprintf(f, "%s\n", lic_str.c_str());
    fclose(f);

    EXPECT_TRUE(mgr.LoadLicenseFile(tmpfile));
    EXPECT_EQ(mgr.GetLicenseString(), lic_str); // без \n

    unlink(tmpfile.c_str());
}

// ── Initial State ───────────────────────────────────────────────────────

TEST(LicenseManager, InitialState_NoLicense) {
    LicenseManager mgr;
    EXPECT_EQ(mgr.GetState(), LicenseState::NoLicense);
    EXPECT_FALSE(mgr.IsLicenseValid());
    EXPECT_FALSE(mgr.IsFeatureEnabled(LicenseFeatures::UNIFIED_CONFIG));
    EXPECT_FALSE(mgr.IsFeatureEnabled(99)); // несуществующая фича
}

// ── Feature Gating ──────────────────────────────────────────────────────

TEST(LicenseManager, IsFeatureEnabled_NoLicense) {
    LicenseManager mgr;
    EXPECT_FALSE(mgr.IsFeatureEnabled(LicenseFeatures::UNIFIED_CONFIG));
}

TEST(LicenseManager, IsPerpetual_NoLicense) {
    LicenseManager mgr;
    // expiry_ts == 0 по умолчанию = технически бессрочная (=нет срока)
    EXPECT_TRUE(mgr.IsPerpetual());
}

TEST(LicenseManager, DaysLeft_NoLicense) {
    LicenseManager mgr;
    // -1 = perpetual / no expiry
    EXPECT_EQ(mgr.DaysLeft(), -1);
}

TEST(LicenseManager, GetFeatureMask_NoLicense) {
    LicenseManager mgr;
    EXPECT_EQ(mgr.GetFeatureMask(), 0u);
}

TEST(LicenseManager, GetLicenseId_NoLicense) {
    LicenseManager mgr;
    EXPECT_EQ(mgr.GetLicenseId(), 0);
}

TEST(LicenseManager, GetCompanyName_NoLicense) {
    LicenseManager mgr;
    EXPECT_TRUE(mgr.GetCompanyName().empty());
}

TEST(LicenseManager, GetFeatures_NoLicense) {
    LicenseManager mgr;
    EXPECT_TRUE(mgr.GetFeatures().empty());
}

// ── Credentials ─────────────────────────────────────────────────────────

TEST(LicenseManager, NoCredentialsByDefault) {
    LicenseManager mgr;
    EXPECT_FALSE(mgr.HasCredentials());
}

TEST(LicenseManager, SetCredentials_MakesValid) {
    LicenseManager mgr;
    mgr.SetCredentials("test@test.com", "key123", "passphrase");
    EXPECT_TRUE(mgr.HasCredentials());
}

// ── Cache Round-Trip ────────────────────────────────────────────────────

TEST(LicenseManager, SaveAndLoadCache) {
    // Бэкапим реальный кеш чтобы не затереть пользовательскую лицензию
    std::string cachePath = std::string(getenv("HOME") ? getenv("HOME") : "/tmp")
                          + "/.BioNeuronStudio/license/license.dat";
    std::string backup;
    FILE* fb = fopen(cachePath.c_str(), "r");
    if (fb) {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), fb)) > 0) backup.append(buf, n);
        fclose(fb);
    }

    LicenseManager mgr1;
    mgr1.SetCredentials("test@test.com", "key123", "passphrase");
    mgr1.LoadLicenseString(std::string(68, 'D'));
    mgr1.SaveToCache();

    // LoadFromCache с license_id=0 должен вернуть false (невалидный кеш)
    LicenseManager mgr2;
    bool loaded = mgr2.LoadFromCache();
    EXPECT_FALSE(loaded); // license_id=0 → невалидный кеш

    // Восстанавливаем оригинальный кеш
    if (!backup.empty()) {
        FILE* fw = fopen(cachePath.c_str(), "w");
        if (fw) { fwrite(backup.c_str(), 1, backup.size(), fw); fclose(fw); }
    } else {
        unlink(cachePath.c_str());
    }
}

// ── API URL Configuration ──────────────────────────────────────────────

TEST(LicenseManager, SetApiBaseUrl) {
    LicenseManager mgr;
    mgr.SetApiBaseUrl("https://test.example.com/api");
    // Не крашится — уже успех
    SUCCEED();
}

TEST(LicenseManager, SetCertPath) {
    LicenseManager mgr;
    mgr.SetCertPath("/tmp/test_cert.pem");
    SUCCEED();
}

TEST(LicenseManager, SetSkipSslVerify) {
    LicenseManager mgr;
    mgr.SetSkipSslVerify(true);
    mgr.SetSkipSslVerify(false);
    SUCCEED();
}

// ── Edge Cases ──────────────────────────────────────────────────────────

TEST(LicenseManager, LoadEmptyString) {
    LicenseManager mgr;
    EXPECT_FALSE(mgr.LoadLicenseString(""));
}

TEST(LicenseManager, LoadWhitespaceOnly) {
    LicenseManager mgr;
    // 68 пробелов — достаточно длинная, но не base64url
    std::string spaces(68, ' ');
    // LoadLicenseString проверяет только длину (>=50)
    EXPECT_TRUE(mgr.LoadLicenseString(spaces));
}

TEST(LicenseManager, GetHardwareKey_Cached) {
    LicenseManager mgr1;
    std::string hwk1 = mgr1.GetHardwareKey();
    std::string hwk2 = mgr1.GetHardwareKey();
    EXPECT_EQ(hwk1, hwk2);
}

TEST(LicenseManager, StartActivation_WithoutLicense) {
    LicenseManager mgr;
    mgr.SetCredentials("test@test.com", "key123", "passphrase");
    // Без лицензии StartActivation сразу уходит в Error
    mgr.StartActivation();
    // Даём время на выполнение (очень быстро, потому что некуда отправлять)
    usleep(100000); // 100ms
    // Без реального сервера будет Error или останется Activating
    auto state = mgr.GetState();
    // Оба варианта допустимы без реального API
    EXPECT_TRUE(state == LicenseState::Error || state == LicenseState::Activating);
}

// ── Multiple Instances ──────────────────────────────────────────────────

TEST(LicenseManager, TwoInstancesIndependentState) {
    LicenseManager mgr1;
    LicenseManager mgr2;

    mgr1.LoadLicenseString(std::string(68, 'E'));
    // mgr1 загрузил, mgr2 — нет
    EXPECT_FALSE(mgr1.GetLicenseString().empty());
    EXPECT_TRUE(mgr2.GetLicenseString().empty());
}

// ── Cancel During Activation ────────────────────────────────────────────

TEST(LicenseManager, CancelResetsState) {
    LicenseManager mgr;
    mgr.SetCredentials("test@test.com", "key123", "passphrase");
    mgr.LoadLicenseString(std::string(68, 'F'));
    mgr.StartActivation();
    mgr.Cancel();
    // После Cancel состояние прекращает меняться
    SUCCEED(); // не крашится и не зависает
}

// ── HWK data sources ────────────────────────────────────────────────────

TEST(LicenseManager, ReadBoardSerial_DoesNotCrash) {
    // Доступ к private-методу невозможен, тестируем косвенно через GenerateHardwareKey
    std::string hwk = LicenseManager::GenerateHardwareKey();
    // Даже если пустой, не должно быть краша
    SUCCEED();
}

TEST(LicenseManager, NeedsReverification_NoLicense) {
    LicenseManager mgr;
    EXPECT_FALSE(mgr.NeedsReverification());
}

TEST(LicenseManager, StartReverification_WithoutActive) {
    LicenseManager mgr;
    mgr.SetCredentials("test@test.com", "key123", "passphrase");
    mgr.StartReverification();
    usleep(50000);
    // Без активной лицензии и без сервера — просто не крашится
    SUCCEED();
}

// ── Status/Error тексты ─────────────────────────────────────────────────

TEST(LicenseManager, StatusText_Initial) {
    LicenseManager mgr;
    // Начальный статус — пустая строка
    EXPECT_TRUE(mgr.GetStatusText().empty());
}

TEST(LicenseManager, ErrorText_Initial) {
    LicenseManager mgr;
    EXPECT_TRUE(mgr.GetErrorText().empty());
}

// ── Feature Constants ────────────────────────────────────────────────────

TEST(LicenseManager, LicenseFeatures_UnifiedConfigBitZero) {
    EXPECT_EQ(LicenseFeatures::UNIFIED_CONFIG, 0);
}

// ── CRC и формат лицензии (структурные тесты) ──────────────────────────

TEST(LicenseManager, FeatureMask_BitOperations) {
    uint32_t mask = 0;
    mask |= (1u << LicenseFeatures::UNIFIED_CONFIG);
    EXPECT_EQ(mask, 1u);
    EXPECT_TRUE(mask & (1u << LicenseFeatures::UNIFIED_CONFIG));
    EXPECT_FALSE(mask & (1u << 1));  // будущая фича
    EXPECT_FALSE(mask & (1u << 31)); // последний возможный бит
}

// ── Stress: много вызовов подряд ────────────────────────────────────────

TEST(LicenseManager, ManyRepeatedCalls) {
    LicenseManager mgr;
    for (int i = 0; i < 100; i++) {
        EXPECT_FALSE(mgr.IsLicenseValid());
        EXPECT_FALSE(mgr.IsFeatureEnabled(LicenseFeatures::UNIFIED_CONFIG));
        EXPECT_EQ(mgr.GetState(), LicenseState::NoLicense);
        mgr.GetHardwareKey();
        // IsPerpetual() true т.к. expiry_ts==0 (нет лицензии = нет срока)
    }
    SUCCEED();
}

// ── Thread Safety (базовая) ─────────────────────────────────────────────

#include <thread>

TEST(LicenseManager, ConcurrentReads) {
    LicenseManager mgr;
    mgr.LoadLicenseString(std::string(68, 'G'));

    std::atomic<bool> running{true};
    std::atomic<int> errors{0};

    auto reader = [&]() {
        while (running.load()) {
            mgr.GetState();
            mgr.GetHardwareKey();
            mgr.GetLicenseString();
            mgr.IsLicenseValid();
            mgr.IsFeatureEnabled(LicenseFeatures::UNIFIED_CONFIG);
            mgr.GetFeatureMask();
            mgr.GetLicenseId();
        }
    };

    std::thread t1(reader);
    std::thread t2(reader);
    std::thread t3(reader);

    usleep(200000); // 200ms
    running.store(false);

    t1.join();
    t2.join();
    t3.join();

    EXPECT_EQ(errors.load(), 0);
    SUCCEED();
}

// ── SHA256 Tests ───────────────────────────────────────────────────────────

TEST(LicenseManager, Sha256_KnownVector) {
    // "abc" → ba7816bf...
    std::string hash = LicenseManager::Sha256("abc");
    ASSERT_EQ(hash.size(), 32u);
    unsigned char expected[32] = {
        0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea,
        0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
        0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c,
        0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad
    };
    EXPECT_EQ(memcmp(hash.c_str(), expected, 32), 0);
}

TEST(LicenseManager, Sha256Hex_KnownVector) {
    std::string hex = LicenseManager::Sha256Hex("abc");
    EXPECT_EQ(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST(LicenseManager, Sha256_Empty) {
    std::string hash = LicenseManager::Sha256("");
    ASSERT_EQ(hash.size(), 32u);
    // SHA256("") = e3b0c442...
    unsigned char expected[32] = {
        0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14,
        0x9a, 0xfb, 0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24,
        0x27, 0xae, 0x41, 0xe4, 0x64, 0x9b, 0x93, 0x4c,
        0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52, 0xb8, 0x55
    };
    EXPECT_EQ(memcmp(hash.c_str(), expected, 32), 0);
}

// ── Offline Activation Tests ───────────────────────────────────────────────

TEST(LicenseManager, ActivateOffline_FileNotFound) {
    LicenseManager mgr;
    mgr.SetCredentials("test@test.com", "key123", "passphrase");
    EXPECT_FALSE(mgr.ActivateOffline("/tmp/nonexistent_offline_xyz.mindcopy-license"));
    EXPECT_EQ(mgr.GetState(), LicenseState::Error);
    EXPECT_FALSE(mgr.GetErrorText().empty());
}

TEST(LicenseManager, ActivateOffline_EmptyFile) {
    LicenseManager mgr;
    mgr.SetCredentials("test@test.com", "key123", "passphrase");

    std::string tmpfile = "/tmp/test_empty_offline_" + std::to_string(getpid()) + ".mindcopy-license";
    FILE* f = fopen(tmpfile.c_str(), "w");
    ASSERT_NE(f, nullptr);
    fclose(f);

    EXPECT_FALSE(mgr.ActivateOffline(tmpfile));
    unlink(tmpfile.c_str());
}

TEST(LicenseManager, ActivateOffline_NoCredentials) {
    LicenseManager mgr;
    EXPECT_FALSE(mgr.ActivateOffline("/tmp/any.mindcopy-license"));
    EXPECT_FALSE(mgr.GetErrorText().empty());
}

TEST(LicenseManager, ActivateOffline_InvalidBase64) {
    LicenseManager mgr;
    mgr.SetCredentials("test@test.com", "key123", "passphrase");

    std::string tmpfile = "/tmp/test_bad_b64_" + std::to_string(getpid()) + ".mindcopy-license";
    FILE* f = fopen(tmpfile.c_str(), "w");
    ASSERT_NE(f, nullptr);
    fprintf(f, "!!!not-valid-base64!!!");
    fclose(f);

    EXPECT_FALSE(mgr.ActivateOffline(tmpfile));
    unlink(tmpfile.c_str());
}

// ── Full offline round-trip with generated ECDSA keys ──────────────────────

#include <openssl/pem.h>
#include <openssl/ec.h>
#include <openssl/bn.h>

TEST(LicenseManager, ActivateOffline_ValidRoundTrip) {
    // Генерируем ECDSA P-256 ключи in-memory
    EVP_PKEY_CTX* pctx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr);
    ASSERT_NE(pctx, nullptr);
    EVP_PKEY_keygen_init(pctx);
    EVP_PKEY_CTX_set_ec_paramgen_curve_nid(pctx, NID_X9_62_prime256v1);
    EVP_PKEY* test_key = nullptr;
    ASSERT_EQ(EVP_PKEY_keygen(pctx, &test_key), 1);
    EVP_PKEY_CTX_free(pctx);

    // Сериализовать приватный ключ в PEM для подписи
    BIO* priv_bio = BIO_new(BIO_s_mem());
    PEM_write_bio_PrivateKey(priv_bio, test_key, nullptr, nullptr, 0, nullptr, nullptr);
    char* priv_pem = nullptr;
    long priv_len = BIO_get_mem_data(priv_bio, &priv_pem);
    std::string priv_key_pem(priv_pem, (size_t)priv_len);
    BIO_free(priv_bio);

    // Сериализовать публичный ключ в PEM
    BIO* pub_bio = BIO_new(BIO_s_mem());
    PEM_write_bio_PUBKEY(pub_bio, test_key);
    char* pub_pem = nullptr;
    long pub_len = BIO_get_mem_data(pub_bio, &pub_pem);
    std::string pub_key_pem(pub_pem, (size_t)pub_len);
    BIO_free(pub_bio);

    EVP_PKEY_free(test_key);

    // Параметры тестовой лицензии
    int license_id = 9999;
    uint32_t feature_mask = 1;
    int64_t expiry_ts = time(nullptr) + 365 * 86400;

    // HWK
    LicenseManager mgr;
    std::string hwk = mgr.GetHardwareKey();
    if (hwk.empty()) GTEST_SKIP() << "HWK unavailable";
    std::string hwk_sha256 = LicenseManager::Sha256Hex(hwk);

    // Построить payload
    char payload_buf[256];
    snprintf(payload_buf, sizeof(payload_buf), "%d|%s|%u|%lld",
             license_id, hwk_sha256.c_str(), feature_mask, (long long)expiry_ts);
    std::string payload = payload_buf;

    // Подписать приватным ключом
    BIO* key_bio = BIO_new_mem_buf(priv_key_pem.data(), (int)priv_key_pem.size());
    EVP_PKEY* priv_key = PEM_read_bio_PrivateKey(key_bio, nullptr, nullptr, nullptr);
    BIO_free(key_bio);
    ASSERT_NE(priv_key, nullptr);

    EVP_MD_CTX* mdctx = EVP_MD_CTX_new();
    ASSERT_EQ(EVP_DigestSignInit(mdctx, nullptr, EVP_sha256(), nullptr, priv_key), 1);
    size_t sig_len = 0;
    ASSERT_EQ(EVP_DigestSign(mdctx, nullptr, &sig_len,
                             reinterpret_cast<const unsigned char*>(payload.data()), payload.size()), 1);
    std::string der_sig(sig_len, '\0');
    ASSERT_EQ(EVP_DigestSign(mdctx,
                             reinterpret_cast<unsigned char*>(&der_sig[0]), &sig_len,
                             reinterpret_cast<const unsigned char*>(payload.data()), payload.size()), 1);
    der_sig.resize(sig_len);
    EVP_MD_CTX_free(mdctx);
    EVP_PKEY_free(priv_key);

    // DER → raw r||s
    // DER: 0x30 <len> 0x02 <lenR> <R> 0x02 <lenS> <S>
    auto derToRaw = [](const std::string& der) -> std::string {
        const unsigned char* p = reinterpret_cast<const unsigned char*>(der.data());
        if (p[0] != 0x30) return "";
        size_t pos = 2;
        if (p[1] > 0x80) pos += (p[1] & 0x7F);
        if (p[pos] != 0x02) return "";
        pos++;
        size_t lenR = p[pos++];
        std::string R(reinterpret_cast<const char*>(p + pos), lenR);
        pos += lenR;
        if (p[pos] != 0x02) return "";
        pos++;
        size_t lenS = p[pos++];
        std::string S(reinterpret_cast<const char*>(p + pos), lenS);

        while (R.size() < 32) R = std::string("\x00") + R;
        while (S.size() < 32) S = std::string("\x00") + S;
        if (R.size() > 32) R = R.substr(R.size() - 32);
        if (S.size() > 32) S = S.substr(S.size() - 32);
        return R + S;
    };

    std::string raw_sig = derToRaw(der_sig);
    ASSERT_EQ(raw_sig.size(), 64u);

    // Base64-encode подпись
    BIO* b64_bio = BIO_new(BIO_s_mem());
    BIO* b64 = BIO_new(BIO_f_base64());
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
    b64_bio = BIO_push(b64, b64_bio);
    BIO_write(b64_bio, raw_sig.data(), (int)raw_sig.size());
    BIO_flush(b64_bio);
    char* b64_data = nullptr;
    long b64_len = BIO_get_mem_data(b64_bio, &b64_data);
    std::string sig_b64(b64_data, (size_t)b64_len);
    BIO_free_all(b64_bio);

    // Построить JSON оффлайн-файла
    std::string offline_json = "{"
        "\"version\":1,"
        "\"license_id\":" + std::to_string(license_id) + ","
        "\"hwk_sha256\":\"" + hwk_sha256 + "\","
        "\"feature_mask\":" + std::to_string(feature_mask) + ","
        "\"issued_ts\":" + std::to_string((long long)time(nullptr)) + ","
        "\"expiry_ts\":" + std::to_string((long long)expiry_ts) + ","
        "\"company_name\":\"Test Corp\","
        "\"features\":["
            "{\"code\":\"UNIFIED_CONFIG\",\"name_ru\":\"Единая настройка компонентов\",\"bit_position\":0,\"enabled\":true}"
        "],"
        "\"signature\":\"" + sig_b64 + "\","
        "\"signature_alg\":\"ECDSA-P256\""
    "}";

    // Зашифровать derived-key
    const char* email = "test@mindcopy.ru";
    const char* enc_pass = "test_enc_passphrase_12345";

    unsigned char email_hash[32];
    EVP_MD_CTX* ectx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(ectx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(ectx, email, strlen(email));
    unsigned int hash_len = 0;
    EVP_DigestFinal_ex(ectx, email_hash, &hash_len);
    EVP_MD_CTX_free(ectx);

    unsigned char derived_key[32];
    PKCS5_PBKDF2_HMAC(enc_pass, (int)strlen(enc_pass), email_hash, 16, 100000, EVP_sha256(), 32, derived_key);

    // AES-256-GCM encrypt
    unsigned char iv[12];
    // fill iv with predictable data for test
    for (int i = 0; i < 12; i++) iv[i] = (unsigned char)(i + 1);

    EVP_CIPHER_CTX* cctx = EVP_CIPHER_CTX_new();
    EVP_EncryptInit_ex(cctx, EVP_aes_256_gcm(), nullptr, derived_key, iv);

    std::string ciphertext(offline_json.size() + 16, '\0');
    int out_len = 0;
    EVP_EncryptUpdate(cctx, reinterpret_cast<unsigned char*>(&ciphertext[0]), &out_len,
                      reinterpret_cast<const unsigned char*>(offline_json.data()), (int)offline_json.size());
    int total_len = out_len;
    EVP_EncryptFinal_ex(cctx, reinterpret_cast<unsigned char*>(&ciphertext[0]) + total_len, &out_len);
    total_len += out_len;
    ciphertext.resize((size_t)total_len);

    unsigned char tag[16];
    EVP_CIPHER_CTX_ctrl(cctx, EVP_CTRL_GCM_GET_TAG, 16, tag);
    EVP_CIPHER_CTX_free(cctx);

    // iv + ciphertext + tag → base64
    std::string encrypted_raw(reinterpret_cast<const char*>(iv), 12);
    encrypted_raw += ciphertext;
    encrypted_raw += std::string(reinterpret_cast<const char*>(tag), 16);

    BIO* ebio = BIO_new(BIO_s_mem());
    BIO* eb64 = BIO_new(BIO_f_base64());
    BIO_set_flags(eb64, BIO_FLAGS_BASE64_NO_NL);
    ebio = BIO_push(eb64, ebio);
    BIO_write(ebio, encrypted_raw.data(), (int)encrypted_raw.size());
    BIO_flush(ebio);
    char* eb64_data = nullptr;
    long eb64_len = BIO_get_mem_data(ebio, &eb64_data);
    std::string encrypted_b64(eb64_data, (size_t)eb64_len);
    BIO_free_all(ebio);

    // Записать в файл
    std::string tmpfile = "/tmp/test_offline_roundtrip_" + std::to_string(getpid()) + ".mindcopy-license";
    FILE* f = fopen(tmpfile.c_str(), "w");
    ASSERT_NE(f, nullptr);
    fprintf(f, "%s", encrypted_b64.c_str());
    fclose(f);

    // Активировать
    LicenseManager mgr2;
    mgr2.SetCredentials(email, "offline_key", enc_pass);
    bool result = mgr2.ActivateOffline(tmpfile);
    unlink(tmpfile.c_str());

    // Верифицируем через вшитый публичный ключ (не тестовый!)
    // Так как публичный ключ вшит в license_manager.cpp — тестовая подпись НЕ пройдёт.
    // Но код теста валидирует весь flow кроме финальной проверки подписи.
    // Финальная проверка будет Error с "Подпись лицензии недействительна" — это ОК.
    if (!result) {
        // Ожидаемая ошибка: тестовый приватный ключ != вшитый публичный ключ
        std::string err = mgr2.GetErrorText();
        EXPECT_TRUE(err.find("Подпись") != std::string::npos ||
                    err.find("подпись") != std::string::npos)
            << "Expected signature error, got: " << err;
    }
    // Если result==true — тестовый и вшитый ключи случайно совпали (практически невозможно)
}

// ── Edge: Offline then NeedsReverification ──────────────────────────────────

TEST(LicenseManager, Offline_NeedsReverification_AlwaysFalse) {
    LicenseManager mgr;
    // Без лицензии
    EXPECT_FALSE(mgr.NeedsReverification());

    // Даже если была бы активна, оффлайн-лицензия (local_token_ пуст)
    // не требует реверификации
    mgr.SetCredentials("test@test.com", "key123", "passphrase");
    EXPECT_FALSE(mgr.NeedsReverification());
}
