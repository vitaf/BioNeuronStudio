// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "dialog_import.h"
#include <imgui.h>
#include <cstdio>

bool ShowVersionMismatchDialog(const char* filename, uint32_t file_version, uint32_t expected_version) {
    bool open_anyway = false;

    ImGui::SetNextWindowSize(ImVec2(420, 220), ImGuiCond_Always);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));

    if (ImGui::Begin(TR("dialog.import.title"), nullptr,
                     ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_Modal)) {

        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
                           "Файл \"%s\" имеет версию %u,", filename, file_version);
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
                           "текущая версия: %u.", expected_version);
        ImGui::Spacing();

        ImGui::TextWrapped("Возможна потеря данных или несовместимость. "
                           "Рекомендуется обновить файл через конвертер.");

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Button(TR("dialog.import.open_anyway"), ImVec2(180, 0))) {
            open_anyway = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(TR("dialog.save.cancel"), ImVec2(180, 0))) {
            open_anyway = false;
        }

        ImGui::End();
    }

    return open_anyway;
}
