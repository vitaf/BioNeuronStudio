// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include <cstdint>
#include <string>
#include "i18n.h"

// ── Диалог предупреждения о несовместимой версии .bion ────────────────

// Возвращает true если пользователь выбрал "Всё равно открыть"
bool ShowVersionMismatchDialog(const char* filename, uint32_t file_version, uint32_t expected_version);

// Состояние диалога
struct ImportDialogState {
    bool active = false;
    std::string filename;
    uint32_t file_version = 0;
    uint32_t expected_version = 3;
    bool* p_open = nullptr;  // Указатель на bool для закрытия извне
};
