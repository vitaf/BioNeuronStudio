// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// probe_panel.cpp — реализация ProbeManager, ProbePanel, ProbeGraph
#include "probe_panel.h"
#include "experiment_data.h"
#include <imgui.h>
#include <implot.h>
#include <cstdio>
#include <cmath>
#include <cstring>

// ── ProbeManager ──────────────────────────────────────────────────────────

void ProbeManager::onModelChanged(const NetworkModel& model) {
    // Синхронизируем записи с пробами: удаляем лишние, добавляем новые
    recordings.resize(model.probes.size());
}

void ProbeManager::onPreTick(NetworkModel& model, SimulationBridge& bridge) {
    for (size_t pi = 0; pi < model.probes.size(); pi++) {
        const Probe& probe = model.probes[pi];
        auto* seg = model.find_segment(probe.segment_id);
        if (!seg) continue;

        if (probe.type == ProbeType::ELECTRODE && probe.stim_enabled) {
            bridge.addCurrentStimulus(probe.segment_id,
                probe.stim_amplitude_pA,
                probe.stim_duration_ms,
                probe.stim_delay_ms);
        }

        if (probe.type == ProbeType::CANNULE && probe.inject_enabled) {
            if (probe.substance_type == CannulaSubstance::ION) {
                bool extracellular = (probe.cannula_placement == CannulaPlacement::EXTRACELLULAR);
                bridge.addIonInjection(probe.segment_id,
                    probe.inject_substance_idx,
                    probe.inject_amount_mM,
                    extracellular);
            } else {
                bool intracellular = (probe.cannula_placement == CannulaPlacement::INTRACELLULAR);
                bridge.addLigandInjection(probe.segment_id,
                    probe.inject_substance_idx,
                    probe.inject_amount_mM,
                    intracellular);
            }
        }
    }
}

void ProbeManager::onPostTick(const NetworkModel& model) {
    for (size_t pi = 0; pi < model.probes.size() && pi < recordings.size(); pi++) {
        const Probe& probe = model.probes[pi];
        auto* seg = model.find_segment(probe.segment_id);
        if (!seg) continue;

        float v = probe.record_vm ? seg->V_m : 0.0f;
        const float* ion_vals = (probe.type == ProbeType::CANNULE &&
                                 probe.cannula_placement == CannulaPlacement::EXTRACELLULAR)
                                    ? seg->extra_ions : seg->intra_ions;
        recordings[pi].push(v, ion_vals);
    }
}

const ProbeRecording* ProbeManager::getRecording(uint32_t probe_id) const {
    // Ищем запись по probe_id (предполагаем, что порядок совпадает)
    // В общем случае нужен маппинг; для простоты — линейный поиск
    (void)probe_id;
    return nullptr; // используется в Render через прямую индексацию
}

// ── ProbePanel ────────────────────────────────────────────────────────────

