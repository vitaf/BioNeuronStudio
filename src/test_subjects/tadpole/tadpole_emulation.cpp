// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_emulation.cpp — эмуляция головастика

#include "tadpole_emulation.h"
#include "tadpole_develop.h"
#include "../../serialization.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <imgui.h>
#include <implot.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

TadpoleEmulation::TadpoleEmulation() {
    name = TR("panel.test_subjects.tadpole_emu_title");
}

TadpoleEmulation::~TadpoleEmulation() {
    shutdown();
}

// File-scope буферы ACh для NMJ (доступны из init() и step())
static constexpr int ACH_MAX_SEG = 16;
float ach_left_buf[ACH_MAX_SEG] = {};
float ach_right_buf[ACH_MAX_SEG] = {};

void TadpoleEmulation::init() {
    printf("[TadpoleEmu] init() called\n"); fflush(stdout);
    if (myotome.segments().empty())
        myotome.Init(16); // 16 сегментов хвоста
    // Сброс ACh-буферов NMJ
    for (int i = 0; i < ACH_MAX_SEG; i++) { ach_left_buf[i] = 0; ach_right_buf[i] = 0; }
    running = true;
}

void TadpoleEmulation::shutdown() {
    printf("[TadpoleEmu] shutdown()\n"); fflush(stdout);
    body.Shutdown();
    habitat.Shutdown();
    initialized_ = false;
    running = false;
}

void TadpoleEmulation::reset_ontogenesis_state() {
    kickstart_done_ = false;
    sensory_feedback_ticks_ = 0;
    tonic_drive_ticks_ = 0;
    sensory_noise_ticks_ = 0;
    motor_wired_ = false;
    growth_history_ticks.clear();
    growth_history_segments.clear();
    growth_history_active.clear();
    growth_record_counter_ = 0;
}

void TadpoleEmulation::auto_wire_motor_output(NetworkModel* network) {
    if (!network) return;
    std::vector<uint32_t> left_mn, right_mn;
    int skipped_y = 0, skipped_x = 0;

    for (auto& seg : network->segments) {
        if (seg.type != SegmentType::SOMA) continue;
        // MN DV=20 ± 5 + random(-5,5) → y ∈ [10, 30]
        if (seg.position.y < 10.0f || seg.position.y > 30.0f) { skipped_y++; continue; }
        if (seg.position.x < -1.0f) left_mn.push_back(seg.id);
        else if (seg.position.x > 1.0f) right_mn.push_back(seg.id);
        else { skipped_x++; continue; }  // x ≈ 0 — неопределённая сторона
    }

    auto sort_by_z = [&](std::vector<uint32_t>& ids) {
        std::sort(ids.begin(), ids.end(), [&](uint32_t a, uint32_t b) {
            auto* sa = network->find_segment(a);
            auto* sb = network->find_segment(b);
            if (!sa || !sb) return false;
            return sa->position.z > sb->position.z; // desc Z = rostral first
        });
    };
    sort_by_z(left_mn);
    sort_by_z(right_mn);

    printf("[TadpoleEmu] Motor wiring: %zu left MN, %zu right MN (skipped: %d y-range, %d x-ambiguous)\n",
           left_mn.size(), right_mn.size(), skipped_y, skipped_x);

    if (left_mn.empty() || right_mn.empty()) {
        printf("[TadpoleEmu] WARNING: asymmetric MN distribution — CPG won't produce alternating swim!\n");
    }
}

