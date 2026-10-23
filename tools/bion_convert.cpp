// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// bion_convert.cpp — утилита пересохранения .bion в актуальную версию формата.
// Загружает файл (Core мигрирует v3..v9 → текущую версию в памяти) и сохраняет
// обратно (bion_save пишет текущую BION_VERSION). Атомарно: tmp + rename.

#include "simulation_core_api.h"
#include <cstdio>
#include <cstring>

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: bion_convert file.bion [file2.bion ...]\n");
        return 1;
    }
    int ok = 0, fail = 0;
    for (int i = 1; i < argc; i++) {
        CoreData d = core_load_bion(argv[i]);
        if (!d) {
            fprintf(stderr, "FAIL load: %s\n", argv[i]);
            fail++;
            continue;
        }
        char tmp[1024];
        snprintf(tmp, sizeof(tmp), "%s.v10tmp", argv[i]);
        int r = core_save_bion(tmp, d);
        core_unload_bion(d);
        if (r == 0) {
            if (rename(tmp, argv[i]) == 0) {
                printf("OK: %s\n", argv[i]);
                ok++;
            } else {
                fprintf(stderr, "FAIL rename: %s\n", argv[i]);
                remove(tmp);
                fail++;
            }
        } else {
            fprintf(stderr, "FAIL save (r=%d): %s\n", r, argv[i]);
            remove(tmp);
            fail++;
        }
    }
    printf("done: %d ok, %d fail\n", ok, fail);
    return fail ? 1 : 0;
}
