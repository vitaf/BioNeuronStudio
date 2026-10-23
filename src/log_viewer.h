// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include <vector>
#include <string>
#include <cstdio>
#include <ctime>
#include <sys/stat.h>

struct LogViewer {
    std::vector<std::string> lines;
    std::string  file_path;
    int64_t      last_size = 0;
    bool         auto_scroll = true;
    size_t       max_lines = 500;

    void SetFile(const char* path) {
        file_path = path;
        last_size = 0;
        lines.clear();
        ReadAll();
    }

    void Refresh() {
        if (file_path.empty()) return;
        struct stat st;
        if (stat(file_path.c_str(), &st) != 0) return;
        if (st.st_size == last_size) return;

        if (st.st_size < last_size) {
            // Файл был ротирован или усечён — перечитываем
            lines.clear();
            last_size = 0;
        }

        FILE* f = fopen(file_path.c_str(), "rb");
        if (!f) return;

        if (last_size > 0) {
            fseeko(f, last_size, SEEK_SET);
        }

        char buf[4096];
        std::string pending;
        while (fgets(buf, sizeof(buf), f)) {
            pending += buf;
            // Обрабатываем накопленные строки
            while (true) {
                size_t nl = pending.find('\n');
                if (nl == std::string::npos) break;
                lines.push_back(pending.substr(0, nl));
                pending.erase(0, nl + 1);
            }
        }
        // Остаток без \n — тоже строка
        if (!pending.empty()) {
            lines.push_back(pending);
        }

        last_size = ftello(f);
        fclose(f);

        // Обрезаем старые строки
        while (lines.size() > max_lines) {
            lines.erase(lines.begin());
        }
    }

    void ReadAll() {
        lines.clear();
        last_size = 0;
        if (file_path.empty()) return;

        struct stat st;
        if (stat(file_path.c_str(), &st) != 0) return;
        last_size = st.st_size;
        if (last_size == 0) return;

        // Читаем только последние max_lines строк (с конца файла)
        FILE* f = fopen(file_path.c_str(), "rb");
        if (!f) return;

        // Начинаем с конца, идём назад
        int64_t pos = last_size;
        int line_count = 0;
        char buf[4096];

        while (pos > 0 && line_count <= (int)max_lines) {
            int64_t chunk = (pos > 4096) ? 4096 : pos;
            pos -= chunk;
            fseeko(f, pos, SEEK_SET);
            size_t n = fread(buf, 1, (size_t)chunk, f);
            for (int64_t i = (int64_t)n - 1; i >= 0; i--) {
                if (buf[i] == '\n') line_count++;
                if (line_count > (int)max_lines) {
                    pos += i + 1; // начало первой нужной строки
                    break;
                }
            }
        }

        // Читаем от pos до конца
        fseeko(f, pos, SEEK_SET);
        std::string pending;
        char rbuf[4096];
        while (fgets(rbuf, sizeof(rbuf), f)) {
            pending += rbuf;
            while (true) {
                size_t nl = pending.find('\n');
                if (nl == std::string::npos) break;
                lines.push_back(pending.substr(0, nl));
                pending.erase(0, nl + 1);
            }
        }
        if (!pending.empty()) lines.push_back(pending);

        fclose(f);

        while (lines.size() > max_lines)
            lines.erase(lines.begin());
    }

    void Clear() {
        lines.clear();
        last_size = 0;
    }
};
