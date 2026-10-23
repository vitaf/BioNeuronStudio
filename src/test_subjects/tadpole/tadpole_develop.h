// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// tadpole_develop.h — алгоритм развития нервной системы головастика
// Реализует 7 правил Roberts et al. (2014) для генерации коннектома.

#pragma once
#include "tadpole_types.h"
#include "../../data_model.h"
#include <vector>
#include <cstdint>
#include <functional>
#include <unordered_map>

class TadpoleDevelop {
public:
    explicit TadpoleDevelop(const TadpoleGenerationParams& params);

    // Детерминированный сид для воспроизводимых тестов (позиции/синапсы стохастичны)
    void set_seed(uint32_t seed) { rng_state_ = seed; }

    // Главная точка входа: сгенерировать полный коннектом
    NetworkModel generate_connectome();

    // Коллбэк прогресса: percent=0..100, label — текстовое описание этапа
    using ProgressFn = std::function<void(int percent, const char* label)>;
    void set_progress_callback(ProgressFn cb) { progress_cb_ = std::move(cb); }

    // Коллбэк прокачки UI-событий (glfwPollEvents) — не дать OS считать приложение зависшим
    static void SetPollEventsCallback(void (*cb)());

    // Детерминированный CPG-шаблон для Build Panel (без вероятностных синапсов)
    static NetworkModel generate_cpg_template(int n_segments = 5);

    // Стадийная сеть для онтогенеза (N сегментов с пропорциональным масштабированием)
    static NetworkModel generate_staged_network(int n_segments);

    // ── Сохранение/восстановление состояния нейронов при онтогенезе ─────────
    struct NeuronState {
        TadpoleNeuronType type;
        float lr_side;
        int   segment_index;
        float V_m;
        float intra_ions[ION_COUNT];
        float extra_ions[ION_COUNT];
        float intra_nt[NT_COUNT];
        float neurotransmitters[NT_COUNT];
        float temperature;
        float ATP_level;
        float I_buffer;
        float transcription_signal;
        uint8_t  modifier_count;
        Modifier modifiers[MAX_MODIFIERS_PER_SEGMENT]; // from data_model.h
    };

    static std::vector<NeuronState> capture_neuron_states(const NetworkModel& network, float segment_spacing);
    static int transfer_neuron_states(NetworkModel& grown, const std::vector<NeuronState>& saved, float segment_spacing);

    // Доступ к промежуточным данным (для отладки/визуализации)
    const std::vector<NeuronTemplate>& neurons() const { return neurons_; }
    const std::vector<AxonTemplate>&  axons()  const { return axons_; }
    int total_segments() const { return total_segments_; }
    int total_synapses() const { return total_synapses_; }

private:
    TadpoleGenerationParams params_;
    NetworkModel model_;
    uint32_t rng_state_;
    uint32_t next_id_ = 1;
    std::unordered_map<uint32_t, size_t> seg_index_;  // segment ID → index in model_.segments
    ProgressFn progress_cb_;

    // Промежуточные структуры
    std::vector<NeuronTemplate> neurons_;
    std::vector<AxonTemplate>   axons_;

    // Метрики
    int total_segments_ = 0;
    int total_synapses_ = 0;

    // ── Правило 1: Дифференцировка нейронов ────────────────────────────────
    void differentiate_neurons();

    // ── Правило 2+3: Рост аксонов по градиентам ────────────────────────────
    void grow_axons();

    // ── Правило 4: Применение физических барьеров ──────────────────────────
    Vec3 apply_barriers(Vec3 pos, Vec3 dir);

    // ── Правило 5: Ветвление аксонов ───────────────────────────────────────
    void branch_axons();

    // ── Правило 6: Синаптогенез ────────────────────────────────────────────
    void form_synapses();

    // ── CPG-усиление: гарантированные перекрёстные связи + gap junctions ─────
    int add_cpg_circuit();

    // ── Глиальная сеть: K⁺ spatial buffer через Kir4.1 + connexin-43 синцитий ─
    int add_glial_network();

    // ── Правило 7: Назначение STDP и консолидации ─────────────────────────
    void assign_plasticity();

    // ── Вспомогательные ────────────────────────────────────────────────────
    uint32_t create_segment(Vec3 pos, SegmentType type, Vec3 dir, float len, float rad, float Vm);
    uint32_t create_soma(const NeuronTemplate& nt);
    void     add_modifier(uint32_t seg_id, ModifierType mt, float density);
    void     connect_segments(uint32_t a, uint32_t b, float resistance = 1.0f);
    uint32_t create_synapse(uint32_t pre, uint32_t post, int nt_type,
                            float weight, ModifierType post_receptor);
    Vec3     neuron_position(const NeuronTemplate& nt);
    float    random_float(float min, float max);
    int      random_int(int min, int max);
    Vec3     random_direction(Vec3 base, float spread_angle);
    Vec3     avoid_collision(Vec3 pos, float min_dist);

    // Рост одного сегмента: герметичная стыковка base→tip с барьерами
    struct GrowResult { uint32_t seg_id; Vec3 tip; };
    GrowResult grow_one_segment(Vec3 base, Vec3 raw_tip, const Vec3& fallback_dir,
                                 float fallback_len, SegmentType type, float rad,
                                 float Vm, uint32_t prev_id);

    // Создание PRE/POSTSYNAPSE пары для синаптического контакта
    struct SynapticContact { uint32_t pre_syn_id; uint32_t post_syn_id; };
    SynapticContact create_synaptic_contact(uint32_t pre_seg_id, uint32_t post_seg_id,
                                             uint32_t pre_neuron_id, uint32_t post_neuron_id);
};
