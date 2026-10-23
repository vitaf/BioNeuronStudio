// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "debug_log.h"
#include "i18n.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <unordered_map>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

// ── Внутренние структуры ────────────────────────────────────────────────────

struct LanguagePack {
    Language lang;
    std::unordered_map<std::string, std::string> strings;
};

// ── Статическое состояние ───────────────────────────────────────────────────

static Language                     g_current_lang = Language::RU;
static std::vector<LanguagePack>    g_packs;
static i18n_font_reload_cb          g_font_cb = nullptr;
static std::string                  g_i18n_dir;
static bool                         g_init_attempted = false;

static void ensure_init() {
    if (!g_init_attempted) {
        g_init_attempted = true;
        i18n_init();
    }
}

// ── Минимальный JSON-парсер (без зависимостей) ──────────────────────────────
// Поддерживает: строки (с escape-последовательностями \n\r\t\\\"/), объекты,
// вложенные объекты (рекурсивно), числа (целые), true/false/null.
// Формат языковых пакетов: {"strings": {"key": "value", ...}} — плоский,
// UTF-8, без массивов и float. Поэтому \uXXXX и числа с плавающей точкой
// не реализованы — они не встречаются в i18n JSON и не нужны.

static const char* json_skip_whitespace(const char* p) {
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    return p;
}

static std::string json_parse_string(const char*& p) {
    if (*p != '"') return "";
    p++; // skip opening quote
    std::string result;
    while (*p && *p != '"') {
        if (*p == '\\') {
            p++;
            switch (*p) {
                case '"':  result += '"';  break;
                case '\\': result += '\\'; break;
                case '/':  result += '/';  break;
                case 'n':  result += '\n'; break;
                case 'r':  result += '\r'; break;
                case 't':  result += '\t'; break;
                default:   result += *p;   break;
            }
        } else {
            result += *p;
        }
        p++;
    }
    if (*p == '"') p++; // skip closing quote
    return result;
}

static bool json_parse_object(const char*& p, std::unordered_map<std::string, std::string>& out) {
    p = json_skip_whitespace(p);
    if (*p != '{') return false;
    p++; // skip '{'
    p = json_skip_whitespace(p);

    while (*p && *p != '}') {
        p = json_skip_whitespace(p);
        if (*p == '}') break;
        if (*p == ',') { p++; continue; }

        std::string key = json_parse_string(p);
        if (key.empty()) return false;

        p = json_skip_whitespace(p);
        if (*p != ':') return false;
        p++; // skip ':'
        p = json_skip_whitespace(p);

        if (*p == '{') {
            // Вложенный объект — парсим рекурсивно, но не сохраняем
            // (нам нужен только плоский "strings" объект)
            std::unordered_map<std::string, std::string> nested;
            if (!json_parse_object(p, nested)) return false;
            // Копируем вложенные ключи с префиксом родительского ключа
            // Это нужно для _meta — игнорируем, для strings — записываем
            for (const auto& kv : nested) {
                out[key + "." + kv.first] = kv.second;
            }
        } else if (*p == '"') {
            std::string value = json_parse_string(p);
            out[key] = value;
        } else {
            // Пропускаем неизвестные значения (числа, true/false/null)
            while (*p && *p != ',' && *p != '}' && *p != '\n') p++;
        }
    }
    if (*p == '}') p++; // skip '}'
    return true;
}

static void parse_json_flat(const char* json_text, size_t len,
                            std::unordered_map<std::string, std::string>& out) {
    const char* p = json_text;
    // Парсим корневой объект
    json_parse_object(p, out);

    // Извлекаем вложенные ключи "strings.X" → "X"
    std::unordered_map<std::string, std::string> flat;
    std::string prefix = "strings.";
    for (const auto& kv : out) {
        if (kv.first.compare(0, prefix.size(), prefix) == 0) {
            std::string real_key = kv.first.substr(prefix.size());
            flat[real_key] = kv.second;
        } else if (kv.first == "_meta.language" ||
                   kv.first == "_meta.language_name" ||
                   kv.first == "_meta.language_name_en" ||
                   kv.first == "_meta.version") {
            // сохраняем мета-ключи как есть
            flat[kv.first] = kv.second;
        }
    }
    out = std::move(flat);
}

// ── Поиск директории i18n ───────────────────────────────────────────────────

