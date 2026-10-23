// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// converter_panel.cpp — панель конвертера SWC→BION + тестовый нейрон
#include "converter_panel.h"
#include "serialization.h"
#include "neuroml_import.h"
#include "compartment_modifiers.h"
#include <imgui.h>
#include <cstring>
#include <cmath>
#include <unordered_map>
#include <vector>
#include <functional>

#include <cstdio>
#include <string>

// ── Сегмент создаётся с базовыми параметрами (V_m, ионы) ─────────────────
static SegmentSnapshot makeDefaultSegment(SegmentType type, Vec3 pos, Vec3 dir,
                                          float length, float radius) {
    SegmentSnapshot s = {};
    s.type      = type;
    s.position  = pos;
    s.direction = dir;
    s.length    = length;
    s.radius    = radius;
    s.V_m       = -65.0f;

    DefaultIonConcentrations::fill_all(s);

    assignCompartmentModifiers(s, type, radius);

    return s;
}

// ── Кончик сегмента (base + direction * length) ─────────────────────
static inline Vec3 SegTip(const SegmentSnapshot& seg) {
    return {seg.position.x + seg.direction.x * seg.length,
            seg.position.y + seg.direction.y * seg.length,
            seg.position.z + seg.direction.z * seg.length};
}

// ── Создание тестового нейрона (заменяет утилиту create_test_neuron) ──
void ConverterPanel::createTestNeuron(NetworkModel& model) {
    // Очищаем модель
    model.segments.clear();
    model.synapses.clear();
    model.connections.clear();
    model.neurons.clear();
    model.next_id = 1;
    model.selected_id = 0;

    // Сома
    SegmentSnapshot* soma = model.create_segment({0, 0, 0}, SegmentType::SOMA, {0, 1, 0});
    soma->length = 100.0f;
    soma->radius = 10.0f;
    soma->V_m = -65.0f;
    DefaultIonConcentrations::fill_all(*soma);
    assignCompartmentModifiers(*soma, SegmentType::SOMA, 10.0f);

    // Аксон
    SegmentSnapshot* axon = model.create_segment({0, 100, 0}, SegmentType::AXON, {0, 1, 0});
    axon->length = 200.0f;
    axon->radius = 2.0f;
    axon->V_m = -65.0f;
    DefaultIonConcentrations::fill_all(*axon);
    assignCompartmentModifiers(*axon, SegmentType::AXON, 2.0f);

    // Связь (используем ID сегментов, не индексы)
    IntraConnection conn = {};
    conn.segment_a = soma->id;
    conn.segment_b = axon->id;
    model.connections.push_back(conn);

    // Нейрон
    NeuronInfo ni = {};
    ni.id = 0;
    ni.soma_index = 0;
    ni.threshold = -40.0f;
    model.neurons.push_back(ni);

    model.bion_mode = 0;
    model.bion_filename.clear();
    model.has_arbitrary_formulas = false;
    model.dirty = true;
    model.current_tick = 0;

    if (on_model_replaced) on_model_replaced();
}

// ── Вспомогательная: shell-escape для zenity ──────────────────────────
static std::string shell_escape(const std::string& s) {
    std::string r = "'";
    for (char c : s) {
        if (c == '\'') r += "'\\''";
        else r += c;
    }
    r += '\'';
    return r;
}

