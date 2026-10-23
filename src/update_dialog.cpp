// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "update_dialog.h"
#include "update_checker.h"
#include "i18n.h"
#include <imgui.h>
#include <sys/stat.h>
#include <cstring>

void UpdateDialog::FormatBytes(uint64_t bytes, char* out, size_t out_size) {
    if (bytes < 1024)         snprintf(out, out_size, "%lu B",   (unsigned long)bytes);
    else if (bytes < 1048576) snprintf(out, out_size, "%.1f KB", bytes / 1024.0);
    else if (bytes < 1073741824ULL) snprintf(out, out_size, "%.1f MB", bytes / 1048576.0);
    else                      snprintf(out, out_size, "%.2f GB", bytes / 1073741824.0);
}

const char* UpdateDialog::DetectPackageType(const char* path) {
    const char* ext = strrchr(path, '.');
    if (!ext) return TR("dialog.update.file_type_unknown");
    if (strcasecmp(ext, ".deb") == 0)      return TR("dialog.update.file_type_deb");
    if (strcasecmp(ext, ".rpm") == 0)      return TR("dialog.update.file_type_rpm");
    if (strcasestr(path, ".AppImage"))     return TR("dialog.update.file_type_appimage");
    if (strcasecmp(ext, ".so") == 0)       return TR("dialog.update.file_type_so");
    if (strstr(path, ".tar.gz") || strstr(path, ".tgz"))
        return TR("dialog.update.file_type_targz");
    return TR("dialog.update.file_type_unknown");
}

