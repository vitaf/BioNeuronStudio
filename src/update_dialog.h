// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

class UpdateChecker;

// Окно проверки/загрузки/установки обновлений.
// Онлайн (через API mindcopy.ru) + локальный источник (файл).
class UpdateDialog {
public:
    bool show_ = false;

    // Рендерит диалог. Вызывается каждый кадр из главного цикла.
    void Render(UpdateChecker& checker,
                const char* studio_ver,
                const char* core_ver,
                const char* sdk_ver);

    // Поля для ввода в настройках
    char email_buf_[128]   = {};
    char api_key_buf_[128] = {};
    char enc_key_buf_[128] = {};
    char api_url_buf_[256] = {};

    // Локальный файл
    char local_file_path_[512] = {};

    // Форматирует размер в читаемый вид (KB, MB, GB)
    static void FormatBytes(uint64_t bytes, char* out, size_t out_size);

    // Определяет тип пакета по расширению
    static const char* DetectPackageType(const char* path);

    int selected_update_ = -1;
    std::string install_feedback_;
    bool install_ok_ = false;
};
