// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// drosophila_consolidation.h — гомеостаз и обучение дрозофилы через генную сеть.
// Регистрирует Drosophila-специфичные гены (id ≥ GENE_COUNT=68, разреженный пул) +
// правила + gene_to_mod (register_gene_rule/register_gene_mod_map, поверх
// gene_builtin_register()). Три контура (литература: Baines 2003, Davis 2005,
// Frank 2009, Günay 2015):
//   1) NMJ synaptic homeostasis — GluRIIA (постсинаптический) ↔ Wit/BMP (PHP);
//   2) интринсивный гомеостаз — cAMP/PKA → I_Na/I_Nap (para);
//   3) обучение mushroom body — rutabaga (AC) / dunce (PDE) → cAMP → dKCNQ.

#pragma once
#include "gene_interface.h"

// ── Гены дрозофилы (id ≥ GENE_COUNT=68 — свободный разреженный пул) ─────────
#define DGENE_DKCNQ    68   // dKCNQ (M-current K⁺) — обучение mushroom body (α/β-KC)
#define DGENE_DUNCE    69   // dunce — cAMP фосфодиэстераза (обучение, деградация cAMP)
#define DGENE_RUTABAGA 70   // rutabaga — Ca²⁺/CaM-аденилатциклаза (обучение, синтез cAMP)
#define DGENE_PKA      71   // PKA-C1 — cAMP-зависимая киназа (интринсивный гомеостаз Na)
#define DGENE_GLURIIA  72   // GluRIIA — постсинаптический NMJ-рецептор (synaptic homeostasis)
#define DGENE_WIT      73   // Wit — BMP-рецептор (пресинаптическая potentiation, PHP)

namespace DrosophilaConsolidation {

static GeneInput fin(uint8_t factor, float w) {
    GeneInput in{}; in.src_type = GENE_SRC_FACTOR; in.src_id = factor; in.weight = w; return in;
}
static GeneInput gin(uint16_t gene, float w) {
    GeneInput in{}; in.src_type = GENE_SRC_GENE; in.src_id = (uint8_t)gene; in.weight = w; return in;
}
static void add_rule(uint16_t gid, float rate, float offset, uint8_t n,
                     GeneInput i0 = {}, GeneInput i1 = {}, GeneInput i2 = {}) {
    GeneRule r{};
    r.gene_id = gid; r.rate = rate; r.offset = offset; r.n_inputs = n;
    r.inputs[0] = i0; r.inputs[1] = i1; r.inputs[2] = i2;
    register_gene_rule(&r);
}
static void add_mod(uint16_t mod, uint16_t g0, uint16_t g1, float w0, float w1, uint8_t n) {
    GeneModMap m{};
    m.mod_type = mod; m.n_genes = n;
    m.gene_ids[0] = g0; m.gene_ids[1] = g1;
    m.gene_weights[0] = w0; m.gene_weights[1] = w1;
    register_gene_mod_map(&m);
}

// Регистрация Drosophila-контура (вызывать после gene_builtin_register()).
inline void drosophila_gene_register() {
    // ── Обучение mushroom body: rutabaga (AC) / dunce (PDE) → cAMP ──
    add_rule(DGENE_RUTABAGA, 0.01f, 0.1f, 1, fin(GENE_FACTOR_PCREB, 0.5f));   // AC ← активность
    add_rule(DGENE_DUNCE,    0.01f, 0.3f, 0);                                 // PDE — конститутивный
    // dKCNQ (M-current) ← cAMP = rutabaga − dunce
    add_rule(DGENE_DKCNQ,    0.005f, 0.0f, 2, gin(DGENE_RUTABAGA, 0.5f), gin(DGENE_DUNCE, -0.4f));

    // ── Интринсивный гомеостаз: cAMP/PKA → I_Na/I_Nap (Baines 2003) ──
    add_rule(DGENE_PKA,      0.005f, 0.0f, 2, gin(DGENE_RUTABAGA, 0.6f), gin(DGENE_DUNCE, -0.4f));

    // ── NMJ synaptic homeostasis: GluRIIA ↔ Wit/BMP (PHP) ──
    add_rule(DGENE_GLURIIA,  0.005f, 0.2f, 1, fin(GENE_FACTOR_PCREB, 0.3f));  // GluRIIA ← активность
    add_rule(DGENE_WIT,      0.005f, 0.0f, 1, gin(DGENE_GLURIIA, 0.3f));      // BMP ← GluRIIA

    // ── gene_to_mod: гены → модификаторы дрозофилы ──
    // (gene_mod_map индексируется по ПЕРВОМУ гену → один ген = один модификатор)
    add_mod(MOD_GLURIIA,  DGENE_GLURIIA, 0, 1.0f, 0.0f, 1);   // NMJ рецептор
    add_mod(MOD_PARA_NA,  DGENE_PKA, 0, 1.0f, 0.0f, 1);       // интринсивный гомеостаз → NaT
    // dKCNQ (M-current) — модификатор ещё не создан (mod_type=0), маппинг отложен.
}

}  // namespace DrosophilaConsolidation