static std::string resolve_i18n_dir() {
    // Попытка 1: рядом с бинарником
    char exe_path[4096];
    ssize_t n = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
    if (n > 0) {
        exe_path[n] = '\0';
        char* slash = strrchr(exe_path, '/');
        if (slash) {
            *slash = '\0';
            // 1a: exe_dir/i18n (для BioNeuronStudio в build/)
            std::string candidate = std::string(exe_path) + "/i18n";
            DIR* d = opendir(candidate.c_str());
            if (d) { closedir(d); return candidate; }

            // 1b: exe_dir/../i18n (для тестового бинарника в build/tests/)
            candidate = std::string(exe_path) + "/../i18n";
            d = opendir(candidate.c_str());
            if (d) { closedir(d); return candidate; }
        }
    }

    // Попытка 2: ~/.BioNeuronStudio/i18n/
    const char* home = getenv("HOME");
    if (home) {
        std::string candidate = std::string(home) + "/.BioNeuronStudio/i18n";
        DIR* d = opendir(candidate.c_str());
        if (d) { closedir(d); return candidate; }
    }

    // Попытка 3: /usr/share/BioNeuronStudio/i18n/
    DIR* d = opendir("/usr/share/BioNeuronStudio/i18n");
    if (d) { closedir(d); return "/usr/share/BioNeuronStudio/i18n"; }

    return "";
}

// ── Загрузка языкового пакета ───────────────────────────────────────────────

static bool load_pack(const char* path, Language lang) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    rewind(f);

    char* buf = new char[sz + 1];
    fread(buf, 1, sz, f);
    buf[sz] = '\0';
    fclose(f);

    LanguagePack pack;
    pack.lang = lang;
    parse_json_flat(buf, sz, pack.strings);

    delete[] buf;

    if (pack.strings.empty()) return false;

    g_packs.push_back(std::move(pack));
    return true;
}

// ── Публичный API ───────────────────────────────────────────────────────────

bool i18n_init() {
    g_i18n_dir = resolve_i18n_dir();
    if (g_i18n_dir.empty()) {
        LOG("warn", "[i18n] Языковые пакеты не найдены. Используются встроенные строки.");
        return false;
    }

    const char* filenames[] = {"ru.json", "en.json", "zh.json"};
    Language    langs[]     = {Language::RU, Language::EN, Language::ZH};

    bool any_loaded = false;
    for (int i = 0; i < 3; i++) {
        std::string full_path = g_i18n_dir + "/" + filenames[i];
        if (load_pack(full_path.c_str(), langs[i])) {
            any_loaded = true;
        } else {
            LOG("warn", "[i18n] Не удалось загрузить %s", full_path.c_str());
        }
    }

    if (!any_loaded) {
        LOG("warn", "[i18n] Ни один языковой пакет не загружен.");
        return false;
    }

    return true;
}

void i18n_shutdown() {
    g_packs.clear();
    g_i18n_dir.clear();
    g_font_cb = nullptr;
}

void i18n_set_font_reload_callback(i18n_font_reload_cb cb) {
    g_font_cb = cb;
}

Language i18n_language() {
    return g_current_lang;
}

void i18n_set_language(Language lang) {
    if (lang == g_current_lang) return;
    g_current_lang = lang;
    if (g_font_cb) g_font_cb(lang);
}

const char* i18n_tr(const char* key) {
    if (!key || !key[0]) return "";
    ensure_init();

    // Поиск в активном языке
    for (const auto& pack : g_packs) {
        if (pack.lang == g_current_lang) {
            auto it = pack.strings.find(key);
            if (it != pack.strings.end() && !it->second.empty())
                return it->second.c_str();
        }
    }

    // Fallback: русский
    if (g_current_lang != Language::RU) {
        for (const auto& pack : g_packs) {
            if (pack.lang == Language::RU) {
                auto it = pack.strings.find(key);
                if (it != pack.strings.end() && !it->second.empty())
                    return it->second.c_str();
            }
        }
    }

    // Абсолютный fallback: сам ключ
    return key;
}

const char* i18n_language_name(Language lang) {
    // Эти строки — единственные, которые не проходят через i18n_tr
    // (иначе рекурсия при инициализации)
    switch (lang) {
        case Language::RU: return "Русский";
        case Language::EN: return "English";
        case Language::ZH: return "中文";
        default:           return "???";
    }
}