// ── Открытие SWC через нативный диалог (zenity) ──────────────────────
void ConverterPanel::openSwcFile() {
    std::string cmd = "zenity --file-selection --title="
        + shell_escape("Открыть SWC файл");
    if (!last_swc_dir_.empty()) {
        cmd += " --filename=" + shell_escape(last_swc_dir_ + "/");
    }
    cmd += " --file-filter=" + shell_escape("SWC files (*.swc) | *.swc *.SWC")
        + " 2>/dev/null";
    FILE* f = popen(cmd.c_str(), "r");
    if (!f) return;
    char path[512] = {};
    if (fgets(path, sizeof(path), f)) {
        size_t len = strlen(path);
        while (len > 0 && (path[len-1] == '\n' || path[len-1] == '\r')) path[--len] = '\0';
        if (len > 0) {
            swc_filename_ = path;
            // Запоминаем директорию
            const char* slash = strrchr(path, '/');
            if (slash) {
                last_swc_dir_ = std::string(path, slash - path);
            }
            swc_morph_ = swc_parse(path);
            if (!swc_morph_.points.empty()) {
                state_ = State::SwcLoaded;
            } else {
                if (!swc_morph_.error_msg.empty()) {
                    swc_error_ = swc_morph_.error_msg;
                } else {
                    swc_filename_.clear();
                }
                state_ = State::Idle;
            }
        }
    }
    pclose(f);
}

// ── Трассировка ветви для branch-based режимов ────────────────────────
ConverterPanel::BranchInfo ConverterPanel::traceBranch(
    size_t start_idx,
    const std::unordered_map<int, std::vector<size_t>>& children)
{
    BranchInfo info;
    const SwcPoint& start_pt = swc_morph_.points[start_idx];
    info.swc_type = start_pt.type;
    info.point_indices.push_back(start_idx);

    // Позиция начала ветви — родитель первой точки (или сама точка)
    const SwcPoint* parent = swc_morph_.find(start_pt.parent);
    if (parent) {
        info.start_pos = {parent->x, parent->y, parent->z};
    } else {
        info.start_pos = {start_pt.x, start_pt.y, start_pt.z};
    }

    float radius_sum = start_pt.radius;
    int point_count = 1;
    size_t cur_idx = start_idx;

    while (true) {
        auto it = children.find(swc_morph_.points[cur_idx].index);
        if (it == children.end() || it->second.empty()) break; // лист
        if (it->second.size() > 1) break; // точка ветвления

        size_t next_idx = it->second[0];
        const SwcPoint& next_pt = swc_morph_.points[next_idx];

        // Смена типа SWC → конец ветви
        if (next_pt.type != info.swc_type) break;

        // Режим 2: проверка изменения диаметра
        if (tree_mode_ == 2) {
            float prev_r = swc_morph_.points[cur_idx].radius;
            float next_r = next_pt.radius;
            float denom = std::max(prev_r, 1e-6f);
            float change_pct = fabsf(next_r - prev_r) / denom * 100.0f;
            if (change_pct > diameter_threshold_) break;
        }

        cur_idx = next_idx;
        info.point_indices.push_back(cur_idx);
        radius_sum += swc_morph_.points[cur_idx].radius;
        point_count++;
    }

    info.last_pt_idx = cur_idx;
    const SwcPoint& last_pt = swc_morph_.points[cur_idx];
    info.end_pos = {last_pt.x, last_pt.y, last_pt.z};
    info.avg_radius = radius_sum / (float)point_count;

    // Суммарная длина вдоль ветви
    info.total_length = 0;
    Vec3 prev = info.start_pos;
    for (size_t idx : info.point_indices) {
        const SwcPoint& pt = swc_morph_.points[idx];
        Vec3 cur = {pt.x, pt.y, pt.z};
        float dx = cur.x - prev.x, dy = cur.y - prev.y, dz = cur.z - prev.z;
        info.total_length += sqrtf(dx*dx + dy*dy + dz*dz);
        prev = cur;
    }

    return info;
}

