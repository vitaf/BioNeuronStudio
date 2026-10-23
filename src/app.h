// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"
#include "i18n.h"
#include "viewport_3d.h"
#include "viewport_recorder.h"
#include "build_panel.h"
#include "network_tree.h"
#include "property_panel.h"
#include "simulation_bridge.h"
#include "settings.h"
#include "plot_window.h"
#include "update_checker.h"
#include "update_dialog.h"
#include "license_manager.h"
#include "license_dialog.h"
#include "external_interface.h"
#include "log_viewer.h"
#include "stimulus_dialog.h"
#include "history_buffer.h"
#include "dialog_import.h"
#include "reference_panel.h"
#include "converter_panel.h"
#include "cell_library_panel.h"
#include "probe_panel.h"
#include "experiment_manager.h"
#include "experiment_panel.h"
#include "experiment_templates.h"
#include "experiment_player.h"
#include "cell_params_panel.h"
#include "test_subjects/test_subjects_panel.h"
#include "orchestrator_panel.h"
#include "cloud_panel.h"
#include "histology_panel.h"
#include <string>
#include <vector>

#ifdef STUDIO_MCP_SERVER
#include "mcp_server.h"
#endif

struct GLFWwindow;
struct ImFont;

class Application {
public:
    Application();
    ~Application();

    bool Init();
    void Run();
    void Shutdown();
    void setMcpMode(bool on) { mcp_mode_ = on; }

private:
    GLFWwindow* window_ = nullptr;
    bool shutdown_done_ = false;
    bool config_loaded_ = false;   // защита от сохранения дефолтов при падении до load()
    bool mcp_mode_ = false;        // --mcp: JSON-RPC сервер на stdin/stdout

#ifdef STUDIO_MCP_SERVER
    McpServer mcp_server_;
    void setupMcpCallbacks();
#endif
    int window_width_ = 1920;
    int window_height_ = 1080;

    // Модель
    NetworkModel model_;

    // Undo/Redo
    std::vector<NetworkModel> undo_stack_;
    std::vector<NetworkModel> redo_stack_;
    static constexpr int kMaxUndoDepth = 50;
    int last_undo_frame_ = 0;
    int current_frame_ = 0;

    // Clipboard
    enum class ClipboardType : uint8_t { None = 0, Segment = 1, Synapse = 2 };
    ClipboardType clipboard_type_ = ClipboardType::None;
    SegmentSnapshot clipboard_segment_;
    SynapseSnapshot clipboard_synapse_;

    // Компоненты
    Viewport3D viewport_;
    BuildPanel build_panel_;
    NetworkTree network_tree_;
    PropertyPanel property_panel_;
    SimulationBridge sim_bridge_;
    SettingsManager settings_;
    PlotWindow plot_window_;
    ExternalInterfaceWindow external_interface_;
    ViewportRecorder  viewport_recorder_;
    StimulusDialog stimulus_dialog_;
    ReferencePanel reference_panel_;
    ConverterPanel converter_;
    CellLibraryPanel cell_library_;
    ProbeManager probe_manager_;
    ProbePanel probe_panel_;
    ProbeGraph probe_graph_;
    ExperimentManager experiment_manager_;
    ExperimentPanel experiment_panel_;
    ExperimentPlayer experiment_player_;
    CellParametersPanel cell_params_panel_;
    TestSubjectsPanel   test_subjects_panel_;
    OrchestratorPanel   orch_panel_;
    CloudPanel          cloud_panel_;

    // Виртуальная гистология
    HistologyConfig histo_cfg_;
    HistologyPanel  histo_panel_;

    // История для графиков
    std::vector<SegmentHistory> segment_histories_;

    // Лог-вьювер
    LogViewer log_viewer_;

    // Состояние UI
    bool show_plot_window_ = false;
    bool show_text_log_ = false;
    bool show_sycl_console_ = false;
    bool show_external_interfaces_ = false;
    bool show_converter_ = false;
    bool show_probe_panel_ = true;
    bool show_probe_graph_ = true;
    bool show_experiment_panel_ = false;
    bool show_experiment_player_ = false;
    bool show_detection_panel_ = false;   // панель детекторов
    bool show_settings_ = false;
    bool show_about_ = false;
    bool show_license_ = false;
    bool show_ownership_ = false;
    unsigned int prava_texture_ = 0;
    int prava_w_ = 0, prava_h_ = 0;
    bool show_orch_panel_ = false;
    bool show_cloud_panel_ = false;
    unsigned int logo_texture_left_ = 0;
    unsigned int logo_texture_right_ = 0;
    int logo_left_w_ = 0, logo_left_h_ = 0;
    int logo_right_w_ = 0, logo_right_h_ = 0;
    bool show_network_tree_ = true;
    bool show_cell_params_ = false;
    bool show_test_subjects_ = false;
    bool show_build_panel_ = true;
    bool show_property_panel_ = true;
    // Состояние детекции (заполняется при загрузке шаблона эксперимента)
    ExperimentDetection template_detection_;
    bool template_has_detection_ = false;
    int  template_verify_type_ = 0;   // 1=motion, 2=dirsel, 3=stdp_ltp, 4=stdp_ltd
    char verify_report_[256] = {};
    bool verify_ok_ = false;
    char status_text_[256] = "Готов";

