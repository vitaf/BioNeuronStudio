// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// experiment_templates.h — сети для лабораторных экспериментов + детекция
//
// ВНИМАНИЕ: Код НЕ УДАЛЯТЬ. Эти 4 эксперимента перенесены в .bexp формат.
// Меню Build Panel больше не показывает их — вместо этого загружайте .bexp:
//   examples/experiments/graduate/motion_detection.bexp
//   examples/experiments/graduate/direction_selective.bexp
//   examples/experiments/graduate/stdp_ltp.bexp
//   examples/experiments/graduate/stdp_ltd.bexp
//
// Функции build_* используются для генерации сетей. Сами эксперименты
// воспроизводятся через .bexp рецепты (Studio → Загрузить эксперимент,
// или biocore-daemon --load-bexp, или оркестратор create_experiment API).

#pragma once
#include "data_model.h"
#include "experiment_data.h"

// ── Информация для детекции работы эксперимента ──────────────────────────
struct ExperimentDetection {
    const char* description = nullptr;   // что измеряется
    uint32_t    output_segment_id = 0;    // ID сегмента для пробы
    const char* probe_label = nullptr;   // метка детектирующей пробы
    float       expected_min = 0.0f;      // мин. ожидаемое значение
    float       expected_max = 0.0f;      // макс. ожидаемое значение
    const char* metric_name = nullptr;    // что измеряем ("V_m", "spike_rate", "weight_delta")
    const char* condition = nullptr;      // условие срабатывания ("rightward_motion", "pre_before_post")
    // ID детектирующих проб (заполняются билдером)
    uint32_t    probe_id_1 = 0;
    uint32_t    probe_id_2 = 0;
};

// Эксперимент 1: Детектор движения через асимметричное латеральное торможение.
// Каждый рецептор R_i ингибирует левого соседа R_{i-1} через GABA-A.
// Правостороннее движение (R0→R9) активирует output, левостороннее — блокируется.
// detection: настраивает пробу на output-нейроне.
uint32_t build_motion_detection_network(NetworkModel& model,
                                         ExperimentDetection* detection = nullptr);

// Эксперимент 2: Direction-Selective Circuit (Barlow-Levick delay-line).
// R_{i-1}→delay→output (медленный путь), R_i→output (быстрый).
// Совпадение только при правостороннем движении с интервалом ~9ms.
// detection: пробы на C-детекторах и output.
uint32_t build_direction_selective_network(NetworkModel& model,
                                            ExperimentDetection* detection = nullptr);

// Эксперимент 3: STDP Hebbian LTP (pre-before-post).
// detection: пробы на pre/post, отслеживание Δsyn.weight.
void build_stdp_ltp_network(NetworkModel& model,
    uint32_t& pre_soma_id, uint32_t& post_soma_id, uint32_t& synapse_id,
    ExperimentDetection* detection = nullptr);

// Эксперимент 4: STDP LTD (post-before-pre, anti-Hebb).
// detection: пробы на pre/post, отслеживание Δsyn.weight.
void build_stdp_ltd_network(NetworkModel& model,
    uint32_t& pre_soma_id, uint32_t& post_soma_id, uint32_t& synapse_id,
    ExperimentDetection* detection = nullptr);

// Проверяет наличие всех необходимых модификаторов в модели эксперимента.
// type: 1=motion, 2=dirsel, 3=stdp_ltp, 4=stdp_ltd
bool verify_template_modifiers(const NetworkModel& model, int exp_type,
                               char* report, size_t report_size);