// ── Конвертация SWC в BION-сегменты ──────────────────────────────────
void ConverterPanel::convertSwcToModel(NetworkModel& model) {
    converted_segs_.clear();
    converted_conns_.clear();
    converted_segments_ = 0;
    converted_connections_ = 0;
    converted_soma_idx_ = 0;

    if (swc_morph_.points.empty()) return;

    // ── Шаг 1: Строим карту дети: index → vector<child-index-in-points> ──
    std::unordered_map<int, std::vector<size_t>> children;
    for (size_t i = 0; i < swc_morph_.points.size(); i++) {
        int parent = swc_morph_.points[i].parent;
        children[parent].push_back(i);
    }

    // Ищем корень (первая точка с parent == -1 или index 1)
    size_t root_idx = 0;
    for (size_t i = 0; i < swc_morph_.points.size(); i++) {
        if (swc_morph_.points[i].parent == -1 || swc_morph_.points[i].index == 1) {
            root_idx = i;
            break;
        }
    }

    // ── Шаг 2: Создаём сому ──────────────────────────────────────────────
    {
        float cx = 0, cy = 0, cz = 0, cr = 0;
        int soma_pts = 0;
        for (size_t i = 0; i < swc_morph_.points.size(); i++) {
            if (swc_morph_.points[i].type == 1) {
                cx += swc_morph_.points[i].x;
                cy += swc_morph_.points[i].y;
                cz += swc_morph_.points[i].z;
                cr += swc_morph_.points[i].radius;
                soma_pts++;
            }
        }
        // Если точек типа 1 нет — берём корень как сому
        if (soma_pts == 0) {
            cx = swc_morph_.points[root_idx].x;
            cy = swc_morph_.points[root_idx].y;
            cz = swc_morph_.points[root_idx].z;
            cr = swc_morph_.points[root_idx].radius;
            soma_pts = 1;
        }
        cx /= soma_pts;
        cy /= soma_pts;
        cz /= soma_pts;
        cr /= soma_pts;

        float soma_radius = cr;
        if (soma_single_segment_ && soma_pts > 1) {
            // Bounding sphere: макс. расстояние от центроида до точек сомы
            float max_dist2 = 0;
            Vec3 centroid = {cx, cy, cz};
            for (size_t i = 0; i < swc_morph_.points.size(); i++) {
                if (swc_morph_.points[i].type == 1) {
                    float dx = swc_morph_.points[i].x - centroid.x;
                    float dy = swc_morph_.points[i].y - centroid.y;
                    float dz = swc_morph_.points[i].z - centroid.z;
                    float d2 = dx*dx + dy*dy + dz*dz;
                    if (d2 > max_dist2) max_dist2 = d2;
                }
            }
            float bs_radius = sqrtf(max_dist2);
            if (bs_radius > cr) soma_radius = bs_radius;
        }

        SegmentSnapshot soma = makeDefaultSegment(SegmentType::SOMA,
            {cx, cy, cz}, {0, 1, 0}, soma_radius * 2.0f, soma_radius);
        // assignCompartmentModifiers уже добавила PUMP_NAK с density=0.8*rf
        converted_segs_.push_back(soma);
        converted_soma_idx_ = 0;
        converted_segments_ = 1;
    }

    // ── Шаг 3: Обход дерева ──────────────────────────────────────────────
    auto mapSwcType = [](int swc_type) -> SegmentType {
        switch (swc_type) {
            case 1: return SegmentType::SOMA;
            case 2: return SegmentType::AXON;
            case 3: case 4: return SegmentType::DENDRITE;
            case 5: return SegmentType::PRESYNAPSE;
            default: return SegmentType::DENDRITE;
        }
    };

    if (tree_mode_ == 0) {
        // ── Равномерная/потиповая нарезка (существующая логика) ─────────
        struct Frame {
            size_t pt_idx;
            uint32_t parent_seg_idx;
        };
        std::vector<Frame> stack;

        {
            auto it = children.find(swc_morph_.points[root_idx].index);
            if (it != children.end()) {
                for (size_t child_idx : it->second) {
                    const SwcPoint& child = swc_morph_.points[child_idx];
                    if (soma_single_segment_ && child.type == 1) continue;
                    stack.push_back({child_idx, converted_soma_idx_});
                }
            }
        }

        while (!stack.empty()) {
            Frame f = stack.back();
            stack.pop_back();

            const SwcPoint& child = swc_morph_.points[f.pt_idx];
            const SwcPoint* parent = swc_morph_.find(child.parent);
            if (!parent) continue;

            // Стартовая позиция от кончика родительского сегмента
            Vec3 eff_start = SegTip(converted_segs_[f.parent_seg_idx]);
            if (f.parent_seg_idx == converted_soma_idx_ && f.parent_seg_idx < converted_segs_.size()) {
                // Дети сомы: проецируем на поверхность сомы-сферы (центр → ребёнок, радиус сомы)
                const auto& soma_seg = converted_segs_[converted_soma_idx_];
                Vec3 sc = soma_seg.position;
                float sr = soma_seg.radius;
                float sdx = child.x - sc.x;
                float sdy = child.y - sc.y;
                float sdz = child.z - sc.z;
                float sd = sqrtf(sdx*sdx + sdy*sdy + sdz*sdz);
                if (sd > 0.01f) {
                    eff_start = {sc.x + sdx/sd * sr,
                                 sc.y + sdy/sd * sr,
                                 sc.z + sdz/sd * sr};
                }
            }

            float dx = child.x - eff_start.x;
            float dy = child.y - eff_start.y;
            float dz = child.z - eff_start.z;
            float dist = sqrtf(dx*dx + dy*dy + dz*dz);
            if (dist < 0.01f) {
                auto it = children.find(child.index);
                if (it != children.end()) {
                    for (size_t c2 : it->second)
                        stack.push_back({c2, f.parent_seg_idx});
                }
                continue;
            }

            float max_len = uniform_length_;
            if (!use_uniform_length_) {
                switch (child.type) {
                    case 1: max_len = soma_len_; break;
                    case 2: max_len = axon_len_; break;
                    case 3: case 4: max_len = dendrite_len_; break;
                    default: max_len = custom_len_; break;
                }
            }
            if (max_len < 1.0f) max_len = 1.0f;

            SegmentType segtype = mapSwcType(child.type);

            float ndx = dx / dist, ndy = dy / dist, ndz = dz / dist;
            Vec3 dir = {ndx, ndy, ndz};

            int subdivisions = (int)ceilf(dist / max_len);
            if (subdivisions < 1) subdivisions = 1;
            float sub_len = dist / (float)subdivisions;

            uint32_t chain_prev = f.parent_seg_idx;

            for (int k = 0; k < subdivisions; k++) {
                float t0 = (float)k / (float)subdivisions;
                float t1 = (float)(k + 1) / (float)subdivisions;

                // Позиция — начало подсегмента (торец-к-торцу от eff_start)
                Vec3 pos = {
                    eff_start.x + dx * t0,
                    eff_start.y + dy * t0,
                    eff_start.z + dz * t0
                };
                float r0 = parent->radius + (child.radius - parent->radius) * t0;
                float r1 = parent->radius + (child.radius - parent->radius) * t1;
                float r_avg = (r0 + r1) * 0.5f;

                SegmentSnapshot seg = makeDefaultSegment(segtype, pos, dir, sub_len, r_avg);
                seg.neuron_id = 0;

                converted_segs_.push_back(seg);
                int cur_idx = (int)converted_segs_.size() - 1;

                IntraConnection conn = {};
                conn.segment_a = chain_prev;
                conn.segment_b = (uint32_t)cur_idx;
                converted_conns_.push_back(conn);
                converted_connections_++;

                chain_prev = (uint32_t)cur_idx;
                converted_segments_++;
            }

            uint32_t branch_point_seg = chain_prev;

            auto it = children.find(child.index);
            if (it != children.end()) {
                for (size_t c2 : it->second)
                    stack.push_back({c2, branch_point_seg});
            }
        }
    } else {
        // ── Branch-based режимы (1 и 2) ──────────────────────────────────
        struct BranchFrame {
            size_t start_pt_idx;
            uint32_t parent_seg_idx;
        };
        std::vector<BranchFrame> stack;

        {
            auto it = children.find(swc_morph_.points[root_idx].index);
            if (it != children.end()) {
                for (size_t child_idx : it->second) {
                    const SwcPoint& child = swc_morph_.points[child_idx];
                    if (soma_single_segment_ && child.type == 1) continue;
                    stack.push_back({child_idx, converted_soma_idx_});
                }
            }
        }

        while (!stack.empty()) {
            BranchFrame bf = stack.back();
            stack.pop_back();

            BranchInfo branch = traceBranch(bf.start_pt_idx, children);

            if (branch.total_length < 0.01f) {
                // Нулевая ветвь — дети крепятся к тому же родителю
                auto it = children.find(swc_morph_.points[branch.last_pt_idx].index);
                if (it != children.end()) {
                    for (size_t c2 : it->second)
                        stack.push_back({c2, bf.parent_seg_idx});
                }
                continue;
            }

            SegmentType segtype = mapSwcType(branch.swc_type);

            // Позиция — от кончика родительского сегмента
            Vec3 seg_start = SegTip(converted_segs_[bf.parent_seg_idx]);
            if (bf.parent_seg_idx == converted_soma_idx_ && bf.parent_seg_idx < converted_segs_.size()) {
                const auto& soma_seg = converted_segs_[converted_soma_idx_];
                Vec3 sc = soma_seg.position;
                float sr = soma_seg.radius;
                float sdx = branch.start_pos.x - sc.x;
                float sdy = branch.start_pos.y - sc.y;
                float sdz = branch.start_pos.z - sc.z;
                float sd = sqrtf(sdx*sdx + sdy*sdy + sdz*sdz);
                if (sd > 0.01f) {
                    seg_start = {sc.x + sdx/sd * sr,
                                 sc.y + sdy/sd * sr,
                                 sc.z + sdz/sd * sr};
                }
            }

            // Направление: от позиции сегмента к концу ветви
            float ndx = branch.end_pos.x - seg_start.x;
            float ndy = branch.end_pos.y - seg_start.y;
            float ndz = branch.end_pos.z - seg_start.z;
            float ndist = sqrtf(ndx*ndx + ndy*ndy + ndz*ndz);
            Vec3 dir;
            if (ndist > 1e-6f) {
                dir = {ndx / ndist, ndy / ndist, ndz / ndist};
            } else {
                dir = {0, 1, 0};
            }

            // Длина — евклидово расстояние
            float seg_len = ndist > 0.01f ? ndist : branch.total_length;
            SegmentSnapshot seg = makeDefaultSegment(segtype, seg_start, dir,
                seg_len, branch.avg_radius);
            seg.neuron_id = 0;

            converted_segs_.push_back(seg);
            uint32_t cur_idx = (uint32_t)converted_segs_.size() - 1;

            IntraConnection conn = {};
            conn.segment_a = bf.parent_seg_idx;
            conn.segment_b = cur_idx;
            converted_conns_.push_back(conn);
            converted_connections_++;
            converted_segments_++;

            // Дети последней точки ветви
            auto it = children.find(swc_morph_.points[branch.last_pt_idx].index);
            if (it != children.end()) {
                for (size_t c2 : it->second)
                    stack.push_back({c2, cur_idx});
            }
        }
    }

    state_ = State::Converted;
}

