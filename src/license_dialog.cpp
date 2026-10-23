// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "license_dialog.h"
#include <imgui.h>
#include <cstdio>
#include <cstring>
#include <ctime>

static const char* TITLE = "Лицензия";

void LicenseDialog::Render(LicenseManager& mgr, const char* studio_ver) {
    if (!show_) return;

    auto state = mgr.GetState();

    ImGui::OpenPopup(TITLE);

    bool open = true;
    if (ImGui::BeginPopupModal(TITLE, &open, ImGuiWindowFlags_AlwaysAutoResize)) {

        switch (state) {
        case LicenseState::NoLicense:
            RenderNoLicense(mgr);
            break;
        case LicenseState::Activating:
            RenderActivating(mgr);
            break;
        case LicenseState::Active:
            RenderActiveLicense(mgr);
            break;
        case LicenseState::Expired:
            ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "Срок лицензии истёк");
            ImGui::Separator();
            RenderNoLicense(mgr);
            break;
        case LicenseState::Revoked:
            ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "Лицензия отозвана");
            ImGui::Separator();
            RenderNoLicense(mgr);
            break;
        case LicenseState::Error:
            RenderError(mgr);
            break;
        }

        ImGui::Spacing();
        ImGui::Separator();
        if (ImGui::Button("Закрыть", ImVec2(120, 0))) {
            show_ = false;
        }

        ImGui::EndPopup();
    }

    if (!open) show_ = false;
}

void LicenseDialog::RenderNoLicense(LicenseManager& mgr) {
    ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.3f, 1.0f), "Статус: Нет лицензии");
    ImGui::Separator();

    // Аппаратный ключ
    ImGui::Text("Аппаратный ключ:");
    std::string hwk = mgr.GetHardwareKey();
    if (hwk.empty()) hwk = "(не удалось определить)";
    ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f), "%s", hwk.c_str());
    ImGui::SameLine();
    if (ImGui::Button("Копировать")) {
        ImGui::SetClipboardText(hwk.c_str());
        copied_hwk_ = true;
    }
    if (copied_hwk_) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f), "Скопировано!");
    }

    ImGui::Spacing();
    ImGui::Separator();

    // Выбор режима активации
    ImGui::Text("Режим активации:");
    ImGui::RadioButton("Онлайн (сервер)", &activation_mode_, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Оффлайн (файл)", &activation_mode_, 1);

    if (activation_mode_ == 0) {
        ImGui::Text("Введите лицензию:");

        // Выбор способа ввода
        ImGui::RadioButton("Строка", &selected_input_type_, 0);
        ImGui::SameLine();
        ImGui::RadioButton("Файл", &selected_input_type_, 1);

        if (selected_input_type_ == 0) {
            ImGui::InputText("##license_str", license_input_buf_, sizeof(license_input_buf_));
            if (ImGui::Button("Активировать", ImVec2(200, 0)) && strlen(license_input_buf_) > 0) {
                error_buf_[0] = '\0';
                if (strlen(license_input_buf_) < 50) {
                    snprintf(error_buf_, sizeof(error_buf_),
                             "Слишком короткая строка (%zu симв., нужно минимум 50).",
                             strlen(license_input_buf_));
                } else if (!mgr.LoadLicenseString(license_input_buf_)) {
                    snprintf(error_buf_, sizeof(error_buf_), "Неверный формат лицензии.");
                } else {
                    mgr.StartActivation();
                }
            }
        } else {
            ImGui::InputText("##license_file", license_file_path_, sizeof(license_file_path_),
                             ImGuiInputTextFlags_ReadOnly);
            ImGui::SameLine();
            if (ImGui::Button("Выбрать...")) {
                std::string cmd = "zenity --file-selection --title=\"Выберите файл лицензии\""
                    " --file-filter=\"*.txt *.dat *.lic\" 2>/dev/null";
                FILE* f = popen(cmd.c_str(), "r");
                if (f) {
                    char path[512] = {};
                    if (fgets(path, sizeof(path), f)) {
                        size_t len = strlen(path);
                        if (len > 0 && path[len-1] == '\n') path[len-1] = '\0';
                        strncpy(license_file_path_, path, sizeof(license_file_path_) - 1);
                    }
                    pclose(f);
                }
            }
            if (license_file_path_[0] && ImGui::Button("Активировать из файла", ImVec2(200, 0))) {
                error_buf_[0] = '\0';
                if (!mgr.LoadLicenseFile(license_file_path_)) {
                    snprintf(error_buf_, sizeof(error_buf_), "Не удалось загрузить файл лицензии.");
                } else {
                    mgr.StartActivation();
                }
            }
        }
    } else {
        RenderOfflineActivation(mgr);
    }

    // Ошибка валидации (до отправки на сервер)
    if (error_buf_[0]) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "%s", error_buf_);
    }
}

