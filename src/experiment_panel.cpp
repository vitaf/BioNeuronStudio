// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// experiment_panel.cpp — браузер экспериментов
#include "debug_log.h"
#include "experiment_panel.h"
#include <imgui.h>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cstdlib>

static const char* kCellTypes[] = {
    "Пирамидный нейрон",
    "Интернейрон",
    "Гранулярная клетка",
    "Клетка Пуркинье",
    "Мотонейрон",
    "Другая"
};
static const int kCellTypeCount = sizeof(kCellTypes) / sizeof(kCellTypes[0]);

void ExperimentPanel::AutoDetectCellType(const NetworkModel& model) {
    if (model.populations.empty()) return;
    // Собираем все component_id из популяций
    std::string hint;
    for (auto& p : model.populations) {
        if (!p.component.empty()) {
            if (!hint.empty()) hint += ", ";
            hint += p.component;
        }
    }
    if (hint.empty()) return;

    // Пробуем сопоставить с известными типами
    int best = 5; // "Другая" по умолчанию
    for (int i = 0; i < kCellTypeCount - 1; i++) {
        std::string lower = kCellTypes[i];
        for (auto& c : lower) c = (char)tolower((unsigned char)c);
        if (lower.find("пирамид") != std::string::npos &&
            (hint.find("pyr") != std::string::npos || hint.find("PYR") != std::string::npos))
            { best = 0; break; }
        if (lower.find("интернейрон") != std::string::npos &&
            (hint.find("bask") != std::string::npos || hint.find("inter") != std::string::npos))
            { best = 1; break; }
    }
    new_cell_type_ = best;
}