void ConverterPanel::convertSwcToModel(NetworkModel& model, const SwcMorphology& morph) {
    swc_morph_ = morph;
    swc_filename_ = "(external)";
    swc_error_.clear();
    state_ = State::SwcLoaded;
    convertSwcToModel(model);
}

void ConverterPanel::openNmlFile(NetworkModel& model) {
    char filename[512] = {};
    std::string cmd = "zenity --file-selection --title="
        + std::string("\"") + TR("dialog.import.neuroml_title") + "\"";
    cmd += " --file-filter=\"NeuroML files (*.xml *.nml) | *.xml *.nml *.XML *.NML\"";
    cmd += " 2>/dev/null";
    FILE* f = popen(cmd.c_str(), "r");
    if (f) {
        if (fgets(filename, sizeof(filename), f)) {
            size_t len = strlen(filename);
            while (len > 0 && (filename[len-1] == '\n' || filename[len-1] == '\r'))
                filename[--len] = '\0';
            if (len > 0) {
                std::string err;
                if (ImportNeuroML(filename, model, err)) {
                    save_status_ = "NeuroML импортирован: " + std::to_string(model.segments.size()) + " сегментов";
                    model.dirty = true;
                    if (on_model_replaced) on_model_replaced();
                } else {
                    save_status_ = "Ошибка импорта NeuroML: " + err;
                }
            }
        }
        pclose(f);
    }
}

