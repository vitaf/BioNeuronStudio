// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// probe_panel.h — управление канюлями/электродами, запись, графики
#include "data_model.h"
#include "simulation_bridge.h"
#include <vector>
#include <cstdint>

struct ExperimentData;  // forward decl для сравнения

// ── ProbeManager: запись данных пробов, применение стимуляции/инжекции ──────
class ProbeManager {
public:
    void onPreTick(NetworkModel& model, SimulationBridge& bridge);
    void onPostTick(const NetworkModel& model);
    void onModelChanged(const NetworkModel& model);

    const ProbeRecording* getRecording(uint32_t probe_id) const;

    std::vector<ProbeRecording> recordings;
};

// ── Панель управления пробами ──────────────────────────────────────────────
class ProbePanel {
public:
    void Render(NetworkModel& model, ProbeManager& manager);
};

// ── Окно графиков с пробов ─────────────────────────────────────────────────
class ProbeGraph {
public:
    void Render(const NetworkModel& model, const ProbeManager& manager,
                uint32_t current_tick, bool sim_running);

    // Сравнение с записанным экспериментом
    void SetComparisonData(const ExperimentData* data) { comparison_data_ = data; compare_mode_ = (data != nullptr); }
    bool IsCompareMode() const { return compare_mode_; }
    void ClearComparison() { comparison_data_ = nullptr; compare_mode_ = false; }

private:
    bool auto_scroll_ = true;
    bool compare_mode_ = false;
    const ExperimentData* comparison_data_ = nullptr;
};
