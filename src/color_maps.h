// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"

// ── V_m → Цвет (heatmap) ─────────────────────────────────────────────────
// Синий (< -80) → Голубой (-80..-60) → Белый (-60..-40) →
// Жёлтый (-40..-20) → Оранжевый (-20..0) → Красный (> 0)
Color VmToColor(float V_m);

// ── Концентрация иона → Цвет ─────────────────────────────────────────────
// Зелёный (низкая) → Жёлтый (норма) → Красный (высокая)
Color IonToColor(float conc, float min_conc, float max_conc);

// ── Концентрация нейромедиатора → Цвет ──────────────────────────────────
Color NtToColor(float conc, float max_conc);

// ── Цвет сегмента по визуальному режиму ──────────────────────────────────
Color GetSegmentColor(const SegmentSnapshot& seg, VisualMode mode,
                      int selected_ion, int selected_nt);  // устаревшая, для обратной совместимости

// Новая версия с поддержкой множественного выбора ионов/NT
Color GetSegmentColorMulti(const SegmentSnapshot& seg, const NetworkModel& model);

// ── Базовые цвета для ионов и нейромедиаторов ──────────────────────────────
Color IonBaseColor(int idx);
Color NtBaseColor(int idx);

// ── Базовые цвета для типов сегментов (структурный режим) ────────────────
Color SegmentTypeColor(SegmentType t);

// ── Подсветка активности по V_m (замена бинарного спайк-чекера) ─────────
// Дискретные band-ы с шагом step_mv, от -80mV (синий) до +40mV (пурпурный)
Color GetActivityColor(float V_m, float step_mv);

// Смешивает базовый цвет сегмента с цветом активности.
// source=Vm: blend=0 в покое (-70mV), blend=1 при деполяризации (-30mV+)
// source=dVdt: dV=V_m-prev_V_m, 0mV/тик=без изменений, >10mV/тик=фронт волны
Color ApplyActivityToBase(Color base, float V_m, float prev_V_m,
                          float step_mv, ActivitySource source);