// ── Рендер панели ────────────────────────────────────────────────────
void ConverterPanel::Render(NetworkModel& model) {
    if (ImGui::Begin(TR("panel.converter.title"))) {

        // ═══════════════════════════════════════════════════════════════
        // Секция 1: Тестовый нейрон
        // ═══════════════════════════════════════════════════════════════
        if (ImGui::CollapsingHeader("Тестовый нейрон", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::TextWrapped("Создать двухсегментный нейрон (сома + аксон) "
                               "с Na/K-каналом и насосом для быстрого старта.");
            if (ImGui::Button("Создать тестовый нейрон", ImVec2(-1, 0))) {
                createTestNeuron(model);
            }
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // ═══════════════════════════════════════════════════════════════
        // Секция 2: SWC → BION конвертер
        // ═══════════════════════════════════════════════════════════════
        if (ImGui::CollapsingHeader("SWC → BION конвертер", ImGuiTreeNodeFlags_DefaultOpen)) {

            // ── Кнопка открытия ────────────────────────────────────
            if (ImGui::Button("Открыть SWC...", ImVec2(-1, 0))) {
                openSwcFile();
            }
            ImGui::SameLine();
            if (ImGui::Button("Открыть NML...", ImVec2(-1, 0))) {
                openNmlFile(model);
            }

            // ── Ошибка загрузки ─────────────────────────────────
            if (!swc_error_.empty()) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
                ImGui::TextWrapped("Ошибка: %s", swc_error_.c_str());
                ImGui::PopStyleColor();
                if (ImGui::Button("Сбросить")) { swc_error_.clear(); }
                ImGui::Spacing();
            }

            // ── Карточка с метриками ──────────────────────────────
            if (state_ == State::SwcLoaded || state_ == State::Converted) {
                ImGui::Spacing();
                ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.08f, 0.08f, 0.10f, 1.0f));
                ImGui::BeginChild("swc_info", ImVec2(0, 0),
                                  ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);

                ImGui::Text("SWC: %s", swc_filename_.c_str());
                ImGui::Separator();
                ImGui::Text("Точек: %d", swc_morph_.point_count);
                ImGui::Text("Общая протяжённость: %.1f μm", swc_morph_.total_extent);
                ImGui::Spacing();

                auto metric_line = [](const char* label, float val) {
                    if (val > 0.01f)
                        ImGui::Text("%s: %.1f μm", label, val);
                    else
                        ImGui::TextDisabled("%s: — (нет данных)", label);
                };

                metric_line(TR("data.segment_type.soma"), swc_morph_.soma_extent);
                metric_line("Базальные дендриты", swc_morph_.basal_extent);
                metric_line("Апикальные дендриты", swc_morph_.apical_extent);
                metric_line(TR("data.segment_type.axon"), swc_morph_.axon_extent);
                metric_line("Пресинапсы/другое", swc_morph_.custom_extent);

                ImGui::EndChild();
                ImGui::PopStyleColor();

                // ── Настройки сегментации ──────────────────────────
                ImGui::Spacing();
                ImGui::TextUnformatted("Сегментация:");

                // Сома
                ImGui::Checkbox("Сома одним сегментом", &soma_single_segment_);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Вкл: одна сома размером с bounding sphere точек типа 1.\n"
                                      "Выкл: точки сомы сегментируются как остальные.");

                // Режим дерева
                ImGui::Spacing();
                ImGui::TextUnformatted("Режим дендритного/аксонального дерева:");
                if (ImGui::RadioButton("Равномерно", tree_mode_ == 0)) tree_mode_ = 0;
                ImGui::SameLine();
                if (ImGui::RadioButton("По ветвям", tree_mode_ == 1)) tree_mode_ = 1;
                ImGui::SameLine();
                if (ImGui::RadioButton("По ветвям + диаметр", tree_mode_ == 2)) tree_mode_ = 2;

                if (tree_mode_ == 0) {
                    // ── Равномерная нарезка: длина сегментов ─────────
                    ImGui::Spacing();
                    ImGui::TextUnformatted("Длина сегментов:");
                    if (ImGui::RadioButton("Единая", use_uniform_length_))
                        use_uniform_length_ = true;
                    ImGui::SameLine();
                    if (ImGui::RadioButton("По типам", !use_uniform_length_))
                        use_uniform_length_ = false;

                    if (use_uniform_length_) {
                        ImGui::InputFloat("Длина сегмента (μm)", &uniform_length_, 1.0f, 10.0f, "%.0f");
                        if (uniform_length_ < 1.0f) uniform_length_ = 1.0f;
                    } else {
                        if (swc_morph_.soma_extent > 0.01f)
                            ImGui::InputFloat("Сома (μm)", &soma_len_, 1.0f, 10.0f, "%.0f");
                        if (swc_morph_.basal_extent + swc_morph_.apical_extent > 0.01f)
                            ImGui::InputFloat("Дендриты (μm)", &dendrite_len_, 1.0f, 10.0f, "%.0f");
                        if (swc_morph_.axon_extent > 0.01f)
                            ImGui::InputFloat("Аксон (μm)", &axon_len_, 1.0f, 10.0f, "%.0f");
                        if (swc_morph_.custom_extent > 0.01f)
                            ImGui::InputFloat("Пресинапсы (μm)", &custom_len_, 1.0f, 10.0f, "%.0f");
                    }
                } else if (tree_mode_ == 2) {
                    // ── Порог изменения диаметра ────────────────────
                    ImGui::Spacing();
                    ImGui::InputFloat("Порог изменения диаметра (%)", &diameter_threshold_,
                                      1.0f, 10.0f, "%.0f");
                    if (diameter_threshold_ < 1.0f) diameter_threshold_ = 1.0f;
                    if (diameter_threshold_ > 100.0f) diameter_threshold_ = 100.0f;
                    ImGui::TextDisabled("Ветвь дробится при |Δd|/d > %.0f%%", diameter_threshold_);
                } else {
                    // Режим 1 — без доп. настроек
                    ImGui::Spacing();
                    ImGui::TextDisabled("Один сегмент на ветвь до точки ветвления / смены типа.");
                }

                // ── Кнопка конвертации ───────────────────────────
                ImGui::Spacing();
                if (ImGui::Button("Конвертировать в BION", ImVec2(-1, 0))) {
                    convertSwcToModel(model);
                }
            }

            // ── Результат конвертации ───────────────────────────────
            if (state_ == State::Converted) {
                ImGui::Spacing();
                ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.05f, 0.10f, 0.05f, 1.0f));
                ImGui::BeginChild("convert_result", ImVec2(0, 0),
                                  ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);

                ImGui::TextColored(ImVec4(0.2f, 0.8f, 0.2f, 1.0f),
                                   "Готово: %d сегментов, %d связей",
                                   converted_segments_, converted_connections_);

                ImGui::EndChild();
                ImGui::PopStyleColor();

                ImGui::Spacing();
                if (ImGui::Button("Загрузить в сеть", ImVec2(-1, 0))) {
                    // Очищаем модель
                    model.segments.clear();
                    model.synapses.clear();
                    model.connections.clear();
                    model.neurons.clear();
                    model.next_id = 1;
                    model.selected_id = 0;

                    // Добавляем сконвертированные сегменты
                    for (size_t i = 0; i < converted_segs_.size(); i++) {
                        SegmentSnapshot s = converted_segs_[i];
                        s.id = model.next_id++;
                        model.segments.push_back(s);
                    }
                    // Ремапим соединения: индексы массива -> ID сегментов
                    for (size_t i = 0; i < converted_conns_.size(); i++) {
                        IntraConnection conn = converted_conns_[i];
                        if (conn.segment_a < model.segments.size())
                            conn.segment_a = model.segments[conn.segment_a].id;
                        if (conn.segment_b < model.segments.size())
                            conn.segment_b = model.segments[conn.segment_b].id;
                        model.connections.push_back(conn);
                    }

                    // Создаём нейрон
                    NeuronInfo ni = {};
                    ni.id = 0;
                    ni.soma_index = 0;
                    ni.threshold = -40.0f;
                    model.neurons.push_back(ni);

                    model.bion_mode = 0;
                    model.bion_filename.clear();
                    model.has_arbitrary_formulas = false;
                    model.dirty = true;
                    model.current_tick = 0;

                    state_ = State::Idle;
                    if (on_model_replaced) on_model_replaced();
                }

                if (ImGui::Button("Сохранить в .bion", ImVec2(-1, 0))) {
                    std::string cmd = "zenity --file-selection --save --confirm-overwrite --title="
                        + shell_escape("Сохранить .bion")
                        + " --file-filter=" + shell_escape("BION files (*.bion) | *.bion")
                        + " 2>/dev/null";
                    FILE* pf = popen(cmd.c_str(), "r");
                    if (pf) {
                        char path[512] = {};
                        if (fgets(path, sizeof(path), pf)) {
                            size_t len = strlen(path);
                            while (len > 0 && (path[len-1] == '\n' || path[len-1] == '\r')) path[--len] = '\0';
                            if (len > 0) {
                                NetworkModel tmp;
                                tmp.next_id = 1;
                                for (size_t i = 0; i < converted_segs_.size(); i++) {
                                    SegmentSnapshot s = converted_segs_[i];
                                    s.id = tmp.next_id++;
                                    tmp.segments.push_back(s);
                                }
                                // Ремапим соединения: индексы массива -> ID сегментов
                                for (size_t i = 0; i < converted_conns_.size(); i++) {
                                    IntraConnection conn = converted_conns_[i];
                                    if (conn.segment_a < tmp.segments.size())
                                        conn.segment_a = tmp.segments[conn.segment_a].id;
                                    if (conn.segment_b < tmp.segments.size())
                                        conn.segment_b = tmp.segments[conn.segment_b].id;
                                    tmp.connections.push_back(conn);
                                }
                                NeuronInfo ni = {};
                                ni.id = 0;
                                ni.soma_index = 0;
                                ni.threshold = -40.0f;
                                tmp.neurons.push_back(ni);
                                tmp.bion_mode = 0;

                                if (studio_save_bion(path, &tmp) == 0) {
                                    save_status_ = "Сохранено: " + std::string(path);
                                } else {
                                    save_status_ = "Ошибка сохранения!";
                                }
                            }
                        }
                        pclose(pf);
                    }
                }

                if (!save_status_.empty()) {
                    ImGui::Spacing();
                    ImGui::TextWrapped("%s", save_status_.c_str());
                }
            }
        }

        ImGui::End();
    }
}