void UpdateDialog::Render(UpdateChecker& checker,
                          const char* studio_ver,
                          const char* core_ver,
                          const char* sdk_ver) {
    if (!show_) return;

    auto state = checker.GetState();
    bool is_busy = (state == UpdateChecker::State::Checking ||
                    state == UpdateChecker::State::Downloading ||
                    state == UpdateChecker::State::Installing);

    // Открываем окно если есть активность (не Idle) или если show_==true
    if (state != UpdateChecker::State::Idle || show_) {
        ImGui::OpenPopup(TR("dialog.update.title"));
    }

    bool open = true;
    if (ImGui::BeginPopupModal(TR("dialog.update.title"), &open,
                               ImGuiWindowFlags_AlwaysAutoResize)) {

        // ── Текущие версии ──────────────────────────────────────────
        ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f),
                           "%s", TR("dialog.update.current_versions"));
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f),
                           "Studio %s | Core %s | SDK %s",
                           studio_ver, core_ver, sdk_ver);
        ImGui::Separator();

        // ── Онлайн-обновление ─────────────────────────────────────
        ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.3f, 1.0f),
                           "%s", TR("dialog.update.online_section"));
        ImGui::Separator();

        // Кнопка проверки
        bool has_creds = checker.HasCredentials();
        if (!has_creds) {
            ImGui::BeginDisabled();
        }
        if (ImGui::Button(TR("dialog.update.check_online"), ImVec2(200, 0))) {
            if (checker.HasCredentials()) {
                checker.StartBackgroundCheck();
            }
        }
        if (!has_creds) {
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f),
                               "(настройте учётные данные в Настройках)");
        }

        // Статус онлайн-проверки
        ImGui::SameLine();
        switch (state) {
        case UpdateChecker::State::Idle:
            if (!has_creds)
                ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.3f, 1.0f), "(требуется настройка)");
            break;

        case UpdateChecker::State::Checking:
            ImGui::TextColored(ImVec4(0.3f, 0.6f, 1.0f, 1.0f),
                               "%s", TR("dialog.update.checking"));
            break;

        case UpdateChecker::State::NoUpdate:
            ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f),
                               "%s", TR("dialog.update.uptodate"));
            break;

        case UpdateChecker::State::UpdateAvailable: {
            auto& updates = checker.GetUpdates();
            ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f),
                               "%s %zu", TR("dialog.update.found"), updates.size());

            for (size_t i = 0; i < updates.size(); i++) {
                auto& u = updates[i];
                char size_str[64];
                FormatBytes(u.size_bytes, size_str, sizeof(size_str));

                ImGui::PushID((int)i);
                ImGui::Spacing();

                // Детали в раскрывающемся TreeNode
                char tree_label[256];
                snprintf(tree_label, sizeof(tree_label), "%s v%s — %s (%s)%s",
                         u.type.c_str(), u.version.c_str(),
                         u.package_type.c_str(), size_str,
                         "###tree");
                if (ImGui::TreeNode(tree_label, "%s v%s — %s (%s)",
                                    u.type.c_str(), u.version.c_str(),
                                    u.package_type.c_str(), size_str)) {
                    const char* changelog = u.changelog_ru.empty() ?
                        u.changelog_en.c_str() : u.changelog_ru.c_str();
                    if (changelog[0]) {
                        ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f),
                                           "%s", TR("dialog.update.changelog"));
                        ImGui::TextWrapped("%s", changelog);
                    }
                    if (u.checksum_sha256[0]) {
                        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f),
                                           "SHA256: %.16s...", u.checksum_sha256.c_str());
                    }
                    ImGui::TreePop();
                }

                if (ImGui::Button(TR("dialog.update.download"), ImVec2(100, 0))) {
                    selected_update_ = (int)i;
                    checker.StartDownload(i);
                }
                ImGui::PopID();
                ImGui::Separator();
            }
            break;
        }

        case UpdateChecker::State::Downloading: {
            int pct = checker.GetProgressPercent();
            ImGui::Text(TR("dialog.update.downloading"), pct);
            ImGui::ProgressBar(pct / 100.0f, ImVec2(-1, 0));
            if (ImGui::Button(TR("dialog.update.cancel"))) {
                checker.Cancel();
            }
            break;
        }

        case UpdateChecker::State::ReadyToInstall: {
            auto& updates = checker.GetUpdates();
            if (selected_update_ >= 0 && (size_t)selected_update_ < updates.size()) {
                auto& u = updates[(size_t)selected_update_];
                ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f),
                                   TR("dialog.update.ready"), u.version.c_str());
                char size_str[64];
                FormatBytes(u.size_bytes, size_str, sizeof(size_str));
                ImGui::Text("%s: %s | SHA256: %.16s...",
                            u.package_type.c_str(), size_str,
                            u.checksum_sha256.c_str());
                ImGui::Spacing();
                if (ImGui::Button(TR("dialog.update.install"), ImVec2(200, 0))) {
                    bool ok = checker.ApplyUpdate((size_t)selected_update_);
                    install_feedback_ = ok ? "Установка успешна. Перезапустите приложение."
                                           : ("Ошибка установки: " + checker.GetError());
                    install_ok_ = ok;
                }
                if (!install_feedback_.empty()) {
                    ImGui::SameLine();
                    ImGui::TextColored(install_ok_ ? ImVec4(0.3f, 1.0f, 0.3f, 1.0f)
                                                   : ImVec4(1.0f, 0.3f, 0.3f, 1.0f),
                                       "%s", install_feedback_.c_str());
                }
                ImGui::SameLine();
                if (ImGui::Button(TR("dialog.update.later"), ImVec2(100, 0))) {
                    show_ = false;
                }
            }
            break;
        }

        case UpdateChecker::State::Installing:
            ImGui::TextColored(ImVec4(0.3f, 0.6f, 1.0f, 1.0f),
                               "%s", TR("dialog.update.installing"));
            break;

        case UpdateChecker::State::Done:
            ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f),
                               "%s", TR("dialog.update.install_complete"));
            break;

        case UpdateChecker::State::Error: {
            // Классифицируем ошибки для понятного пользователю сообщения
            const std::string& err = checker.GetError();
            const char* err_msg = err.c_str();
            if (err.find("Couldn't connect") != std::string::npos ||
                err.find("resolve host") != std::string::npos ||
                err.find("timeout") != std::string::npos ||
                err.find("SSL") != std::string::npos) {
                ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f),
                                   "%s", TR("dialog.update.error_network"));
            } else if (err.find("401") != std::string::npos ||
                       err.find("403") != std::string::npos) {
                ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f),
                                   "%s", TR("dialog.update.error_auth"));
            } else if (err.find("503") != std::string::npos ||
                       err.find("500") != std::string::npos ||
                       err.find("502") != std::string::npos) {
                ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f),
                                   "%s", TR("dialog.update.error_server"));
            } else if (!err.empty()) {
                ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f),
                                   TR("dialog.update.error_other"), err.c_str());
            }
            break;
        }

        default:
            break;
        }

        ImGui::Spacing();
        ImGui::Separator();

        // ── Локальное обновление ──────────────────────────────────
        ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.3f, 1.0f),
                           "%s", TR("dialog.update.local_section"));
        ImGui::Separator();

        if (ImGui::Button(TR("dialog.update.select_file"), ImVec2(200, 0))) {
            std::string cmd = "zenity --file-selection --title=\""
                + std::string(TR("dialog.update.select_file")) + "\""
                " --file-filter=\"*.deb *.rpm *.AppImage *.so *.tar.gz\""
                " 2>/dev/null";
            FILE* f = popen(cmd.c_str(), "r");
            if (f) {
                char path[512] = {};
                if (fgets(path, sizeof(path), f)) {
                    size_t len = strlen(path);
                    if (len > 0 && path[len-1] == '\n') path[len-1] = '\0';
                    strncpy(local_file_path_, path, sizeof(local_file_path_) - 1);
                }
                pclose(f);
            }
        }

        if (local_file_path_[0]) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f),
                               "%s", local_file_path_);

            // Информация о файле
            struct stat st;
            if (stat(local_file_path_, &st) == 0) {
                char size_str[64];
                FormatBytes((uint64_t)st.st_size, size_str, sizeof(size_str));
                const char* pkg_type = DetectPackageType(local_file_path_);
                ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f),
                                   "%s: %s | %s: %s",
                                   TR("dialog.update.local_file_label"),
                                   pkg_type,
                                   TR("dialog.update.size"),
                                   size_str);

                // Кнопка установки
                if (!is_busy) {
                    if (strstr(pkg_type, "so") || strstr(pkg_type, "SO")) {
                        if (ImGui::Button(TR("dialog.update.local_sdk_install"), ImVec2(200, 0))) {
                            checker.InstallLocalFile(local_file_path_);
                        }
                    } else {
                        if (ImGui::Button(TR("dialog.update.local_install"), ImVec2(200, 0))) {
                            checker.InstallLocalFile(local_file_path_);
                        }
                    }
                }
            }
        }

        ImGui::Spacing();
        ImGui::Separator();

        // ── Закрыть ────────────────────────────────────────────────
        if (ImGui::Button(TR("dialog.update.close"), ImVec2(120, 0))) {
            show_ = false;
        }

        ImGui::EndPopup();
    }

    if (!open) {
        show_ = false;
    }
}