void ExperimentPanel::Render(ExperimentManager& manager) {
    if (!ImGui::Begin(TR("panel.experiment.title"))) {
        return;
    }

    // Авто-загрузка индекса при первом открытии
    if (manager.indexEntries().empty()) {
        manager.scanIndex(ExperimentManager::getDefaultExperimentsDir().c_str());
    }

    // ── Строка поиска и кнопки ──────────────────────────────────────────
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 310);
    ImGui::InputTextWithHint("##search", "Поиск по имени/описанию...", search_buf_, sizeof(search_buf_));
    ImGui::SameLine();
    if (ImGui::Button("Сканировать")) {
        manager.scanIndex(ExperimentManager::getDefaultExperimentsDir().c_str());
    }
    ImGui::SameLine();
    if (ImGui::Button(TR("menu.file.new"))) {
        show_new_experiment_dialog_ = true;
        strcpy(new_name_buf_, "");
        strcpy(new_desc_buf_, "");
        new_cell_type_ = 0;
    }
    ImGui::SameLine();
    if (ImGui::Button("Загрузить...")) {
        // Используем тот же асинхронный подход что и в app.cpp для открытия файлов
        char* path = (char*)malloc(512);
        snprintf(path, 512, "zenity --file-selection --title=\"Загрузить эксперимент\" --file-filter=\"*.bexp\" 2>/dev/null");
        FILE* fp = popen(path, "r");
        free(path);
        if (fp) {
            char filepath[512] = {};
            if (fgets(filepath, sizeof(filepath), fp)) {
                size_t len = strlen(filepath);
                if (len > 0 && filepath[len-1] == '\n') filepath[len-1] = '\0';
                if (len > 1 && on_load_experiment) on_load_experiment(filepath);
                // После загрузки — обновить индекс
            }
            pclose(fp);
        }
    }

    ImGui::Separator();

    // ── Таблица ──────────────────────────────────────────────────────────
    manager.sortIndex(sort_column_, sort_ascending_);
    const auto& entries = manager.indexEntries();
    auto indices = manager.search(search_buf_);

    if (entries.empty()) {
        ImGui::TextDisabled("Нет сохранённых экспериментов.");
        ImGui::TextDisabled("Создайте новый через «Новый» или загрузите .bexp через «Загрузить...».");
        ImGui::End();
        return;
    }

    ImGui::TextDisabled("Найдено: %zu из %zu", indices.size(), entries.size());

    ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersV
                          | ImGuiTableFlags_BordersOuterH | ImGuiTableFlags_Resizable
                          | ImGuiTableFlags_Reorderable | ImGuiTableFlags_Hideable
                          | ImGuiTableFlags_Sortable | ImGuiTableFlags_ScrollY;

    if (ImGui::BeginTable("##exp_table", 5, flags, ImVec2(0, 160))) {
        ImGui::TableSetupColumn(TR("panel.experiment.table.name"), ImGuiTableColumnFlags_DefaultSort, 0, 0);
        ImGui::TableSetupColumn("Описание", ImGuiTableColumnFlags_DefaultSort, 0, 0);
        ImGui::TableSetupColumn("Дата/Время", ImGuiTableColumnFlags_DefaultSort, 0, 0);
        ImGui::TableSetupColumn("Клетка", ImGuiTableColumnFlags_DefaultSort, 0, 0);
        ImGui::TableSetupColumn("Тиков", ImGuiTableColumnFlags_DefaultSort, 0, 0);
        ImGui::TableHeadersRow();

        // Обработка сортировки через ImGui API
        if (ImGuiTableSortSpecs* sorts = ImGui::TableGetSortSpecs()) {
            if (sorts->SpecsDirty) {
                sort_column_ = (int)sorts->Specs->ColumnIndex;
                sort_ascending_ = sorts->Specs->SortDirection == ImGuiSortDirection_Ascending;
                sorts->SpecsDirty = false;
            }
        }

        for (auto idx : indices) {
            if (idx >= entries.size()) continue;
            const auto& e = entries[idx];

            ImGui::TableNextRow();
            ImGui::TableNextColumn();

            char label[64];
            snprintf(label, sizeof(label), "%s##%zu", e.name.c_str(), idx);
            bool selected = false;
            if (ImGui::Selectable(label, &selected, ImGuiSelectableFlags_SpanAllColumns)) {
                // Загружаем эксперимент с предварительной валидацией
                if (on_load_experiment) {
                    std::string exp_dir = ExperimentManager::getDefaultExperimentsDir();
                    std::string full_path = exp_dir + "/" + e.file_path;
                    // Проверяем что файл существует и не повреждён
                    FILE* test = fopen(full_path.c_str(), "rb");
                    if (test) {
                        uint32_t magic = 0;
                        bool valid = (fread(&magic, 4, 1, test) == 1 && magic == BEXP_MAGIC);
                        fclose(test);
                        if (valid) {
                            on_load_experiment(full_path.c_str());
                        } else {
                            LOG("error", "[ExperimentPanel] Corrupted .bexp: %s (magic=0x%08X)",
                                    full_path.c_str(), magic);
                        }
                    } else {
                        LOG("error", "[ExperimentPanel] File not found: %s", full_path.c_str());
                    }
                }
            }

            // Контекстное меню: удаление / повторить
            if (ImGui::BeginPopupContextItem()) {
                if (ImGui::MenuItem(TR("menu.edit.redo"))) {
                    if (on_repeat_from_browser) {
                        std::string exp_dir = ExperimentManager::getDefaultExperimentsDir();
                        std::string full_path = exp_dir + "/" + e.file_path;
                        on_repeat_from_browser(full_path.c_str());
                    }
                }
                ImGui::Separator();
                if (ImGui::MenuItem(TR("menu.edit.delete"))) {
                    delete_index_ = (int)idx;
                }
                ImGui::EndPopup();
            }

            ImGui::TableNextColumn();
            ImGui::TextUnformatted(e.description.c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(e.date.c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(e.cell_type.c_str());
            ImGui::TableNextColumn();
            ImGui::Text("%u", e.tick_count);
        }
        ImGui::EndTable();
    }

    // ── Диалоги ──────────────────────────────────────────────────────────
    if (show_new_experiment_dialog_) RenderNewExperimentDialog();
    if (delete_index_ >= 0) RenderDeleteConfirmDialog(manager);
    if (show_repeat_dialog_) RenderRepeatExperimentDialog();
    if (show_batch_dialog_) RenderBatchDialog();

    ImGui::End();
}

void ExperimentPanel::RenderNewExperimentDialog() {
    ImGui::OpenPopup("Новый эксперимент##new_exp");

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(400, 320), ImGuiCond_Appearing);

    if (ImGui::BeginPopupModal("Новый эксперимент##new_exp",
            &show_new_experiment_dialog_)) {
        ImGui::TextUnformatted("Название:");
        ImGui::SetNextItemWidth(-1);
        ImGui::InputText("##name", new_name_buf_, sizeof(new_name_buf_));

        ImGui::TextUnformatted("Описание:");
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextMultiline("##desc", new_desc_buf_, sizeof(new_desc_buf_),
                                   ImVec2(0, 60));

        ImGui::TextUnformatted("Тип клетки:");
        ImGui::SetNextItemWidth(-1);
        ImGui::Combo("##cell_type", &new_cell_type_, kCellTypes, kCellTypeCount);

        ImGui::Spacing();
        ImGui::TextUnformatted("Запись каждые N тиков:");
        ImGui::SetNextItemWidth(120);
        ImGui::InputInt("##interval", &new_record_interval_, 1, 10);
        if (new_record_interval_ < 1) new_record_interval_ = 1;
        if (new_record_interval_ > 1000) new_record_interval_ = 1000;
        ImGui::SameLine();
        ImGui::TextDisabled("(1 = каждый тик)");

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        bool can_start = strlen(new_name_buf_) > 0;
        if (!can_start) ImGui::BeginDisabled();

        if (ImGui::Button(TR("menu.laboratory.video.start"), ImVec2(-1, 0))) {
            if (on_start_recording) {
                on_start_recording(new_name_buf_, new_desc_buf_,
                                   kCellTypes[new_cell_type_],
                                   new_record_interval_);
            }
            show_new_experiment_dialog_ = false;
            ImGui::CloseCurrentPopup();
        }
        if (!can_start) ImGui::EndDisabled();

        ImGui::SameLine();
        if (ImGui::Button(TR("dialog.save.cancel"), ImVec2(-1, 0))) {
            show_new_experiment_dialog_ = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void ExperimentPanel::RenderDeleteConfirmDialog(ExperimentManager& manager) {
    ImGui::OpenPopup("Удалить эксперимент?##delete_exp");

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(350, 130), ImGuiCond_Appearing);

    if (ImGui::BeginPopupModal("Удалить эксперимент?##delete_exp", nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("Удалить выбранный эксперимент?");
        ImGui::TextUnformatted("Это действие нельзя отменить.");

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Button(TR("menu.edit.delete"), ImVec2(120, 0))) {
            manager.deleteExperiment((size_t)delete_index_,
                ExperimentManager::getDefaultExperimentsDir().c_str());
            delete_index_ = -1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(TR("dialog.save.cancel"), ImVec2(120, 0))) {
            delete_index_ = -1;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void ExperimentPanel::OpenRepeatDialog(const ExperimentData& data) {
    repeat_data_ = &data;
    repeat_record_new_ = false;
    show_repeat_dialog_ = true;
}

void ExperimentPanel::RenderRepeatExperimentDialog() {
    if (!repeat_data_) {
        show_repeat_dialog_ = false;
        return;
    }

    ImGui::OpenPopup("Настройка повтора##repeat_exp");

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(500, 400), ImGuiCond_Appearing);

    if (ImGui::BeginPopupModal("Настройка повтора##repeat_exp",
            &show_repeat_dialog_)) {
        const auto& meta = repeat_data_->meta;

        ImGui::Text("Эксперимент: %s", meta.name.c_str());
        ImGui::TextDisabled("Дата: %s", meta.date.c_str());
        ImGui::TextDisabled("Модель: %s", meta.model_name.c_str());
        if (!meta.bion_file_path.empty())
            ImGui::TextDisabled("Путь: %s", meta.bion_file_path.c_str());
        else
            ImGui::TextColored(ImVec4(1, 0.5f, 0.3f, 1),
                "Путь к .bion не сохранён — потребуется найти модель вручную");

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Text("Пробы (%zu):", repeat_data_->probes.size());

        ImGui::BeginChild("##probe_list", ImVec2(0, 120), ImGuiChildFlags_Borders);
        for (size_t i = 0; i < repeat_data_->probes.size(); i++) {
            const auto& cfg = repeat_data_->probes[i];
            const char* type_str = cfg.type == ProbeType::CANNULE ? "Канюля"
                : (cfg.type == ProbeType::ION_SELECTIVE ? "Ион-селект." : "Электрод");
            const char* place_str = cfg.cannula_placement == CannulaPlacement::EXTRACELLULAR
                ? "внеклет." : "внутриклет.";

            ImGui::Text("%s \"%s\" на сегменте %u (%s)",
                type_str, cfg.label, cfg.segment_id, place_str);

            if (cfg.stim_enabled) {
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(1, 0.4f, 0.3f, 1),
                    " стим %.0f pA x %.0f мс", cfg.stim_amplitude_pA, cfg.stim_duration_ms);
            }
            if (cfg.inject_enabled) {
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(1, 0.7f, 0.3f, 1),
                    " ввод в-ва #%d x %.2f мМ/тик", cfg.inject_substance, cfg.inject_amount);
            }
        }
        ImGui::EndChild();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::Checkbox("Записать новый эксперимент при повторе", &repeat_record_new_);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Создать новый .bexp файл с результатами этого запуска");

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Button("Пакетный повтор...", ImVec2(-1, 0))) {
            show_repeat_dialog_ = false;
            OpenBatchDialog(*repeat_data_);
            ImGui::CloseCurrentPopup();
        }

        ImGui::Spacing();

        if (ImGui::Button("Запустить", ImVec2(-1, 0))) {
            if (on_confirm_repeat) {
                on_confirm_repeat(repeat_record_new_);
            }
            show_repeat_dialog_ = false;
            repeat_data_ = nullptr;
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();
        if (ImGui::Button(TR("dialog.save.cancel"), ImVec2(-1, 0))) {
            show_repeat_dialog_ = false;
            repeat_data_ = nullptr;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void ExperimentPanel::OpenBatchDialog(const ExperimentData& data) {
    repeat_data_ = &data;
    batch_param_type_ = 0;
    batch_probe_idx_ = 0;
    batch_min_ = 50.0f;
    batch_max_ = 200.0f;
    batch_step_ = 50.0f;
    batch_record_ = true;
    show_batch_dialog_ = true;
}

void ExperimentPanel::RenderBatchDialog() {
    ImGui::OpenPopup("Пакетный повтор##batch_exp");

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(450, 340), ImGuiCond_Appearing);

    if (ImGui::BeginPopupModal("Пакетный повтор##batch_exp", &show_batch_dialog_)) {
        ImGui::Text("Варьируемый параметр:");

        const char* param_names[] = {"Амплитуда стимула (pA)", "Длительность стимула (мс)", "Количество инжекции (мМ/тик)"};
        ImGui::Combo("##param", &batch_param_type_, param_names, 3);

        if (repeat_data_) {
            std::vector<const char*> probe_labels;
            for (const auto& cfg : repeat_data_->probes) {
                probe_labels.push_back(cfg.label);
            }
            if (!probe_labels.empty()) {
                ImGui::Combo("Проб", &batch_probe_idx_, probe_labels.data(), (int)probe_labels.size());
            }
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Text("Диапазон:");

        ImGui::InputFloat("Мин.", &batch_min_, 10.0f, 50.0f, "%.1f");
        ImGui::InputFloat("Макс.", &batch_max_, 10.0f, 50.0f, "%.1f");
        ImGui::InputFloat("Шаг", &batch_step_, 10.0f, 50.0f, "%.1f");

        if (batch_step_ <= 0) batch_step_ = 1.0f;
        int runs = (int)((batch_max_ - batch_min_) / batch_step_) + 1;
        if (runs < 1) runs = 1;
        if (runs > 50) runs = 50;

        ImGui::Spacing();
        ImGui::Text("Будет выполнено запусков: %d", runs);

        ImGui::Spacing();
        ImGui::Checkbox("Записывать каждый запуск", &batch_record_);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Button("Запустить серию", ImVec2(-1, 0))) {
            if (on_start_batch) {
                on_start_batch(batch_param_type_, batch_probe_idx_,
                              batch_min_, batch_max_, batch_step_, batch_record_);
            }
            show_batch_dialog_ = false;
            repeat_data_ = nullptr;
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();
        if (ImGui::Button(TR("dialog.save.cancel"), ImVec2(-1, 0))) {
            show_batch_dialog_ = false;
            repeat_data_ = nullptr;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}
