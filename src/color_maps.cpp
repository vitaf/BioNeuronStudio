// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "color_maps.h"
#include <cmath>
#include <algorithm>

// ── Вспомогательная: линейная интерполяция ───────────────────────────────
static float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

static Color lerp_color(Color a, Color b, float t) {
    return { lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t), 1.0f };
}

// ── V_m → Цвет ───────────────────────────────────────────────────────────
Color VmToColor(float V_m) {
    // Границы (мВ): -80, -60, -40, -20, 0
    if (V_m <= -80.0f) return { 0.0f, 0.0f, 1.0f, 1.0f };   // Синий
    if (V_m <= -60.0f) {  // -80..-60: синий → голубой
        float t = (V_m + 80.0f) / 20.0f;
        return lerp_color({0,0,1}, {0,1,1}, t);
    }
    if (V_m <= -40.0f) {  // -60..-40: голубой → белый
        float t = (V_m + 60.0f) / 20.0f;
        return lerp_color({0,1,1}, {1,1,1}, t);
    }
    if (V_m <= -20.0f) {  // -40..-20: белый → жёлтый
        float t = (V_m + 40.0f) / 20.0f;
        return lerp_color({1,1,1}, {1,1,0}, t);
    }
    if (V_m <= 0.0f) {    // -20..0: жёлтый → оранжевый
        float t = (V_m + 20.0f) / 20.0f;
        return lerp_color({1,1,0}, {1,0.5f,0}, t);
    }
    // > 0: оранжевый → красный (ограничиваем сверху +40 мВ)
    float t = std::min(V_m / 40.0f, 1.0f);
    return lerp_color({1,0.5f,0}, {1,0,0}, t);
}

// ── Ион → Цвет ───────────────────────────────────────────────────────────
Color IonToColor(float conc, float min_conc, float max_conc) {
    float range = max_conc - min_conc;
    if (range <= 0.0f) return { 0.0f, 1.0f, 0.0f, 1.0f };  // Зелёный по умолчанию

    float t = (conc - min_conc) / range;
    t = std::clamp(t, 0.0f, 1.0f);

    if (t < 0.5f) {
        // Зелёный → Жёлтый
        return lerp_color({0,1,0}, {1,1,0}, t * 2.0f);
    } else {
        // Жёлтый → Красный
        return lerp_color({1,1,0}, {1,0,0}, (t - 0.5f) * 2.0f);
    }
}

// ── Нейромедиатор → Цвет ────────────────────────────────────────────────
Color NtToColor(float conc, float max_conc) {
    float t = (max_conc > 0.0f) ? std::clamp(conc / max_conc, 0.0f, 1.0f) : 0.0f;
    // Зелёный → Жёлтый → Красный
    if (t < 0.5f)
        return lerp_color({0,1,0}, {1,1,0}, t * 2.0f);
    else
        return lerp_color({1,1,0}, {1,0,0}, (t - 0.5f) * 2.0f);
}

// ── Цвет типа сегмента (структурный режим) ───────────────────────────────
Color SegmentTypeColor(SegmentType t) {
    switch (t) {
        case SegmentType::DENDRITE:    return { 0.2f, 0.4f, 1.0f, 1.0f }; // Синий
        case SegmentType::SOMA:        return { 1.0f, 0.2f, 0.2f, 1.0f }; // Красный
        case SegmentType::AXON:        return { 1.0f, 0.9f, 0.1f, 1.0f }; // Жёлтый
        case SegmentType::PRESYNAPSE:  return { 0.1f, 0.9f, 0.3f, 1.0f }; // Зелёный
        case SegmentType::POSTSYNAPSE: return { 0.7f, 0.2f, 0.9f, 1.0f }; // Фиолетовый
        case SegmentType::NECK:        return { 1.0f, 0.55f, 0.3f, 1.0f }; // Оранжевый (перешеек)
    }
    return { 0.5f, 0.5f, 0.5f, 1.0f };
}

