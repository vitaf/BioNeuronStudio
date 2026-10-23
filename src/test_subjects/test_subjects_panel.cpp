// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_subjects_panel.cpp — единая панель: генерация + эмуляция + 3D + сенсоры

#include "test_subjects_panel.h"
#include "tadpole/tadpole_emulation.h"
#include "tadpole/tadpole_develop.h"
#include "tadpole/tadpole_debug_network.h"
#include "serialization.h"
#include <imgui.h>
#include <cstdio>
#include <cmath>

void TestSubjectsPanel::Render(NetworkModel& model) {
    if (show_tadpole_panel) {
        RenderTadpolePanel(model);
    }
}

void TestSubjectsPanel::Shutdown() {
    // Останавливаем фоновые потоки и дожидаемся их завершения
    generating_ = false;
    loading_into_editor_ = false;
    network_ready_ = false;
    load_ready_ = false;
    if (generation_thread_.joinable()) generation_thread_.join();
    if (load_thread_.joinable()) load_thread_.join();
}

void TestSubjectsPanel::RenderTadpolePanel(NetworkModel& model) {
    static int trp=0; if(trp<3){printf("[GUI-TEST] RenderTadpolePanel entry\n"); fflush(stdout); trp++;}
    if (!ImGui::Begin(TR("panel.test_subjects.title"), &show_tadpole_panel)) {
        ImGui::End();
        return;
    }

    // ═══════════════════════════════════════════════════════════════════════
    // РАЗДЕЛ 1: Генерация коннектома
    // ═══════════════════════════════════════════════════════════════════════
    ImGui::TextColored(ImVec4(0.4f, 0.9f, 1.0f, 1.0f), "ГЕНЕРАЦИЯ КОННЕКТОМА");
    ImGui::Separator();

    ImGui::TextWrapped("Модель Roberts et al. (2014): 7 правил роста аксонов, "
                       "вероятностный синаптогенез, CPG-сеть ~200 нейронов.");

    ImGui::Text("Стадия:");
    const char* stages[] = {"Early Tailbud (~24 hpf)", "Late Tailbud (~36 hpf)",
                            "Hatching (~48 hpf)", "Free Swimming (~72 hpf)"};
    ImGui::Combo("##stage", &tadpole_stage_, stages, 4);
    ImGui::SameLine();
    ImGui::Checkbox("Консолидация", &tadpole_consolidation_);

    // ── Проверка завершения фоновой генерации ──────────────────────
    if (network_ready_) {
        std::lock_guard<std::mutex> lock(generation_mutex_);
        if (generation_thread_.joinable()) generation_thread_.join();
        tadpole_model_ = std::move(pending_network_);
        snprintf(tadpole_status_, sizeof(tadpole_status_), "%s", pending_status_.c_str());
        printf("[GUI-TEST] GENERATE done (async): %zu segs\n", tadpole_model_.segments.size()); fflush(stdout);
        tadpole_generated_ = true;
        network_ready_ = false;
        generating_ = false;
    }

    // ── Проверка завершения фонового сохранения в редактор ──────
    if (load_ready_) {
        std::lock_guard<std::mutex> lock(generation_mutex_);
        if (load_thread_.joinable()) load_thread_.join();
        // Применяем сохранённую модель к основному интерфейсу
        model = saved_model_;
        model.dirty = true;
        rebuild_neuron_tree(model);
        if (on_connectome_generated) on_connectome_generated(saved_model_);
        snprintf(tadpole_status_, sizeof(tadpole_status_),
                 "Загружено! %zu нейронов", model.neurons.size());
        loading_into_editor_ = false;
        load_ready_ = false;
    }

    // CPG шаблон: 6 сегментов × 6 нейронов + 2 dlc = 38 нейронов (+ 72 глии = 110 клеток)
    if (ImGui::Button("Отладка: CPG шаблон", ImVec2(200, 22))) {
        printf("[GUI-TEST] CPG TEMPLATE button clicked\n"); fflush(stdout);
        NetworkModel debug_net;
        generate_debug_tadpole_network(debug_net);
        pending_network_ = std::move(debug_net);
        pending_status_ = "OK: CPG шаблон готов (38 нейронов, 6 сегментов)";
        network_ready_ = true;
        snprintf(tadpole_status_, sizeof(tadpole_status_), "%s", pending_status_.c_str());
    }
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("CPG шаблон: 38 нейронов (6 dIN+6 cIN+6 MN на сторону + 2 dlc), 6 спинальных сегментов. Параметры из cpg_config.h.");

    ImGui::Spacing();

    if (generating_) {
        // Прогресс-бар во время генерации
        float frac = gen_total_ > 0 ? (float)gen_phase_ / (float)gen_total_ : 0.0f;
        ImGui::ProgressBar(frac, ImVec2(280, 22));
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.4f, 1.0f), "%s", gen_label_);
    } else {
        if (ImGui::Button("Сгенерировать коннектом", ImVec2(200, 25))) {
            printf("[GUI-TEST] GENERATE button clicked (async)\n"); fflush(stdout);
            generating_ = true;
            gen_phase_ = 0; gen_total_ = 100;
            snprintf(gen_label_, sizeof(gen_label_), "Подготовка...");
            snprintf(tadpole_status_, sizeof(tadpole_status_), "Генерация...");
            int stage = tadpole_stage_;
            bool cons = tadpole_consolidation_;
            generation_thread_ = std::thread([this, stage, cons]() {
                TadpoleGenerationParams params;
                params.stage = static_cast<TadpoleStage>(stage);
                params = default_tadpole_params(params.stage);
                params.enable_consolidation = cons;
                params.enable_stdp = cons;
                TadpoleDevelop dev(params);
                // Коллбэк прогресса: percent 0..100 + описание этапа
                dev.set_progress_callback([this](int percent, const char* label) {
                    std::lock_guard<std::mutex> lock(generation_mutex_);
                    gen_phase_ = percent;
                    gen_total_ = 100;
                    snprintf(gen_label_, sizeof(gen_label_), "%s", label);
                });
                NetworkModel result = dev.generate_connectome();
                std::lock_guard<std::mutex> lock(generation_mutex_);
                pending_network_ = std::move(result);
                char buf[256];
                snprintf(buf, sizeof(buf), "OK: %zu сегментов, %zu синапсов",
                         pending_network_.segments.size(), pending_network_.synapses.size());
                pending_status_ = buf;
                network_ready_ = true;
            });
        }
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "%s", tadpole_status_);
    }

    if (tadpole_generated_) {
        if (loading_into_editor_) {
            float frac = save_total_ > 0 ? (float)save_phase_ / (float)save_total_ : 0.0f;
            ImGui::ProgressBar(frac, ImVec2(280, 22));
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.4f, 1.0f), "%s", save_label_);
        } else {
            if (ImGui::Button("Загрузить в редактор", ImVec2(200, 25))) {
                printf("[GUI-TEST] LOAD button clicked (async save)\n"); fflush(stdout);
                loading_into_editor_ = true;
                load_ready_ = false;
                save_phase_ = 0; save_total_ = 100;
                snprintf(save_label_, sizeof(save_label_), "Сохранение...");
                NetworkModel captured = tadpole_model_;
                auto saved_hm = model.show_vm_heatmap; auto saved_net = model.show_network;
                auto saved_vis = model.visual_mode; auto saved_hist = model.histology_mode;
                auto saved_step = model.activity_step_mv; auto saved_src = model.activity_source;
                auto cb = on_connectome_generated;

                load_thread_ = std::thread([this, captured, saved_hm, saved_net,
                                             saved_vis, saved_hist, saved_step,
                                             saved_src, cb]() {
                    ::SaveNetwork(captured, "network.bion",
                        [this](int pct, const char* label) {
                            std::lock_guard<std::mutex> lock(generation_mutex_);
                            save_phase_ = pct;
                            snprintf(save_label_, sizeof(save_label_), "%s", label);
                        });
                    std::lock_guard<std::mutex> lock(generation_mutex_);
                    saved_model_ = captured;
                    saved_model_.show_vm_heatmap = saved_hm;
                    saved_model_.show_network = saved_net;
                    saved_model_.visual_mode = saved_vis;
                    saved_model_.histology_mode = saved_hist;
                    saved_model_.activity_step_mv = saved_step;
                    saved_model_.activity_source = saved_src;
                    saved_model_.dirty = true;
                    saved_model_.bion_filename = "network.bion";
                    load_ready_ = true;
                });
            }
        }
    }

    // ═══════════════════════════════════════════════════════════════════════
    // РАЗДЕЛ 2: Эмуляция (3D-тело + среда + сенсоры)
    // ═══════════════════════════════════════════════════════════════════════
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.4f, 0.9f, 1.0f, 1.0f), "3D-ТЕЛО И СРЕДА ОБИТАНИЯ");
    ImGui::Separator();

    if (!tadpole_emu) {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.3f, 1.0f),
                           "Эмуляция не привязана. Откройте Лаборатория → External Interfaces.");
        ImGui::End();
        return;
    }

    bool running = tadpole_emu->running;

    // Кнопка запуска/остановки
    if (!running) {
        if (ImGui::Button("▶ Запустить эмуляцию + симуляцию", ImVec2(280, 30))) {
            // Загружаем отладочную/сгенерированную сеть в основную модель
            if (tadpole_generated_ && tadpole_model_.segments.size() > 0) {
                printf("[GUI-TEST] Loading tadpole model into main model (%zu segs)\n",
                       tadpole_model_.segments.size()); fflush(stdout);
                // Сохраняем настройки визуализации
                bool saved_hm = model.show_vm_heatmap, saved_net = model.show_network;
                VisualMode saved_vis = model.visual_mode;
                HistologyMode saved_hist = model.histology_mode;
                float saved_step = model.activity_step_mv;
                ActivitySource saved_src = model.activity_source;
                model = tadpole_model_;
                model.show_vm_heatmap = true;  // ВКЛЮЧАЕМ heatmap!
                model.show_network = saved_net;
                model.visual_mode = saved_vis;
                model.histology_mode = saved_hist;
                model.activity_step_mv = saved_step;
                model.activity_source = saved_src;
                ::SaveNetwork(model, "network.bion");
                model.bion_filename = "network.bion";
                model.dirty = true;
                rebuild_neuron_tree(model);
            }
            tadpole_emu->reset_ontogenesis_state();
            tadpole_emu->init();
            if (tadpole_emu->running && on_start_emulation) {
                on_start_emulation();  // авто-старт Core
            }
        }
    } else {
        if (ImGui::Button("■ Остановить", ImVec2(200, 30))) {
            tadpole_emu->running = false;
        }
    }

    ImGui::SameLine();
    ImGui::Text("Статус: %s", running ? "▶ АКТИВНА" : "■ остановлена");

    if (running) {
        ImGui::Text("Частота CPG: %.0f Гц | Левая mn: %.2f | Правая mn: %.2f",
                    tadpole_emu->swim_frequency_,
                    tadpole_emu->body.left_mn_activation,
                    tadpole_emu->body.right_mn_activation);
    }

    // Настройки видимости
    ImGui::Checkbox("3D-тело", &tadpole_emu->show_body);
    ImGui::SameLine();
    ImGui::Checkbox("Среда", &tadpole_emu->show_habitat);
    ImGui::SameLine();
    ImGui::Checkbox("Нейросеть", &model.show_network);
    ImGui::SameLine();
    ImGui::Checkbox("Отладка: тело на месте", &tadpole_emu->debug_lock_body);
    ImGui::SameLine();
    ImGui::Checkbox("Глиальные связи", &model.show_glial_connections);

    ImGui::SliderFloat("Макс. частота плавания (Гц)", &tadpole_emu->swim_frequency_, 5.0f, 30.0f, "%.0f");
    ImGui::SameLine(); ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Urgency (голод+касание) модулирует от 10 Гц до этого максимума");

    // Онтогенез
    ImGui::Spacing();
    ImGui::Checkbox("Онтогенез (рост сегментов)", &tadpole_emu->ontogenesis_enabled);
    if (tadpole_emu->ontogenesis_enabled) {
        ImGui::Indent();
        ImGui::Text("Сегментов: %d / %d", tadpole_emu->current_segments_, tadpole_emu->target_segments_);
        ImGui::SliderInt("Цель", &tadpole_emu->target_segments_, 2, 10);
        ImGui::SliderInt("Тиков на рост", &tadpole_emu->ticks_per_growth_, 100, 10000);
        if (!running) {
            // Сброс при новой эмуляции
            tadpole_emu->current_segments_ = 2;
            tadpole_emu->ticks_since_growth_ = 0;
        }
        ImGui::Unindent();
    }

    // ═══════════════════════════════════════════════════════════════════════
    // РАЗДЕЛ 3: Стимулы (только когда эмуляция активна)
    // ═══════════════════════════════════════════════════════════════════════
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.4f, 0.9f, 1.0f, 1.0f), "СТИМУЛЫ");
    ImGui::Separator();

    if (!running) {
        ImGui::TextDisabled("Запустите эмуляцию для взаимодействия");
    } else {
        // Еда
        if (ImGui::Button("Бросить еду", ImVec2(140, 25))) {
            tadpole_emu->habitat.AddFood(glm::vec3(
                (rand() % 40 - 20) * 1.0f, -10.0f, (rand() % 100 - 100) * 1.0f));
        }
        ImGui::SameLine();
        ImGui::Text("Частиц: %d", (int)tadpole_emu->habitat.food.size());

        // Касание
        bool touch = tadpole_emu->habitat.touch_active;
        if (ImGui::Button(touch ? "Убрать касание" : "Касание (тактильный стимул)", ImVec2(200, 25))) {
            tadpole_emu->habitat.touch_active = !touch;
            tadpole_emu->habitat.touch_pos = glm::vec3(0, 90, 0);
        }
        ImGui::SameLine();
        ImGui::Text(touch ? "АКТИВНО" : "неактивно");

        // Свет
        float light = tadpole_emu->habitat.light_intensity;
        if (ImGui::Button(light > 0.5f ? "Выключить свет" : "Включить свет", ImVec2(140, 25))) {
            tadpole_emu->habitat.light_intensity = (light > 0.5f) ? 0.0f : 1.0f;
        }
        ImGui::SameLine();
        ImGui::Text("Интенсивность: %.1f", light);
        ImGui::SliderFloat("Яркость", &tadpole_emu->habitat.light_intensity, 0.0f, 2.0f);
        ImGui::SliderFloat3("Позиция света", &tadpole_emu->habitat.light_pos.x, -400.0f, 400.0f);

        // Преграда (тень)
        ImGui::Separator();
        bool bar = tadpole_emu->habitat.barrier.active;
        if (ImGui::Button(bar ? "Убрать преграду" : "Поставить преграду", ImVec2(180, 25))) {
            tadpole_emu->habitat.barrier.active = !bar;
        }
        if (bar) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.4f, 0.4f, 0.5f, 1.0f), "АКТИВНА");
            ImGui::SliderFloat3("Центр преграды", &tadpole_emu->habitat.barrier.center.x, -400.0f, 400.0f);
            ImGui::SliderFloat("Ширина", &tadpole_emu->habitat.barrier.width, 10.0f, 300.0f);
            ImGui::SliderFloat("Высота", &tadpole_emu->habitat.barrier.height, 10.0f, 300.0f);
            ImGui::SliderFloat("Непрозрачность", &tadpole_emu->habitat.barrier.opacity, 0.1f, 1.0f);
        }

        // Сброс
        if (ImGui::Button("Сбросить позу", ImVec2(140, 25))) {
            tadpole_emu->body.SetPosition(0, 0, 0);
            tadpole_emu->body.SetHeading(0);
        }
    }

    // ═══════════════════════════════════════════════════════════════════════
    // РАЗДЕЛ 4: Информация
    // ═══════════════════════════════════════════════════════════════════════
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.4f, 0.9f, 1.0f, 1.0f), "СОСТАВ СЕТИ");
    ImGui::Separator();

    ImGui::BulletText("RB (Rohon-Beard): тактильные сенсоры — дорсальные");
    ImGui::BulletText("dIN: возбуждающие CPG с PIR (T-Ca²⁺ + HCN Ih)");
    ImGui::BulletText("cIN: тормозные перекрёстные (глицинергические)");
    ImGui::BulletText("aIN: восходящие тормозные (GABA, ипсилатеральные)");
    ImGui::BulletText("mn: мотонейроны — выход на мышцы");
    ImGui::BulletText("dlc/MHR: стволовые инициаторы плавания (PIR- bursting)");
    ImGui::BulletText("Pineal: фоторецепторы (CNG-канал, GHK)");
    ImGui::BulletText("Hypothalamic: сенсоры голода (ATP-монитор, GHK)");
    ImGui::BulletText("Синапсы: AMPA/Glycine/GABA/Electrical gap junctions");
    ImGui::BulletText("STDP: CaMKII + Calcineurin + eCB");
    ImGui::BulletText("Консолидация: MAPK/ERK + IKK/NF-kB");

    ImGui::End();
}
