// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// drosophila_gene_map.h — маппинг ортологов: человеческие гены (GENE_*, Core) →
// дрозофильные ортологи (ген + модификатор MOD_*). Декларативная таблица фазы 5.
// Источник: PLAN_drosophila.md (таблица ортологов); гены дрозофилы: para/Shab/Shal/Shaker/Shaw/dKCNQ/Irk/Ca-alpha1T/slo.

#pragma once
#include <cstdint>

namespace Drosophila {

struct OrthologEntry {
    uint16_t human_gene;      // GENE_* из Core types.h (0..67)
    const char* human_name;   // символ человека (SCN1A, KCND2, ...)
    const char* drosophila_gene;  // ортолог дрозофилы (para, Shab, Shal, ...)
    uint16_t mod_type;        // MOD_* из Core (0 = модификатор ещё не создан)
    const char* note;         // «1:1», «N:1», «много:много»
};

// Маппинг ортологов (полный, как в PLAN_drosophila.md). mod_type=0 — модификатор
// ещё не реализован (Kf/KA/Ca-KCa — Günay 2015 их не использует, см. фазу 2).
inline const OrthologEntry* ortholog_table(int* out_count) {
    static const OrthologEntry t[] = {
        // ── Натриевые (вся семья NaV → para) ──
        { 26, "SCN1A",  "para",        217, "N:1 (вся семья NaV → para)" },   // MOD_PARA_NA
        // ── Калиевые ──
        { 27, "KCND2",  "Shal",        0,   "1:1 (A-type, не создан)" },
        { 0,  "KCNA",   "Shaker",      0,   "1:1 (fast Kf, не создан)" },
        { 0,  "KCNC",   "Shaw",        0,   "1:1 (Kv3, не создан)" },
        { 0,  "KCNB",   "Shab",        218, "1:1 (Ks, создан)" },             // MOD_SHAB
        { 28, "KCNQ2",  "dKCNQ",       0,   "5:1 (M-current, не создан)" },
        { 33, "KCNJ2",  "Irk",         0,   "1:3 (Kir, не создан)" },
        { 0,  "KCNH",   "eag",         223, "1:1 (ether-a-go-go, создан)" },  // MOD_EAG
        // ── Кальциевые ──
        { 30, "CACNA1G","Ca-alpha1T",  0,   "1:1 (T-type, не создан)" },
        // ── Кальций-активируемый K ──
        { 0,  "KCNMA1", "slo",         104, "1:1 (BK, создан)" },             // MOD_BK_CHANNEL
        // ── Утечка K ──
        { 0,  "KCNK2",  "ORK1",        0,   "много:много (нет 1:1)" },
    };
    *out_count = (int)(sizeof(t) / sizeof(t[0]));
    return t;
}

// Найти ортолога по человеческому гену (GENE_*). Возвращает nullptr если нет.
inline const OrthologEntry* find_ortholog(uint16_t human_gene) {
    int n = 0;
    const OrthologEntry* t = ortholog_table(&n);
    for (int i = 0; i < n; i++) if (t[i].human_gene == human_gene) return &t[i];
    return nullptr;
}

}  // namespace Drosophila
