// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include <cstdint>

struct SemVer {
    int major = 0;
    int minor = 0;
    int patch = 0;
};

// Парсит "0.34.1" → {0, 34, 1}. При ошибке возвращает {0,0,0}.
inline SemVer ParseSemVer(const char* str) {
    SemVer v;
    if (!str) return v;
    int n = 0;
    // Отсекаем '-' (pre-release) если есть
    for (const char* p = str; *p; p++) {
        if (*p == '-') break;
        if (*p >= '0' && *p <= '9') {
            if (n == 0)      v.major = v.major * 10 + (*p - '0');
            else if (n == 1) v.minor = v.minor * 10 + (*p - '0');
            else if (n == 2) v.patch = v.patch * 10 + (*p - '0');
        } else if (*p == '.') {
            n++;
            if (n > 2) break;
        }
    }
    return v;
}

// True если candidate новее current
inline bool IsNewer(const SemVer& candidate, const SemVer& current) {
    if (candidate.major != current.major) return candidate.major > current.major;
    if (candidate.minor != current.minor) return candidate.minor > current.minor;
    return candidate.patch > current.patch;
}
