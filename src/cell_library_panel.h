// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// cell_library_panel.h — Библиотека клеток: браузер шаблонов нейронов

#pragma once
#include "data_model.h"
#include "neuron_library.h"
#include <vector>
#include <string>

class CellLibraryPanel {
public:
    bool show = false;

    struct Entry {
        std::string name;
        std::string category;
        std::string description;
        std::string name_en;
        std::string name_zh;
        std::string description_en;
        std::string description_zh;
        float soma_radius = 5.0f;
        int nt_released = 0;
        std::string modifiers;
        const NeuronBlueprint* bp = nullptr;
    };

    void Render(NetworkModel& model);
    static std::string modifierName(ModifierType t);
    static std::string ntName(int nt);
    void ensureInitialized();

    const std::vector<Entry>& tadpoleEntries() const { return tadpole_; }
    const std::vector<Entry>& humanEntries() const { return human_; }

private:
    std::vector<Entry> tadpole_;
    std::vector<Entry> human_;
    bool initialized_ = false;
    int selected_ = -1;
    int selected_category_ = 0;

    void createInModel(NetworkModel& model, const Entry& e, bool replace);
};
