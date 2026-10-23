// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// experiment_manager.h — управление записью, сохранением/загрузкой экспериментов
#include "experiment_data.h"
#include "probe_panel.h"
#include "simulation_bridge.h"
#include <vector>
#include <string>
#include <functional>

class ExperimentManager {
public:
    ExperimentManager();

    // ── Управление записью ─────────────────────────────────────────
    bool startRecording(const NetworkModel& model,
                        const char* name,
                        const char* description,
                        const char* cell_type,
                        int record_interval = 1);
    void stopRecording();
    bool isRecording() const { return recording_; }
    bool isPaused() const { return paused_; }
    void pauseRecording();
    void resumeRecording();
    int  getRecordInterval() const { return record_interval_; }

    // Вызов из UpdateGUIFromSimulation после onPostTick
    void recordTick(const NetworkModel& model,
                    const ProbeManager& probe_manager,
                    uint32_t current_tick);

    // ── События стимуляции/инжекции ───────────────────────────────
    void recordStimulusStart(uint32_t probe_index, float amplitude_pA,
                             float duration_ms, float delay_ms);
    void recordStimulusEnd(uint32_t probe_index);
    void recordInjection(uint32_t probe_index, int ion_idx, float amount_mM);

    // ── Сохранение / загрузка ─────────────────────────────────────
    bool saveToFile(const char* path);
    bool saveAsTemplate(const char* path, const ExperimentData& data);  // только setup, без кадров
    bool loadFromFile(const char* path, ExperimentData& out_data, std::string& err);

    // ── Доступ к активному эксперименту ───────────────────────────
    const ExperimentData& activeExperiment() const { return active_experiment_; }

    // ── Индекс экспериментов ──────────────────────────────────────
    bool scanIndex(const char* experiments_dir);
    bool updateIndex(const char* experiments_dir);
    const std::vector<ExperimentIndexEntry>& indexEntries() const { return index_entries_; }

    // ── Удаление эксперимента ─────────────────────────────────────
    bool deleteExperiment(size_t index, const char* experiments_dir);

    // ── Поиск и сортировка ────────────────────────────────────────
    std::vector<size_t> search(const char* query) const;
    void sortIndex(int column, bool ascending);

    // ── Повтор эксперимента ────────────────────────────────────────
    /// Создать Probe из ExperimentProbeConfig (обратная конвертация)
    static Probe ConfigToProbe(const ExperimentProbeConfig& cfg);
    /// Заполнить model.probes из данных эксперимента
    static void ApplyExperimentSetup(NetworkModel& model, const ExperimentData& data);
    /// Найти .bion файл по сохранённому пути (с fallback-поиском)
    static std::string ResolveBionPath(const ExperimentMeta& meta, const char* bexp_path);

    // ── Утилиты ───────────────────────────────────────────────────
    static std::string getDefaultExperimentsDir();
    static std::string getCurrentTimestamp();  // ISO 8601

private:
    bool recording_ = false;
    bool paused_ = false;
    int  record_interval_ = 1;

    // Активный эксперимент (накопление во время записи)
    ExperimentData active_experiment_;
    std::string active_model_name_;
    std::string active_bion_path_;     // абсолютный путь к .bion
    std::string active_exp_name_;
    std::string active_exp_desc_;
    std::string active_exp_cell_type_;
    std::vector<float> frame_buffer_;
    std::vector<ExperimentEvent> event_buffer_;
    uint32_t frame_stride_ = 0;
    uint32_t total_channels_ = 0;

    // Потоковая запись: кадры сразу на диск, не буферизуем в памяти
    FILE*    stream_file_ = nullptr;
    std::string stream_path_;
    uint32_t stream_frame_count_ = 0;
    long     stream_count_offs_ = 0;  // смещение frame_count в заголовке

    // Индекс
    std::vector<ExperimentIndexEntry> index_entries_;

    // Вспомогательные методы
    uint32_t computeTotalChannels(const std::vector<ExperimentProbeConfig>& probes) const;
    bool writeJsonHeader(FILE* f, const ExperimentMeta& meta,
                         const std::vector<ExperimentProbeConfig>& probes) const;
    bool readJsonHeader(const char* json, size_t len,
                        ExperimentMeta& meta,
                        std::vector<ExperimentProbeConfig>& probes) const;
    bool writeIndexFile(const char* path) const;
    bool readIndexFile(const char* path);
};
