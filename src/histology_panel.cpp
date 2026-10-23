// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// histology_panel.cpp — Панель виртуальной гистологии

#include "histology_panel.h"
#include <imgui.h>
#include <cstdio>
#include <cmath>

void HistologyPanel::Render(HistologyConfig& cfg, const NetworkModel& model) {
    if (!cfg.active) return;

    ImGui::SetNextWindowSize(ImVec2(380, 500), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(TR("panel.histology.title"), &cfg.active)) {
        ImGui::End();
        return;
    }

    // ── Плоскость среза ──
    if (ImGui::CollapsingHeader("Плоскость среза", ImGuiTreeNodeFlags_DefaultOpen)) {
        int plane = (int)cfg.plane;
        ImGui::RadioButton(TR("panel.histology.coronal"), &plane, 0); ImGui::SameLine();
        ImGui::RadioButton(TR("panel.histology.sagittal"), &plane, 1); ImGui::SameLine();
        ImGui::RadioButton(TR("panel.histology.horizontal"), &plane, 2);
        cfg.plane = (SectionPlane)plane;

        ImGui::DragFloat("Позиция среза (µm)", &cfg.section_z, 5.0f, -500.0f, 500.0f);
        ImGui::DragFloat("Толщина среза (µm)", &cfg.thickness, 1.0f, 1.0f, 50.0f);
        ImGui::DragFloat("Усадка ткани", &cfg.tissue_shrinkage, 0.01f, 0.5f, 1.0f, "%.2f");
    }

    // ── Режим окраски ──
    if (ImGui::CollapsingHeader("Окраска", ImGuiTreeNodeFlags_DefaultOpen)) {
        int stain = (int)cfg.stain;
        ImGui::RadioButton("Nissl (крезил-виолет)", &stain, 0);
        ImGui::RadioButton("H&E (гематоксилин+эозин)", &stain, 1);
        ImGui::RadioButton("Golgi (импрегнация серебром)", &stain, 2);
        ImGui::RadioButton("Myelin (Luxol fast blue)", &stain, 3);
        cfg.stain = (HistoStain)stain;

        if (cfg.stain == HistoStain::GOLGI) {
            ImGui::SliderFloat("Доля окрашенных", &cfg.golgi_fraction, 0.01f, 0.15f, "%.2f");
            ImGui::DragInt("Seed", &cfg.golgi_seed, 1, 0, 9999);
        }
    }

    // ── Статистика среза ──
    if (ImGui::CollapsingHeader("Статистика среза")) {
        int soma_count = 0, axon_count = 0, dend_count = 0;
        for (auto& seg : model.segments) {
            float dz = 0;
            switch (cfg.plane) {
                case SectionPlane::CORONAL: dz = fabsf(seg.position.z - cfg.section_z); break;
                case SectionPlane::SAGITTAL: dz = fabsf(seg.position.x - cfg.section_z); break;
                case SectionPlane::HORIZONTAL: dz = fabsf(seg.position.y - cfg.section_z); break;
            }
            if (dz > seg.radius + cfg.thickness) continue;
            if (seg.type == SegmentType::SOMA) soma_count++;
            else if (seg.type == SegmentType::AXON) axon_count++;
            else dend_count++;
        }
        ImGui::Text("Сегментов в срезе: %d", soma_count + axon_count + dend_count);
        ImGui::Text("  Сом: %d", soma_count);
        ImGui::Text("  Аксонов: %d", axon_count);
        ImGui::Text("  Дендритов: %d", dend_count);
        ImGui::Text("Нейронов: %zu", model.neurons.size());
    }

    // ── Масштабная линейка ──
    if (ImGui::CollapsingHeader("Линейка")) {
        ImGui::Checkbox(TR("panel.histology.show_scale_bar"), &cfg.show_scale_bar);
        ImGui::DragFloat("Размер (µm)", &cfg.scale_bar_um, 10.0f, 10.0f, 500.0f);
    }

    ImGui::End();
}