void TadpoleEmulation::step(float dt, NetworkModel* network) {
    if (!running) return;
    if (!network) return;
    float dt_sec = dt * 0.001f;
    elapsed_ += dt_sec;

    // Механо-мост: проброс коллбэка записи state[] в сенсорный слой
    sensors.on_set_modifier_state = on_set_modifier_state;

    // ── Ленивая привязка рецепторов (первый тик) ─────────────────────────
    if (!body.IsReceptorsBound() && !network->segments.empty()) {
        body.BindReceptors(*network, 150.0f);
    }

    // ── CPG Kick-Start: alternating лево-право через dlc_MHR (ствол мозга) + dIN ─
    // ОДНА стимуляция на фазовый переход (не каждый кадр!)
    if (on_apply_stimulus && !kickstart_done_ && elapsed_ < 3.0f) {
        float cycle = fmodf(elapsed_ * 1000.0f, 120.0f);

        // Детект фазовых переходов (левая→правая или правая→левая полуволна)
        int current_half = (cycle < 60.0f) ? 0 : 1;  // 0=левая фаза, 1=правая
        int last_half = (last_cycle_ < 0 || last_cycle_ >= 60.0f) ? 1 : 0;

        if (current_half != last_half || last_cycle_ < 0) {
            float side = (current_half == 0) ? -1.0f : 1.0f;  // -1=лево, +1=право
            int found = 0, stimulated = 0, din_stim = 0;

            // ── dlc_MHR: 1200pA (стволовой драйв) ─────────────────
            for (auto& seg : network->segments) {
                if (seg.type != SegmentType::SOMA) continue;
                if (seg.position.y < 40.0f || seg.position.y > 60.0f) continue;
                if (seg.position.z < 200.0f || seg.position.z > 300.0f) continue;
                found++;
                bool has_pir = false;
                for (int m = 0; m < seg.modifier_count && m < MAX_MODIFIERS_PER_SEGMENT; m++)
                    if (seg.modifiers[m].mod_type() == ModifierType::MOD_HCN2)
                        { has_pir = true; break; }
                if (!has_pir) continue;
                if ((side < 0 && seg.position.x > 0) || (side > 0 && seg.position.x < 0)) continue;
                stimulated++;
                on_apply_stimulus(seg.id, 1200.0f, 50.0f);
            }

            // ── dIN: 300pA (для отладочной сети, где dlc→dIN отключен) ─
            for (auto& seg : network->segments) {
                if (seg.type != SegmentType::SOMA) continue;
                if (seg.position.y < 60.0f || seg.position.y > 80.0f) continue;
                if (seg.position.z > 100.0f) continue;  // только спинальные
                bool has_hcn = false;
                for (int m = 0; m < seg.modifier_count && m < MAX_MODIFIERS_PER_SEGMENT; m++)
                    if (seg.modifiers[m].mod_type() == ModifierType::MOD_HCN2)
                        { has_hcn = true; break; }
                if (!has_hcn) continue;
                if ((side < 0 && seg.position.x > 0) || (side > 0 && seg.position.x < 0)) continue;
                din_stim++;
                on_apply_stimulus(seg.id, 300.0f, 30.0f);  // мягкий кикстарт dIN
            }

            static int phase_count = 0;
            if (phase_count < 5) {
                printf("[TadpoleEmu] Phase %d side=%.0f: dlc found=%d stim=%d dIN=%d\n",
                       phase_count, side, found, stimulated, din_stim); fflush(stdout);
                phase_count++;
            }
        }
        last_cycle_ = cycle;

        static bool kickstart_reported = false;
        if (!kickstart_reported) {
            printf("[TadpoleEmu] Kickstart: dlc_MHR (brainstem) 1200pA + dIN 300pA, ~8 Hz, 50ms, 3s\n");
            kickstart_reported = true;
        }
        if (elapsed_ > 3.0f) kickstart_done_ = true;

        // Диагностика: замер V_m dlc и dIN через 0.5s
        static bool vm_sampled = false;
        if (!vm_sampled && elapsed_ > 0.5f) {
            vm_sampled = true;
            int dlc_count = 0, din_count = 0, mn_count = 0;
            for (auto& seg : network->segments) {
                if (seg.type != SegmentType::SOMA) continue;
                if (seg.position.y >= 40 && seg.position.y <= 60 && seg.position.z >= 200) {
                    printf("[Diag] dlc V_m=%.1f id=%u x=%.0f\n", seg.V_m, seg.id, seg.position.x);
                    dlc_count++;
                }
                if (seg.position.y >= 65 && seg.position.y <= 76) {
                    if (din_count < 3) printf("[Diag] dIN V_m=%.1f id=%u x=%.0f\n", seg.V_m, seg.id, seg.position.x);
                    din_count++;
                }
                if (seg.position.y >= 15 && seg.position.y <= 25) {
                    if (mn_count < 3) printf("[Diag] MN V_m=%.1f id=%u x=%.0f\n", seg.V_m, seg.id, seg.position.x);
                    mn_count++;
                }
            }
            printf("[Diag] V_m sample: %d dlc, %d dIN, %d MN @ elapsed=%.2fs\n",
                   dlc_count, din_count, mn_count, elapsed_); fflush(stdout);
        }
    }

    // ── Сбалансированный тонический драйв dIN (4pA L + 3pA R) ──────────
    // Лёгкая асимметрия (L>R) компенсирует R-смещение intrinsic dynamics.
    if (on_apply_stimulus && tonic_drive_ticks_ <= 0) {
        for (auto& seg : network->segments) {
            if (seg.type != SegmentType::SOMA) continue;
            if (seg.position.y < 60.0f || seg.position.y > 80.0f) continue;
            if (seg.position.z > 100.0f) continue;  // только спинальные dIN
            bool has_hcn = false;
            for (int m = 0; m < seg.modifier_count; m++)
                if (seg.modifiers[m].mod_type() == ModifierType::MOD_HCN2)
                    { has_hcn = true; break; }
            if (!has_hcn) continue;
            float pa = (seg.position.x < 0) ? 4.0f : 3.0f;  // L=4pA, R=3pA
            on_apply_stimulus(seg.id, pa, 50.0f);
        }
        tonic_drive_ticks_ = 5;  // обновляем каждые 5 тиков (sustained)
    }
    if (tonic_drive_ticks_ > 0) tonic_drive_ticks_--;

    // ── Фоновый шум на не-CPG нейроны (RB, aIN, TECTUM, LL, ORN, dlc) ─
    // Сильный случайный ток (20-100pA × 20-50ms) для видимого «мерцания» V_m.
    // CPG-нейроны (dIN/cIN/MN с HCN/SK) не трогаем — у них свой ритм.
    if (on_apply_stimulus && sensory_noise_ticks_ <= 0) {
        for (auto& seg : network->segments) {
            if (seg.type != SegmentType::SOMA) continue;
            // Пропускаем CPG: dIN (y=65-76, HCN), cIN (y=40-52, SK), MN (y=15-25)
            bool is_cpg = false;
            if (seg.position.y >= 60.0f && seg.position.y <= 80.0f) {
                for (int m = 0; m < seg.modifier_count; m++)
                    if (seg.modifiers[m].mod_type() == ModifierType::MOD_HCN2)
                        { is_cpg = true; break; }
            }
            if (seg.position.y >= 38.0f && seg.position.y <= 55.0f) {
                for (int m = 0; m < seg.modifier_count; m++)
                    if (seg.modifiers[m].mod_type() == ModifierType::MOD_SK_CHANNEL && seg.modifiers[m].density > 0.2f)
                        { is_cpg = true; break; }
            }
            if (seg.position.y >= 10.0f && seg.position.y <= 28.0f) is_cpg = true;  // MN
            if (is_cpg) continue;
            // Сильный случайный ток: 20-100pA, 20-50ms — ΔV≈10-30mV (видимо на heatmap)
            float noise_pa = 20.0f + (rand() % 800) * 0.1f;    // 20–100 pA
            float noise_ms = 20.0f + (rand() % 300) * 0.1f;    // 20–50 ms
            on_apply_stimulus(seg.id, noise_pa, noise_ms);
        }
        sensory_noise_ticks_ = 3;  // каждые 3 тика (~30ms) — частое мерцание
    }
    if (sensory_noise_ticks_ > 0) sensory_noise_ticks_--;

    // ── Начальное обеднение ATP (голодное состояние) ──────────────────
    if (!initial_atp_set_ && !network->segments.empty()) {
        for (auto& seg : network->segments) {
            if (seg.type == SegmentType::SOMA)
                seg.ATP_level = 0.1f;  // Умеренное ATP (0.1 = 10% нормы, scaling для pump)
        }
        initial_atp_set_ = true;
    }

    // ── Сенсорный вход (через рецептивные поля на 3D-теле) ──────────────
    if (habitat.touch_active && on_apply_stimulus) {
        sensors.apply_receptive_touch(habitat.touch_pos, 0.8f, network, body);
    }

    if (habitat.light_intensity > 0.01f && on_apply_stimulus) {
        sensors.apply_receptive_light(habitat.light_pos, habitat.light_intensity, network, body, &habitat);
    }

    // Поток воды (lateral line) — локальный: глобальный + вихри + турбулентность
    if ((habitat.flow_active || !habitat.vortices.empty()) && on_apply_stimulus) {
        glm::vec3 local_flow = habitat.GetFlowAt(body.GetPosition());
        float local_vel = glm::length(local_flow);
        glm::vec3 local_dir = local_vel > 0.001f ? local_flow / local_vel : habitat.flow_dir;
        sensors.apply_lateral_line(local_dir, local_vel, network, body);
    }

    // Звук/вибрация (аудиотаксис)
    if (habitat.sound_source.active && on_apply_stimulus) {
        sensors.apply_auditory(habitat.sound_source.pos, habitat.sound_source.frequency,
                               habitat.sound_source.amplitude, network, body);
    }

    // Вестибулярный аппарат (гравитация + ускорение) — всегда активен
    {
        glm::vec3 body_vel = {0, 0, 0};
        const glm::vec3& pos = body.GetPosition();
        if (dt_sec > 0.001f) {
            body_vel.x = (pos.x - prev_body_pos_.x) / dt_sec;
            body_vel.y = (pos.y - prev_body_pos_.y) / dt_sec;
            body_vel.z = (pos.z - prev_body_pos_.z) / dt_sec;
        }
        sensors.apply_vestibular(habitat.gravity, body_vel,
                                 body.heading_, prev_heading_, dt_sec, network, body);
        prev_heading_ = body.heading_;
        prev_body_pos_ = pos;
    }

    // Температура воды → сегменты (Q10-эффекты через MOD_NB_SOMA_THERMAL)
    habitat.UpdateWaterParams();
    habitat.UpdateVortices(dt_sec);
    // Циркадный цикл: время суток + daylight intensity
    if (habitat.circadian_enabled) {
        habitat.time_of_day += dt_sec / 3600.0f;  // секунды → часы
        if (habitat.time_of_day >= 24.0f) habitat.time_of_day -= 24.0f;
        habitat.light_intensity = habitat.GetDaylightIntensity();
    }
    for (auto& seg : network->segments)
        seg.temperature = habitat.water_temperature;

    // Обоняние: градиент аминокислот от еды → ORN активация
    // Клинотаксис: swim_phase модулирует латеральное смещение ноздрей
    if (!habitat.food.empty()) {
        float urgency = hunger_level_ * 0.6f;
        if (habitat.touch_active) urgency += 0.2f;
        urgency = fminf(1.0f, urgency);
        float freq = 10.0f + urgency * (swim_frequency_ - 10.0f);
        if (freq < 5.0f) freq = 5.0f;
        float swim_phase = fmodf(elapsed_ * freq * 2.0f * (float)M_PI, 2.0f * (float)M_PI);
        sensors.apply_olfactory(network, body, habitat.food, swim_phase);
    }

    // ── Нейромодуляторная volume transmission (bio-enrichment M1-M3) ──────
    // RAPHE→5-HT, DA_NEURON→dopamine, LC_NEURON→noradrenaline.
    // При спайке — повышаем NT на ВСЕХ nearby сомах (volume, не точечный синапс).
    // Рецепторы (5HT1A, 5HT2A, D1, D2) уже на целевых нейронах.
    {
        const float mod_tau_ms = 200.0f;  // медленное: volume transmission
        const float mod_decay = expf(-dt_sec * 1000.0f / mod_tau_ms);
        const float vol_radius = 80.0f;   // радиус volume-влияния (мкм)

        // Сначала затухание на всех сомах
        for (auto& seg : network->segments) {
            if (seg.type != SegmentType::SOMA) continue;
            seg.neurotransmitters[2] *= mod_decay;  // dopamine
            seg.neurotransmitters[3] *= mod_decay;  // serotonin
            seg.neurotransmitters[6] *= mod_decay;  // noradrenaline
        }

        // Выброс от спайкнувших модуляторных нейронов
        for (auto& src : network->segments) {
            if (src.type != SegmentType::SOMA) continue;
            bool spiking = (src.V_m > -20.0f);
            if (!spiking) continue;

            int nt_idx = -1;
            if (src.position.y >= 100.0f && src.position.y <= 105.0f)
                nt_idx = 3;  // RAPHE → serotonin
            else if (src.position.y >= 55.0f && src.position.y <= 65.0f &&
                     src.position.z >= 150.0f && src.position.z <= 200.0f)
                nt_idx = 2;  // DA_NEURON → dopamine
            else if (src.position.y >= 95.0f && src.position.y <= 100.0f &&
                     src.position.z >= 180.0f && src.position.z <= 220.0f)
                nt_idx = 6;  // LC_NEURON → noradrenaline
            if (nt_idx < 0) continue;

            // Распространяем NT на все сомы в радиусе volume transmission
            for (auto& tgt : network->segments) {
                if (tgt.type != SegmentType::SOMA) continue;
                float dx = src.position.x - tgt.position.x;
                float dy = src.position.y - tgt.position.y;
                float dz = src.position.z - tgt.position.z;
                float dist2 = dx*dx + dy*dy + dz*dz;
                if (dist2 < vol_radius * vol_radius) {
                    float falloff = 1.0f / (1.0f + dist2 / (vol_radius * vol_radius * 0.25f));
                    tgt.neurotransmitters[nt_idx] += 0.3f * falloff * dt_sec;
                }
            }
        }
    }

    // Голод: только мониторинг ATP (без прямой стимуляции)
    sensors.update_hunger(network, dt_sec);

    // ── Голодовая мотивация: sustained I_clamp на гипоталамические нейроны ──
    if (on_apply_stimulus) {
        // Вычисляем уровень голода по среднему ATP
        float total_atp = 0.0f; int atp_count = 0;
        for (auto& seg : network->segments) {
            if (seg.type == SegmentType::SOMA) { total_atp += seg.ATP_level; atp_count++; }
        }
        float avg_atp = atp_count > 0 ? total_atp / (float)atp_count : 0.0005f;
        float atp_norm = avg_atp;  // 0..1 (уже в правильном диапазоне)
        if (atp_norm > 1.0f) atp_norm = 1.0f;
        hunger_level_ = 1.0f - atp_norm;

        // При голоде (ATP<50% нормы): sustained ток на гипоталамические нейроны
        if (hunger_level_ > 0.5f && hunger_drive_ticks_ <= 0) {
            float drive_pa = hunger_level_ * 40.0f;  // до 40 pA при сильном голоде
            for (auto& seg : network->segments) {
                if (seg.type != SegmentType::SOMA) continue;
                if (seg.position.y < 40.0f || seg.position.y > 60.0f) continue;
                if (seg.position.z < 100.0f) continue;
                on_apply_stimulus(seg.id, drive_pa, 50.0f);  // длительный sustained ток
            }
            hunger_drive_ticks_ = 20;  // обновляем каждые 20 тиков
        }
        if (hunger_drive_ticks_ > 0) hunger_drive_ticks_--;
    }

    // ── Сенсорная обратная связь ───────────────────────────────────────────
    if (use_proprioceptive_feedback && use_myotome_model) {
        // Проприоцептивная обратная связь: изгиб хвоста → stretch → PROPRIOCEPTOR
        // Биологически: muscle spindles/stretch receptors в миотоме.
        // Раньше использовались RB (кожные touch-рецепторы) — это было неверно.
        if (on_apply_stimulus && sensory_feedback_ticks_ <= 0) {
            float seg_spacing = 150.0f;
            for (int seg_idx = 0; seg_idx < myotome.num_segments(); seg_idx++) {
                float stretch = myotome.stretch_amplitude(seg_idx);
                if (stretch < 0.02f) continue;

                float joint_angle = myotome.joint_angles()[seg_idx];
                bool left_stretched = (joint_angle > 0.02f);
                bool right_stretched = (joint_angle < -0.02f);
                float intensity = fminf(1.0f, stretch * 2.0f);

                // PROPRIOCEPTOR: DV=15-20 (рядом с MN, в миотоме)
                for (auto& seg : network->segments) {
                    if (seg.type != SegmentType::SOMA) continue;
                    if (seg.position.y < 15.0f || seg.position.y > 20.0f) continue;
                    int s_idx = (int)(-seg.position.z / seg_spacing + 0.5f);
                    if (s_idx != seg_idx) continue;

                    bool is_left = (seg.position.x < -1.0f);
                    bool is_right = (seg.position.x > 1.0f);
                    if ((left_stretched && is_left) || (right_stretched && is_right)) {
                        float amp = intensity * 200.0f;
                        on_apply_stimulus(seg.id, amp, 10.0f);
                    }
                }
            }
            sensory_feedback_ticks_ = 5; // чаще: 5 тиков вместо 15
        }
    } else {
        // Старая обратная связь: mn→RB (движение → тактильная стимуляция)
        if (on_apply_stimulus && sensory_feedback_ticks_ <= 0) {
            float left_spikes = 0, right_spikes = 0;
            for (auto& seg : network->segments) {
                if (seg.type != SegmentType::SOMA) continue;
                if (seg.position.y < 10.0f || seg.position.y > 25.0f) continue;
                if (seg.V_m > -20.0f) {
                    if (seg.position.x < 0) left_spikes++;
                    else right_spikes++;
                }
            }
            float threshold = 0.3f;
            if (left_spikes > threshold || right_spikes > threshold) {
                for (auto& seg : network->segments) {
                    if (seg.type != SegmentType::SOMA) continue;
                    if (seg.position.y < 85.0f || seg.position.y > 95.0f) continue;
                    bool same_side = (left_spikes > threshold && seg.position.x < 0) ||
                                     (right_spikes > threshold && seg.position.x > 0);
                    if (same_side)
                        on_apply_stimulus(seg.id, 150.0f, 5.0f);
                }
                sensory_feedback_ticks_ = 15;
            }
        }
    }
    if (sensory_feedback_ticks_ > 0) sensory_feedback_ticks_--;

    // ── Поиск и поедание еды ──────────────────────────────────────────
    if (!habitat.food.empty()) {
        auto body_pos = body.GetPosition();
        for (auto it = habitat.food.begin(); it != habitat.food.end(); ) {
            float dx = body_pos.x - it->pos.x;
            float dy = body_pos.y - it->pos.y;
            float dz = body_pos.z - it->pos.z;
            float dist = sqrtf(dx*dx + dy*dy + dz*dz);
            if (dist < 25.0f) {
                // Съедаем: восстанавливаем ATP
                for (auto& seg : network->segments) {
                    if (seg.type == SegmentType::SOMA)
                        seg.ATP_level = fminf(1.0f, seg.ATP_level + 0.3f);
                }
                it = habitat.food.erase(it);
            } else {
                ++it;
            }
        }
    }

    // ── Моторный выход: ACh-опосредованный NMJ синапс ─────────────────────
    // MN спайк → ACh выброс → nAChR активация → myotome contraction.
    // Биологически честно: не бинарный V_m>порог, а leaky integrator ACh.
    const int MAX_SEG = 16;
    const float ach_release_per_spike = 0.3f;   // квант ACh на спайк
    const float ach_tau_ms = 8.0f;              // tau затухания ACh в щели (ms)
    const float ach_decay = expf(-dt_sec * 1000.0f / ach_tau_ms);

    // Используем внешние file-scope буферы ACh (см. объявление перед init())
    float left_mn_by_seg[MAX_SEG] = {};
    float right_mn_by_seg[MAX_SEG] = {};
    float left_act = 0.0f, right_act = 0.0f;
    int left_count = 0, right_count = 0;

    float seg_spacing = 150.0f;
    for (auto& seg : network->segments) {
        if (seg.type != SegmentType::SOMA && seg.type != SegmentType::DENDRITE) continue;
        if (seg.position.y > 25.0f || seg.position.y < 10.0f) continue;
        bool spiking = (seg.V_m > -20.0f);
        int s_idx = (int)(-seg.position.z / seg_spacing + 0.5f);
        if (s_idx < 0) s_idx = 0;
        if (s_idx >= MAX_SEG) s_idx = MAX_SEG - 1;

        if (seg.position.x < 0) {
            if (spiking) ach_left_buf[s_idx] += ach_release_per_spike;
            left_count++;
        } else {
            if (spiking) ach_right_buf[s_idx] += ach_release_per_spike;
            right_count++;
        }
    }

    // Затухание ACh и нормализация
    for (int i = 0; i < MAX_SEG; i++) {
        ach_left_buf[i] *= ach_decay;
        ach_right_buf[i] *= ach_decay;
        if (ach_left_buf[i] > 1.0f) ach_left_buf[i] = 1.0f;
        if (ach_right_buf[i] > 1.0f) ach_right_buf[i] = 1.0f;
        left_mn_by_seg[i]  = ach_left_buf[i];
        right_mn_by_seg[i] = ach_right_buf[i];
        left_act += ach_left_buf[i];
        right_act += ach_right_buf[i];
    }

    float left_norm  = left_count  > 0 ? left_act / (float)left_count  : 0.0f;
    float right_norm = right_count > 0 ? right_act / (float)right_count : 0.0f;
    body.left_mn_activation  = left_norm;
    body.right_mn_activation = right_norm;

    // ── SER-активность: поисковый драйв (орексиновые нейроны гипоталамуса) ──
    // SER активен при голоде без еды → широкие повороты (поиск).
    // При обнаружении еды ORN тормозит SER → узкие повороты (направленное движение).
    float ser_left_act = 0.0f, ser_right_act = 0.0f;
    int ser_left_count = 0, ser_right_count = 0;
    for (auto& seg : network->segments) {
        if (seg.type != SegmentType::SOMA) continue;
        if (seg.position.y < 45.0f || seg.position.y > 55.0f) continue;
        if (seg.position.z < 140.0f || seg.position.z > 180.0f) continue;
        float spike = (seg.V_m > -20.0f) ? 1.0f : 0.0f;
        if (seg.position.x < 0) { ser_left_act += spike; ser_left_count++; }
        else { ser_right_act += spike; ser_right_count++; }
    }
    float ser_left_norm  = ser_left_count  > 0 ? ser_left_act / (float)ser_left_count  : 0.0f;
    float ser_right_norm = ser_right_count > 0 ? ser_right_act / (float)ser_right_count : 0.0f;
    float ser_active = (ser_left_norm + ser_right_norm) * 0.5f;

    // ACh уже per-segment, непрерывный, bounded 0..1 — нормализация не нужна
    float left_norm_seg[MAX_SEG] = {};
    float right_norm_seg[MAX_SEG] = {};
    int n_segs = use_myotome_model ? myotome.num_segments() : MAX_SEG;
    for (int i = 0; i < n_segs; i++) {
        left_norm_seg[i]  = left_mn_by_seg[i];
        right_norm_seg[i] = right_mn_by_seg[i];
    }

    // Авто-привязка мотонейронов (однократно)
    if (!motor_wired_ && !network->segments.empty()) {
        auto_wire_motor_output(network);
        motor_wired_ = true;
    }

    // ── Частота плавания: слайдер=максимум, urgency модулирует 10Hz..max ──
    float urgency = hunger_level_ * 0.6f;
    if (habitat.touch_active) urgency += 0.2f;
    urgency = fminf(1.0f, urgency);
    float freq = 10.0f + urgency * (swim_frequency_ - 10.0f);
    if (freq < 5.0f) freq = 5.0f;

    // ── Анимация тела ────────────────────────────────────────────────────
    float neural_drive = (left_norm + right_norm) * 0.5f;
    float swim_phase = fmodf(elapsed_ * freq * 2.0f * (float)M_PI, 2.0f * (float)M_PI);
    float turn_bias = (right_norm - left_norm) * 0.25f;
    float amplitude_factor = 0.5f + neural_drive * 0.5f;

    if (use_myotome_model) {
        // Миотом-режим: углы суставов из физики мышц
        // Физика интегрируется с фиксированным dt=1ms.
        // Частота плавания (freq) модулирует MN-активацию синусоидой,
        // а не управляет шагом физики (это давало dt=0.1с → instability).
        const float myotome_dt = 0.001f;  // 1ms — стабильный шаг физики
        int substeps = (int)(dt_sec / myotome_dt);
        if (substeps < 1) substeps = 1;
        if (substeps > 10) substeps = 10;

        // Фаза синусоиды: частота плавания × время
        static float swim_phase_accum = 0.0f;
        swim_phase_accum += dt_sec * freq * 2.0f * (float)M_PI;
        if (swim_phase_accum > 100.0f * (float)M_PI) swim_phase_accum -= 100.0f * (float)M_PI;

        for (int s = 0; s < substeps; s++) {
            // Модуляция MN-активации синусоидой на частоте плавания
            float phase = swim_phase_accum + (float)s * myotome_dt * freq * 2.0f * (float)M_PI;
            float wave = sinf(phase);  // -1..+1 на частоте freq
            float mod_left[MAX_SEG], mod_right[MAX_SEG];
            for (int i = 0; i < n_segs; i++) {
                // Ростро-каудальная задержка: ~2ms/сегмент
                float seg_phase = phase - (float)i * 0.15f;
                float seg_wave = sinf(seg_phase);
                // Левая сторона активируется на положительной фазе, правая — на отрицательной
                float left_drive = (seg_wave > 0.0f) ? seg_wave : 0.0f;
                float right_drive = (seg_wave < 0.0f) ? -seg_wave : 0.0f;
                mod_left[i]  = left_norm_seg[i]  * left_drive;
                mod_right[i] = right_norm_seg[i] * right_drive;
            }
            myotome.Step(myotome_dt, mod_left, mod_right, speed_);
        }
        body.use_myotome = true;
        body.SetJointAngles(myotome.joint_angles().data(), myotome.num_segments());
        // Сброс вихрей с кончика хвоста (Kármán vortex street)
        if (speed_ > 0.5f) {
            glm::vec3 tail_tip = body.GetPosition();
            tail_tip.z -= body.tail_length * cosf(body.heading_);
            tail_tip.x -= body.tail_length * sinf(body.heading_);
            glm::vec3 tail_vel = {sinf(body.heading_) * speed_ * 0.5f, 0, cosf(body.heading_) * speed_ * 0.5f};
            habitat.ShedVortex(tail_tip, tail_vel);
        }
    } else {
        // Кинематическая синусоида (старый режим)
        body.use_myotome = false;
        body.SetPose(swim_phase, turn_bias, amplitude_factor);
    }

    habitat.UpdateParticles(dt_sec);

    // ── Отладка: трекинг кончика хвоста ──────────────────────────────────
    {
        static int tail_log_counter = 0;
        if (use_myotome_model && ++tail_log_counter >= 20) { // раз в ~20 тиков
            tail_log_counter = 0;
            const auto& pos = myotome.segment_positions();
            if (!pos.empty()) {
                const auto& tip = pos.back();
                printf("[TailTrack] tip=(%.1f, %.1f, %.1f) body=(%.1f, %.1f, %.1f) heading=%.2f speed=%.3f L_mn=%.2f R_mn=%.2f\n",
                       tip.x, tip.y, tip.z,
                       body.GetPosition().x, body.GetPosition().y, body.GetPosition().z,
                       body.heading_, speed_, left_norm, right_norm);
            }
        }
    }

    // ── Отладка: фиксация тела на месте ──────────────────────────────────
    if (debug_lock_body) {
        body.SetPosition(0, 0, 0);
        body.heading_ = 0;
        speed_ = 0;
    }

    // ── Фототаксис: через нейросеть (PINEAL/TECTUM → CPG → MN → turn) ──
    // Никакого хардкода — асимметрия глаз идёт в PINEAL/TECTUM,
    // оттуда через гарантированные синапсы в dIN/cIN CPG,
    // асимметрия MN даёт поворот. Коэффициент при (right-left)*0.15 достаточен.

    // ── Option C3: Lateral line — модуляция тяги потоком ────────────────
    float flow_force_mod = 1.0f;
    if (habitat.flow_active && habitat.flow_velocity > 0.01f) {
        float dot_heading = -habitat.flow_dir.z;
        flow_force_mod = 1.0f + dot_heading * habitat.flow_velocity * 0.5f;
        if (flow_force_mod < 0.3f) flow_force_mod = 0.3f;
        if (flow_force_mod > 2.0f) flow_force_mod = 2.0f;
    }

    // ── Физическая модель плавания: хвост отталкивается от воды ─────────
    float thrust;
    if (use_myotome_model) {
        // Тяга из миотома (реактивные силы drag на сегментах)
        thrust = myotome.total_thrust() * thrust_efficiency_ * thrust_gain_ * flow_force_mod;
    } else {
        // Реактивная тяга от ундуляции: F ∝ A²ω² × tail_area
        float effective_amplitude = 0.4f * body.tail_height * amplitude_factor;
        float omega = freq * 2.0f * (float)M_PI;
        float tail_area = body.tail_length * body.tail_height;
        thrust = thrust_efficiency_ * effective_amplitude * effective_amplitude
                 * omega * omega * tail_area * flow_force_mod;

        // Пульсация тяги в такт ундуляции
        float phase_factor = 0.9f + 0.1f * cosf(2.0f * swim_phase);
        thrust *= phase_factor;
    }

    // Лобовое сопротивление воды: F_drag = ½ρC_d·A_frontal·v²
    // Вязкость масштабирует drag (холоднее → гуще → больше сопротивление)
    float frontal_area = (float)M_PI * body.trunk_radius * body.trunk_radius;
    float drag = 0.5f * drag_coeff_ * frontal_area * speed_ * speed_ * habitat.water_viscosity;

    // Интеграция: сила → ускорение → скорость → позиция
    float net_force = thrust - drag;
    float acceleration = net_force / body_mass_;
    speed_ += acceleration * dt_sec;
    if (speed_ < 0.0f) speed_ = 0.0f;

    float heading = body.heading_;
    // Плавучесть: отрицательная → тело медленно тонет без плавания
    float vertical_drift = habitat.buoyancy * dt_sec;
    // Субстрат: трение о дно замедляет горизонтальное движение
    float bottom_y = habitat.bounds.y_min;
    float substrate_factor = (body.GetPosition().y < bottom_y + 5.0f) ? habitat.substrate_friction : 1.0f;
    // ── Дыхательный CPG: RESP_CPG нейроны (NaP pacemaker) вместо breath_timer_ ─
    // Биологически: pre-Bötzinger-подобный ритм-генератор ствола мозга.
    // NaP создаёт медленную деполяризацию → спайк → KNa/SK AHP → цикл.
    // При спайке RESP_CPG активирует surfacing behaviour.
    {
        float resp_drive = 0.0f;
        int resp_count = 0;
        for (auto& seg : network->segments) {
            if (seg.type != SegmentType::SOMA) continue;
            // RESP_CPG: DV=80-90, Z=180-220, медиальные (brainstem)
            if (seg.position.y < 80.0f || seg.position.y > 90.0f) continue;
            if (seg.position.z < 180.0f || seg.position.z > 220.0f) continue;
            resp_count++;
            if (seg.V_m > -20.0f) resp_drive += 1.0f;  // спайк → дыхательный драйв
        }
        if (resp_count > 0) {
            float resp_activity = resp_drive / (float)resp_count;
            // Интегратор дыхательного драйва (leaky, τ ~ 30s)
            static float breath_drive = 0.0f;
            breath_drive += resp_activity * dt_sec;
            breath_drive *= expf(-dt_sec / 30.0f);
            float surface_y = habitat.bounds.y_max;
            // При высоком драйве — тянет к поверхности
            if (breath_drive > 0.3f)
                vertical_drift += (surface_y - body.GetPosition().y) * 0.02f * dt_sec;
            // У поверхности — сброс драйва (вдох)
            if (body.GetPosition().y >= surface_y - 1.0f)
                breath_drive = 0.0f;
        }
    }

    if (!debug_lock_body) {
        body.SetPosition(body.GetPosition().x + sinf(heading) * speed_ * dt_sec * substrate_factor,
                         body.GetPosition().y + vertical_drift,
                         body.GetPosition().z + cosf(heading) * speed_ * dt_sec * substrate_factor);
    }

    // Поворот — из физики хвоста: MN-асимметрия → асимметричный изгиб → асимметричный drag → turn_torque
    // Причинная цепь: CPG→MN→миотом(contract_gain×asym)→joint_angles→drag→turn_torque→heading
    // ВСЯ асимметрия поворота — из физического взаимодействия хвоста с водой.
    // Никаких суррогатных нейросетевых turn/turn_bias/avoid_boost.
    float turn_torque = myotome.total_turn_torque();
    float angular_accel = turn_torque * turn_gain_ / body_mass_;
    heading = body.heading_;
    heading += angular_accel * dt_sec;

    // Стабилизация курса: гидродинамическое затухание при слабом torque
    // (биологически: вестибулярный рефлекс + гидродинамическая устойчивость)
    if (fabsf(turn_torque) < 0.001f) {
        float decay = 1.0f - dt_sec * 0.5f;
        if (decay < 0.0f) decay = 0.0f;
        heading *= decay;
    }
    body.SetHeading(heading);

    // ── Границы среды: не даём уплыть за пределы ────────────────────────
    // Биологический тактильный рефлекс: касание → RB → CPG → MN → поворот
    // Никаких хардкодных reflect_bias или speed reduction — всё через нейросеть
    {
        auto pos = body.GetPosition();
        glm::vec3 contact_pt, contact_n;
        if (habitat.ClampToBounds(pos, contact_pt, contact_n)) {
            body.SetPosition(pos.x, pos.y, pos.z);
            // Тактильная стимуляция: sustained пока есть контакт
            if (on_apply_stimulus) {
                habitat.touch_pos = contact_pt;
                habitat.touch_active = true;
                sensors.apply_receptive_touch(contact_pt, 0.8f, network, body);
                // touch_active остаётся true — сбрасывается в начале следующего шага
                // если контакта больше нет (habitat.UpdateParticles проверяет)
            }
        } else {
            habitat.touch_active = false;
        }
    }

    // ── Онтогенез: рост сегментов ────────────────────────────────────────
    if (ontogenesis_enabled && current_segments_ < target_segments_) {
        ticks_since_growth_++;
        if (ticks_since_growth_ >= ticks_per_growth_) {
            auto saved = TadpoleDevelop::capture_neuron_states(*network, 150.0f);
            current_segments_++;
            NetworkModel grown = TadpoleDevelop::generate_staged_network(current_segments_);
            int n = TadpoleDevelop::transfer_neuron_states(grown, saved, 150.0f);
            printf("[TadpoleEmu] Онтогенез: рост до %d сегментов, перенесено %d нейронов\n",
                   current_segments_, n);

            *network = grown;
            network->dirty = true;
            rebuild_neuron_tree(*network);
            ::SaveNetwork(*network, "network.bion");

            if (on_network_grown) on_network_grown();

            ticks_since_growth_ = 0;
            motor_wired_ = false; // перепривязать MN на новой сети

            // Перепривязка рецепторов
            body.BindReceptors(*network, 150.0f);
        }
    }

    // ── Визуализация роста: обновление прогресса ─────────────────────────
    if (ontogenesis_enabled) {
        body.use_growth_colors = true;
        body.growth_progress = (ticks_per_growth_ > 0)
            ? (float)ticks_since_growth_ / (float)ticks_per_growth_ : 0.0f;
        body.current_segments = current_segments_;
        body.target_segments = target_segments_;
    }

    // ── Запись истории роста (каждые 100 тиков) ──────────────────────────
    if (ontogenesis_enabled) {
        growth_record_counter_++;
        if (growth_record_counter_ >= 100) {
            growth_record_counter_ = 0;
            int active = 0;
            for (auto& seg : network->segments)
                if (seg.type == SegmentType::SOMA && seg.V_m > -40.0f) active++;

            if ((int)growth_history_ticks.size() < max_growth_points_) {
                growth_history_ticks.push_back((float)network->current_tick);
                growth_history_segments.push_back((float)current_segments_);
                growth_history_active.push_back((float)active);
            }
        }
    }
}

