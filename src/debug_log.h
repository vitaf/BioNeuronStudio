// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include <cstdio>
#include <cstdarg>
#include <ctime>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <unistd.h>
#include <sys/stat.h>

// Значения по умолчанию для ротации логов
#define LOG_DEFAULT_MAX_SIZE   (10 * 1024 * 1024)  // 10 MB
#define LOG_DEFAULT_MAX_FILES  5

struct LogContext {
    FILE*   file = nullptr;
    int     stderr_backup = -1;
    int     stdout_backup = -1;
    char    dir[512] = {};
    char    path[512] = {};
    int64_t max_size = LOG_DEFAULT_MAX_SIZE;
    int     max_files = LOG_DEFAULT_MAX_FILES;
    int64_t current_size = 0;
};

inline LogContext g_log_ctx;

// Создание директории для логов: ~/.BioNeuronStudio/logs/
inline void log_ensure_dir() {
    const char* home = getenv("HOME");
    if (!home || !home[0]) {
        snprintf(g_log_ctx.dir, sizeof(g_log_ctx.dir), ".");
        return;
    }
    snprintf(g_log_ctx.dir, sizeof(g_log_ctx.dir), "%s/.BioNeuronStudio", home);
    mkdir(g_log_ctx.dir, 0755);
    snprintf(g_log_ctx.dir, sizeof(g_log_ctx.dir), "%s/.BioNeuronStudio/logs", home);
    mkdir(g_log_ctx.dir, 0755);
}

// Ротация лог-файлов: studio.log → studio.log.1 → studio.log.2 → ...
inline void log_rotate() {
    // Удаляем самый старый файл
    char old_path[640];
    snprintf(old_path, sizeof(old_path), "%s.%d", g_log_ctx.path, g_log_ctx.max_files - 1);
    unlink(old_path);

    // Сдвигаем: .N → .N+1 (от старших к младшим)
    for (int i = g_log_ctx.max_files - 2; i >= 0; i--) {
        char src[640], dst[640];
        if (i == 0) {
            snprintf(src, sizeof(src), "%s", g_log_ctx.path);
        } else {
            snprintf(src, sizeof(src), "%s.%d", g_log_ctx.path, i);
        }
        snprintf(dst, sizeof(dst), "%s.%d", g_log_ctx.path, i + 1);
        rename(src, dst);
    }
}

// Открытие лог-файла заново (после ротации)
inline void log_reopen() {
    if (g_log_ctx.file) {
        fclose(g_log_ctx.file);
        g_log_ctx.file = nullptr;
    }
    g_log_ctx.file = fopen(g_log_ctx.path, "a");
    g_log_ctx.current_size = 0;
    if (g_log_ctx.file) {
        if (g_log_ctx.stdout_backup >= 0) {
            dup2(fileno(g_log_ctx.file), 1);
        }
        if (g_log_ctx.stderr_backup >= 0) {
            dup2(fileno(g_log_ctx.file), 2);
        }
    }
}

// Инициализация системы логирования.
// preserve_stdio: не перенаправлять stdout/stderr (нужно для MCP-режима).
inline void debug_log_init(int64_t max_size = LOG_DEFAULT_MAX_SIZE,
                           int max_files = LOG_DEFAULT_MAX_FILES,
                           bool preserve_stdio = false) {
    g_log_ctx.max_size = max_size;
    g_log_ctx.max_files = (max_files < 2) ? 2 : (max_files > 20 ? 20 : max_files);
    log_ensure_dir();
    snprintf(g_log_ctx.path, sizeof(g_log_ctx.path), "%s/studio.log", g_log_ctx.dir);

    // Текущий размер файла (если существует)
    struct stat st;
    if (stat(g_log_ctx.path, &st) == 0) {
        g_log_ctx.current_size = st.st_size;
    }

    g_log_ctx.file = fopen(g_log_ctx.path, "a");
    if (g_log_ctx.file) {
        time_t now = time(nullptr);
        fprintf(g_log_ctx.file, "=== BioNeuronStudio Debug Log === %s", ctime(&now));
        fflush(g_log_ctx.file);

        // Перенаправляем stdout и stderr в лог-файл (кроме MCP-режима)
        if (!preserve_stdio) {
            g_log_ctx.stdout_backup = dup(1);
            g_log_ctx.stderr_backup = dup(2);
            if (g_log_ctx.stdout_backup >= 0) {
                dup2(fileno(g_log_ctx.file), 1);
            }
            if (g_log_ctx.stderr_backup >= 0) {
                dup2(fileno(g_log_ctx.file), 2);
            }
        }
    }
}

// Закрытие системы логирования
inline void debug_log_close() {
    if (g_log_ctx.stdout_backup >= 0) {
        fflush(stdout);
        dup2(g_log_ctx.stdout_backup, 1);
        close(g_log_ctx.stdout_backup);
        g_log_ctx.stdout_backup = -1;
    }
    if (g_log_ctx.stderr_backup >= 0) {
        fflush(stderr);
        dup2(g_log_ctx.stderr_backup, 2);
        close(g_log_ctx.stderr_backup);
        g_log_ctx.stderr_backup = -1;
    }
    if (g_log_ctx.file) {
        fclose(g_log_ctx.file);
        g_log_ctx.file = nullptr;
    }
}

// Получить путь к директории логов (для отображения в UI)
inline const char* log_dir() { return g_log_ctx.dir; }

// Получить текущий размер лога
inline int64_t log_current_size() { return g_log_ctx.current_size; }

inline void log_update_settings(int64_t max_size, int max_files) {
    g_log_ctx.max_size = (max_size > 0) ? max_size : LOG_DEFAULT_MAX_SIZE;
    g_log_ctx.max_files = (max_files < 2) ? 2 : (max_files > 20 ? 20 : max_files);
}

// Вывод в реальную консоль (через сохранённый stdout), с переводом строки
inline void CONSOLE(const char* fmt, ...) {
    if (g_log_ctx.stdout_backup < 0) return;
    va_list ap;
    va_start(ap, fmt);
    vdprintf(g_log_ctx.stdout_backup, fmt, ap);
    va_end(ap);
    dprintf(g_log_ctx.stdout_backup, "\n");
}

// Безусловное логирование: LOG("info", "format", ...) → "[timestamp] [info] format"
inline void LOG(const char* level, const char* fmt, ...) {
    if (!g_log_ctx.file) return;

    // Проверка необходимости ротации
    if (g_log_ctx.current_size >= g_log_ctx.max_size && g_log_ctx.max_size > 0) {
        log_rotate();
        log_reopen();
    }

    // Unix-таймстемп и уровень важности
    time_t now = time(nullptr);
    int n = fprintf(g_log_ctx.file, "[%lld] [%s] ", (long long)now, level);

    va_list ap;
    va_start(ap, fmt);
    n += vfprintf(g_log_ctx.file, fmt, ap);
    va_end(ap);
    n += fprintf(g_log_ctx.file, "\n");
    fflush(g_log_ctx.file);

    if (n > 0) g_log_ctx.current_size += n;
}