    // Версии
    char studio_version_[32] = "0.37.0";
    char core_version_from_file_[32] = {};
    char sdk_version_from_file_[32] = {};
    char orch_version_from_file_[32] = {};

    // Обновления
    UpdateChecker update_checker_;
    UpdateDialog  update_dialog_;
    bool update_background_pending_ = false;

    // Лицензия
    LicenseManager license_mgr_;
    LicenseDialog  license_dlg_;
    void ReadCoreVersionFromFile();
    void ReadSdkVersionFromFile();
    void ReadOrchVersionFromFile();
    std::string GetBinaryDir();
    std::string AutoDetectSibling(const char* name);
    std::string ResolveCorePath();
    std::string ResolveSdkPath();
    std::string ResolveOrchPath();
    std::string ResolvePluginsPath();

    // Диалог импорта
    ImportDialogState import_dialog_;

    // Диалог открытия файла
    bool show_open_dialog_ = false;
    char open_filename_buf_[256] = "network.bion";

    // Диалог соединения (snap → выбрать соединять или нет)
    uint32_t pending_conn_a_ = 0;
    uint32_t pending_conn_b_ = 0;
    bool show_connect_dialog_ = false;

    // Контекстное меню viewport (правый клик)
    uint32_t viewport_context_seg_id_ = 0;
    bool show_viewport_context_ = false;

    // Время
    double last_frame_time_ = 0.0;

    // Меню
    void RenderMenuBar();
    void RenderToolbar();
    void RenderStatusBar();
    void RenderMainLayout();

    // Действия
    void NewNetwork();
    void OpenNetwork();
    void OpenFile(const char* path, bool force = false);
    void SaveNetwork();
    void SaveNetworkAs();
    void CreateSampleNetwork();

    // Симуляция
    void UpdateGUIFromSimulation();

    // Проверка несохранённых изменений
    bool MaybeSave();
    void ExecutePendingAction();
    enum class PendingAction { None, New, Open, Close };
    PendingAction pending_action_ = PendingAction::None;
    bool show_save_dialog_ = false;
    bool loading_network_ = false;       // индикатор загрузки для статус-бара
    char pending_open_path_[512] = {};

    // Чекпоинты
    std::string CheckpointBaseName() const;
    std::string GetCheckpointDir() const;
    std::string MakeCheckpointPath() const;
    std::string FindCheckpointPath() const;
    bool ParseCheckpointTick(const std::string& path, uint32_t& tick) const;
    bool CheckpointExists() const;
    void SaveCheckpoint();
    void LoadCheckpoint();

    // Шрифты и язык
    void RebuildFontAtlas(Language lang);
    bool CheckCJKFontAvailable();
    ImFont* default_font_ = nullptr;
    bool pending_font_rebuild_ = false;
    bool cjk_font_available_ = false;

    // Колбэки панелей
    void SetupCallbacks();

    // Undo/Redo/Copy/Paste
    void pushUndo();
    void performUndo();
    void performRedo();
    void copySelected();
    void pasteSelected();

    // Справка
    void ShowHelpForModifier(int type_id);

    // Настройки
    void RenderSettingsDialog();

    std::string current_file_;
    ExperimentData loaded_experiment_;
    bool auto_save_experiment_ = false;  // авто-сохранение .bexp при остановке симуляции
    bool pending_sim_start_ = false;      // отложенный запуск симуляции (вне Render-контекста)
    std::thread sim_load_thread_;          // фоновая загрузка .bion в Core
    bool sim_start_ready_ = false;         // загрузка завершена — можно стартовать
    std::string sim_load_path_;            // путь к загружаемому .bion
    bool pending_batch_next_ = false;     // отложенный пакетный переход

    // Пакетный повтор
    struct BatchState {
        bool active = false;
        int param_type = 0;      // 0=stim_amp, 1=stim_dur, 2=inject_amt
        int probe_index = 0;
        float min_val = 0, max_val = 0, step = 0;
        float current_val = 0;
        int total_runs = 0;
        int current_run = 0;
        bool record_each = true;
    } batch_;

    // Асинхронный zenity-диалог для сохранения эксперимента
    pid_t zenity_pid_ = 0;
    int   zenity_pipe_fd_ = -1;
    void  LaunchZenitySave();
    void  PollZenityResult();

    // Чекпоинт
    std::string checkpoint_filename_;

    // Пакетный повтор — продолжение
    void HandleBatchNext();

    // Проверить что Core загружен перед симуляцией
    void EnsureCoreLoaded();
    void ReloadCoreForRepeat();
    bool tryAutoStartDaemon();    // авто-запуск демона в IPC-режиме
    uint32_t    checkpoint_tick_ = 0;

    // Эмуляция: последний тик, на котором вызывался StepEmulations
    uint32_t last_emu_tick_ = 0;
};
