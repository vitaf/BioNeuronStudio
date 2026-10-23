// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"
#include "history_buffer.h"
#include <vector>
#include <deque>

class PlotWindow {
public:
    void Render(const NetworkModel& model,
                const std::vector<SegmentHistory>& histories,
                bool live_simulation);

    bool auto_follow = true;
    float history_window = 200.0f;

private:
    void RenderVmTab(const NetworkModel& model,
                     const std::vector<SegmentHistory>& histories,
                     uint32_t selected_id);
    void RenderIonsTab(const NetworkModel& model,
                       const std::vector<SegmentHistory>& histories,
                       uint32_t selected_id);
    void RenderSpikeRasterTab(const NetworkModel& model, int current_tick);
    void RenderCurrentsTab(const NetworkModel& model);
};