void ProbePanel::Render(NetworkModel& model, ProbeManager& manager) {
    if (!ImGui::Begin(TR("panel.probe.title"))) {
        ImGui::End();
        return;
    }

    if (ImGui::Button("+ Добавить электрод", ImVec2(-1, 0))) {
        Probe p;
        p.id = (uint32_t)model.probes.size() + 1;
        p.type = ProbeType::ELECTRODE;
        p.segment_id = model.selected_id;
        snprintf(p.label, sizeof(p.label), "Electrode %u", p.id);
        p.color[0] = 1.0f; p.color[1] = 0.6f; p.color[2] = 0.1f; // оранжевый
        model.probes.push_back(p);
        manager.onModelChanged(model);
        model.dirty = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("+ Добавить канюлю", ImVec2(-1, 0))) {
        Probe p;
        p.id = (uint32_t)model.probes.size() + 1;
        p.type = ProbeType::CANNULE;
        p.segment_id = model.selected_id;
        snprintf(p.label, sizeof(p.label), "Cannula %u", p.id);
        p.color[0] = 0.1f; p.color[1] = 0.8f; p.color[2] = 0.3f; // зелёный
        p.record_vm = false; // канюли не пишут V_m по умолчанию
        p.record_ions[0] = true;
        model.probes.push_back(p);
        manager.onModelChanged(model);
        model.dirty = true;
    }
    if (ImGui::Button("+ Ион-селект. микроэлектрод", ImVec2(-1, 0))) {
        Probe p;
        p.id = (uint32_t)model.probes.size() + 1;
        p.type = ProbeType::ION_SELECTIVE;
        p.segment_id = model.selected_id;
        snprintf(p.label, sizeof(p.label), "IonSel %u", p.id);
        p.color[0] = 0.2f; p.color[1] = 0.5f; p.color[2] = 1.0f; // синий
        p.record_vm = false;
        p.record_ions[0] = true; p.record_ions[1] = true;
        model.probes.push_back(p);
        manager.onModelChanged(model);
        model.dirty = true;
    }

    if (model.selected_id != 0) {
        ImGui::TextDisabled("Выделен сегмент #%u", model.selected_id);
    }

    ImGui::Separator();
    ImGui::Spacing();

    // Список пробов
    int remove_idx = -1;
    for (size_t pi = 0; pi < model.probes.size(); pi++) {
        Probe& probe = model.probes[pi];
        char header[64];
        snprintf(header, sizeof(header), "%s  [%s] → сегм. #%u",
                 probe.type == ProbeType::ELECTRODE ? "⚡" : (probe.type == ProbeType::ION_SELECTIVE ? "🧪" : "💉"),
                 probe.label, probe.segment_id);

        ImGui::PushID((int)pi);
        if (ImGui::CollapsingHeader(header, ImGuiTreeNodeFlags_DefaultOpen)) {

            ImGui::InputText(TR("panel.probe.label"), probe.label, sizeof(probe.label));

            // Выбор сегмента
            int seg_id = (int)probe.segment_id;
            ImGui::InputInt(TR("panel.probe.segment_id"), &seg_id);
            if (seg_id > 0) probe.segment_id = (uint32_t)seg_id;

            // Цвет
            ImGui::ColorEdit3("Цвет", probe.color);

            // ── Запись ──
            ImGui::TextUnformatted("Запись:");
            ImGui::Checkbox("V_m", &probe.record_vm);
            ImGui::SameLine();
            ImGui::Checkbox(TR("data.visual_mode.na"), &probe.record_ions[0]);
            ImGui::SameLine();
            ImGui::Checkbox(TR("data.visual_mode.k"), &probe.record_ions[1]);
            ImGui::SameLine();
            ImGui::Checkbox(TR("data.visual_mode.ca"), &probe.record_ions[2]);
            ImGui::SameLine();
            ImGui::Checkbox(TR("data.visual_mode.cl"), &probe.record_ions[3]);
            ImGui::SameLine();
            ImGui::Checkbox(TR("data.visual_mode.mg"), &probe.record_ions[4]);

            ImGui::Spacing();

            // ── Тип-специфичные настройки ──
            if (probe.type == ProbeType::ELECTRODE) {
                ImGui::TextUnformatted("Стимуляция (электрод):");
                ImGui::Checkbox(TR("panel.probe.active"), &probe.stim_enabled);
                ImGui::InputFloat(TR("panel.probe.current"), &probe.stim_amplitude_pA, 10.0f, 100.0f, "%.0f");
                ImGui::InputFloat(TR("panel.stimulus.duration"), &probe.stim_duration_ms, 1.0f, 10.0f, "%.1f");
                ImGui::InputFloat(TR("panel.stimulus.delay"), &probe.stim_delay_ms, 1.0f, 10.0f, "%.1f");
            } else {
                ImGui::TextUnformatted("Инжекция веществ (канюля):");
                ImGui::Checkbox(TR("panel.probe.active"), &probe.inject_enabled);

                // Тип вещества: ион или лиганд
                const char* substance_names[] = { "Ион", "Лиганд (нейромедиатор)" };
                int subst = (int)probe.substance_type;
                ImGui::Combo(TR("panel.probe.substance"), &subst, substance_names, 2);
                probe.substance_type = (CannulaSubstance)subst;

                if (probe.substance_type == CannulaSubstance::ION) {
                    const char* ion_names[] = { TR("data.visual_mode.na"), TR("data.visual_mode.k"), TR("data.visual_mode.ca"), TR("data.visual_mode.cl"), TR("data.visual_mode.mg") };
                    ImGui::Combo("Ион", &probe.inject_substance_idx, ion_names, 5);
                } else {
                    const char* nt_names[] = {
                        TR("data.visual_mode.glutamate"), TR("data.visual_mode.gaba"), TR("data.visual_mode.dopamine"), TR("data.visual_mode.serotonin"),
                        TR("data.visual_mode.acetylcholine"), TR("data.visual_mode.adenosine"), TR("data.visual_mode.noradrenaline"), TR("data.visual_mode.glycine"),
                        TR("data.visual_mode.histamine"), TR("data.visual_mode.endocannabinoid"), TR("data.visual_mode.atp"), TR("data.visual_mode.melatonin"),
                        TR("data.nt.magnesium"), TR("data.nt.nicotine")
                    };
                    ImGui::Combo("Лиганд", &probe.inject_substance_idx, nt_names, 14);
                }
                ImGui::InputFloat("Количество (мМ/тик)", &probe.inject_amount_mM, 0.1f, 1.0f, "%.2f");
                const char* placement_names[] = { "Внутриклеточно", "Внеклеточно" };
                int placement = (int)probe.cannula_placement;
                ImGui::Combo("Размещение", &placement, placement_names, 2);
                probe.cannula_placement = (CannulaPlacement)placement;
            }

            ImGui::Spacing();
            if (ImGui::Button(TR("menu.edit.delete"), ImVec2(-1, 0))) {
                remove_idx = (int)pi;
            }
        }
        ImGui::PopID();

        if (pi < model.probes.size() - 1) ImGui::Separator();
    }

    if (remove_idx >= 0) {
        model.probes.erase(model.probes.begin() + remove_idx);
        manager.onModelChanged(model);
        model.dirty = true;
    }

    if (model.probes.empty()) {
        ImGui::TextDisabled("Нет установленных канюль или электродов.");
        ImGui::TextDisabled("Выделите сегмент и нажмите «Добавить».");
    }

    ImGui::End();
}

