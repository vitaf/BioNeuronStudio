// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// converter_panel.h — панель конвертера SWC→BION + создание тестового нейрона
#include "data_model.h"
#include "swc_parser.h"
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

class ConverterPanel {
public:
    void Render(NetworkModel& model);

    // Публичные методы для вызова из меню
    void openSwcFile();
    void openNmlFile(NetworkModel& model);
    void convertSwcToModel(NetworkModel& model);
    void convertSwcToModel(NetworkModel& model, const SwcMorphology& morph);
    void createTestNeuron(NetworkModel& model);  // public для тестов

    std::function<void()> on_model_replaced;

private:

    // Состояние
    enum class State { Idle, SwcLoaded, Converted };
    State state_ = State::Idle;

    // SWC данные
    std::string swc_filename_;
    std::string swc_error_;
    std::string last_swc_dir_;
    SwcMorphology swc_morph_;

    // Настройки сегментации
    bool soma_single_segment_ = true;   // сома одним сегментом (размер bounding sphere)
    int  tree_mode_ = 0;               // 0=равномерно, 1=по ветвям, 2=по ветвям+диаметр
    float diameter_threshold_ = 10.0f; // порог изменения диаметра для mode 2 (%)

    bool use_uniform_length_ = true;
    float uniform_length_ = 10.0f;  // μm
    float soma_len_ = 10.0f;
    float dendrite_len_ = 20.0f;
    float axon_len_ = 20.0f;
    float custom_len_ = 20.0f;

    // Вспомогательный: трассировка ветви для branch-based режимов
    struct BranchInfo {
        std::vector<size_t> point_indices;
        size_t last_pt_idx = 0;
        float total_length = 0;
        float avg_radius = 0;
        Vec3 start_pos = {0,0,0};
        Vec3 end_pos = {0,0,0};
        int swc_type = 0;
    };
    BranchInfo traceBranch(size_t start_idx,
                           const std::unordered_map<int, std::vector<size_t>>& children);

    // Результат конвертации
    int converted_segments_ = 0;
    int converted_connections_ = 0;
    std::string save_status_;
    std::vector<SegmentSnapshot> converted_segs_;
    std::vector<IntraConnection> converted_conns_;
    uint32_t converted_soma_idx_ = 0;  // индекс сомы в converted_segs_
};
