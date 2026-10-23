// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// settings.cpp — реализация бинарного конфигурационного файла.
#include "settings.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <climits>
#include <unistd.h>
#include <sys/stat.h>
#include <fstream>

namespace {
bool fileExists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}
void copyFile(const char* from, const char* to) {
    std::ifstream src(from, std::ios::binary);
    std::ofstream dst(to, std::ios::binary);
    dst << src.rdbuf();
}
}

// ── CRC32 (IEEE 802.3) ──────────────────────────────────────────────────
static uint32_t crc32_table[256];
static bool crc32_table_ready = false;

static void crc32_init() {
    if (crc32_table_ready) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t crc = i;
        for (int j = 0; j < 8; j++) {
            crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0);
        }
        crc32_table[i] = crc;
    }
    crc32_table_ready = true;
}

static uint32_t crc32_update(uint32_t crc, const void* buf, size_t len) {
    crc32_init();
    const uint8_t* p = (const uint8_t*)buf;
    crc = ~crc;
    for (size_t i = 0; i < len; i++) {
        crc = crc32_table[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
    }
    return ~crc;
}

SettingsManager::SettingsManager() {
    // Конфиг в ~/.config/MindCopy/ (переживает обновление пакета)
    const char* home = getenv("HOME");
    if (home) {
        std::string config_dir = std::string(home) + "/.config/MindCopy";
        mkdir(home, 0755);  // ~/.config может не существовать
        std::string dot_config = std::string(home) + "/.config";
        mkdir(dot_config.c_str(), 0755);
        mkdir(config_dir.c_str(), 0755);
        filePath_ = config_dir + "/" + SETTINGS_FILENAME;

        // Миграция: скопировать старый конфиг из директории бинарника если новый отсутствует
        if (!fileExists(filePath_.c_str())) {
            char exe_path[4096];
            ssize_t len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
            if (len > 0) {
                exe_path[len] = '\0';
                std::string exe_dir(exe_path);
                size_t slash = exe_dir.rfind('/');
                if (slash != std::string::npos) {
                    std::string old_path = exe_dir.substr(0, slash + 1) + SETTINGS_FILENAME;
                    if (fileExists(old_path.c_str())) {
                        copyFile(old_path.c_str(), filePath_.c_str());
                    }
                }
            }
        }
    } else {
        filePath_ = SETTINGS_FILENAME;
    }

    // Значения по умолчанию
    set(KEY_PLUGINS_PATH, DEFAULT_PLUGINS_PATH);
    set(KEY_UTILITIES_PATH, DEFAULT_UTILITIES_PATH);
    set(KEY_SDK_PATH, "");   // будет угадан при запуске
    set(KEY_ORCH_URL, "http://127.0.0.1:8090");   // локальный оркестратор по умолчанию
    set_int(KEY_DEFAULT_MODE, 0);  // BIO
    set_int(KEY_SIM_SPEED, 5);     // NORMAL
    set_int(KEY_LANGUAGE, 0);     // Russian
}

// ── Запись бинарного файла (атомарная: tmp + fsync + rename) ──────────
bool SettingsManager::save(const char* path) {
    const std::string& fp = path ? std::string(path) : filePath_;
    std::string tmp_path = fp + ".tmp";
    std::string bak_path = fp + ".bak";

    // Пишем в tmp-файл
    FILE* f = fopen(tmp_path.c_str(), "wb");
    if (!f) return false;

    // Заголовок: magic + version + entry_count
    uint32_t magic = SETTINGS_MAGIC;
    uint32_t version = SETTINGS_VERSION;
    uint32_t count = (uint32_t)data_.size();
    fwrite(&magic, 4, 1, f);
    fwrite(&version, 4, 1, f);
    fwrite(&count, 4, 1, f);

    // Записи
    for (const auto& kv : data_) {
        uint16_t key_len = (uint16_t)kv.first.size();
        uint32_t val_len = (uint32_t)kv.second.size();
        fwrite(&key_len, 2, 1, f);
        fwrite(kv.first.data(), 1, key_len, f);
        fwrite(&val_len, 4, 1, f);
        fwrite(kv.second.data(), 1, val_len, f);
    }
    fclose(f);

    // Вычисляем CRC32 по tmp-файлу
    f = fopen(tmp_path.c_str(), "rb");
    if (!f) { unlink(tmp_path.c_str()); return false; }

    fseek(f, 0, SEEK_END);
    long data_size = ftell(f);
    rewind(f);

    uint8_t* buf = new uint8_t[data_size];
    size_t nread = fread(buf, 1, data_size, f);
    fclose(f);
    uint32_t crc = crc32_update(0, buf, nread);
    delete[] buf;

    // Дописываем CRC
    f = fopen(tmp_path.c_str(), "ab");
    if (!f) { unlink(tmp_path.c_str()); return false; }
    fwrite(&crc, 4, 1, f);
    fflush(f);
    fsync(fileno(f));  // гарантируем сброс на диск
    fclose(f);

    // Создаём бэкап предыдущего валидного конфига
    if (fileExists(fp.c_str())) {
        // Проверяем, что существующий файл валиден
        FILE* old = fopen(fp.c_str(), "rb");
        if (old) {
            fseek(old, 0, SEEK_END);
            long old_sz = ftell(old);
            if (old_sz > 12) {  // минимальный размер: header(12) + CRC(4)
                fclose(old);
                copyFile(fp.c_str(), bak_path.c_str());
            } else {
                fclose(old);
            }
        }
    }

    // Атомарно заменяем целевой файл (на одном разделе — атомарно)
    if (rename(tmp_path.c_str(), fp.c_str()) != 0) {
        unlink(tmp_path.c_str());
        return false;
    }
    return true;
}

// ── Чтение бинарного файла (со строгой CRC-валидацией + .bak fallback) ──
static bool loadImpl(const std::string& fp, std::unordered_map<std::string, std::string>& data) {
    FILE* f = fopen(fp.c_str(), "rb");
    if (!f) return false;

    // Заголовок
    uint32_t magic = 0, version = 0, count = 0;
    if (fread(&magic, 4, 1, f) != 1) { fclose(f); return false; }
    if (magic != SETTINGS_MAGIC)      { fclose(f); return false; }
    if (fread(&version, 4, 1, f) != 1) { fclose(f); return false; }
    if (fread(&count, 4, 1, f) != 1)   { fclose(f); return false; }

    if (count > 10000) { fclose(f); return false; }

    std::unordered_map<std::string, std::string> tmp_data;

    for (uint32_t i = 0; i < count; i++) {
        uint16_t key_len = 0;
        uint32_t val_len = 0;
        if (fread(&key_len, 2, 1, f) != 1) break;
        if (key_len > 512) break;

        char* key_buf = new char[key_len + 1];
        if (fread(key_buf, 1, key_len, f) != key_len) { delete[] key_buf; break; }
        key_buf[key_len] = '\0';

        if (fread(&val_len, 4, 1, f) != 1) { delete[] key_buf; break; }
        if (val_len > 4096) { delete[] key_buf; break; }

        char* val_buf = new char[val_len + 1];
        if (fread(val_buf, 1, val_len, f) != val_len) {
            delete[] val_buf; delete[] key_buf; break;
        }
        val_buf[val_len] = '\0';

        tmp_data[key_buf] = val_buf;
        delete[] val_buf;
        delete[] key_buf;
    }

    // Проверка CRC32 — строгая: при несовпадении отбрасываем ВСЁ
    long data_size = ftell(f);
    uint32_t stored_crc = 0;
    bool crc_ok = false;
    if (fread(&stored_crc, 4, 1, f) == 1) {
        uint8_t* buf = new uint8_t[data_size];
        rewind(f);
        if (fread(buf, 1, data_size, f) == (size_t)data_size) {
            uint32_t calc_crc = crc32_update(0, buf, data_size);
            crc_ok = (stored_crc == calc_crc);
        }
        delete[] buf;
    }
    fclose(f);

    if (!crc_ok) return false;  // битый файл — не загружаем

    data.swap(tmp_data);
    return true;
}

bool SettingsManager::load(const char* path) {
    const std::string& fp = path ? std::string(path) : filePath_;

    // Пробуем основной файл
    if (loadImpl(fp, data_)) return true;

    // Основной файл битый/отсутствует — пробуем .bak
    std::string bak_path = fp + ".bak";
    if (loadImpl(bak_path, data_)) {
        // Восстанавливаем основной файл из бэкапа
        copyFile(bak_path.c_str(), fp.c_str());
        return true;
    }

    return false;
}

// ── Аксессоры ────────────────────────────────────────────────────────────

bool SettingsManager::has(const char* key) const {
    return data_.find(key) != data_.end();
}

const char* SettingsManager::get(const char* key, const char* default_val) const {
    auto it = data_.find(key);
    return (it != data_.end()) ? it->second.c_str() : default_val;
}

int32_t SettingsManager::get_int(const char* key, int32_t default_val) const {
    auto it = data_.find(key);
    if (it == data_.end()) return default_val;
    return (int32_t)strtol(it->second.c_str(), nullptr, 10);
}

float SettingsManager::get_float(const char* key, float default_val) const {
    auto it = data_.find(key);
    if (it == data_.end()) return default_val;
    return strtof(it->second.c_str(), nullptr);
}

void SettingsManager::set(const char* key, const char* value) {
    data_[key] = value;
}

void SettingsManager::set_int(const char* key, int32_t value) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%d", value);
    data_[key] = buf;
}

void SettingsManager::set_float(const char* key, float value) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%.6f", value);
    data_[key] = buf;
}