// ── Основные функции выбора цвета ────────────────────────────────────────
Color GetSegmentColor(const SegmentSnapshot& seg, VisualMode mode,
                      int selected_ion, int selected_nt) {
    switch (mode) {
        case VisualMode::VIS_STRUCTURAL:
            return SegmentTypeColor(seg.type);

        case VisualMode::VIS_VM_HEATMAP:
            return VmToColor(seg.V_m);

        case VisualMode::VIS_ION_NA:
        case VisualMode::VIS_ION_K:
        case VisualMode::VIS_ION_CA:
        case VisualMode::VIS_ION_CL:
        case VisualMode::VIS_ION_MG: {
            int idx = static_cast<int>(mode) - static_cast<int>(VisualMode::VIS_ION_NA);
            if (idx >= 0 && idx < ION_COUNT) {
                static float mins[ION_COUNT] = { 5.0f, 80.0f, 0.0001f, 5.0f, 0.0f };
                static float maxs[ION_COUNT] = { 150.0f, 160.0f, 0.001f, 130.0f, 2.0f };
                return IonToColor(seg.intra_ions[idx], mins[idx], maxs[idx]);
            }
            return {0.5f, 0.5f, 0.5f, 1.0f};
        }

        case VisualMode::VIS_NT_GLUTAMATE ... VisualMode::VIS_NT_MELATONIN: {
            int idx = static_cast<int>(mode) - static_cast<int>(VisualMode::VIS_NT_GLUTAMATE);
            if (idx >= 0 && idx < NT_COUNT) {
                return NtToColor(seg.neurotransmitters[idx], 1.0f);
            }
            return {0.5f, 0.5f, 0.5f, 1.0f};
        }

        case VisualMode::VIS_MODIFIER_DENSITY:
            return {0.5f, 0.5f, 0.5f, 1.0f};  // handled in GetSegmentColorMulti
    }
    return {0.5f, 0.5f, 0.5f, 1.0f};
}

// Цвета для ионов (различимые)
Color IonBaseColor(int idx) {
    static Color cols[ION_COUNT] = {
        {1.0f, 0.4f, 0.0f, 1.0f},  // Na⁺ — оранжевый
        {0.4f, 0.2f, 1.0f, 1.0f},  // K⁺  — фиолетовый
        {0.0f, 1.0f, 0.4f, 1.0f},  // Ca²⁺ — зелёный
        {0.2f, 0.8f, 1.0f, 1.0f},  // Cl⁻  — голубой
        {0.8f, 0.2f, 0.6f, 1.0f},  // Mg²⁺ — розовый
    };
    return (idx >= 0 && idx < ION_COUNT) ? cols[idx] : Color{0.5f,0.5f,0.5f,1.0f};
}

Color NtBaseColor(int idx) {
    static Color cols[NT_COUNT] = {
        {1.0f,0.3f,0.0f,1}, {0.3f,0.3f,1.0f,1}, {1.0f,0.6f,0.0f,1}, {1.0f,0.8f,0.2f,1},
        {0.0f,1.0f,0.0f,1}, {0.5f,0.0f,1.0f,1}, {1.0f,0.0f,0.0f,1}, {0.5f,0.8f,0.0f,1},
        {0.0f,1.0f,1.0f,1}, {1.0f,0.0f,0.8f,1}, {0.8f,0.8f,0.0f,1}, {0.0f,0.5f,1.0f,1},
        {0.7f,0.7f,0.7f,1}, {0.3f,0.7f,0.3f,1},  // Mg²⁺ (серый), Никотин (зелёный)
    };
    return (idx >= 0 && idx < NT_COUNT) ? cols[idx] : Color{0.5f,0.5f,0.5f,1.0f};
}

// Множественный выбор: блендинг цветов ионов
static Color BlendIonColors(const SegmentSnapshot& seg, const bool show_ions[ION_COUNT]) {
    float mins[ION_COUNT] = { 5.0f, 80.0f, 0.0001f, 5.0f, 0.0f };
    float maxs[ION_COUNT] = { 150.0f, 160.0f, 0.001f, 130.0f, 2.0f };

    Color result = {0, 0, 0, 1};
    float total_weight = 0;
    for (int i = 0; i < ION_COUNT; i++) {
        if (show_ions[i]) {
            float range = maxs[i] - mins[i];
            float t = (range > 0) ? std::clamp((seg.intra_ions[i] - mins[i]) / range, 0.0f, 1.0f) : 0.5f;
            Color c = IonBaseColor(i);
            result.r += c.r * t;
            result.g += c.g * t;
            result.b += c.b * t;
            total_weight += t;
        }
    }
    if (total_weight > 0.001f) {
        result.r /= total_weight;
        result.g /= total_weight;
        result.b /= total_weight;
        return result;
    }
    return SegmentTypeColor(seg.type);
}

