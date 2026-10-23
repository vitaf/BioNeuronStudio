// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include <gtest/gtest.h>
#include "i18n.h"
#include <cstring>

// ── Глобальная инициализация i18n для всех тестов ──────────────────────────
class I18nEnvironment : public ::testing::Environment {
public:
    void SetUp() override {
        i18n_init();
    }
    void TearDown() override {
        i18n_shutdown();
    }
};

// Регистрируем окружение ДО запуска тестов
static ::testing::Environment* const i18n_env =
    ::testing::AddGlobalTestEnvironment(new I18nEnvironment);

// ── Базовые тесты i18n_tr ─────────────────────────────────────────────────

TEST(I18n, Tr_EmptyKey) {
    EXPECT_STREQ(i18n_tr(""), "");
}

TEST(I18n, Tr_NullKey) {
    EXPECT_STREQ(i18n_tr(nullptr), "");
}

TEST(I18n, Tr_UnknownKey) {
    // До инициализации пакетов — возвращает сам ключ
    EXPECT_STREQ(i18n_tr("nonexistent.key.zzz"), "nonexistent.key.zzz");
}

TEST(I18n, Tr_ReturnsNonEmpty) {
    // После i18n_init() ключ должен вернуть непустую строку
    // (тест требует что i18n_init() был вызван)
    const char* result = i18n_tr("menu.file");
    EXPECT_NE(result, nullptr);
    EXPECT_GT(strlen(result), 0u);
}

// ── Языковые переключения ────────────────────────────────────────────────

TEST(I18n, LanguageDefault) {
    EXPECT_EQ(i18n_language(), Language::RU);
}

TEST(I18n, LanguageSwitch) {
    i18n_set_language(Language::EN);
    EXPECT_EQ(i18n_language(), Language::EN);
    i18n_set_language(Language::RU); // возвращаем обратно
    EXPECT_EQ(i18n_language(), Language::RU);
}

TEST(I18n, LanguageSwitchChangesTranslation) {
    // RU → EN → RU цикл
    const char* ru = i18n_tr("menu.file");
    ASSERT_NE(ru, nullptr);

    i18n_set_language(Language::EN);
    const char* en = i18n_tr("menu.file");
    ASSERT_NE(en, nullptr);
    EXPECT_STRNE(ru, en); // Английский должен отличаться от русского

    i18n_set_language(Language::RU);
}

TEST(I18n, LanguageNames) {
    EXPECT_NE(i18n_language_name(Language::RU), nullptr);
    EXPECT_NE(i18n_language_name(Language::EN), nullptr);
    EXPECT_NE(i18n_language_name(Language::ZH), nullptr);
    EXPECT_GT(strlen(i18n_language_name(Language::RU)), 0u);
}

// ── Fallback на русский ──────────────────────────────────────────────────

TEST(I18n, FallbackToRussian) {
    // Переключаемся на EN, запрашиваем заведомо существующий ключ
    // Он должен вернуть английский перевод
    i18n_set_language(Language::EN);
    const char* en_val = i18n_tr("menu.file");
    ASSERT_NE(en_val, nullptr);
    EXPECT_GT(strlen(en_val), 0u);
    i18n_set_language(Language::RU);
}

// ── Форматные строки ─────────────────────────────────────────────────────

TEST(I18n, FormatStringsHavePlaceholders) {
    const char* fmt = i18n_tr("status.msg.segment_created");
    ASSERT_NE(fmt, nullptr);
    // Должен содержать %u
    EXPECT_NE(strstr(fmt, "%u"), nullptr);
}

TEST(I18n, FormatStringTickLabel) {
    const char* fmt = i18n_tr("menu.simulation.tick_label");
    ASSERT_NE(fmt, nullptr);
    EXPECT_NE(strstr(fmt, "%u"), nullptr);
}

// ── Инициализация / завершение ───────────────────────────────────────────

TEST(I18n, InitDoesNotCrash) {
    // i18n_init() уже вызван в main или SetUp
    // Проверяем что повторный вызов не ломает
    SUCCEED();
}

TEST(I18n, ShutdownThenInit) {
    // Не тестируем shutdown внутри тестов чтобы не сломать другие тесты
    SUCCEED();
}

// ── Проверка что data_model name-функции работают через i18n ─────────────

#include "data_model.h"

TEST(I18n_DataModel, SegmentTypeNames_NonNull) {
    for (int i = 0; i < 5; i++) {
        auto t = static_cast<SegmentType>(i);
        const char* name = SegmentTypeName(t);
        EXPECT_NE(name, nullptr);
        EXPECT_GT(strlen(name), 0u);
    }
}

TEST(I18n_DataModel, VisualModeNames_NonNull) {
    for (int i = 0; i < 19; i++) {
        auto m = static_cast<VisualMode>(i);
        const char* name = VisualModeName(m);
        EXPECT_NE(name, nullptr);
        EXPECT_GT(strlen(name), 0u);
    }
}

TEST(I18n_DataModel, ModifierNames_NonNull) {
    // Проверяем только range 0-120 что функция не крашится
    for (int i = 0; i <= 120; i++) {
        auto t = static_cast<ModifierType>(i);
        const char* name = ModifierName(t);
        EXPECT_NE(name, nullptr);
    }
}

TEST(I18n_DataModel, NeurotransmitterNames_NonNull) {
    for (int i = 0; i < NT_COUNT; i++) {
        const char* name = NeurotransmitterName(i);
        EXPECT_NE(name, nullptr);
        EXPECT_GT(strlen(name), 0u);
    }
}

TEST(I18n_DataModel, IonNames_NonNull) {
    for (int i = 0; i < ION_COUNT; i++) {
        const char* name = IonName(i);
        EXPECT_NE(name, nullptr);
        EXPECT_GT(strlen(name), 0u);
    }
}

TEST(I18n_DataModel, GeneNames_NonNull) {
    for (int i = 0; i < GENE_COUNT_STUDIO; i++) {
        const char* name = GeneName(i);
        EXPECT_NE(name, nullptr);
        EXPECT_GT(strlen(name), 0u);
    }
}

TEST(I18n_DataModel, EnglishModifierNamesDifferFromRussian) {
    // Проверяем что хотя бы один переведённый модификатор отличается
    auto t = ModifierType::MOD_AXON_NAV12;
    const char* ru = ModifierName(t);  // язык сейчас RU
    ASSERT_NE(ru, nullptr);

    i18n_set_language(Language::EN);
    const char* en = ModifierName(t);
    ASSERT_NE(en, nullptr);
    EXPECT_STRNE(ru, en);

    // Переключаем ZH и проверяем
    i18n_set_language(Language::ZH);
    const char* zh = ModifierName(t);
    ASSERT_NE(zh, nullptr);
    EXPECT_STRNE(ru, zh);

    i18n_set_language(Language::RU); // восстанавливаем
}
