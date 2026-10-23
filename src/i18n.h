// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// i18n.h — Мультиязычный движок BioNeuronStudio.
// Хранилище: JSON-пакеты в i18n/<lang>.json рядом с бинарником.
// Горячий путь: хэш-лукап unordered_map, без аллокаций, const char* напрямую в ImGui.

#include <cstdint>

enum class Language : uint8_t {
    RU = 0,
    EN = 1,
    ZH = 2,
    COUNT = 3
};

// Инициализация: загружает все JSON-пакеты из i18n/ директории.
// Должна вызываться после ImGui::CreateContext() (нужен контекст для шрифтов).
bool         i18n_init();

// Освобождение памяти языковых пакетов.
void         i18n_shutdown();

// Текущий язык.
Language     i18n_language();

// Установить язык. Если скрипт изменился (RU/EN ↔ ZH), вызывает font reload callback.
void         i18n_set_language(Language lang);

// Основная функция перевода. Возвращает const char* совместимый с ImGui API.
// Порядок поиска: активный язык → fallback RU → сам ключ.
// Никогда не возвращает nullptr.
const char*  i18n_tr(const char* key);

// Человеко-читаемое имя языка.
const char*  i18n_language_name(Language lang);

// Callback для перестройки шрифтового атласа при смене языка.
typedef void (*i18n_font_reload_cb)(Language new_lang);
void i18n_set_font_reload_callback(i18n_font_reload_cb cb);

// Макросы для читаемости кода.
#define TR(key)  i18n_tr(key)
#define FMT(key) i18n_tr(key)
