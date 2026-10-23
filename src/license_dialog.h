// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "license_manager.h"

class LicenseDialog {
public:
    bool show_ = false;

    void Render(LicenseManager& mgr, const char* studio_ver);

    // Поля ввода
    char license_input_buf_[128] = {};
    char license_file_path_[512] = {};

    // Оффлайн-поля
    char offline_email_buf_[128] = {};
    char offline_enc_key_buf_[128] = {};
    char offline_file_path_[512] = {};

private:
    void RenderNoLicense(LicenseManager& mgr);
    void RenderActiveLicense(LicenseManager& mgr);
    void RenderActivating(LicenseManager& mgr);
    void RenderError(LicenseManager& mgr);
    void RenderOfflineActivation(LicenseManager& mgr);

    int  selected_input_type_ = 0;  // 0=string, 1=file
    int  activation_mode_ = 0;      // 0=online, 1=offline
    bool copied_hwk_ = false;
    char error_buf_[256] = {};
};
