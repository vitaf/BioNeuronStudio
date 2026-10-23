// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// ── BioNeuronStudio — точка входа ───────────────────────────────────────
#include "app.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <malloc.h>

int main(int argc, char** argv) {
    // ── Настройка glibc-аллокатора ДО любых аллокаций ──────────────────
    mallopt(M_ARENA_MAX, 2);               // макс. 2 арены (не 8×cores)
    mallopt(M_TRIM_THRESHOLD, 128*1024);   // возвращать память агрессивнее

    bool mcp_mode = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--mcp") == 0) {
            mcp_mode = true;
        }
    }

    {
        Application app;

        if (mcp_mode) app.setMcpMode(true);

        if (!app.Init()) {
            fprintf(stderr, "[FATAL] Не удалось инициализировать приложение\n");
            return EXIT_FAILURE;
        }

        app.Run();
        // Shutdown вызывается в деструкторе ~Application() при выходе из блока
    }

    // _exit(0) пропускает багнутые Intel OpenCL atexit-обработчики
    // (double free or corruption в CPUDetect::Deleter::~Deleter).
    // Все ресурсы уже освобождены в Shutdown().
    _exit(0);
}
