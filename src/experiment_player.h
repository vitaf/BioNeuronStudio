// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// experiment_player.h — воспроизведение записанного эксперимента
#include "experiment_data.h"
#include <vector>
#include <functional>

class ExperimentPlayer {
public:
    bool Load(const ExperimentData& data);
    void Unload();
    bool IsLoaded() const { return loaded_; }
    bool IsPlaying() const { return playing_; }

    void Render(float dt);

    // Колбэки
    std::function<void()> on_close;
    std::function<void()> on_repeat_experiment;
    std::function<void(bool active)> on_toggle_compare;  // включить/выключить сравнение
    std::function<void()> on_save_template;              // сохранить как шаблон

    // Доступ к данным для 3D-вьюпорта
    uint32_t GetCurrentFrame() const { return (uint32_t)current_frame_; }
    const ExperimentData& GetData() const { return data_; }

    // Доступ к данным кадров (public для тестов)
    void BuildCache();
    float GetChannelValue(uint32_t frame_idx, uint32_t probe_idx, int channel) const;

private:
    bool loaded_ = false;
    ExperimentData data_;

    // Управление воспроизведением
    bool playing_ = false;
    int  current_frame_ = 0;
    int  speed_index_ = 5;      // 1x (default)
    float accumulated_time_ = 0.0f;

    // Курсор
    float cursor_tick_val_ = 0.0f;

    // Переключатели видов
    bool show_graphs_ = true;
    bool show_text_view_ = false;
    bool compare_active_ = false;

    // Кеш для plot данных (полная история для всех пробов)
    struct ProbeCache {
        std::vector<float> xs;
        std::vector<float> vm;
        std::vector<float> ions[ION_COUNT];
    };
    std::vector<ProbeCache> probe_cache_;

    void RenderControls();
    void RenderGraphs();
    void RenderTextView();
};
