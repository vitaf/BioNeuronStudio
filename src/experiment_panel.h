// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// experiment_panel.h — браузер экспериментов (таблица, поиск, диалоги)
#include "experiment_manager.h"
#include <functional>
#include <string>

class ExperimentPanel {
public:
    void Render(ExperimentManager& manager);

    // Авто-определение типа клетки из загруженной модели
    void AutoDetectCellType(const class NetworkModel& model);

    // Диалог нового эксперимента
    bool show_new_experiment_dialog_ = false;
    // Диалог настройки повтора эксперимента
    bool show_repeat_dialog_ = false;

    // Колбэки
    std::function<void(const char* path)> on_load_experiment;
    std::function<void(const char* name, const char* desc, const char* cell_type, int record_interval)> on_start_recording;
    std::function<void(bool record_new)> on_confirm_repeat;  // подтверждение повтора
    std::function<void(const char* bexp_path)> on_repeat_from_browser;  // повторить из контекстного меню
    std::function<void(int param_type, int probe_idx, float min_val, float max_val, float step, bool record)> on_start_batch;

    // Открыть диалог повтора извне
    void OpenRepeatDialog(const ExperimentData& data);

private:
    // Состояние таблицы
    int sort_column_ = 2;       // по дате по умолчанию
    bool sort_ascending_ = false;
    char search_buf_[256] = {};

    // Диалог нового эксперимента
    char new_name_buf_[128] = {};
    char new_desc_buf_[256] = {};
    int  new_cell_type_ = 0;
    int  new_record_interval_ = 25;  // запись каждые N тиков

    // Диалог удаления
    int delete_index_ = -1;

    // Диалог повтора
    const ExperimentData* repeat_data_ = nullptr;
    bool repeat_record_new_ = false;  // записать новый .bexp

    // Диалог пакетного повтора
    bool show_batch_dialog_ = false;
    int batch_param_type_ = 0;   // 0=stim_amp, 1=stim_dur, 2=inject_amt
    int batch_probe_idx_ = 0;
    float batch_min_ = 50.0f, batch_max_ = 200.0f, batch_step_ = 50.0f;
    bool batch_record_ = true;

    void OpenBatchDialog(const ExperimentData& data);
    void RenderBatchDialog();

    void RenderNewExperimentDialog();
    void RenderDeleteConfirmDialog(ExperimentManager& manager);
    void RenderRepeatExperimentDialog();
};
