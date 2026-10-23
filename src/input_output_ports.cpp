// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "input_output_ports.h"
#include <cmath>
#include <cstring>
#include <algorithm>

// ── InputPort::apply ─────────────────────────────────────────────────────
void InputPort::apply(NetworkModel* network, float dt) {
    if (!network) return;

    auto* seg = network->find_segment(target_segment_id);
    if (!seg) return;

    timer += dt;

    switch (type) {
        case I_CLAMP: {
            // Импульсный ток: delay мс тишины, затем duration мс импульса, затем interval мс паузы, повтор
            float period = delay + duration + interval;
            float phase = fmodf(timer, period);
            if (phase >= delay && phase < delay + duration) {
                // Впрыскиваем ток в V_m (упрощённо: сдвиг потенциала)
                seg->V_m += amplitude * 0.01f * dt;
            }
            break;
        }
        case NT_WAVE: {
            // Выброс нейромедиатора в синаптическую щель
            float period = nt_duration + 500.0f; // период: duration + 500мс паузы
            float phase = fmodf(timer, period);
            if (phase < nt_duration) {
                if (nt_type >= 0 && nt_type < NT_COUNT) {
                    seg->neurotransmitters[nt_type] += nt_amplitude * dt * 0.001f;
                }
                seg->V_m += nt_amplitude * 5.0f * dt;
            }
            break;
        }
        case MECHANICAL: {
            // Механическое воздействие: сдвиг позиции
            float period = 100.0f; // 100 мс
            float phase = fmodf(timer, period);
            float f = (phase < period * 0.5f) ? force : -force;
            seg->position.x += direction.x * f * dt * 0.001f;
            seg->position.y += direction.y * f * dt * 0.001f;
            seg->position.z += direction.z * f * dt * 0.001f;
            break;
        }
        case TEMPERATURE: {
            // Температурное воздействие на V_m (уравнение Нернста зависит от T)
            float delta_T = temperature - 310.0f;
            seg->V_m += delta_T * 0.05f * dt * 0.001f;
            break;
        }
        case LIGHT: {
            // Световое воздействие: опсины/фоторецепторы
            float energy = intensity * (550.0f / wavelength);
            seg->V_m += energy * 0.02f * dt;
            seg->intra_ions[0] += energy * 0.001f * dt; // Na+ вход через каналы
            break;
        }
    }
}

void InputPort::test_pulse() {
    active = true;
    timer = 0.0f;
}

// ── OutputPort::record ───────────────────────────────────────────────────
void OutputPort::record(NetworkModel* network) {
    if (!network) return;

    auto* seg = network->find_segment(source_segment_id);
    if (!seg) return;

    float value = 0.0f;
    switch (type) {
        case SPIKE_DETECTOR:
            value = (seg->V_m >= threshold) ? 1.0f : 0.0f;
            break;
        case VM_MONITOR:
            value = seg->V_m;
            break;
        case ION_MONITOR:
            value = seg->intra_ions[0]; // По умолчанию Na+
            break;
    }

    history.push_back(value);
    if ((int)history.size() > MAX_HISTORY)
        history.erase(history.begin());

    if (log_file) {
        fprintf(log_file, "%.2f\n", value);
    }
}

void OutputPort::open_log(const char* path) {
    close_log();
    log_file = fopen(path, "w");
}

void OutputPort::close_log() {
    if (log_file) { fclose(log_file); log_file = nullptr; }
}

float OutputPort::last_value() const {
    return history.empty() ? 0.0f : history.back();
}