// ── ProbeGraph ────────────────────────────────────────────────────────────

void ProbeGraph::Render(const NetworkModel& model, const ProbeManager& manager,
                         uint32_t current_tick, bool sim_running) {
    if (model.probes.empty()) return;

    if (!ImGui::Begin(TR("panel.probe.graph_title"))) {
        ImGui::End();
        return;
    }

    ImGui::Checkbox("Автоскролл", &auto_scroll_);
    ImGui::SameLine();
    if (comparison_data_ && ImGui::Button("Сравнение: ВКЛ")) {
        ClearComparison();
    }
    if (!comparison_data_ && ImGui::Button("Сравнить с записью")) {
        // Кнопка-индикатор — сравнение активируется извне через SetComparisonData
    }
    ImGui::SameLine();
    ImGui::TextDisabled(TR("toolbar.tick"), current_tick);

    // Лямбда для отрисовки линии сравнения из .bexp данных
    auto plotComparison = [this](int probe_idx, int channel, const float* color,
                                  const char* label) {
        if (!comparison_data_ || probe_idx >= (int)comparison_data_->probes.size())
            return;
        const auto& cfg = comparison_data_->probes[probe_idx];
        // Проверяем, что канал записан
        if (channel == 0 && !cfg.record_vm) return;
        if (channel >= 1 && channel <= 5 && !cfg.record_ions[channel - 1]) return;

        uint32_t n = comparison_data_->meta.tick_count;
        if (n == 0) return;

        std::vector<float> xs(n), ys(n);
        for (uint32_t fi = 0; fi < n; fi++) {
            const float* f = comparison_data_->frame_data(fi);
            if (!f) continue;
            xs[fi] = f[0]; // tick

            // Вычисляем offset в кадре для данного проба и канала
            uint32_t off = 1;
            for (int pj = 0; pj < probe_idx; pj++)
                off += comparison_data_->probes[pj].channels;
            // Пропускаем предыдущие каналы этого проба
            if (channel == 0) {
                // V_m — первый канал
            } else {
                if (cfg.record_vm) off++;
                for (int c = 0; c < channel - 1; c++)
                    if (cfg.record_ions[c]) off++;
            }
            if (off < comparison_data_->frame_stride)
                ys[fi] = f[off];
        }
        ImPlot::PlotLine(label, xs.data(), ys.data(), (int)n,
            ImPlotSpec(ImPlotProp_LineColor,
                ImVec4(color[0], color[1], color[2], 0.35f)));
    };

    // Собираем, какие каналы отображать
    bool show_vm = false, show_na = false, show_k = false, show_ca = false, show_cl = false, show_mg = false;
    for (const auto& probe : model.probes) {
        if (probe.record_vm) show_vm = true;
        if (probe.record_ions[0]) show_na = true;
        if (probe.record_ions[1]) show_k = true;
        if (probe.record_ions[2]) show_ca = true;
        if (probe.record_ions[3]) show_cl = true;
        if (probe.record_ions[4]) show_mg = true;
    }

    int plot_count = (show_vm ? 1 : 0) + (show_na ? 1 : 0) + (show_k ? 1 : 0)
                   + (show_ca ? 1 : 0) + (show_cl ? 1 : 0) + (show_mg ? 1 : 0);
    if (plot_count == 0) {
        ImGui::TextDisabled("Нет данных для отображения.");
        ImGui::End();
        return;
    }

    // ── V_m график ──
    if (show_vm) {
        if (ImPlot::BeginPlot("V_m", ImVec2(-1, -1 / (float)plot_count))) {
            ImPlot::SetupAxes("тик", "mV");
            ImPlot::SetupAxisLimits(ImAxis_X1,
                sim_running ? (double)current_tick - 500.0 : 0.0,
                sim_running ? (double)current_tick + 10.0 : 100.0,
                auto_scroll_ ? ImGuiCond_Always : ImGuiCond_Once);
            ImPlot::SetupAxisLimits(ImAxis_Y1, -90.0, 50.0);
            for (size_t pi = 0; pi < model.probes.size() && pi < manager.recordings.size(); pi++) {
                const auto& probe = model.probes[pi];
                if (!probe.record_vm) continue;
                const auto& rec = manager.recordings[pi];
                if (rec.count == 0) continue;
                // Строим X-ось (номера тиков назад от head)
                std::vector<float> xs(rec.count), ys(rec.count);
                for (size_t j = 0; j < rec.count; j++) {
                    size_t idx = (rec.head - rec.count + j + ProbeRecording::kMaxSamples) % ProbeRecording::kMaxSamples;
                    xs[j] = (float)(current_tick - rec.count + j + 1);
                    ys[j] = rec.vm[idx];
                }
                ImPlot::PlotLine(probe.label, xs.data(), ys.data(), (int)rec.count,
                    ImPlotSpec(ImPlotProp_LineColor, ImVec4(probe.color[0], probe.color[1], probe.color[2], 1.0f)));
                // Сравнение: полупрозрачная линия из записи
                if (compare_mode_)
                    plotComparison((int)pi, 0, probe.color, " (запись)");
            }
            ImPlot::EndPlot();
        }
    }

    // ── Ионные графики ──
    auto plotIon = [&](int ion_idx, const char* title, const char* ylabel, float ymin, float ymax) {
        bool any = false;
        for (const auto& probe : model.probes) {
            if (probe.record_ions[ion_idx]) { any = true; break; }
        }
        if (!any) return;

        if (ImPlot::BeginPlot(title, ImVec2(-1, -1 / (float)plot_count))) {
            ImPlot::SetupAxes("тик", ylabel);
            ImPlot::SetupAxisLimits(ImAxis_X1,
                sim_running ? (double)current_tick - 500.0 : 0.0,
                sim_running ? (double)current_tick + 10.0 : 100.0,
                auto_scroll_ ? ImGuiCond_Always : ImGuiCond_Once);
            ImPlot::SetupAxisLimits(ImAxis_Y1, ymin, ymax);
            for (size_t pi = 0; pi < model.probes.size() && pi < manager.recordings.size(); pi++) {
                const auto& probe = model.probes[pi];
                if (!probe.record_ions[ion_idx]) continue;
                const auto& rec = manager.recordings[pi];
                if (rec.count == 0) continue;
                std::vector<float> xs(rec.count), ys(rec.count);
                for (size_t j = 0; j < rec.count; j++) {
                    size_t idx = (rec.head - rec.count + j + ProbeRecording::kMaxSamples) % ProbeRecording::kMaxSamples;
                    xs[j] = (float)(current_tick - rec.count + j + 1);
                    ys[j] = rec.ions[ion_idx][idx];
                }
                ImPlot::PlotLine(probe.label, xs.data(), ys.data(), (int)rec.count,
                    ImPlotSpec(ImPlotProp_LineColor, ImVec4(probe.color[0], probe.color[1], probe.color[2], 1.0f)));
                // Сравнение: полупрозрачная линия из записи
                if (compare_mode_)
                    plotComparison((int)pi, ion_idx + 1, probe.color, " (запись)");
            }
            ImPlot::EndPlot();
        }
    };

    plotIon(0, TR("data.visual_mode.na"), "mM", 0.0f, 20.0f);
    plotIon(1, TR("data.visual_mode.k"), "mM", 130.0f, 150.0f);
    plotIon(2, TR("data.visual_mode.ca"), "mM", 0.0f, 0.001f);
    plotIon(3, TR("data.visual_mode.cl"), "mM", 0.0f, 20.0f);
    plotIon(4, TR("data.visual_mode.mg"), "mM", 0.0f, 2.0f);

    ImGui::End();
}
