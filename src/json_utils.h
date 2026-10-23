// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
// json_utils.h — minimal JSON key-value extractor (header-only)

#pragma once
#include <string>
#include <cstdlib>
#include <cstring>

namespace json_utils {

inline std::string get_string(const char* json, const char* key) {
    std::string search = "\"";
    search += key;
    search += "\"";
    const char* p = strstr(json, search.c_str());
    if (!p) return "";
    p = strchr(p + search.size(), ':');
    if (!p) return "";
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p == '"') {
        p++;
        const char* end = strchr(p, '"');
        if (!end) return "";
        // Обработка escape-последовательностей (включая PHP \/)
        std::string result;
        result.reserve(end - p);
        for (const char* q = p; q < end; ++q) {
            if (*q == '\\' && q + 1 < end) {
                switch (*(q + 1)) {
                    case '"':  result += '"';  q++; break;
                    case '\\': result += '\\'; q++; break;
                    case '/':  result += '/';  q++; break;
                    case 'n':  result += '\n'; q++; break;
                    case 'r':  result += '\r'; q++; break;
                    case 't':  result += '\t'; q++; break;
                    default:   result += *q; break;
                }
            } else {
                result += *q;
            }
        }
        return result;
    }
    const char* end = p;
    while (*end && *end != ',' && *end != '}' && *end != ']' &&
           *end != '\n' && *end != '\r' && *end != ' ' && *end != '\t')
        end++;
    return std::string(p, end - p);
}

inline std::string get_string(const std::string& json, const std::string& key) {
    return get_string(json.c_str(), key.c_str());
}

inline int get_int(const char* json, const char* key, int default_val = 0) {
    std::string val = get_string(json, key);
    if (val.empty() || val == "null") return default_val;
    return atoi(val.c_str());
}

inline int get_int(const std::string& json, const std::string& key, int default_val = 0) {
    return get_int(json.c_str(), key.c_str(), default_val);
}

} // namespace json_utils
