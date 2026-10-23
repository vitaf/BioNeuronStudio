// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_subjects_panel.h — единая панель управления подопытными (генерация + эмуляция + 3D)

#pragma once
#include "../data_model.h"
#include <functional>
#include <string>
#include <thread>
#include <mutex>

// Forward declarations — избегаем тяжёлых include'ов в app.h
class TadpoleEmulation;
struct TadpoleGenerationParams;

class TestSubjectsPanel {
public:
    void Render(NetworkModel& model);
    void Shutdown();  // join фоновых потоков при завершении приложения
    bool show_tadpole_panel = false;

    TadpoleEmulation* tadpole_emu = nullptr;
    class SimulationBridge* sim_bridge = nullptr;  // для Core API (стимулы)
    std::function<void(const NetworkModel&)> on_connectome_generated;
    std::function<void()> on_start_emulation;  // запустить Core симуляцию

private:
    void RenderTadpolePanel(NetworkModel& model);

    int   tadpole_stage_ = 1;
    bool  tadpole_consolidation_ = false;  // включить консолидацию
    char  tadpole_status_[256] = "Готов";
    bool  tadpole_generated_ = false;
    NetworkModel tadpole_model_;

    // Асинхронная генерация
    std::thread generation_thread_;
    std::mutex  generation_mutex_;
    bool generating_ = false;
    bool network_ready_ = false;
    NetworkModel pending_network_;
    std::string pending_status_;

    // Прогресс генерации (percent 0..100, пишется из фонового потока)
    int  gen_phase_ = 0;
    int  gen_total_ = 100;
    char gen_label_[128] = "";

    // Фоновая загрузка в редактор
    std::thread load_thread_;
    bool loading_into_editor_ = false;
    bool load_ready_ = false;
    NetworkModel saved_model_;
    int  save_phase_ = 0;
    int  save_total_ = 100;
    char save_label_[128] = "";
};
