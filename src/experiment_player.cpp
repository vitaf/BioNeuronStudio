// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// experiment_player.cpp — воспроизведение эксперимента
#include "debug_log.h"
#include "experiment_player.h"
#include <imgui.h>
#include <implot.h>
#include <cstdio>
#include <cmath>
#include <algorithm>

bool ExperimentPlayer::Load(const ExperimentData& data) {
    // Полная валидация перед загрузкой
    if (data.empty()) {
        LOG("error", "[ExperimentPlayer] Load failed: empty data");
        return false;
    }
    if (data.frame_stride == 0 || data.frame_stride > 1000) {
        LOG("error", "[ExperimentPlayer] Load failed: bad frame_stride=%u", data.frame_stride);
        return false;
    }
    if (data.meta.tick_count == 0 || data.meta.tick_count > 10000000) {
        LOG("error", "[ExperimentPlayer] Load failed: bad tick_count=%u", data.meta.tick_count);
        return false;
    }
    size_t expected = (size_t)data.meta.tick_count * data.frame_stride;
    if (data.frames.size() < expected) {
        LOG("error", "[ExperimentPlayer] Load failed: frames too small "
            "(need %zu, got %zu, tick_count=%u, stride=%u)",
            expected, data.frames.size(), data.meta.tick_count, data.frame_stride);
        return false;
    }
    if (data.probes.empty() || data.probes.size() > 256) {
        LOG("error", "[ExperimentPlayer] Load failed: bad probe count=%zu", data.probes.size());
        return false;
    }
    // Проверка что meta.name не пустой (иначе ImGui упадёт)
    if (data.meta.name.empty()) {
        LOG("error", "[ExperimentPlayer] Load failed: empty experiment name");
        return false;
    }

    // Безопасное копирование
    data_ = data;
    current_frame_ = 0;
    cursor_tick_val_ = 0.0f;
    playing_ = false;
    accumulated_time_ = 0.0f;
    show_graphs_ = true;
    show_text_view_ = false;
    compare_active_ = false;
    loaded_ = false; // сбрасываем перед BuildCache

    BuildCache();
    loaded_ = true;
    return true;
}

void ExperimentPlayer::Unload() {
    loaded_ = false;
    data_.clear();
    probe_cache_.clear();
    current_frame_ = 0;
    playing_ = false;
}

void ExperimentPlayer::BuildCache() {
    probe_cache_.clear();
    probe_cache_.resize(data_.probes.size());

    for (size_t pi = 0; pi < data_.probes.size(); pi++) {
        auto& cache = probe_cache_[pi];
        const auto& cfg = data_.probes[pi];

        size_t n = data_.meta.tick_count;
        cache.xs.resize(n);
        if (cfg.record_vm) cache.vm.resize(n);
        for (int i = 0; i < ION_COUNT; i++)
            if (cfg.record_ions[i]) cache.ions[i].resize(n);

        for (uint32_t fi = 0; fi < n; fi++) {
            const float* f = data_.frame_data(fi);
            if (!f) continue;
            cache.xs[fi] = f[0];

            uint32_t offset = 1;
            for (size_t pj = 0; pj < pi; pj++)
                offset += data_.probes[pj].channels;

            if (cfg.record_vm && offset < data_.frame_stride)
                cache.vm[fi] = f[offset++];
            for (int i = 0; i < ION_COUNT; i++)
                if (cfg.record_ions[i] && offset < data_.frame_stride)
                    cache.ions[i][fi] = f[offset++];
        }
    }
}

float ExperimentPlayer::GetChannelValue(uint32_t frame_idx, uint32_t probe_idx,
                                          int channel) const {
    if (probe_idx >= probe_cache_.size()) return 0.0f;
    if (frame_idx >= data_.meta.tick_count) return 0.0f;

    const auto& cache = probe_cache_[probe_idx];
    if (frame_idx >= cache.xs.size()) return 0.0f;

    if (channel == 0) return cache.vm[frame_idx];
    if (channel >= 1 && channel <= 4)
        return cache.ions[channel - 1][frame_idx];
    return 0.0f;
}

