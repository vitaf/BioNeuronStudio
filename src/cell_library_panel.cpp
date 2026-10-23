// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// cell_library_panel.cpp — Библиотека клеток: браузер 227+ шаблонов нейронов

#include "cell_library_panel.h"
#include "blueprint_assembly.h"
#include <imgui.h>
#include <cstring>
#include <cmath>

static const char* locName(const CellLibraryPanel::Entry& e) {
    switch (i18n_language()) {
        case Language::EN: return e.name_en.empty() ? e.name.c_str() : e.name_en.c_str();
        case Language::ZH: return e.name_zh.empty() ? e.name.c_str() : e.name_zh.c_str();
        default: return e.name.c_str();
    }
}
static const char* locDesc(const CellLibraryPanel::Entry& e) {
    switch (i18n_language()) {
        case Language::EN: return e.description_en.empty() ? e.description.c_str() : e.description_en.c_str();
        case Language::ZH: return e.description_zh.empty() ? e.description.c_str() : e.description_zh.c_str();
        default: return e.description.c_str();
    }
}

// ── Вспомогательные функции ──────────────────────────────────────────────

std::string CellLibraryPanel::modifierName(ModifierType t) {
    const char* s = ::ModifierName(t);
    return s ? s : "?";
}

std::string CellLibraryPanel::ntName(int nt) {
    // Порядок соответствует NT_* константам в Core types.h
    static const char* names[] = {
        "Глутамат", "GABA", "Дофамин", "Серотонин",
        "Ацетилхолин", "Аденозин", "Норадреналин", "Глицин",
        "Гистамин", "NO", "Эндоканнабиноид", "Субстанция P",
        "Mg²⁺", "Никотин"
    };
    return (nt >= 0 && nt < 14) ? names[nt] : "?";
}

// Сбор строки модификаторов из NeuronBlueprint
static std::string collectModifiers(const NeuronBlueprint& bp) {
    std::string s;
    for (int i = 0; i < bp.soma_modifier_count; i++) {
        if (i > 0) s += ", ";
        s += CellLibraryPanel::modifierName(bp.soma_modifiers[i].type);
    }
    for (int i = 0; i < bp.axon.modifier_count; i++) {
        bool dup = false;
        for (int j = 0; j < bp.soma_modifier_count; j++)
            if (bp.axon.modifiers[i].type == bp.soma_modifiers[j].type) { dup = true; break; }
        if (!dup) { s += (s.empty() ? "" : ", ") + CellLibraryPanel::modifierName(bp.axon.modifiers[i].type); }
    }
    return s;
}

// ── Инициализация ────────────────────────────────────────────────────────

void CellLibraryPanel::ensureInitialized() {
    if (initialized_) return;
    initialized_ = true;

    // Единый источник: все типы нейронов из реестра NeuronLibrary::all_blueprints()
    // (головастик + человек, без ручного перечисления ADD_TADPOLE/ADD_HUMAN).
    for (const NeuronBlueprint* bp : NeuronLibrary::all_blueprints()) {
        if (!bp) continue;
        Entry e;
        e.name           = bp->name;
        e.category       = bp->category;
        e.description    = bp->description;
        e.name_en        = bp->name_en ? bp->name_en : "";
        e.name_zh        = bp->name_zh ? bp->name_zh : "";
        e.description_en = bp->description_en ? bp->description_en : "";
        e.description_zh = bp->description_zh ? bp->description_zh : "";
        e.soma_radius    = bp->soma_radius_um;
        e.nt_released    = bp->nt_released;
        e.modifiers      = collectModifiers(*bp);
        e.bp             = bp;
        if (bp->category && strcmp(bp->category, "Tadpole") == 0)
            tadpole_.push_back(e);
        else
            human_.push_back(e);
    }
}

// ── Создание нейрона в модели ────────────────────────────────────────────

void CellLibraryPanel::createInModel(NetworkModel& model, const Entry& e, bool replace) {
    if (!e.bp) return;
    if (replace) model = NetworkModel{};

    float x_offset = 0;
    if (!model.segments.empty()) {
        // Размещаем рядом с существующими
        float max_x = 0;
        for (auto& seg : model.segments)
            if (seg.position.x > max_x) max_x = seg.position.x;
        x_offset = max_x + 100.0f;
    }

    assembleNeuron(model, *e.bp, x_offset);
    model.dirty = true;
}