// Множественный выбор: блендинг цветов нейромедиаторов
static Color BlendNtColors(const SegmentSnapshot& seg, const bool show_nts[NT_COUNT]) {
    Color result = {0, 0, 0, 1};
    float total_weight = 0;
    for (int i = 0; i < NT_COUNT; i++) {
        if (show_nts[i]) {
            float t = std::clamp(seg.neurotransmitters[i], 0.0f, 1.0f);
            Color c = NtBaseColor(i);
            result.r += c.r * t;
            result.g += c.g * t;
            result.b += c.b * t;
            total_weight += t;
        }
    }
    if (total_weight > 0.001f) {
        result.r /= total_weight;
        result.g /= total_weight;
        result.b /= total_weight;
        return result;
    }
    return SegmentTypeColor(seg.type);
}

static bool has_modifier(const SegmentSnapshot& seg, ModifierType mt) {
    for (int i = 0; i < seg.modifier_count && i < MAX_MODIFIERS_PER_SEGMENT; i++)
        if (seg.modifiers[i].mod_type() == mt) return true;
    return false;
}

Color GetSegmentColorMulti(const SegmentSnapshot& seg, const NetworkModel& model) {
    // Глия — отдельный цвет (бирюзовый), всегда отличима от нейронов
    if (seg.neuron_id == 0xFFFFFFFF)
        return {0.1f, 0.9f, 0.8f, 1.0f};  // яркий бирюзовый — видно на тёмном фоне

    bool myelinated = has_modifier(seg, ModifierType::MOD_MYELIN);

    // Приоритет: modifier density > V_m heatmap > ионы > нейромедиаторы > структурный
    if (model.visual_mode == VisualMode::VIS_MODIFIER_DENSITY) {
        uint8_t mt = model.heatmap_modifier_type;
        for (int i = 0; i < seg.modifier_count && i < MAX_MODIFIERS_PER_SEGMENT; i++) {
            if ((uint8_t)seg.modifiers[i].mod_type() == mt) {
                float t = seg.modifiers[i].density;  // 0..1
                // Синий (0) → зелёный (0.5) → красный (1)
                Color c;
                if (t < 0.5f) { c.r = 0; c.g = t * 2.0f; c.b = 1.0f - t * 2.0f; }
                else { c.r = (t - 0.5f) * 2.0f; c.g = 1.0f - (t - 0.5f) * 2.0f; c.b = 0; }
                c.a = 1.0f;
                return c;
            }
        }
        return {0.15f, 0.15f, 0.15f, 1.0f};  // нет модификатора — тёмно-серый
    }

    if (model.show_vm_heatmap) {
        Color c = VmToColor(seg.V_m);
        // Миелинизированные аксоны светятся ярче — видно проведение сигнала
        if (myelinated && seg.type == SegmentType::AXON) {
            c.r = fminf(1.0f, c.r * 1.3f);
            c.g = fminf(1.0f, c.g * 1.3f);
            c.b = fminf(1.0f, c.b * 1.3f);
        }
        return c;
    }

    bool any_ion = false;
    for (int i = 0; i < ION_COUNT; i++) if (model.show_ions[i]) any_ion = true;
    if (any_ion) {
        Color c = BlendIonColors(seg, model.show_ions);
        if (myelinated && seg.type == SegmentType::AXON) {
            c.r = fminf(1.0f, c.r * 1.2f);
            c.g = fminf(1.0f, c.g * 1.2f);
            c.b = fminf(1.0f, c.b * 1.2f);
        }
        return c;
    }

    bool any_nt = false;
    for (int i = 0; i < NT_COUNT; i++) if (model.show_nts[i]) any_nt = true;
    if (any_nt) {
        return BlendNtColors(seg, model.show_nts);
    }

    // В структурном режиме миелинизированные аксоны — беловатые
    Color c = SegmentTypeColor(seg.type);
    if (myelinated && seg.type == SegmentType::AXON) {
        c.r = fminf(1.0f, c.r * 0.7f + 0.3f);
        c.g = fminf(1.0f, c.g * 0.7f + 0.3f);
        c.b = fminf(1.0f, c.b * 0.7f + 0.3f);
    }
    return c;
}