void ExperimentPlayer::Render(float dt) {
    if (!loaded_) return;

    // Полная проверка целостности перед рендерингом
    if (data_.frame_stride == 0 || data_.meta.tick_count == 0 ||
        data_.probes.empty() || data_.frames.size() < (size_t)data_.meta.tick_count * data_.frame_stride ||
        data_.meta.name.empty()) {
        ImGui::TextColored(ImVec4(1,0.3f,0.3f,1), "Ошибка: данные эксперимента повреждены.");
        ImGui::Text("tick=%u stride=%u probes=%zu frames=%zu name='%s'",
            data_.meta.tick_count, data_.frame_stride, data_.probes.size(), data_.frames.size(),
            data_.meta.name.c_str());
        return;
    }

    // Автопродвижение: плавное, без рывков (30 кадров/сек при 1x)
    if (playing_ && data_.meta.tick_count > 0) {
        float speeds[] = {0.001f, 0.01f, 0.1f, 0.25f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f};
        float sim_speed = speeds[speed_index_];
        accumulated_time_ += dt * sim_speed * 30.0f;

        int max_frame = (int)data_.meta.tick_count - 1;
        while (accumulated_time_ >= 1.0f && current_frame_ < max_frame) {
            current_frame_++;
            accumulated_time_ -= 1.0f;
        }
        if (current_frame_ >= max_frame) {
            playing_ = false;
            current_frame_ = max_frame;
            accumulated_time_ = 0.0f;
        }

        const float* f_cur = data_.frame_data((uint32_t)current_frame_);
        if (f_cur) cursor_tick_val_ = f_cur[0];
    }

    if (!ImGui::Begin(TR("panel.experiment.player_title"), &loaded_,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        return;
    }

    // ── Метаданные ──────────────────────────────────────────────────────
    ImGui::Text("Эксперимент: %s", data_.meta.name.c_str());
    ImGui::SameLine(250);
    ImGui::TextDisabled("Дата: %s", data_.meta.date.c_str());
    ImGui::SameLine(500);
    ImGui::TextDisabled("Модель: %s", data_.meta.model_name.c_str());
    ImGui::SameLine();
    ImGui::TextDisabled("Клетка: %s", data_.meta.cell_type.c_str());

    ImGui::Separator();

    // ── Панель управления ───────────────────────────────────────────────
    RenderControls();

    ImGui::Separator();

    // ── Графики ─────────────────────────────────────────────────────────
    bool show_graphs = show_graphs_;
    bool show_table = show_text_view_;

    // Если ничего не выбрано — показываем только графики
    if (!show_graphs && !show_table) show_graphs = true;

    if (show_graphs && show_table) {
        ImGui::BeginChild("##graph_area", ImVec2(0, -150), ImGuiChildFlags_Borders);
        RenderGraphs();
        ImGui::EndChild();
        RenderTextView();
    } else if (show_graphs) {
        RenderGraphs();
    } else if (show_table) {
        RenderTextView();
    }

    ImGui::End();
}

void ExperimentPlayer::RenderControls() {
    uint32_t tick_count = data_.meta.tick_count;
    if (tick_count < 1) tick_count = 1;

    // Play/Pause
    const char* play_label = playing_ ? "||" : ">";
    if (ImGui::Button(play_label, ImVec2(30, 0))) {
        playing_ = !playing_;
    }
    ImGui::SameLine();

    // Stop
    if (ImGui::Button("[]", ImVec2(30, 0))) {
        playing_ = false;
        current_frame_ = 0;
        cursor_tick_val_ = 0.0f;
    }
    ImGui::SameLine();

    // Скорость (синхронизирована с симуляцией)
    const char* speeds[] = {"1/1000x", "1/100x", "1/10x", "1/4x", "1/2x", TR("menu.simulation.speed_1x"), TR("menu.simulation.speed_2x"), "5x", "10x"};
    ImGui::SetNextItemWidth(90);
    ImGui::Combo("##speed", &speed_index_, speeds, 9);
    ImGui::SameLine();

    // Скруббер (кадры записи, синхронно с графиком)
    int frame = current_frame_;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 200);
    if (ImGui::SliderInt("##scrubber", &frame, 0, (int)tick_count - 1)) {
        current_frame_ = frame;
        playing_ = false;
    }
    ImGui::SameLine();
    const float* tf = data_.frame_data((uint32_t)current_frame_);
    ImGui::TextDisabled("тик %.0f | %d/%u | [ext]=вне [int]=внутри", tf?tf[0]:0.0f, current_frame_, tick_count-1);
    ImGui::SameLine();

    // Счётчик
    ImGui::Text("Кадр: %d / %u", current_frame_, tick_count);

    // Переключатели видов
    ImGui::Checkbox(TR("menu.window.plot"), &show_graphs_);
    ImGui::SameLine();
    ImGui::Checkbox("Текстовый просмотр", &show_text_view_);
    ImGui::SameLine();

    // Сравнение с записью
    if (on_toggle_compare) {
        if (ImGui::Checkbox("Сравнить с записью", &compare_active_)) {
            on_toggle_compare(compare_active_);
        }
    }
    ImGui::SameLine();

    // Кнопка «Повторить»
    if (on_repeat_experiment) {
        bool has_bion = !data_.meta.bion_file_path.empty() || !data_.meta.model_name.empty();
        if (!has_bion) {
            ImGui::BeginDisabled();
            ImGui::Button(TR("menu.edit.redo"), ImVec2(90, 0));
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("Не указан путь к .bion модели");
            ImGui::EndDisabled();
        } else {
            if (ImGui::Button(TR("menu.edit.redo"), ImVec2(90, 0))) {
                on_repeat_experiment();
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Загрузить модель, настроить пробы и запустить симуляцию заново");
        }
    }
    // Кнопка «Шаблон»
    ImGui::SameLine();
    if (on_save_template) {
        if (ImGui::Button("Шаблон", ImVec2(70, 0))) {
            on_save_template();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Сохранить настройки как шаблон для повторного использования");
    }

    // ── Статус детекции (если есть в .bexp) ──────────────────────────
    if (data_.meta.detection.enabled) {
        ImGui::Spacing();
        ImGui::SeparatorText("Детекция");
        auto& d = data_.meta.detection;
        ImGui::Text("Метрика: %s", d.metric.c_str());
        ImGui::SameLine(0, 20);
        ImGui::Text("Условие: %s", d.condition.c_str());
        ImGui::Text("Ожидаемый диапазон: [%.2f, %.2f]", d.expected_min, d.expected_max);
        if (!d.probe_label.empty())
            ImGui::Text("Проб: %s (seg #%u)", d.probe_label.c_str(), d.output_segment_id);
        // Подсказка
        ImGui::SameLine();
        ImGui::TextDisabled("(?)");
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Детекция встроена в .bexp-файл при записи шаблона. "
                             "Проверьте, попадают ли ваши измерения в ожидаемый диапазон.");
    }
}

void ExperimentPlayer::RenderGraphs() {
    if (data_.meta.tick_count == 0 || probe_cache_.empty()) {
        ImGui::TextDisabled("Нет данных для отображения.");
        return;
    }

    // Определяем, какие каналы есть
    bool has_vm = false, has_ion[ION_COUNT] = {};
    for (const auto& cfg : data_.probes) {
        if (cfg.record_vm) has_vm = true;
        for (int i = 0; i < ION_COUNT; i++)
            if (cfg.record_ions[i]) has_ion[i] = true;
    }

    int plot_count = (has_vm ? 1 : 0);
    for (int i = 0; i < ION_COUNT; i++)
        if (has_ion[i]) plot_count++;
    if (plot_count == 0) return;

    float plot_height = ImGui::GetContentRegionAvail().y / (float)plot_count;
    if (plot_height < 80.0f) plot_height = 80.0f;

    // ── V_m ─────────────────────────────────────────────────────────────
    if (has_vm && probe_cache_.size() > 0 && !probe_cache_[0].xs.empty()) {
        if (ImPlot::BeginPlot("V_m", ImVec2(-1, plot_height))) {
            ImPlot::SetupAxes("тик", "mV");
            double max_x = probe_cache_.empty() ? (double)data_.meta.tick_count
                : (probe_cache_[0].xs.empty() ? 0.0 : (double)probe_cache_[0].xs.back());
            ImPlot::SetupAxisLimits(ImAxis_X1, 0.0, max_x > 0 ? max_x + 50.0 : 210.0, ImGuiCond_Always);
            ImPlot::SetupAxisLimits(ImAxis_Y1, -90.0, 110.0, ImGuiCond_Once);
            ImPlot::SetupAxis(ImAxis_X1, nullptr, ImPlotAxisFlags_NoHighlight);

            double cursor_x = (double)cursor_tick_val_;
            ImPlot::DragLineX(0, &cursor_x, ImVec4(1, 1, 1, 0.7f), 1.5f);
            cursor_tick_val_ = (float)cursor_x;

            // Сначала рисуем все линии
            std::vector<std::pair<float,size_t>> vm_at_cursor;
            for (size_t pi = 0; pi < probe_cache_.size(); pi++) {
                const auto& cfg = data_.probes[pi];
                if (!cfg.record_vm) continue;
                const auto& cache = probe_cache_[pi];
                if (cache.vm.empty()) continue;
                ImPlot::PlotLine(cfg.label, cache.xs.data(), cache.vm.data(),
                    (int)cache.vm.size(),
                    ImPlotSpec(ImPlotProp_LineColor,
                        ImVec4(cfg.color[0], cfg.color[1], cfg.color[2], 1.0f)));
                // Собираем значения в точке курсора
                if (cursor_x >= 0 && cursor_x <= max_x) {
                    int nearest = 0; float best = 1e9f;
                    for (size_t fi = 0; fi < cache.xs.size(); fi++)
                        { float d = fabsf(cache.xs[fi]-(float)cursor_x); if(d<best){best=d;nearest=(int)fi;} }
                    if (nearest < (int)cache.vm.size())
                        vm_at_cursor.push_back({cache.vm[nearest], pi});
                }
            }
            // Аннотации с разносом по вертикали (сортировка по V_m)
            std::sort(vm_at_cursor.begin(), vm_at_cursor.end());
            for (size_t rank = 0; rank < vm_at_cursor.size(); rank++) {
                size_t pi = vm_at_cursor[rank].second;
                const auto& cfg = data_.probes[pi];
                float val = vm_at_cursor[rank].first;
                ImPlot::Annotation(cursor_x, (double)val,
                    ImVec4(cfg.color[0], cfg.color[1], cfg.color[2], 1.0f),
                    ImVec2(10, -10 - (float)rank * 20), true,
                    "%s: %.1f mV", cfg.label, val);
            }
            ImPlot::TagX(cursor_x, ImVec4(1, 1, 1, 0.7f), "t=%.0f", cursor_x);
            ImPlot::EndPlot();
        }
    }

    // ── Ионы ────────────────────────────────────────────────────────────
    auto plotIon = [&](int ion_idx, const char* title, const char* ylabel,
                        float ymin, float ymax) {
        if (!has_ion[ion_idx] || !title || !ylabel) return;
        if (ImPlot::BeginPlot(title, ImVec2(-1, plot_height))) {
            ImPlot::SetupAxes("тик", ylabel);
            double max_ix = probe_cache_.empty() ? (double)data_.meta.tick_count
                : (probe_cache_[0].xs.empty() ? 0.0 : (double)probe_cache_[0].xs.back());
            ImPlot::SetupAxisLimits(ImAxis_X1, 0.0, max_ix > 0 ? max_ix + 50.0 : 210.0, ImGuiCond_Always);
            ImPlot::SetupAxisLimits(ImAxis_Y1, (double)ymin, (double)ymax);
            ImPlot::SetupAxis(ImAxis_X1, nullptr, ImPlotAxisFlags_NoHighlight);

            double cursor_x = (double)cursor_tick_val_;
            ImPlot::DragLineX(1 + ion_idx, &cursor_x,
                ImVec4(1, 1, 1, 0.7f), 1.5f);
            cursor_tick_val_ = (float)cursor_x;

            for (size_t pi = 0; pi < probe_cache_.size(); pi++) {
                const auto& cfg = data_.probes[pi];
                if (!cfg.record_ions[ion_idx]) continue;
                const auto& cache = probe_cache_[pi];
                if (cache.ions[ion_idx].empty()) continue;

                ImPlot::PlotLine(cfg.label, cache.xs.data(),
                    cache.ions[ion_idx].data(), (int)cache.ions[ion_idx].size(),
                    ImPlotSpec(ImPlotProp_LineColor,
                        ImVec4(cfg.color[0], cfg.color[1], cfg.color[2], 1.0f)));

                if (cursor_x >= 0 && cursor_x <= max_ix) {
                    int nearest_frame = 0; float best = 1e9f;
                    for (size_t fi = 0; fi < cache.xs.size(); fi++)
                        { float d = fabsf(cache.xs[fi] - (float)cursor_x); if (d < best) { best = d; nearest_frame = (int)fi; } }
                    if (nearest_frame < (int)cache.ions[ion_idx].size()) {
                        float val = cache.ions[ion_idx][nearest_frame];
                        ImPlot::Annotation(cursor_x, (double)val,
                            ImVec4(cfg.color[0], cfg.color[1], cfg.color[2], 1.0f),
                            ImVec2(10, -10), true, "%s: %.2f %s", title, val, ylabel);
                    }
                }
            }
            ImPlot::TagX(cursor_x, ImVec4(1, 1, 1, 0.7f), "t=%.0f", cursor_x);
            ImPlot::EndPlot();
        }
    };

    // Динамические графики ионов: собираем какие ионы записаны
    static const char* kIonNames[ION_COUNT] = {TR("data.visual_mode.na"), TR("data.visual_mode.k"), TR("data.visual_mode.ca"), TR("data.visual_mode.cl"), TR("data.visual_mode.mg")};
    static const char* kIonUnits[ION_COUNT] = {"mM", "mM", "mM", "mM", "mM"};
    static float kIonYMin[ION_COUNT] = {130.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    static float kIonYMax[ION_COUNT] = {160.0f, 20.0f, 0.002f, 20.0f, 5.0f};

    for (int i = 0; i < ION_COUNT; i++)
        if (has_ion[i] && kIonNames[i] && kIonUnits[i])
            plotIon(i, kIonNames[i], kIonUnits[i], kIonYMin[i], kIonYMax[i]);
}

void ExperimentPlayer::RenderTextView() {
    if (data_.meta.tick_count == 0) {
        ImGui::TextDisabled("Нет данных.");
        return;
    }

    const float* f = data_.frame_data((uint32_t)current_frame_);
    if (!f) return;

    ImGui::Text("Кадр %d / Тик %.0f", current_frame_, f[0]);
    ImGui::Separator();

    ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders
                          | ImGuiTableFlags_ScrollY;
    // Собираем какие ионы записаны (для динамических колонок)
    bool has_ion_tv[ION_COUNT] = {};
    for (auto& cfg : data_.probes) for (int i = 0; i < ION_COUNT; i++) if (cfg.record_ions[i]) has_ion_tv[i] = true;

    // Динамические колонки: база + активные ионы
    int ncols = 3; // Проб, Размещение, V_m
    for (int i = 0; i < ION_COUNT; i++) if (has_ion_tv[i]) ncols++;

    // Сводка по инжекциям и стимуляции
    static const char* kIonNamesTV[ION_COUNT] = {TR("data.visual_mode.na"),TR("data.visual_mode.k"),TR("data.visual_mode.ca"),TR("data.visual_mode.cl"),TR("data.visual_mode.mg")};
    for (auto& cfg : data_.probes) {
        if (cfg.inject_enabled) {
            float total = cfg.inject_amount * (float)data_.meta.tick_count / 100.0f;
            const char* sub = (cfg.inject_substance>=0&&cfg.inject_substance<ION_COUNT) ? kIonNamesTV[cfg.inject_substance] : "?";
            ImGui::TextColored(ImVec4(1.0f,0.6f,0.2f,1.0f), "%s: введено ~%.1f мМ %s за %u кадров",
                cfg.label, total, sub, data_.meta.tick_count);
        }
        if (cfg.stim_enabled) {
            const char* st = cfg.stim_type==1?"ramp":(cfg.stim_type==2?"train":"pulse");
            ImGui::TextColored(ImVec4(1.0f,0.3f,0.3f,1.0f), "%s: стим %s %.0f→%.0f pA × %.0f ms",
                cfg.label, st, 0.0f, cfg.stim_amplitude_pA, cfg.stim_duration_ms);
        }
    }

    if (ImGui::BeginTable("##tv", ncols, flags,
            ImVec2(0, ImGui::GetContentRegionAvail().y))) {
        ImGui::TableSetupColumn("Проб");
        ImGui::TableSetupColumn("Размещение");
        ImGui::TableSetupColumn("V_m (mV)");
        static const char* kIonNamesTV[ION_COUNT] = {"Na⁺ (mM)","K⁺ (mM)","Ca²⁺ (mM)","Cl⁻ (mM)","Mg²⁺ (mM)"};
        for (int i = 0; i < ION_COUNT; i++) if (has_ion_tv[i]) ImGui::TableSetupColumn(kIonNamesTV[i]);
        ImGui::TableHeadersRow();

        uint32_t offset = 1;
        for (size_t pi = 0; pi < data_.probes.size(); pi++) {
            const auto& cfg = data_.probes[pi];
            if (offset + cfg.channels > data_.frame_stride) break;

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(cfg.label);
            ImGui::TableNextColumn();
            if (cfg.type == ProbeType::ION_SELECTIVE) ImGui::TextUnformatted("ион-селект.");
            else if (cfg.placement == 0) ImGui::TextUnformatted("внеклет.");
            else if (cfg.placement == 1) ImGui::TextUnformatted("внутриклет.");
            else ImGui::TextUnformatted("—");
            // Показ инжекции/стимуляции
            if (cfg.inject_enabled) {
                ImGui::SameLine();
                static const char* ion_names[]={TR("data.visual_mode.na"),TR("data.visual_mode.k"),TR("data.visual_mode.ca"),TR("data.visual_mode.cl"),TR("data.visual_mode.mg")};
                const char* sub = (cfg.inject_substance>=0&&cfg.inject_substance<5) ? ion_names[cfg.inject_substance] : "?";
                ImGui::TextDisabled(" ввод %s %.2f мМ", sub, cfg.inject_amount);
            }
            if (cfg.stim_enabled) {
                ImGui::SameLine();
                const char* stype = cfg.stim_type==1 ? "ramp" : (cfg.stim_type==2 ? "train" : "pulse");
                ImGui::TextDisabled(" стим %s %.0fpA %.0fms", stype, cfg.stim_amplitude_pA, cfg.stim_duration_ms);
            }

            if (cfg.record_vm) {
                ImGui::TableNextColumn();
                ImGui::Text("%.2f", f[offset]);
                offset++;
            } else {
                ImGui::TableNextColumn();
                ImGui::TextUnformatted("-");
            }

            for (int i = 0; i < ION_COUNT; i++) {
                if (!has_ion_tv[i]) continue;
                ImGui::TableNextColumn();
                if (cfg.record_ions[i]) {
                    ImGui::Text("%.4f", f[offset]);
                    offset++;
                } else {
                    ImGui::TextUnformatted("-");
                }
            }
        }
        ImGui::EndTable();
    }
}
