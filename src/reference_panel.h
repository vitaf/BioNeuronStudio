// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"
#include <functional>

// Панель справочной информации о модификаторах и генах.
// Две вкладки: «Модификаторы» (124) и «Гены» (46).
// Каждая — режим обзора (категории + поиск) и карточка (детали).

class ReferencePanel {
public:
    ReferencePanel() = default;

    void Show();                     // открыть в режиме обзора
    void ShowModifier(int type_id);  // открыть карточку модификатора
    void ShowGene(int gene_idx);     // открыть карточку гена
    void Hide();
    void Render();

    std::function<const char*(int type_id)> on_get_info;

    struct CategoryGroup {
        const char* name;
        int start_id;
        int end_id;
    };

    struct GeneDesc {
        const char* name;
        const char* full_name;
        const char* category;
        const char* function;
    };

    static const GeneDesc& GetGene(int idx);
    static const CategoryGroup* GeneCategories();
    static int GeneCategoryCount();

private:
    bool visible_ = false;
    int  active_tab_ = 0;             // 0=модификаторы, 1=гены
    int  current_type_id_ = -1;       // -1=обзор, >=0=карточка модификатора
    int  current_gene_idx_ = -1;      // -1=обзор, >=0=карточка гена
    char cached_json_[8192] = {};
    char search_buf_[128] = {};

    struct InfoFields {
        char name[128] = {};
        char version[32] = {};
        char category[64] = {};
        char mechanism_type[128] = {};
        char signaling[2048] = {};
        char inputs[512] = {};
        char outputs[512] = {};
        char neuron_types[512] = {};
        char subcellular[512] = {};
        char kinetics[1024] = {};
        char function_text[2048] = {};
        char references[1024] = {};
    };

    void ParseJson(const char* json, InfoFields& out);
    void RenderField(const char* label, const char* value);
    void RenderModifierBrowse();
    void RenderModifierDetail();
    void RenderGeneBrowse();
    void RenderGeneDetail();
    bool MatchesModifierFilter(int type_id, const char* filter);
};
