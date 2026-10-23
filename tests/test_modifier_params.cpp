// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// Тесты modifier_params.cpp: целостность таблицы параметров модификаторов
#include <gtest/gtest.h>
#include "data_model.h"

// ═══════════════════════════════════════════════════════════════
// GetModifierParamDesc для каждого типа 0-79 возвращает валидный указатель или nullptr
// ═══════════════════════════════════════════════════════════════
TEST(ModifierParams, AllTypesReturnValidOrNull) {
    // Типы где ожидается таблица: все системные (0-79)
    // Таблица должна быть не-nullptr для всех 80 типов, или nullptr для типов без параметров
    for (int i = 0; i < 80; i++) {
        const auto* desc = GetModifierParamDesc((uint8_t)i);
        // Все системные типы имеют записи в таблице
        EXPECT_NE(desc, nullptr) << "Type " << i << " has no entry in kModifierParams";
        if (desc) {
            // param_count должен быть в разумных пределах
            EXPECT_LE(desc->param_count, 6) << "Type " << i << ": param_count exceeds MAX";
            // active_vars + param_count не должно превышать 7 (MAX_STATE_VARS - 1, state[7] reserved)
            EXPECT_LE(desc->active_vars + desc->param_count, 7)
                << "Type " << i << ": active_vars(" << (int)desc->active_vars
                << ") + param_count(" << (int)desc->param_count << ") exceeds state[7]";
        }
    }
}

// ═══════════════════════════════════════════════════════════════
// Для каждого типа: имена параметров непустые и юниты непустые
// ═══════════════════════════════════════════════════════════════
TEST(ModifierParams, ParamNamesAndUnitsNotEmpty) {
    for (int i = 0; i < 80; i++) {
        const auto* desc = GetModifierParamDesc((uint8_t)i);
        if (!desc) continue;

        for (int p = 0; p < desc->param_count; p++) {
            EXPECT_NE(desc->params[p].name, nullptr)
                << "Type " << i << " param " << p << " name is null";
            EXPECT_NE(desc->params[p].unit, nullptr)
                << "Type " << i << " param " << p << " unit is null";

            if (desc->params[p].name) {
                EXPECT_GT(strlen(desc->params[p].name), 0u)
                    << "Type " << i << " param " << p << " name is empty";
            }
            if (desc->params[p].unit) {
                EXPECT_GT(strlen(desc->params[p].unit), 0u)
                    << "Type " << i << " param " << p << " unit is empty";
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════
// Параметры: def в пределах [min, max], min < max
// ═══════════════════════════════════════════════════════════════
TEST(ModifierParams, ParamDefaultsInRange) {
    for (int i = 0; i < 80; i++) {
        const auto* desc = GetModifierParamDesc((uint8_t)i);
        if (!desc) continue;

        for (int p = 0; p < desc->param_count; p++) {
            const auto& param = desc->params[p];
            EXPECT_LT(param.min, param.max)
                << "Type " << i << " param " << p << ": min >= max";
            EXPECT_GE(param.def, param.min)
                << "Type " << i << " param " << p << " '" << param.name << "': def < min";
            EXPECT_LE(param.def, param.max)
                << "Type " << i << " param " << p << " '" << param.name << "': def > max";
        }
    }
}

// ═══════════════════════════════════════════════════════════════
// Типы 80+ возвращают nullptr (не-системные)
// ═══════════════════════════════════════════════════════════════
TEST(ModifierParams, PluginTypesReturnNull) {
    for (int i = 87; i < 128; i++) {  // 0-86 = built-in, 87+ = plugin
        EXPECT_EQ(GetModifierParamDesc((uint8_t)i), nullptr)
            << "Type " << i << " should return nullptr (plugin-only)";
    }
}

// ═══════════════════════════════════════════════════════════════
// Проверка documented-типов с известными active_vars
// ═══════════════════════════════════════════════════════════════
TEST(ModifierParams, KnownActiveVars) {
    // Тип 0: Na/K HH — 3 гейтинга (m, h, n)
    EXPECT_EQ(GetModifierParamDesc(0)->active_vars, 3);
    // Тип 7: Na/K-АТФаза — 2 гейтинга
    EXPECT_EQ(GetModifierParamDesc(7)->active_vars, 2);
    // Тип 8: AMPA — 1 гейтинг (r — receptor activation)
    EXPECT_EQ(GetModifierParamDesc(8)->active_vars, 1);
    // Тип 9: NMDA — 1 гейтинг (r, Mg_block вычисляется inline из V_m)
    EXPECT_EQ(GetModifierParamDesc(9)->active_vars, 1);
    // Тип 63: MoradiFull NMDA — 5 гейтингов
    EXPECT_EQ(GetModifierParamDesc(63)->active_vars, 5);
    // Тип 75: MsnNMDAR — 5 гейтингов
    EXPECT_EQ(GetModifierParamDesc(75)->active_vars, 5);
    // Тип 76: MsnAMPAR — 2 гейтинга
    EXPECT_EQ(GetModifierParamDesc(76)->active_vars, 2);
    // Тип 77: SomaATP — 1 гейтинг (NADH)
    EXPECT_EQ(GetModifierParamDesc(77)->active_vars, 1);
    // Тип 78: SomaThermal — 1 гейтинг (heat_stress)
    EXPECT_EQ(GetModifierParamDesc(78)->active_vars, 1);
    // Тип 79: CREB — 3 гейтинга (pCREB, late, struct_pl)
    EXPECT_EQ(GetModifierParamDesc(79)->active_vars, 3);
}

// ═══════════════════════════════════════════════════════════════
// Gi/o типы (17-40): унифицированные параметры EC50, g_GIRK, tau_act
// ═══════════════════════════════════════════════════════════════
TEST(ModifierParams, GiOTypesHaveCommonParams) {
    for (int i = 17; i <= 40; i++) {
        const auto* desc = GetModifierParamDesc((uint8_t)i);
        ASSERT_NE(desc, nullptr) << "Gi/o type " << i << " has no entry";
        EXPECT_GE(desc->param_count, 2) << "Gi/o type " << i << " should have >=2 params";
        // Первый параметр — обычно EC50
        EXPECT_NE(desc->params[0].name, nullptr);
    }
}

// ═══════════════════════════════════════════════════════════════
// Gs типы (41-51): унифицированные параметры EC50, g_K_red, tau_act
// ═══════════════════════════════════════════════════════════════
TEST(ModifierParams, GsTypesHaveCommonParams) {
    for (int i = 41; i <= 51; i++) {
        const auto* desc = GetModifierParamDesc((uint8_t)i);
        ASSERT_NE(desc, nullptr) << "Gs type " << i << " has no entry";
        EXPECT_GE(desc->param_count, 2) << "Gs type " << i << " should have >=2 params";
    }
}

// ═══════════════════════════════════════════════════════════════
// Gq/11 типы (52-62): унифицированные параметры EC50, Ca_mob, tau_act
// ═══════════════════════════════════════════════════════════════
TEST(ModifierParams, GqTypesHaveCommonParams) {
    for (int i = 52; i <= 62; i++) {
        const auto* desc = GetModifierParamDesc((uint8_t)i);
        ASSERT_NE(desc, nullptr) << "Gq type " << i << " has no entry";
        EXPECT_GE(desc->param_count, 2) << "Gq type " << i << " should have >=2 params";
    }
}