void TadpoleEmulation::render_visualization() {
    if (!initialized_) return;
    bool vis = true;
    ImGui::Begin(TR("panel.test_subjects.tadpole_emu_title"), &vis);
    ImGui::Text("Частота плавания: %.1f Гц", swim_frequency_);
    ImGui::Text("Левая активация:  %.2f", body.left_mn_activation);
    ImGui::Text("Правая активация: %.2f", body.right_mn_activation);
    ImGui::Text("Свет: L=%.2f R=%.2f", body.eye_activation_left, body.eye_activation_right);
    ImGui::Text("Turn torque: %.4f  Thrust raw: %.4f", myotome.total_turn_torque(), myotome.total_thrust());
    ImGui::Separator();
    ImGui::Checkbox("Показывать тело", &show_body);
    ImGui::Checkbox("Показывать среду", &show_habitat);
    ImGui::SliderFloat("Частота CPG", &swim_frequency_, 5.0f, 30.0f, "%.0f Гц");

    if (ImGui::Button("Сбросить позу")) {
        body.SetPosition(0, 0, 0);
        body.SetHeading(0);
    }
    ImGui::SameLine();
    if (ImGui::Button("Добавить еду")) {
        habitat.AddFood(glm::vec3(0, -10, -50));
        habitat.AddFood(glm::vec3(10, -10, -40));
        habitat.AddFood(glm::vec3(-10, -10, -60));
    }

    // ── График роста ─────────────────────────────────────────────────────
    if (ontogenesis_enabled && !growth_history_segments.empty()) {
        ImGui::Separator();
        ImGui::Text("График роста");
        if (ImPlot::BeginPlot("##GrowthPlot", ImVec2(-1, 130), ImPlotFlags_NoLegend)) {
            ImPlot::SetupAxes("Тик", "N", ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_AutoFit);
            ImPlot::PlotLine("Сегменты", growth_history_ticks.data(),
                             growth_history_segments.data(),
                             (int)growth_history_segments.size());
            ImPlot::EndPlot();
        }
    }

    ImGui::End();
}

void TadpoleEmulation::Render3D(const glm::mat4& view, const glm::mat4& proj) {
    if (show_habitat) habitat.Render(view, proj);
    if (show_body) body.Render(view, proj);
}