// ── Рендер ────────────────────────────────────────────────────────────────

void CellLibraryPanel::Render(NetworkModel& model) {
    ensureInitialized();

    ImGui::SetNextWindowSize(ImVec2(750, 500), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(TR("panel.cell_library.title"), &show)) {
        ImGui::End();
        return;
    }

    // Вкладки категорий
    if (ImGui::BeginTabBar("CellCat")) {
        char tab_label[64];
        snprintf(tab_label, sizeof(tab_label), "Головастик (%zu)", tadpole_.size());
        if (ImGui::BeginTabItem(tab_label)) { selected_category_ = 0; ImGui::EndTabItem(); }
        snprintf(tab_label, sizeof(tab_label), "Человек (%zu)", human_.size());
        if (ImGui::BeginTabItem(tab_label))  { selected_category_ = 1; ImGui::EndTabItem(); }
        ImGui::EndTabBar();
    }

    auto& list = (selected_category_ == 0) ? tadpole_ : human_;
    ImGui::Text("Всего: %zu типов. Выберите строку — детали внизу.", list.size());
    ImGui::Separator();

    // Резерв под детали: заголовок + описание + модификаторы (или строка подсказки)
    float details_h = (selected_ >= 0 && selected_ < (int)list.size())
        ? ImGui::GetTextLineHeightWithSpacing() * 5 + ImGui::GetFrameHeightWithSpacing() * 2
        : ImGui::GetTextLineHeightWithSpacing() * 2;
    float table_h = ImGui::GetContentRegionAvail().y - details_h;
    if (table_h < 100.0f) table_h = 100.0f;

    // Таблица
    if (ImGui::BeginTable("CellTbl", 5,
            ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
            ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable,
            ImVec2(0, table_h))) {
        ImGui::TableSetupColumn("Нейрон", ImGuiTableColumnFlags_WidthFixed, 230);
        ImGui::TableSetupColumn("R", ImGuiTableColumnFlags_WidthFixed, 40);
        ImGui::TableSetupColumn("NT", ImGuiTableColumnFlags_WidthFixed, 70);
        ImGui::TableSetupColumn("Модификаторы", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 130);
        ImGui::TableHeadersRow();

        for (int i = 0; i < (int)list.size(); i++) {
            auto& e = list[i];
            ImGui::TableNextRow();
            ImGui::TableNextColumn();

            char lbl[256];
            snprintf(lbl, sizeof(lbl), "%s###cl%d", locName(e), i);
            bool sel = (selected_ == i);
            if (ImGui::Selectable(lbl, &sel, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap)) {
                selected_ = i;
                sel = true;
            }

            ImGui::TableNextColumn();
            ImGui::Text("%.1f", e.soma_radius);

            ImGui::TableNextColumn();
            ImGui::Text("%s", ntName(e.nt_released).c_str());

            ImGui::TableNextColumn();
            ImGui::PushTextWrapPos(0);
            ImGui::TextWrapped("%s", e.modifiers.c_str());
            ImGui::PopTextWrapPos();

            ImGui::TableNextColumn();
            ImGui::PushID(i * 100);
            if (ImGui::SmallButton("Создать")) createInModel(model, e, true);
            ImGui::SameLine();
            if (ImGui::SmallButton("Добавить")) createInModel(model, e, false);
            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    // Детали
    if (selected_ >= 0 && selected_ < (int)list.size()) {
        ImGui::Separator();
        auto& e = list[selected_];
        ImGui::Text("%s  |  R=%.1f μm  |  NT: %s  |  %s",
                     locName(e), e.soma_radius, ntName(e.nt_released).c_str(), e.category.c_str());
        ImGui::Separator();
        ImGui::PushTextWrapPos(0);
        ImGui::TextWrapped("%s", locDesc(e));
        ImGui::PopTextWrapPos();
        ImGui::Separator();
        ImGui::TextWrapped("Модификаторы: %s", e.modifiers.c_str());
    }

    ImGui::End();
}