void LicenseDialog::RenderOfflineActivation(LicenseManager& mgr) {
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.3f, 0.6f, 1.0f, 1.0f), "Оффлайн-активация");

    ImGui::Spacing();
    ImGui::TextWrapped("Для активации без интернета отправьте ваш HWK администратору "
                       "и получите файл .mindcopy-license.");

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Text("Учётные данные (из настроек обновлений):");

    ImGui::InputText("Email", offline_email_buf_, sizeof(offline_email_buf_));
    ImGui::InputText("Encryption Key", offline_enc_key_buf_, sizeof(offline_enc_key_buf_),
                     ImGuiInputTextFlags_Password);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Text("Файл оффлайн-лицензии:");

    ImGui::InputText("##offline_file", offline_file_path_, sizeof(offline_file_path_),
                     ImGuiInputTextFlags_ReadOnly);
    ImGui::SameLine();
    if (ImGui::Button("Выбрать...##offline")) {
        std::string cmd = "zenity --file-selection --title=\"Выберите файл оффлайн-лицензии\""
            " --file-filter=\"*.mindcopy-license\" 2>/dev/null";
        FILE* f = popen(cmd.c_str(), "r");
        if (f) {
            char path[512] = {};
            if (fgets(path, sizeof(path), f)) {
                size_t len = strlen(path);
                if (len > 0 && path[len-1] == '\n') path[len-1] = '\0';
                strncpy(offline_file_path_, path, sizeof(offline_file_path_) - 1);
            }
            pclose(f);
        }
    }

    if (offline_file_path_[0]) {
        ImGui::Spacing();
        if (ImGui::Button("Активировать оффлайн", ImVec2(200, 0))) {
            error_buf_[0] = '\0';

            if (strlen(offline_email_buf_) == 0 || strlen(offline_enc_key_buf_) == 0) {
                snprintf(error_buf_, sizeof(error_buf_),
                         "Введите Email и Encryption Key.");
            } else {
                mgr.SetCredentials(offline_email_buf_, "offline", offline_enc_key_buf_);
                if (!mgr.ActivateOffline(offline_file_path_)) {
                    snprintf(error_buf_, sizeof(error_buf_), "%s",
                             mgr.GetErrorText().c_str());
                }
            }
        }
    }
}

void LicenseDialog::RenderActivating(LicenseManager& mgr) {
    ImGui::TextColored(ImVec4(0.3f, 0.6f, 1.0f, 1.0f), "Активация...");
    ImGui::Text("Проверка лицензии на сервере MindCopy");
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Пожалуйста, подождите...");
}

void LicenseDialog::RenderActiveLicense(LicenseManager& mgr) {
    const std::string& status = mgr.GetStatusText();
    bool is_offline = (status.find("оффлайн") != std::string::npos);

    ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f), "[✓] Лицензия активна%s",
                       is_offline ? " (оффлайн)" : "");

    const char* type = mgr.IsPerpetual() ? "Коммерческая (бессрочная)" : "Коммерческая";
    ImGui::Text("#%d — %s", mgr.GetLicenseId(), type);

    if (!mgr.GetCompanyName().empty()) {
        ImGui::Text("Компания: %s", mgr.GetCompanyName().c_str());
    }

    int dl = mgr.DaysLeft();
    if (dl >= 0) {
        if (dl <= 30) {
            ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.3f, 1.0f),
                               "Срок: %d дн.", dl);
        } else {
            ImGui::Text("Срок: %d дн.", dl);
        }
    }

    ImGui::Separator();
    ImGui::Text("Доступные функции:");
    auto& features = mgr.GetFeatures();
    if (features.empty()) {
        uint32_t mask = mgr.GetFeatureMask();
        ImGui::Text("  %s Онлайн-обновления", (mask & 1) ? "[✓]" : "[✗]");
    } else {
        for (auto& f : features) {
            ImGui::Text("  %s %s", f.enabled ? "[✓]" : "[✗]", f.name.c_str());
        }
    }

    ImGui::Separator();
    ImGui::Text("Аппаратный ключ: %s", mgr.GetHardwareKey().c_str());
    ImGui::SameLine();
    if (ImGui::Button("Копировать##hwk")) {
        ImGui::SetClipboardText(mgr.GetHardwareKey().c_str());
        copied_hwk_ = true;
    }
    if (copied_hwk_) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f), "Скопировано!");
    }

    if (mgr.NeedsReverification()) {
        ImGui::SameLine();
        if (ImGui::Button("Проверить лицензию")) {
            mgr.StartReverification();
        }
    }
}

void LicenseDialog::RenderError(LicenseManager& mgr) {
    ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "Ошибка активации");

    const std::string& err = mgr.GetErrorText();
    if (err.find("license_decrypt_failed") != std::string::npos ||
        err.find("license_not_found") != std::string::npos) {
        ImGui::TextWrapped("Лицензия не найдена или повреждена. Проверьте строку лицензии.");
    } else if (err.find("hardware_key_mismatch") != std::string::npos) {
        ImGui::TextWrapped("Аппаратный ключ не совпадает. Лицензия привязана к другой машине.");
    } else if (err.find("license_revoked") != std::string::npos) {
        ImGui::TextWrapped("Лицензия отозвана. Свяжитесь с администратором.");
    } else if (err.find("license_expired") != std::string::npos) {
        ImGui::TextWrapped("Срок лицензии истёк.");
    } else if (err.find("Encryption failed") != std::string::npos ||
               err.find("Decryption failed") != std::string::npos) {
        ImGui::TextWrapped("Ошибка шифрования. Проверьте учётные данные в Настройках.");
    } else if (err.find("resolve host") != std::string::npos ||
               err.find("Couldn't connect") != std::string::npos ||
               err.find("timeout") != std::string::npos) {
        ImGui::TextWrapped("Нет соединения с сервером. Проверьте интернет-подключение.");
    } else {
        ImGui::TextWrapped("Ошибка: %s", err.c_str());
    }

    ImGui::Spacing();
    ImGui::Separator();
    // Позволяем повторить
    RenderNoLicense(mgr);
}