// ── Подсветка активности по V_m (дискретные band-ы) ─────────────────────
Color GetActivityColor(float V_m, float step_mv) {
    if (step_mv <= 0.0f) step_mv = 5.0f;

    // Квантуем до центра band-а
    float band = roundf(V_m / step_mv) * step_mv;

    // Диапазон -80..+40 mV → нормализация [0, 1]
    float t = (band + 80.0f) / 120.0f;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;

    // Палитра: синий→циан→зелёный→жёлтый→оранжевый→красный→пурпурный
    if      (band < -70.0f) return {0.15f, 0.25f, 0.85f}; // тёмно-синий
    else if (band < -60.0f) return {0.20f, 0.55f, 1.00f}; // синий
    else if (band < -50.0f) return {0.20f, 0.80f, 0.90f}; // циан
    else if (band < -40.0f) return {0.25f, 0.95f, 0.40f}; // зелёный
    else if (band < -30.0f) return {0.80f, 1.00f, 0.15f}; // жёлтый
    else if (band < -20.0f) return {1.00f, 0.65f, 0.05f}; // оранжевый
    else if (band < -10.0f) return {1.00f, 0.25f, 0.05f}; // красный
    else if (band <   0.0f) return {1.00f, 0.05f, 0.10f}; // ярко-красный
    else                    return {1.00f, 0.00f, 0.40f}; // пурпурный (сильный спайк)
}

Color ApplyActivityToBase(Color base, float V_m, float prev_V_m,
                          float step_mv, ActivitySource source) {
    if (source == ActivitySource::dVdt) {
        float dV = V_m - prev_V_m;

        // Порог чувствительности: игнорируем шум < 0.5 mV/тик
        if (fabsf(dV) < 0.5f) return base;

        // Нормализация: 0..15 mV/тик → blend 0..1
        float blend = fabsf(dV) / 15.0f;
        if (blend > 1.0f) blend = 1.0f;

        // Деполяризация (dV>0): тёплые тона (жёлтый→оранжевый→красный)
        // Реполяризация (dV<0): холодные тона (циан→синий)
        Color act;
        if (dV > 0.0f) {
            if      (blend < 0.33f) act = {1.00f, 0.85f, 0.10f}; // жёлтый
            else if (blend < 0.66f) act = {1.00f, 0.45f, 0.05f}; // оранжевый
            else                    act = {1.00f, 0.05f, 0.05f}; // красный
        } else {
            if      (blend < 0.33f) act = {0.20f, 0.80f, 1.00f}; // голубой
            else if (blend < 0.66f) act = {0.10f, 0.50f, 1.00f}; // синий
            else                    act = {0.05f, 0.10f, 0.90f}; // тёмно-синий
        }

        return {
            base.r * (1.0f - blend) + act.r * blend,
            base.g * (1.0f - blend) + act.g * blend,
            base.b * (1.0f - blend) + act.b * blend,
            1.0f
        };
    }

    // Режим V_m: blend от 0 (гиперполяризация) до 1 (спайк)
    // Расширенный диапазон для лучшей видимости подпороговой активности
    Color act = GetActivityColor(V_m, step_mv);
    float blend = (V_m + 75.0f) / 35.0f;
    if (blend < 0.0f) blend = 0.0f;
    if (blend > 1.0f) blend = 1.0f;

    return {
        base.r * (1.0f - blend) + act.r * blend,
        base.g * (1.0f - blend) + act.g * blend,
        base.b * (1.0f - blend) + act.b * blend,
        1.0f
    };
}
