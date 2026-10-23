// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "app.h"
#include "net_util.h"
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <implot.h>
#include "serialization.h"
#include "color_maps.h"
#include "debug_log.h"
#include "neuroml_import.h"
#include "neuroml_export.h"
#include "swc_parser.h"
#include "swc_export.h"
#include "test_subjects/tadpole/tadpole_develop.h"
#include "experiment_templates.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "logos_embedded.h"
#include "prava_embedded.h"
#define GL_GLEXT_PROTOTYPES
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <ImGuizmo.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <fcntl.h>


// ── GLFW колбэки ─────────────────────────────────────────────────────────
static void glfw_error_callback(int error, const char* desc) {
    fprintf(stderr, "[GLFW] Error %d: %s\n", error, desc);
}

static std::string shell_escape(const std::string& s);

// ── Application ──────────────────────────────────────────────────────────
Application::Application() {
    strcpy(status_text_, TR("status.ready"));
}

Application::~Application() {
    // Сначала останавливаем симуляцию и все потоки
    Shutdown();
    // Затем очищаем модель (после полной остановки симуляции)
    model_.segments.clear();
    model_.synapses.clear();
    model_.connections.clear();
    model_.neurons.clear();
}

// ── Загрузка логотипа из памяти в OpenGL-текстуру ──────────────────────
static bool LoadLogoFromMemory(const unsigned char* png_data, unsigned int png_len,
                               unsigned int* tex_id, int* out_w, int* out_h) {
    int w, h, channels;
    unsigned char* data = stbi_load_from_memory(png_data, (int)png_len, &w, &h, &channels, 4);
    if (!data) return false;
    glGenTextures(1, tex_id);
    glBindTexture(GL_TEXTURE_2D, *tex_id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    *out_w = w;
    *out_h = h;
    stbi_image_free(data);
    return true;
}

bool Application::Init() {
    // NVIDIA GPU — native CUDA (nvcc), не требует JIT-маскировки

    glfwSetErrorCallback(glfw_error_callback);

    if (!glfwInit()) {
        fprintf(stderr, "[FATAL] GLFW init failed\n");
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);

    const GLFWvidmode* mode = glfwGetVideoMode(glfwGetPrimaryMonitor());
    window_width_  = mode ? mode->width * 4 / 5  : 1400;
    window_height_ = mode ? mode->height * 4 / 5 : 900;

    window_ = glfwCreateWindow(window_width_, window_height_,
                               "BioNeuronStudio v0.3  [build:" __DATE__ " " __TIME__ "]", nullptr, nullptr);
    if (!window_) {
        fprintf(stderr, "[FATAL] Window creation failed\n");
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(window_);
    glfwSwapInterval(1);

    // При возврате фокуса — переинициализируем OpenGL-ресурсы
    glfwSetWindowFocusCallback(window_, [](GLFWwindow* w, int focused) {
        if (focused) {
            auto* app = (Application*)glfwGetWindowUserPointer(w);
            if (app) app->viewport_.RequestGLReinit();
        }
    });

    // Регистрируем коллбэки прокачки UI-событий при долгих операциях
    TadpoleDevelop::SetPollEventsCallback(glfwPollEvents);
    SetSerializationPollCallback(glfwPollEvents);

    debug_log_init(LOG_DEFAULT_MAX_SIZE, LOG_DEFAULT_MAX_FILES, mcp_mode_);
    log_viewer_.SetFile(g_log_ctx.path);
    log_viewer_.auto_scroll = true;
    LOG("info", "APP START: window %dx%d lang=%d", window_width_, window_height_, (int)i18n_language());

    // ── ImGui ────────────────────────────────────────────────────────
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;

    // ── Сеть ──────────────────────────────────────────────────────────
    NetUtil::InitCurl();

    // ── Языковые пакеты ──────────────────────────────────────────────
    i18n_init();
    i18n_set_font_reload_callback([](Language lang) {
        // Не вызываем напрямую — флаг обрабатывается в главном цикле
    });

    // Инициализация OpenGL-бэкенда ImGui ДО шрифтов
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window_, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    // Загрузка шрифта с поддержкой языков (после инициализации бэкенда)
    CheckCJKFontAvailable();
    {
        bool need_cjk = (i18n_language() == Language::ZH) && cjk_font_available_;
        RebuildFontAtlas(i18n_language());
    }

    // ── Загрузка настроек ДО viewport (при падении viewport конфиг уже загружен) ──
    bool first_run = !settings_.load();
    config_loaded_ = true;

    // ── Viewport ─────────────────────────────────────────────────────
    if (!viewport_.Init()) {
        fprintf(stderr, "[FATAL] Viewport init failed\n");
        return false;
    }

    // ── Логотипы (встроены в код, файлы не требуются) ────────────────
    LoadLogoFromMemory(logo_studio_png, logo_studio_png_len,
                       &logo_texture_left_, &logo_left_w_, &logo_left_h_);
    LoadLogoFromMemory(logo_mindcopy_png, logo_mindcopy_png_len,
                       &logo_texture_right_, &logo_right_w_, &logo_right_h_);
    LoadLogoFromMemory(prava_cert_jpg, prava_cert_jpg_len,
                       &prava_texture_, &prava_w_, &prava_h_);

    // ── Создание ~/.mindcopy/ при первом запуске ─────────────────────
    {
        const char* home = getenv("HOME");
        if (home) {
            std::string mindcopy_dir = std::string(home) + "/.mindcopy";
            mkdir(mindcopy_dir.c_str(), 0755);
            // Сертификат ищется в ~/.mindcopy/cert.pem
            update_checker_.SetCertPath(mindcopy_dir + "/cert.pem");
        }
    }

    // Установка языка интерфейса из настроек
    {
        int lang_val = settings_.get_int(SettingsManager::KEY_LANGUAGE, 0);
        // Первый запуск: язык из окружения (выбор при старте системы) имеет приоритет
        if (first_run) {
            const char* env_lang = getenv("MINDCOPY_LANG");
            if (env_lang) {
                if      (strcmp(env_lang, "en") == 0) lang_val = static_cast<int>(Language::EN);
                else if (strcmp(env_lang, "zh") == 0) lang_val = static_cast<int>(Language::ZH);
                else if (strcmp(env_lang, "ru") == 0) lang_val = static_cast<int>(Language::RU);
            }
        }
        if (lang_val >= 0 && lang_val < static_cast<int>(Language::COUNT)) {
            Language saved_lang = static_cast<Language>(lang_val);
            if (saved_lang == Language::ZH && !cjk_font_available_) {
                // Нет CJK шрифта — переключаем на EN вместо ZH
                i18n_set_language(Language::EN);
                settings_.set_int(SettingsManager::KEY_LANGUAGE, static_cast<int>(Language::EN));
            } else {
                i18n_set_language(saved_lang);
            }
            // Если язык не RU и шрифт уже загружен с правильными диапазонами — всё ок
            // Если нужен другой набор глифов — перестройка будет при первом кадре
            if (saved_lang == Language::ZH && cjk_font_available_) {
                pending_font_rebuild_ = true;
            }
        }
    }

    // Восстановление состояний окон из настроек
    show_plot_window_         = settings_.get_int(SettingsManager::KEY_SHOW_PLOT_WINDOW, 0) != 0;
    show_probe_panel_         = settings_.get_int(SettingsManager::KEY_SHOW_PROBE_PANEL, 1) != 0;
    show_probe_graph_         = settings_.get_int(SettingsManager::KEY_SHOW_PROBE_GRAPH, 1) != 0;
    show_detection_panel_     = settings_.get_int(SettingsManager::KEY_SHOW_DETECTION_PANEL, 0) != 0;
    show_experiment_panel_    = settings_.get_int(SettingsManager::KEY_SHOW_EXPERIMENT_PANEL, 0) != 0;
    show_experiment_player_   = settings_.get_int(SettingsManager::KEY_SHOW_EXPERIMENT_PLAYER, 0) != 0;
    show_text_log_            = settings_.get_int(SettingsManager::KEY_SHOW_TEXT_LOG, 0) != 0;
    show_sycl_console_        = settings_.get_int(SettingsManager::KEY_SHOW_SYCL_CONSOLE, 0) != 0;
    show_external_interfaces_ = settings_.get_int(SettingsManager::KEY_SHOW_EXTERNAL_INTERFACES, 0) != 0;
    show_converter_           = settings_.get_int(SettingsManager::KEY_SHOW_CONVERTER, 0) != 0;
    show_orch_panel_          = settings_.get_int(SettingsManager::KEY_SHOW_ORCH_PANEL, 0) != 0;
    orch_panel_.loadSettings(settings_);
    show_cloud_panel_         = settings_.get_int("show_cloud_panel", 0) != 0;
    show_network_tree_        = settings_.get_int(SettingsManager::KEY_SHOW_NETWORK_TREE, 1) != 0;
    show_build_panel_         = settings_.get_int(SettingsManager::KEY_SHOW_BUILD_PANEL, 1) != 0;
    show_property_panel_      = settings_.get_int(SettingsManager::KEY_SHOW_PROPERTY_PANEL, 1) != 0;
    model_.histology_mode = static_cast<HistologyMode>(
        settings_.get_int(SettingsManager::KEY_HISTOLOGY_MODE, 0));
    model_.activity_step_mv = settings_.get_float(SettingsManager::KEY_ACTIVITY_STEP_MV, 5.0f);
    model_.activity_source = static_cast<ActivitySource>(
        settings_.get_int(SettingsManager::KEY_ACTIVITY_SOURCE, 0));
    model_.visual_mode = static_cast<VisualMode>(
        settings_.get_int(SettingsManager::KEY_VISUAL_MODE, 0));
    model_.show_network = settings_.get_int(SettingsManager::KEY_SHOW_NETWORK, 1) != 0;
    model_.show_vm_heatmap = settings_.get_int(SettingsManager::KEY_SHOW_VM_HEATMAP, 0) != 0;
    {
        auto& t = external_interface_.tadpole();
        t.show_body = settings_.get_int(SettingsManager::KEY_SHOW_TADPOLE_BODY, 0) != 0;
        t.show_habitat = settings_.get_int(SettingsManager::KEY_SHOW_TADPOLE_HABITAT, 0) != 0;
    }

    // ── Инициализация системы обновлений ────────────────────────────
    {
        const char* email = settings_.get(SettingsManager::KEY_UPDATE_EMAIL, "");
        const char* api_key = settings_.get(SettingsManager::KEY_UPDATE_API_KEY, "");
        const char* enc_key = settings_.get(SettingsManager::KEY_UPDATE_ENC_KEY, "");
        if (email[0]) strncpy(update_dialog_.email_buf_, email, sizeof(update_dialog_.email_buf_) - 1);
        if (api_key[0]) strncpy(update_dialog_.api_key_buf_, api_key, sizeof(update_dialog_.api_key_buf_) - 1);
        if (enc_key[0]) strncpy(update_dialog_.enc_key_buf_, enc_key, sizeof(update_dialog_.enc_key_buf_) - 1);
        const char* api_url = settings_.get(SettingsManager::KEY_UPDATE_API_URL, "https://mindcopy.ru/api/updates");
        if (api_url[0]) strncpy(update_dialog_.api_url_buf_, api_url, sizeof(update_dialog_.api_url_buf_) - 1);

        update_checker_.SetCredentials(email, api_key, enc_key);
        update_checker_.SetApiBaseUrl(api_url);
        update_checker_.SetVersions(studio_version_,
                                     core_version_from_file_,
                                     sdk_version_from_file_,
                                     orch_version_from_file_);
        // Сертификат: custom cert.pem, или системный CA, или skip
        {
            std::string cert_path = ResolveCorePath() + "/cert.pem";
            bool cert_exists = (access(cert_path.c_str(), R_OK) == 0);
            if (cert_exists) {
                update_checker_.SetCertPath(cert_path);
            } else {
                // Нет cert.pem — пропускаем SSL-проверку (данные шифруются AES-256-GCM)
                update_checker_.SetSkipSslVerify(true);
            }
        }

        // Автопроверка при старте (тихая, фоновая)
        if (settings_.get_bool(SettingsManager::KEY_UPDATE_AUTO_CHECK, false) &&
            update_checker_.HasCredentials()) {
            update_background_pending_ = true;
        }

        // Настройка облачного хранилища
        {
            const char* cloud_url = settings_.get("cloud_api_url", "https://mindcopy.ru/api");
            cloud_panel_.SetApiBaseUrl(cloud_url);
            cloud_panel_.SetCredentials(email, api_key, enc_key);
            cloud_panel_.SetVersions(studio_version_, core_version_from_file_, orch_version_from_file_, BION_VERSION);
            cloud_panel_.SetLicenseCheck([this]() { return license_mgr_.IsFeatureEnabled(LicenseFeatures::CLOUD_STORAGE); });
        }

        // Настройка лицензирования (свой URL, не /updates)
        {
            const char* license_url = settings_.get(SettingsManager::KEY_LICENSE_API_URL, "https://mindcopy.ru/api/license/");
            license_mgr_.SetCredentials(email, api_key, enc_key);
            license_mgr_.SetApiBaseUrl(license_url);
            license_mgr_.SetSkipSslVerify(true);  // тот же принцип: нет cert.pem
        }
        license_mgr_.LoadFromCache();
    }

    // Применяем настройки логирования
    {
        int size_mb = settings_.get_int(SettingsManager::KEY_LOG_MAX_SIZE, 10);
        int max_files = settings_.get_int(SettingsManager::KEY_LOG_MAX_FILES, 5);
        log_update_settings((int64_t)size_mb * 1024 * 1024, max_files);
    }

    // Читаем версии Core и SDK из VERSION-файлов (с автоопределением путей)
    ReadCoreVersionFromFile();
    ReadSdkVersionFromFile();
    ReadOrchVersionFromFile();

    // Загрузка плагинов (путь автоопределяется от ядра или бинарника)
    sim_bridge_.reloadPlugins(ResolvePluginsPath().c_str());

    // Загрузка GPU-бэкенда (путь автоопределяется от ядра)
    {
        std::string core = ResolveCorePath();
        if (!core.empty()) {
            std::string build = core + "/build";
            sim_bridge_.initGpuBackend(build.c_str());
        } else {
            sim_bridge_.initGpuBackend(nullptr);
        }
    }

    // Авто-подключение к оркестратору (если URL сохранён в настройках и флаг включён)
    orch_panel_.loadSettings(settings_);
    if (settings_.get_bool(SettingsManager::KEY_ORCH_AUTO_CONNECT, false))
        orch_panel_.autoConnect();

#ifdef STUDIO_MCP_SERVER
    // ── MCP Server ──────────────────────────────────────────────────
    if (mcp_mode_) {
        setupMcpCallbacks();
        mcp_server_.start();
        fprintf(stderr, "[MCP] JSON-RPC server started on stdin/stdout\n");
    }
#endif

    // Применяем сохранённую настройку бэкенда
    {
        int backend_val = settings_.get_int(SettingsManager::KEY_SIM_BACKEND, 0);
        SimulationBridge::Backend saved;
        switch (backend_val) {
            case 3:  saved = SimulationBridge::Backend::GPU_ALL; break;
            case 2:  saved = SimulationBridge::Backend::GPU_CUDA; break;
            case 1:  saved = SimulationBridge::Backend::GPU_INTEL; break;
            default: saved = SimulationBridge::Backend::CPU; break;
        }
        if (saved == SimulationBridge::Backend::GPU_INTEL && !sim_bridge_.isIntelAvailable()) {
            saved = SimulationBridge::Backend::CPU;
        }
        if (saved == SimulationBridge::Backend::GPU_CUDA  && !sim_bridge_.isCudaAvailable()) {
            saved = SimulationBridge::Backend::CPU;
        }
        if (saved == SimulationBridge::Backend::GPU_ALL) {
            if (sim_bridge_.gpuEntryCount() < 2 && !orch_panel_.isConnected()) {
                saved = SimulationBridge::Backend::CPU;
                snprintf(status_text_, sizeof(status_text_),
                    "GPU ALL недоступен: нет нескольких GPU и оркестратор не подключён");
            }
        }
        sim_bridge_.setBackend(saved);
    }

    // Применяем сохранённую настройку подключения к Core
    {
        std::string conn = settings_.get(SettingsManager::KEY_CORE_CONNECTION, "static");
        if (conn == "unix" || conn == "tcp") {
            sim_bridge_.setTransport(SimulationBridge::Transport::IPC);
            std::string upath = settings_.get(SettingsManager::KEY_CORE_UNIX_PATH, "/tmp/biocore.sock");
            std::string host = settings_.get(SettingsManager::KEY_CORE_TCP_HOST, "127.0.0.1");
            int port = settings_.get_int(SettingsManager::KEY_CORE_TCP_PORT, 9876);
            sim_bridge_.ipcBridge().unix_path = upath;
            sim_bridge_.ipcBridge().tcp_host = host;
            sim_bridge_.ipcBridge().tcp_port = (uint16_t)port;
        }
    }

    // ── Тестовые данные (или загрузка последнего файла) ──────────────
    {
        const char* last_file = settings_.get(SettingsManager::KEY_LAST_FILE, "");
        bool has_file = false;
        if (last_file && last_file[0]) {
            FILE* test = fopen(last_file, "rb");
            if (test) {
                fclose(test);
                // Отложенная загрузка — на первом кадре после показа окна,
                // чтобы избежать «приложение не отвечает» при старте
                strncpy(pending_open_path_, last_file, sizeof(pending_open_path_) - 1);
                pending_action_ = PendingAction::Open;
                has_file = true;
            }
        }
        if (!has_file) {
            CreateSampleNetwork();
            const char* home = getenv("HOME");
            std::string sample_path = home ? std::string(home) + "/.BioNeuronStudio/_sample_network.bion" : "_sample_network.bion";
            studio_save_bion(sample_path.c_str(), &model_);
            // Core загружается лениво — при первом EnsureCoreLoaded() перед запуском симуляции.
            // Это избегает краша core_unload_bion при повторной загрузке.
        }
    }

    // ── Колбэки ──────────────────────────────────────────────────────
    SetupCallbacks();

    // Применяем сохранённую скорость симуляции
    {
        int spd = settings_.get_int(SettingsManager::KEY_SIM_SPEED, 5);
        if (spd >= 0 && spd <= 5) {
            static float spd_map[6] = {2.0f, 1.0f, 2.0f, 1.0f, 0.5f, 0.2f};
            static bool spd_is_hz[6] = {false, false, true, true, true, true};
            if (spd_is_hz[spd]) sim_bridge_.setSpeedHz(spd_map[spd]);
            else sim_bridge_.setSpeedMultiplier(spd_map[spd]);
        }
    }

    // Применяем сохранённый режим (BIO/ARB)
    {
        int mode = settings_.get_int(SettingsManager::KEY_DEFAULT_MODE, 0);
        if (mode == 1) {
            model_.bion_mode = BION_MODE_ARBITRARY;
            model_.has_arbitrary_formulas = true;
        }
    }

    return true;
}

void Application::Shutdown() {
    if (shutdown_done_) return;
    shutdown_done_ = true;
    LOG("info", "APP STOP");
    sim_bridge_.stop();

    // Дожидаемся фоновые потоки перед разрушением
    if (sim_load_thread_.joinable()) sim_load_thread_.join();

    // Сохранение состояний окон
    settings_.set_int(SettingsManager::KEY_SHOW_PLOT_WINDOW, show_plot_window_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_PROBE_PANEL, show_probe_panel_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_PROBE_GRAPH, show_probe_graph_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_DETECTION_PANEL, show_detection_panel_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_EXPERIMENT_PANEL, show_experiment_panel_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_EXPERIMENT_PLAYER, show_experiment_player_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_TEXT_LOG, show_text_log_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_SYCL_CONSOLE, show_sycl_console_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_EXTERNAL_INTERFACES, show_external_interfaces_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_CONVERTER, show_converter_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_ORCH_PANEL, show_orch_panel_ ? 1 : 0);
    settings_.set_int("show_cloud_panel", show_cloud_panel_ ? 1 : 0);
    orch_panel_.saveSettings(settings_);
    settings_.set_int(SettingsManager::KEY_SHOW_NETWORK_TREE, show_network_tree_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_BUILD_PANEL, show_build_panel_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_PROPERTY_PANEL, show_property_panel_ ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_HISTOLOGY_MODE, static_cast<int>(model_.histology_mode));
    settings_.set_float(SettingsManager::KEY_ACTIVITY_STEP_MV, model_.activity_step_mv);
    settings_.set_int(SettingsManager::KEY_ACTIVITY_SOURCE, static_cast<int>(model_.activity_source));
    settings_.set_int(SettingsManager::KEY_VISUAL_MODE, static_cast<int>(model_.visual_mode));
    settings_.set_int(SettingsManager::KEY_SHOW_NETWORK, model_.show_network ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_SHOW_VM_HEATMAP, model_.show_vm_heatmap ? 1 : 0);
    {
        auto& t = external_interface_.tadpole();
        settings_.set_int(SettingsManager::KEY_SHOW_TADPOLE_BODY, t.show_body ? 1 : 0);
        settings_.set_int(SettingsManager::KEY_SHOW_TADPOLE_HABITAT, t.show_habitat ? 1 : 0);
    }

    settings_.set_int("show_smooth_joints", model_.show_smooth_joints ? 1 : 0);
    settings_.set_int(SettingsManager::KEY_LANGUAGE, static_cast<int>(i18n_language()));
    if (config_loaded_) settings_.save();  // не сохранять дефолты при аварийном выходе

#ifdef STUDIO_MCP_SERVER
    if (mcp_mode_) mcp_server_.stop();
#endif

    test_subjects_panel_.Shutdown();  // join фоновых потоков генерации
    viewport_.Shutdown();

    i18n_shutdown();

    if (logo_texture_left_)  { glDeleteTextures(1, &logo_texture_left_);  logo_texture_left_ = 0; }
    if (prava_texture_)      { glDeleteTextures(1, &prava_texture_);      prava_texture_ = 0; }
    if (logo_texture_right_) { glDeleteTextures(1, &logo_texture_right_); logo_texture_right_ = 0; }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();

    if (window_) {
        glfwDestroyWindow(window_);
        window_ = nullptr;
    }
    // glfwTerminate() НЕ вызываем — внутри dlclose(libXrandr) падает
    // с __cxa_finalize/SIGSEGV. _exit(0) в main() всё почистит за нас.
    debug_log_close();
}

// ── Проверка доступности CJK-шрифта ────────────────────────────────────────
bool Application::CheckCJKFontAvailable() {
    const char* cjk_paths[] = {
        "/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc",
        "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
        "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
    };
    for (const char* path : cjk_paths) {
        FILE* test = fopen(path, "rb");
        if (test) {
            fclose(test);
            cjk_font_available_ = true;
            LOG("info", "CJK font found: %s", path);
            return true;
        }
    }
    cjk_font_available_ = false;
    LOG("warn", "CJK font NOT FOUND — Chinese will show as ???");
    return false;
}

// ── Перестройка шрифтового атласа ──────────────────────────────────────────
void Application::RebuildFontAtlas(Language lang) {
    ImGuiIO& io = ImGui::GetIO();

    // Уничтожаем старые устройства (только если бэкенд уже инициализирован)
    if (ImGui::GetIO().BackendRendererUserData != nullptr) {
        ImGui_ImplOpenGL3_DestroyDeviceObjects();
    }
    io.Fonts->Clear();

    // CJK: всегда загружаем если шрифт доступен (чтобы выпадающий список
    // языков в настройках корректно показывал «中文» на любом языке)
    bool have_cjk = cjk_font_available_;
    if (have_cjk) {
        io.Fonts->Flags |= ImFontAtlasFlags_NoPowerOfTwoHeight;
    }

    // Строим диапазоны: всегда включаем CJK если шрифт есть
    ImFontGlyphRangesBuilder ranges_builder;
    ranges_builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
    ranges_builder.AddRanges(io.Fonts->GetGlyphRangesCyrillic());
    if (have_cjk) {
        static const ImWchar cjk_ranges[] = {
            0x3000, 0x30FF,   // CJK Symbols, Hiragana, Katakana
            0x4E00, 0x9FFF,   // CJK Unified Ideographs (common)
            0xFF00, 0xFFEF,   // Halfwidth and Fullwidth Forms
            0,
        };
        ranges_builder.AddRanges(cjk_ranges);
    }
    ImVector<ImWchar> ranges;
    ranges_builder.BuildRanges(&ranges);

    // Базовый шрифт: DejaVu Sans (Latin + Cyrillic) — всегда загружается первым
    bool base_loaded = false;
    {
        // Диапазоны БЕЗ CJK (Latin + Cyrillic)
        ImFontGlyphRangesBuilder base_ranges;
        base_ranges.AddRanges(io.Fonts->GetGlyphRangesDefault());
        base_ranges.AddRanges(io.Fonts->GetGlyphRangesCyrillic());
        ImVector<ImWchar> base_range_vec;
        base_ranges.BuildRanges(&base_range_vec);

        const char* font_paths[] = {
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
            "/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf",
            "/usr/share/fonts/TTF/DejaVuSans.ttf",
        };
        for (const char* path : font_paths) {
            FILE* test = fopen(path, "rb");
            if (test) {
                fclose(test);
                io.Fonts->AddFontFromFileTTF(path, 16.0f, nullptr, base_range_vec.Data);
                base_loaded = true;
                break;
            }
        }
    }
    if (!base_loaded) {
        io.Fonts->AddFontDefault();
    }

    // CJK: всегда MergeMode если шрифт доступен (не только при ZH)
    if (have_cjk) {
        static const ImWchar cjk_ranges[] = {
            0x3000, 0x30FF,   // CJK Symbols, Hiragana, Katakana
            0x4E00, 0x9FFF,   // CJK Unified Ideographs (common)
            0xFF00, 0xFFEF,   // Halfwidth and Fullwidth Forms
            0,
        };
        ImFontConfig merge_cfg;
        merge_cfg.MergeMode = true;
        merge_cfg.OversampleH = 1;
        merge_cfg.OversampleV = 1;
        merge_cfg.GlyphMaxAdvanceX = 32.0f;  // фикс ширины CJK-глифов

        const char* cjk_paths[] = {
            "/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf",
            "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
            "/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc",
            "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
            "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
            "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
        };
        bool cjk_loaded = false;
        for (const char* path : cjk_paths) {
            FILE* test = fopen(path, "rb");
            if (test) {
                fclose(test);
                ImFont* cjk_font = io.Fonts->AddFontFromFileTTF(path, 16.0f, &merge_cfg, cjk_ranges);
                if (cjk_font != nullptr) {
                    LOG("info", "CJK font merged: %s", path);
                    cjk_loaded = true;
                    break;
                } else {
                    LOG("warn", "CJK merge FAILED for %s (stbtt parse error)", path);
                }
            }
        }
        if (!cjk_loaded) {
            LOG("warn", "CJK font NOT merged — Chinese will show as ???");
        }
    }

    // Перестраиваем текстуру шрифта и устройства
    io.Fonts->Build();
    ImGui_ImplOpenGL3_CreateDeviceObjects();
}

// ── Тестовая сеть ────────────────────────────────────────────────────────
void Application::CreateSampleNetwork() {
    LOG("info", "CreateSampleNetwork: start");
    model_ = NetworkModel{};
    model_.bion_mode = BION_MODE_BIOLOGICAL;

    // Простой нейрон: сегменты примыкают друг к другу без зазоров
    // Сохраняем ID сразу — после push_back указатели инвалидируются
    uint32_t soma_id, dend1_id, dend2_id, axon_id, pre_id, post_id;

    // Сома: от (0,0,0) вверх на 10 единиц → кончик в (0,10,0)
    auto* soma = model_.create_segment({0, 0, 0}, SegmentType::SOMA);
    soma_id = soma->id;
    soma->length = 10.0f;
    soma->radius = 4.0f;
    soma->V_m = -65.0f;
    soma->intra_ions[0] = 15.0f;   // Na
    soma->intra_ions[1] = 140.0f;  // K
    soma->intra_ions[2] = 0.0001f; // Ca
    soma->intra_ions[3] = 10.0f;   // Cl
    soma->intra_ions[4] = 1.0f;    // Mg
    soma->extra_ions[0] = 140.0f;  // Na (внеклеточный)
    soma->extra_ions[1] = 5.0f;    // K
    soma->extra_ions[2] = 1.2f;    // Ca
    soma->extra_ions[3] = 130.0f;  // Cl
    soma->extra_ions[4] = 1.0f;    // Mg
    soma->add_modifier(ModifierType::MOD_AXON_NAV12, 12.48f);
    soma->add_modifier(ModifierType::MOD_PUMP_NAK, 0.5f);

    // Дендрит 1: база на кончике сомы (0,10,0), растёт вправо-вверх
    auto* dend1 = model_.create_segment({0, 10, 0}, SegmentType::DENDRITE, {0.3f, 1.0f, 0.3f});
    dend1_id = dend1->id;
    dend1->length = 15.0f;
    dend1->radius = 1.5f;
    dend1->V_m = -68.0f;
    dend1->add_modifier(ModifierType::MOD_NT_RECEPTOR_AMPA, 0.7f);
    dend1->add_modifier(ModifierType::MOD_NT_RECEPTOR_NMDA, 0.5f);

    // Дендрит 2: база на кончике сомы (0,10,0), растёт влево-вверх
    auto* dend2 = model_.create_segment({0, 10, 0}, SegmentType::DENDRITE, {-0.3f, 1.0f, -0.2f});
    dend2_id = dend2->id;
    dend2->length = 12.0f;
    dend2->radius = 1.2f;
    dend2->V_m = -67.0f;
    dend2->add_modifier(ModifierType::MOD_NT_RECEPTOR_GABAA, 0.6f);
    dend2->add_modifier(ModifierType::MOD_NT_RECEPTOR_D2, 0.4f);

    // Аксон: база на базе сомы (0,0,0), растёт вниз
    auto* axon = model_.create_segment({0, 0, 0}, SegmentType::AXON, {0, -1, 0});
    axon_id = axon->id;
    axon->length = 20.0f;
    axon->radius = 1.0f;
    axon->V_m = -70.0f;
    axon->add_modifier(ModifierType::MOD_MYELIN, 0.9f);

    // Пресинапс: база на кончике аксона (0,-20,0), растёт вниз
    auto* pre = model_.create_segment({0, -20, 0}, SegmentType::PRESYNAPSE, {0, -1, 0});
    pre_id = pre->id;
    pre->length = 3.0f;
    pre->radius = 0.8f;
    pre->V_m = -55.0f;
    pre->add_modifier(ModifierType::MOD_SYNAPTIC_RELEASE, 0.9f);

    // Постсинапс: база на кончике пресинапса (0,-23,0), растёт вниз
    auto* post = model_.create_segment({0, -23, 0}, SegmentType::POSTSYNAPSE, {0, -1, 0});
    post_id = post->id;
    post->length = 3.0f;
    post->radius = 0.8f;
    post->V_m = -62.0f;

    // Синапс с пре- и постсинаптическими рецепторами
    auto* syn = model_.create_synapse(pre_id, post_id, SynapseType::CHEMICAL);
    if (syn) {
        syn->pre_autoreceptors[0].type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_5HT1A); syn->pre_autoreceptors[0].density = 0.3f;
        syn->pre_autoreceptor_count = 1;
        syn->post_receptors[0].type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_AMPA); syn->post_receptors[0].density = 0.5f;
        syn->post_receptors[1].type = static_cast<uint8_t>(ModifierType::MOD_NT_RECEPTOR_NMDA); syn->post_receptors[1].density = 0.2f;
        syn->post_receptor_count = 2;
    }

    // Внутренние связи: каждый сегмент соединён с сомой или через цепочку
    model_.connections.push_back({1, soma_id, dend1_id});
    model_.connections.push_back({2, soma_id, dend2_id});
    model_.connections.push_back({3, soma_id, axon_id});
    model_.connections.push_back({4, axon_id, pre_id});
    model_.connections.push_back({5, pre_id, post_id});
    model_.connections.push_back({6, post_id, soma_id});  // замыкаем постсинапс на сому

    // Построить дерево нейронов
    rebuild_neuron_tree(model_);

    // propagate extra_ions to all segments (default is {0}, GHK needs bio values)
    for (auto& seg : model_.segments) {
        if (seg.extra_ions[0] == 0.0f && seg.extra_ions[1] == 0.0f) {
            seg.extra_ions[0] = 140.0f; seg.extra_ions[1] = 5.0f;
            seg.extra_ions[2] = 1.2f; seg.extra_ions[3] = 130.0f; seg.extra_ions[4] = 1.0f;
        }
    }
    model_.selected_id = soma_id;
    model_.dirty = false;
    probe_manager_.onModelChanged(model_);
    viewport_.FitCameraToModel(model_);
    LOG("info", "CreateSampleNetwork: done segs=%zu conns=%zu syns=%zu selected=%u",
        model_.segments.size(), model_.connections.size(), model_.synapses.size(), soma_id);
}

// ── Undo/Redo/Copy/Paste ──────────────────────────────────────────────────

void Application::pushUndo() {
    if (current_frame_ == last_undo_frame_) return;
    last_undo_frame_ = current_frame_;
    undo_stack_.push_back(model_);
    if ((int)undo_stack_.size() > kMaxUndoDepth)
        undo_stack_.erase(undo_stack_.begin());
    redo_stack_.clear();
}

void Application::performUndo() {
    if (undo_stack_.empty()) return;
    redo_stack_.push_back(std::move(model_));
    model_ = std::move(undo_stack_.back());
    undo_stack_.pop_back();
    rebuild_neuron_tree(model_);
    last_undo_frame_ = 0;
    snprintf(status_text_, sizeof(status_text_), TR("status.msg.undo"), undo_stack_.size());
}

void Application::performRedo() {
    if (redo_stack_.empty()) return;
    undo_stack_.push_back(std::move(model_));
    model_ = std::move(redo_stack_.back());
    redo_stack_.pop_back();
    rebuild_neuron_tree(model_);
    last_undo_frame_ = 0;
    snprintf(status_text_, sizeof(status_text_), TR("status.msg.redo"), redo_stack_.size());
}

void Application::copySelected() {
    if (auto* seg = model_.find_segment(model_.selected_id)) {
        clipboard_type_ = ClipboardType::Segment;
        clipboard_segment_ = *seg;
        snprintf(status_text_, sizeof(status_text_), TR("status.msg.segment_copied"), seg->id);
    } else if (auto* syn = model_.find_synapse(model_.selected_id)) {
        clipboard_type_ = ClipboardType::Synapse;
        clipboard_synapse_ = *syn;
        snprintf(status_text_, sizeof(status_text_), TR("status.msg.synapse_copied"), syn->id);
    }
}

void Application::pasteSelected() {
    if (clipboard_type_ == ClipboardType::None) return;
    pushUndo();
    if (clipboard_type_ == ClipboardType::Segment) {
        auto copy = clipboard_segment_;
        copy.id = model_.next_id++;
        copy.position.x += 5.0f;
        copy.position.y += 5.0f;
        model_.segments.push_back(copy);
        model_.selected_id = copy.id;
        snprintf(status_text_, sizeof(status_text_), TR("status.msg.segment_pasted"), copy.id);
    } else if (clipboard_type_ == ClipboardType::Synapse) {
        auto copy = clipboard_synapse_;
        copy.id = model_.next_id++;
        model_.synapses.push_back(copy);
        model_.selected_id = copy.id;
        snprintf(status_text_, sizeof(status_text_), TR("status.msg.synapse_pasted"), copy.id);
    }
    model_.dirty = true;
    rebuild_neuron_tree(model_);
}

// ── Колбэки панелей ──────────────────────────────────────────────────────
void Application::SetupCallbacks() {
    // ── Viewport 3D ──────────────────────────────────────────────────
    viewport_.on_segment_selected = [this](uint32_t id) {
        model_.selected_id = id;
        snprintf(status_text_, sizeof(status_text_), TR("status.msg.segment_selected"), id);
    };
    viewport_.on_segment_moved = [this](uint32_t id, Vec3 new_pos) {
        auto* seg = model_.find_segment(id);
        if (!seg) { LOG("warn", "on_segment_moved: seg #%u NOT FOUND", id); return; }

        LOG("info", "on_segment_moved: id=%u old=(%.1f,%.1f,%.1f) new=(%.1f,%.1f,%.1f) conns=%zu",
            id, seg->position.x, seg->position.y, seg->position.z,
            new_pos.x, new_pos.y, new_pos.z, model_.connections.size());

        // Сохраняем дельту для совместного движения
        Vec3 delta = {new_pos.x - seg->position.x,
                      new_pos.y - seg->position.y,
                      new_pos.z - seg->position.z};

        // Применяем дельту ко всем связанным сегментам (рекурсивно)
        std::vector<uint32_t> visited;
        auto move_connected = [&](auto& self, uint32_t start_id) -> void {
            visited.push_back(start_id);
            auto* s = model_.find_segment(start_id);
            if (s) {
                s->position.x += delta.x;
                s->position.y += delta.y;
                s->position.z += delta.z;
                // Обновить позиции связанных синапсов
                for (auto& syn : model_.synapses) {
                    if (syn.pre_id == start_id) syn.pre_pos = s->position;
                    if (syn.post_id == start_id) syn.post_pos = s->position;
                }
            }
            for (const auto& conn : model_.connections) {
                uint32_t other = UINT32_MAX;
                if (conn.segment_a == start_id) other = conn.segment_b;
                else if (conn.segment_b == start_id) other = conn.segment_a;
                if (other != UINT32_MAX && std::find(visited.begin(), visited.end(), other) == visited.end()) {
                    self(self, other);
                }
            }
        };

        move_connected(move_connected, id);
        LOG("info", "move_connected: visited %zu segments", visited.size());
        for (uint32_t vid : visited) {
            auto* vs = model_.find_segment(vid);
            if (vs) LOG("info", "  seg #%u: pos=(%.1f,%.1f,%.1f)", vid, vs->position.x, vs->position.y, vs->position.z);
        }
        model_.dirty = true;
    };

    viewport_.on_segment_snapped = [this](uint32_t moved_id, uint32_t target_id) {
        // Проверка на дубликат
        for (const auto& conn : model_.connections) {
            if ((conn.segment_a == moved_id && conn.segment_b == target_id) ||
                (conn.segment_a == target_id && conn.segment_b == moved_id)) {
                snprintf(status_text_, sizeof(status_text_),
                         TR("status.msg.already_connected"), moved_id, target_id);
                return;
            }
        }
        pending_conn_a_ = moved_id;
        pending_conn_b_ = target_id;
        show_connect_dialog_ = true;
    };

    viewport_.on_segment_rotated = [this](uint32_t id, Vec3 new_dir, Vec3 old_dir) {
        auto* seg = model_.find_segment(id);
        if (!seg) return;

        // Нормализуем
        glm::vec3 od(old_dir.x, old_dir.y, old_dir.z);
        glm::vec3 nd(new_dir.x, new_dir.y, new_dir.z);
        if (glm::length(od) < 0.0001f || glm::length(nd) < 0.0001f) return;
        od = glm::normalize(od);
        nd = glm::normalize(nd);
        if (glm::distance(od, nd) < 0.0001f) return;

        // Rotation from old_dir to new_dir via axis-angle
        float cos_theta = glm::dot(od, nd);
        glm::vec3 axis = glm::cross(od, nd);
        float axis_len = glm::length(axis);
        if (axis_len < 0.0001f) return; // parallel, no rotation
        float angle = atan2f(axis_len, cos_theta);
        glm::quat rot = glm::angleAxis(angle, axis / axis_len);

        // Центр вращения — центр выделенного сегмента
        glm::vec3 pivot(seg->position.x + seg->direction.x * seg->length * 0.5f,
                        seg->position.y + seg->direction.y * seg->length * 0.5f,
                        seg->position.z + seg->direction.z * seg->length * 0.5f);

        // Применяем поворот ко всем связанным сегментам
        std::vector<uint32_t> visited;
        auto rotate_connected = [&](auto& self, uint32_t start_id) -> void {
            visited.push_back(start_id);
            auto* s = model_.find_segment(start_id);
            if (s) {
                // Поворачиваем направление
                glm::vec3 sd(s->direction.x, s->direction.y, s->direction.z);
                sd = rot * sd;
                s->direction = {sd.x, sd.y, sd.z};

                // Поворачиваем позицию относительно пивота
                glm::vec3 sp(s->position.x, s->position.y, s->position.z);
                sp = pivot + (rot * (sp - pivot));
                s->position = {sp.x, sp.y, sp.z};

                // Обновить позиции связанных синапсов
                for (auto& syn : model_.synapses) {
                    if (syn.pre_id == start_id) syn.pre_pos = s->position;
                    if (syn.post_id == start_id) syn.post_pos = s->position;
                }
            }
            for (const auto& conn : model_.connections) {
                uint32_t other = UINT32_MAX;
                if (conn.segment_a == start_id) other = conn.segment_b;
                else if (conn.segment_b == start_id) other = conn.segment_a;
                if (other != UINT32_MAX && std::find(visited.begin(), visited.end(), other) == visited.end()) {
                    self(self, other);
                }
            }
        };

        rotate_connected(rotate_connected, id);
        model_.dirty = true;
    };

    viewport_.on_segment_right_clicked = [this](uint32_t id) {
        model_.selected_id = id;
        viewport_context_seg_id_ = id;
        show_viewport_context_ = true;
    };

    viewport_.on_gizmo_begin = [this]() { pushUndo(); };

    // ── Build panel ──────────────────────────────────────────────────
    build_panel_.on_create_segment = [this]() {
        pushUndo();
        Vec3 pos = {0, 0, 0};
        Vec3 dir = {0, 1, 0};
        auto* sel = model_.find_segment(model_.selected_id);
        if (sel) {
            // Разместить за кончиком выделенного сегмента (отступ 2 юнита)
            pos = {sel->position.x + sel->direction.x * (sel->length + 2.0f),
                   sel->position.y + sel->direction.y * (sel->length + 2.0f),
                   sel->position.z + sel->direction.z * (sel->length + 2.0f)};
            dir = sel->direction;
        }
        auto* s = model_.create_segment(pos, SegmentType::DENDRITE, dir);
        s->length = 8.0f;
        s->radius = 1.0f;
        s->V_m = -68.0f;
        model_.selected_id = s->id;
        model_.dirty = true;
        rebuild_neuron_tree(model_);
        snprintf(status_text_, sizeof(status_text_), TR("status.msg.segment_created"), s->id);
    };

    build_panel_.on_create_neuron = [this]() {
        pushUndo();
        // Сома: base=(0,0,-30), tip=(0,8,-30)
        auto* soma = model_.create_segment({0, 0, -30}, SegmentType::SOMA);
        uint32_t soma_id = soma->id;
        soma->length = 8; soma->radius = 4;
        soma->neuron_id = (uint32_t)model_.neurons.size();
        uint32_t neuron_id = soma->neuron_id;
        // Дендриты: базы на кончике сомы
        auto* d1 = model_.create_segment({0, 8, -30}, SegmentType::DENDRITE, {0.3f, 1, 0.3f});
        d1->length = 12; d1->radius = 1.5f;
        d1->neuron_id = neuron_id;
        auto* d2 = model_.create_segment({0, 8, -30}, SegmentType::DENDRITE, {-0.3f, 1, -0.2f});
        d2->length = 10; d2->radius = 1.2f;
        d2->neuron_id = neuron_id;
        // Аксон: база на базе сомы
        auto* ax = model_.create_segment({0, 0, -30}, SegmentType::AXON, {0, -1, 0});
        ax->length = 15; ax->radius = 1.0f;
        ax->neuron_id = neuron_id;
        model_.selected_id = soma_id;
        model_.dirty = true;
        rebuild_neuron_tree(model_);
        snprintf(status_text_, sizeof(status_text_), TR("status.msg.neuron_created"), soma_id);
    };

    build_panel_.on_create_synapse = [this]() {
        pushUndo();
        if (model_.segments.size() >= 2) {
            auto& a = model_.segments[model_.segments.size() - 2];
            auto& b = model_.segments.back();
            auto* s = model_.create_synapse(a.id, b.id);
            if (s) {
                model_.dirty = true;
                snprintf(status_text_, sizeof(status_text_), TR("status.msg.synapse_created"), s->id);
            }
        }
    };

    build_panel_.on_add_modifier = [this](ModifierType t) {
        pushUndo();
        auto* seg = model_.find_segment(model_.selected_id);
        if (seg) {
            seg->add_modifier(t, 0.5f);
            model_.dirty = true;
            snprintf(status_text_, sizeof(status_text_),
                     TR("status.msg.modifier_added"),
                     ModifierName(t), seg->id);
        }
    };

    build_panel_.on_apply_template = [this](const char* name) {
        pushUndo();
        if (strcmp(name, "Пирамидный нейрон") == 0) {
            model_ = NetworkModel{};
            model_.bion_mode = BION_MODE_BIOLOGICAL;
            // Сома: base=(0,0,0), tip=(0,10,0)
            auto* soma = model_.create_segment({0, 0, 0}, SegmentType::SOMA);
            uint32_t soma_id = soma->id;
            soma->length = 10; soma->radius = 5; soma->V_m = -65;
            soma->add_modifier(ModifierType::MOD_AXON_NAV12, 12.48f);
            soma->add_modifier(ModifierType::MOD_PUMP_NAK, 0.5f);
            soma->add_modifier(ModifierType::MOD_K2P_LEAK, 0.03f);   // утечка K⁺ — V_rest
            soma->add_modifier(ModifierType::MOD_KIR_CHANNEL, 0.05f); // входящий K⁺ — стабилизация
            soma->add_modifier(ModifierType::MOD_CA_LEAK, 0.05f);     // Ca²⁺ гомеостаз
            soma->add_modifier(ModifierType::MOD_CA_BUFFER, 0.3f);
            soma->extra_ions[0]=140; soma->extra_ions[1]=5; soma->extra_ions[2]=1.2f; soma->extra_ions[3]=130; soma->extra_ions[4]=1;
            // Апикальный дендрит: база на кончике сомы, растёт вверх
            auto* apical = model_.create_segment({0, 10, 0}, SegmentType::DENDRITE);
            uint32_t apical_id = apical->id;
            apical->length = 25; apical->radius = 2; apical->V_m = -67;
            apical->add_modifier(ModifierType::MOD_NT_RECEPTOR_AMPA, 0.6f);
            // Базальный 1: база на кончике сомы, растёт вправо-вверх
            auto* basal1 = model_.create_segment({0, 10, 0}, SegmentType::DENDRITE, {0.3f, 1, 0});
            uint32_t basal1_id = basal1->id;
            basal1->length = 12; basal1->radius = 1.5f; basal1->V_m = -68;
            basal1->add_modifier(ModifierType::MOD_NT_RECEPTOR_NMDA, 0.5f);
            // Базальный 2: база на кончике сомы, растёт влево-вверх
            auto* basal2 = model_.create_segment({0, 10, 0}, SegmentType::DENDRITE, {-0.3f, 1, 0});
            uint32_t basal2_id = basal2->id;
            basal2->length = 10; basal2->radius = 1.5f; basal2->V_m = -67;
            basal2->add_modifier(ModifierType::MOD_NT_RECEPTOR_GABAA, 0.6f);
            // Аксон: база на базе сомы, растёт вниз
            auto* axon = model_.create_segment({0, 0, 0}, SegmentType::AXON, {0, -1, 0});
            uint32_t axon_id = axon->id;
            axon->length = 20; axon->radius = 1; axon->V_m = -70;
            axon->add_modifier(ModifierType::MOD_MYELIN, 0.9f);
            model_.connections.push_back({1, soma_id, apical_id});
            model_.connections.push_back({2, soma_id, basal1_id});
            model_.connections.push_back({3, soma_id, basal2_id});
            model_.connections.push_back({4, soma_id, axon_id});
            model_.selected_id = soma_id;
            rebuild_neuron_tree(model_);
            snprintf(status_text_, sizeof(status_text_), "Применён шаблон: Пирамидный нейрон");
        } else if (strcmp(name, "Интернейрон") == 0) {
            model_ = NetworkModel{};
            model_.bion_mode = BION_MODE_BIOLOGICAL;
            // Сома: base=(0,0,0), tip=(0,6,0)
            auto* soma = model_.create_segment({0, 0, 0}, SegmentType::SOMA);
            uint32_t soma_id = soma->id;
            soma->length = 6; soma->radius = 3; soma->V_m = -60;
            soma->add_modifier(ModifierType::MOD_AXON_NAV12, 10.92f);
            soma->add_modifier(ModifierType::MOD_PUMP_NAK, 0.4f);
            soma->add_modifier(ModifierType::MOD_K2P_LEAK, 0.03f);    // утечка K⁺ — V_rest
            soma->add_modifier(ModifierType::MOD_KV42, 0.5f);         // A-тип K⁺ — быстрая реполяризация
            soma->add_modifier(ModifierType::MOD_SK_CHANNEL, 0.15f);  // Ca²⁺-активируемый K⁺ — адаптация
            soma->extra_ions[0]=140; soma->extra_ions[1]=5; soma->extra_ions[2]=1.2f; soma->extra_ions[3]=130; soma->extra_ions[4]=1;
            // Дендриты: базы на кончике сомы
            auto* d1 = model_.create_segment({0, 6, 0}, SegmentType::DENDRITE);
            uint32_t d1_id = d1->id;
            d1->length = 10; d1->radius = 1.2f; d1->V_m = -62;
            d1->add_modifier(ModifierType::MOD_NT_RECEPTOR_GABAA, 0.5f);
            auto* d2 = model_.create_segment({0, 6, 0}, SegmentType::DENDRITE, {0.5f, 1, 0});
            uint32_t d2_id = d2->id;
            d2->length = 8; d2->radius = 1; d2->V_m = -63;
            d2->add_modifier(ModifierType::MOD_NT_RECEPTOR_AMPA, 0.4f);
            auto* d3 = model_.create_segment({0, 6, 0}, SegmentType::DENDRITE, {-0.5f, 1, 0});
            uint32_t d3_id = d3->id;
            d3->length = 8; d3->radius = 1; d3->V_m = -61;
            d3->add_modifier(ModifierType::MOD_NT_RECEPTOR_AMPA, 0.4f);
            // Аксон: база на базе сомы
            auto* axon = model_.create_segment({0, 0, 0}, SegmentType::AXON, {0, -1, 0});
            uint32_t axon_id = axon->id;
            axon->length = 10; axon->radius = 0.8f; axon->V_m = -65;
            model_.connections.push_back({1, soma_id, d1_id});
            model_.connections.push_back({2, soma_id, d2_id});
            model_.connections.push_back({3, soma_id, d3_id});
            model_.connections.push_back({4, soma_id, axon_id});
            model_.selected_id = soma_id;
            rebuild_neuron_tree(model_);
            snprintf(status_text_, sizeof(status_text_), "Применён шаблон: Интернейрон");
        } else if (strcmp(name, "Метаботропный модулятор") == 0) {
            model_ = NetworkModel{};
            model_.bion_mode = BION_MODE_BIOLOGICAL;
            auto* soma = model_.create_segment({0, 0, 0}, SegmentType::SOMA);
            uint32_t soma_id = soma->id;
            soma->length = 6; soma->radius = 3; soma->V_m = -60;
            soma->add_modifier(ModifierType::MOD_AXON_NAV12, 7.8f);
            soma->add_modifier(ModifierType::MOD_PUMP_NAK, 0.3f);      // Na/K-АТФаза — градиенты
            soma->add_modifier(ModifierType::MOD_K2P_LEAK, 0.03f);     // утечка K⁺ — V_rest
            soma->add_modifier(ModifierType::MOD_METABOTROPIC, 0.7f);
            soma->add_modifier(ModifierType::MOD_NT_RECEPTOR_5HT2A, 0.4f);
            soma->add_modifier(ModifierType::MOD_NT_RECEPTOR_D2, 0.3f);
            soma->add_modifier(ModifierType::MOD_NT_RECEPTOR_M1, 0.5f);
            soma->extra_ions[0]=140; soma->extra_ions[1]=5; soma->extra_ions[2]=1.2f; soma->extra_ions[3]=130; soma->extra_ions[4]=1;
            auto* mod_seg = model_.create_segment({0, 6, 0}, SegmentType::DENDRITE);
            uint32_t mod_seg_id = mod_seg->id;
            mod_seg->length = 12; mod_seg->radius = 1.5f; mod_seg->V_m = -62;
            mod_seg->add_modifier(ModifierType::MOD_NT_RECEPTOR_MGLUR1, 0.5f);
            mod_seg->add_modifier(ModifierType::MOD_NT_RECEPTOR_CB1, 0.3f);
            mod_seg->add_modifier(ModifierType::MOD_NT_RECEPTOR_H1, 0.4f);
            auto* mod_seg2 = model_.create_segment({0, 18, 0}, SegmentType::DENDRITE);
            uint32_t mod_seg2_id = mod_seg2->id;
            mod_seg2->length = 10; mod_seg2->radius = 1.2f; mod_seg2->V_m = -63;
            mod_seg2->add_modifier(ModifierType::MOD_NT_RECEPTOR_A2A, 0.4f);
            mod_seg2->add_modifier(ModifierType::MOD_NT_RECEPTOR_5HT4, 0.3f);
            model_.connections.push_back({1, soma_id, mod_seg_id});
            model_.connections.push_back({2, mod_seg_id, mod_seg2_id});
            model_.connections.push_back({3, mod_seg2_id, soma_id});  // замыкаем на сому
            model_.selected_id = soma_id;
            rebuild_neuron_tree(model_);
            snprintf(status_text_, sizeof(status_text_), "Применён шаблон: Метаботропный модулятор");
        } else if (strcmp(name, "Модель CPG головастика") == 0) {
            model_ = TadpoleDevelop::generate_cpg_template(5);
            model_.show_smooth_joints = settings_.get_int("show_smooth_joints", 0) != 0;
            rebuild_neuron_tree(model_);
            model_.selected_id = 0;
            ::SaveNetwork(model_, "network.bion");
            model_.bion_filename = "network.bion";
            snprintf(status_text_, sizeof(status_text_),
                     "Применён шаблон: Модель CPG головастика (%zu нейронов)",
                     model_.neurons.size());
#if 0
        // ──────────────────────────────────────────────────────────────────
        // Код НЕ УДАЛЯТЬ. Эксперименты перенесены в .bexp (examples/experiments/).
        // Функции build_* используются для генерации сетей при создании .bexp.
        // Воспроизведение через: Эксперимент → Загрузить .bexp или biocore-daemon --load-bexp
        // ──────────────────────────────────────────────────────────────────
        } else if (strcmp(name, "Детектор движения (лагер. торможение)") == 0) {
            model_ = NetworkModel{};
            model_.bion_mode = BION_MODE_BIOLOGICAL;
            uint32_t out_id = build_motion_detection_network(model_);
            model_.selected_id = out_id;
            rebuild_neuron_tree(model_);
            snprintf(status_text_, sizeof(status_text_),
                     "Применён шаблон: Детектор движения (output=%u)", out_id);
        } else if (strcmp(name, "Селектор направления (delay-line)") == 0) {
            model_ = NetworkModel{};
            model_.bion_mode = BION_MODE_BIOLOGICAL;
            uint32_t out_id = build_direction_selective_network(model_);
            model_.selected_id = out_id;
            rebuild_neuron_tree(model_);
            snprintf(status_text_, sizeof(status_text_),
                     "Применён шаблон: Селектор направления (output=%u)", out_id);
        } else if (strcmp(name, "STDP LTP (Hebb-обучение)") == 0) {
            model_ = NetworkModel{};
            model_.bion_mode = BION_MODE_BIOLOGICAL;
            uint32_t pre_id, post_id, syn_id;
            build_stdp_ltp_network(model_, pre_id, post_id, syn_id);
            model_.selected_id = post_id;
            rebuild_neuron_tree(model_);
            snprintf(status_text_, sizeof(status_text_),
                     "Применён шаблон: STDP LTP (pre=%u post=%u syn=%u)", pre_id, post_id, syn_id);
        } else if (strcmp(name, "STDP LTD (анти-Hebb)") == 0) {
            model_ = NetworkModel{};
            model_.bion_mode = BION_MODE_BIOLOGICAL;
            uint32_t pre_id, post_id, syn_id;
            build_stdp_ltd_network(model_, pre_id, post_id, syn_id);
            model_.selected_id = post_id;
            rebuild_neuron_tree(model_);
            snprintf(status_text_, sizeof(status_text_),
                     "Применён шаблон: STDP LTD (pre=%u post=%u syn=%u)", pre_id, post_id, syn_id);
#endif
        } else {
            snprintf(status_text_, sizeof(status_text_), "Неизвестный шаблон: %s", name);
        }
        probe_manager_.onModelChanged(model_);
        viewport_.FitCameraToModel(model_);
        model_.dirty = true;
    };

    // ── Network tree ─────────────────────────────────────────────────
    network_tree_.on_select_segment = [this](uint32_t id) {
        model_.selected_id = id;
        snprintf(status_text_, sizeof(status_text_), TR("status.msg.segment_selected"), id);
    };

    network_tree_.on_select_synapse = [this](uint32_t id) {
        model_.selected_id = id;
        snprintf(status_text_, sizeof(status_text_), "Выбран синапс #%u", id);
    };

    network_tree_.on_delete_segment = [this](uint32_t id) {
        pushUndo();
        property_panel_.on_delete_segment(id);
        rebuild_neuron_tree(model_);
    };

    network_tree_.on_delete_synapse = [this](uint32_t id) {
        pushUndo();
        property_panel_.on_delete_synapse(id);
    };

    network_tree_.on_disconnect_segment = [this](uint32_t seg_id) {
        pushUndo();
        model_.connections.erase(
            std::remove_if(model_.connections.begin(), model_.connections.end(),
                [seg_id](const IntraConnection& c) {
                    return c.segment_a == seg_id || c.segment_b == seg_id;
                }),
            model_.connections.end());
        model_.dirty = true;
        snprintf(status_text_, sizeof(status_text_), TR("status.msg.segment_disconnected"), seg_id);
    };

    network_tree_.on_focus_neuron = [this](uint32_t neuron_id) {
        for (auto& ni : model_.neurons) {
            if (ni.id == neuron_id && ni.segment_count > 0) {
                uint32_t first_seg = model_.segments[ni.segment_start].id;
                model_.selected_id = first_seg;
                auto* seg = model_.find_segment(first_seg);
                if (seg) {
                    viewport_.Camera().target_x = seg->position.x + seg->direction.x * seg->length * 0.5f;
                    viewport_.Camera().target_y = seg->position.y + seg->direction.y * seg->length * 0.5f;
                    viewport_.Camera().target_z = seg->position.z + seg->direction.z * seg->length * 0.5f;
                }
                break;
            }
        }
    };

    // ── Property panel ───────────────────────────────────────────────
    property_panel_.on_begin_edit = [this]() { pushUndo(); };
    property_panel_.on_delete_segment = [this](uint32_t id) {
        // Удалить связанные IntraConnection
        model_.connections.erase(
            std::remove_if(model_.connections.begin(), model_.connections.end(),
                [id](const IntraConnection& c) {
                    return c.segment_a == id || c.segment_b == id;
                }),
            model_.connections.end());

        // Удалить пробы, привязанные к этому сегменту
        model_.probes.erase(
            std::remove_if(model_.probes.begin(), model_.probes.end(),
                [id](const Probe& p) { return p.segment_id == id; }),
            model_.probes.end());
        probe_manager_.onModelChanged(model_);

        auto it = std::remove_if(model_.segments.begin(), model_.segments.end(),
                                 [id](const SegmentSnapshot& s) { return s.id == id; });
        if (it != model_.segments.end()) {
            model_.segments.erase(it, model_.segments.end());
            if (model_.selected_id == id) model_.selected_id = 0;
            model_.dirty = true;
            rebuild_neuron_tree(model_);
            snprintf(status_text_, sizeof(status_text_), TR("status.msg.segment_deleted"), id);
        }
    };

    property_panel_.on_delete_synapse = [this](uint32_t id) {
        pushUndo();
        auto it = std::remove_if(model_.synapses.begin(), model_.synapses.end(),
                                 [id](const SynapseSnapshot& s) { return s.id == id; });
        if (it != model_.synapses.end()) {
            model_.synapses.erase(it, model_.synapses.end());
            if (model_.selected_id == id) model_.selected_id = 0;
            model_.dirty = true;
            snprintf(status_text_, sizeof(status_text_), TR("status.msg.synapse_deleted"), id);
        }
    };

    property_panel_.on_disconnect_connection = [this](uint32_t conn_id) {
        pushUndo();
        model_.connections.erase(
            std::remove_if(model_.connections.begin(), model_.connections.end(),
                [conn_id](const IntraConnection& c) { return c.id == conn_id; }),
            model_.connections.end());
        model_.dirty = true;
        snprintf(status_text_, sizeof(status_text_), TR("status.msg.connection_deleted"), conn_id);
    };

    property_panel_.on_add_modifier = [this](uint32_t seg_id, ModifierType t) {
        pushUndo();
        auto* seg = model_.find_segment(seg_id);
        if (seg) {
            seg->add_modifier(t, 0.5f);
            model_.dirty = true;
        }
    };

    // Колбэк справки — кнопка (?) в PropertyPanel и NetworkTree
    property_panel_.on_show_help = [this](int type_id) {
        ShowHelpForModifier(type_id);
    };
    property_panel_.on_get_nucleus = [this](uint32_t neuron_idx) -> NucleusSnapshot {
        NucleusSnapshot ns;
        ns.neuron_id = neuron_idx;
        size_t nuc_size = core_nucleus_size();
        std::vector<uint8_t> buf(nuc_size);
        if (core_get_nucleus_snapshot(neuron_idx, buf.data()))
            NucleusToSnapshot(buf.data(), ns);
        return ns;
    };
    property_panel_.on_open_gene_panel = [this]() {
        show_cell_params_ = true;
    };
    network_tree_.on_show_help = [this](int type_id) {
        ShowHelpForModifier(type_id);
    };
    build_panel_.on_show_help = [this](int type_id) {
        ShowHelpForModifier(type_id);
    };
    build_panel_.on_get_nucleus = [this](uint32_t neuron_idx) -> NucleusSnapshot {
        NucleusSnapshot ns; ns.neuron_id = neuron_idx;
        size_t nuc_size = core_nucleus_size();
        std::vector<uint8_t> buf(nuc_size);
        if (core_get_nucleus_snapshot(neuron_idx, buf.data()))
            NucleusToSnapshot(buf.data(), ns);
        return ns;
    };
    build_panel_.on_open_gene_panel = [this]() { show_cell_params_ = true; };
    build_panel_.on_set_nucleus = [this](uint32_t neuron_idx, const void* raw) -> bool {
        return sim_bridge_.setNucleusSnapshot(neuron_idx, raw);
    };
    build_panel_.on_reset_neuron = [this](uint32_t neuron_idx) -> bool {
        return sim_bridge_.resetSingleNucleus(neuron_idx);
    };
    build_panel_.on_load_template = [this](const std::string& path) {
        OpenFile(path.c_str());
    };

    // Подключаем источник .info для ReferencePanel
    reference_panel_.on_get_info = [](int type_id) -> const char* {
        return core_get_modifier_info((uint8_t)type_id);
    };

    // ── Converter panel ──────────────────────────────────────────────
    converter_.on_model_replaced = [this]() {
        viewport_.FitCameraToModel(model_);
    };

    // ── Experiment panel ────────────────────────────────────────────
    experiment_panel_.on_load_experiment = [this](const char* path) {
        std::string load_err;
        if (experiment_manager_.loadFromFile(path, loaded_experiment_, load_err)) {
            if (experiment_player_.Load(loaded_experiment_)) {
                show_experiment_player_ = true;
                snprintf(status_text_, sizeof(status_text_),
                         "Загружен: %s", loaded_experiment_.meta.name.c_str());

                // Авто-загрузка .bion модели и проб для 3D-вьюпорта
                std::string bion_path = ExperimentManager::ResolveBionPath(
                    loaded_experiment_.meta, path);
                bool model_loaded = false;
                if (!bion_path.empty() && bion_path != model_.bion_filename) {
                    NetworkModel new_model;
                    std::string load_bion_err;
                    if (studio_load_bion(bion_path.c_str(), &new_model, load_bion_err) == 0) {
                        if (sim_bridge_.isRunning()) {
                            sim_bridge_.stop();
                            model_.simulating = false;
                            model_.paused = false;
                        }
                        bool saved_hm = model_.show_vm_heatmap, saved_net = model_.show_network;
                        VisualMode saved_vis = model_.visual_mode;
                        HistologyMode saved_hist = model_.histology_mode;
                        float saved_step = model_.activity_step_mv;
                        ActivitySource saved_src = model_.activity_source;
                        bool saved_smooth = model_.show_smooth_joints;
                        model_ = std::move(new_model);
                        model_.show_vm_heatmap = saved_hm; model_.show_network = saved_net;
                        model_.visual_mode = saved_vis; model_.histology_mode = saved_hist;
                        model_.show_smooth_joints = saved_smooth;
                        model_.activity_step_mv = saved_step; model_.activity_source = saved_src;
                        model_.bion_filename = bion_path;
                        model_.dirty = false;
                        rebuild_neuron_tree(model_);
                        segment_histories_.clear();
                        viewport_.FitCameraToModel(model_);
                        // Core загрузится при «Повторить»
                        model_loaded = true;
                    }
                } else if (!bion_path.empty()) {
                    model_loaded = true;  // модель уже загружена
                }
                // Применяем пробы из эксперимента (всегда, если есть модель)
                if (model_loaded && !loaded_experiment_.probes.empty()) {
                    ExperimentManager::ApplyExperimentSetup(model_, loaded_experiment_);
                    probe_manager_.onModelChanged(model_);
                    show_probe_panel_ = true;
                    show_probe_graph_ = true;
                }
                if (model_loaded) {
                    snprintf(status_text_, sizeof(status_text_),
                             "Загружен: %s + модель %s (%zu проб)",
                             loaded_experiment_.meta.name.c_str(),
                             loaded_experiment_.meta.model_name.c_str(),
                             loaded_experiment_.probes.size());
                } else if (bion_path.empty() && !loaded_experiment_.meta.model_name.empty()) {
                    snprintf(status_text_, sizeof(status_text_),
                             "Загружен: %s (модель не найдена: %s)",
                             loaded_experiment_.meta.name.c_str(),
                             loaded_experiment_.meta.model_name.c_str());
                }
            } else {
                snprintf(status_text_, sizeof(status_text_),
                         "Ошибка: данные повреждены (tick=%u stride=%u frames=%zu)",
                         loaded_experiment_.meta.tick_count,
                         loaded_experiment_.frame_stride,
                         loaded_experiment_.frames.size());
            }
        } else {
            snprintf(status_text_, sizeof(status_text_),
                     "Ошибка загрузки: %s", load_err.c_str());
        }
    };

    experiment_panel_.on_start_recording = [this](const char* name,
                                                    const char* desc,
                                                    const char* cell_type,
                                                    int record_interval) {
        if (experiment_manager_.startRecording(model_, name, desc, cell_type, record_interval)) {
            snprintf(status_text_, sizeof(status_text_),
                     "Запись начата: %s (каждые %d тиков)", name, record_interval);
        }
    };

    // ── Experiment player: compare toggle ───────────────────────────
    experiment_player_.on_toggle_compare = [this](bool active) {
        if (active) {
            probe_graph_.SetComparisonData(&loaded_experiment_);
        } else {
            probe_graph_.ClearComparison();
        }
    };

    // ── Experiment player: save as template ─────────────────────────
    experiment_player_.on_save_template = [this]() {
        char path[512] = {};
        std::string cmd = "zenity --file-selection --save --confirm-overwrite "
            "--title=\"Сохранить шаблон эксперимента\" "
            "--file-filter=\"*.bexp_template\" "
            "--filename=\"" + loaded_experiment_.meta.name + ".bexp_template\" 2>/dev/null";
        FILE* f = popen(cmd.c_str(), "r");
        if (f) {
            if (fgets(path, sizeof(path), f)) {
                size_t len = strlen(path);
                while (len > 0 && (path[len-1] == '\n' || path[len-1] == '\r'))
                    path[--len] = '\0';
                if (experiment_manager_.saveAsTemplate(path, loaded_experiment_)) {
                    snprintf(status_text_, sizeof(status_text_),
                             "Шаблон сохранён: %s", path);
                }
            }
            pclose(f);
        }
    };

    // ── Experiment player: repeat ────────────────────────────────────
    experiment_player_.on_repeat_experiment = [this]() {
        // Авто-загрузка модели эксперимента если ещё не загружена
        std::string bion_path = ExperimentManager::ResolveBionPath(
            loaded_experiment_.meta, nullptr);
        if (!bion_path.empty() && bion_path != model_.bion_filename) {
            NetworkModel new_model;
            std::string load_bion_err;
            if (studio_load_bion(bion_path.c_str(), &new_model, load_bion_err) == 0) {
                if (sim_bridge_.isRunning()) {
                    sim_bridge_.stop();
                    model_.simulating = false;
                    model_.paused = false;
                }
                model_ = std::move(new_model);
                model_.bion_filename = bion_path;
                model_.dirty = false;
                rebuild_neuron_tree(model_);
                segment_histories_.clear();
                probe_manager_.onModelChanged(model_);
                viewport_.FitCameraToModel(model_);
                // Core загрузится при подтверждении повтора
            }
        }

        if (model_.segments.empty()) {
            snprintf(status_text_, sizeof(status_text_),
                     "Ошибка: не удалось загрузить модель для эксперимента");
            return;
        }

        // Останавливаем симуляцию, если запущена
        if (sim_bridge_.isRunning()) {
            sim_bridge_.stop();
            model_.simulating = false;
            model_.paused = false;
        }

        // Проверяем, что сегменты из проб существуют в модели
        for (const auto& cfg : loaded_experiment_.probes) {
            if (!model_.find_segment(cfg.segment_id)) {
                snprintf(status_text_, sizeof(status_text_),
                         "Предупреждение: сегмент %u из эксперимента не найден "
                         "в текущей модели. Возможно, модель была изменена.",
                         cfg.segment_id);
                break;
            }
        }

        // Применяем конфигурацию проб из эксперимента к текущей модели
        ExperimentManager::ApplyExperimentSetup(model_, loaded_experiment_);
        probe_manager_.onModelChanged(model_);

        // Открываем диалог настройки
        experiment_panel_.OpenRepeatDialog(loaded_experiment_);
    };

    experiment_panel_.on_confirm_repeat = [this](bool record_new) {
        // Показываем панели проб и графиков
        show_probe_panel_ = true;
        show_probe_graph_ = true;

        // Если нужно записать — стартуем запись и авто-сохранение
        auto_save_experiment_ = record_new;
        if (record_new) {
            char name_buf[128];
            snprintf(name_buf, sizeof(name_buf), "%s (повтор)",
                     loaded_experiment_.meta.name.c_str());
            experiment_manager_.startRecording(model_,
                name_buf,
                loaded_experiment_.meta.description.c_str(),
                loaded_experiment_.meta.cell_type.c_str());
        }

        // Откладываем запуск Core на пост-рендер (loadNetwork крашится в Render-контексте)
        pending_sim_start_ = true;

        snprintf(status_text_, sizeof(status_text_),
                 "Повтор эксперимента запущен%s",
                 record_new ? " (с записью)" : "");
    };

    // ── Experiment panel: batch repeat ───────────────────────────────
    experiment_panel_.on_start_batch = [this](int param_type, int probe_idx,
                                                float min_val, float max_val,
                                                float step, bool record) {
        if (model_.segments.empty() || model_.probes.empty()) return;

        // Останавливаем текущую симуляцию
        if (sim_bridge_.isRunning()) {
            sim_bridge_.stop();
            model_.simulating = false;
            model_.paused = false;
        }

        // Настраиваем пакет
        batch_.active = true;
        batch_.param_type = param_type;
        batch_.probe_index = probe_idx;
        batch_.min_val = min_val;
        batch_.max_val = max_val;
        batch_.step = step;
        batch_.current_val = min_val;
        int runs = (int)((max_val - min_val) / step) + 1;
        if (runs < 1) runs = 1;
        if (runs > 50) runs = 50;
        batch_.total_runs = runs;
        batch_.current_run = 0;
        batch_.record_each = record;

        // Применяем первое значение и запускаем
        if (probe_idx < (int)model_.probes.size()) {
            auto& probe = model_.probes[probe_idx];
            if (param_type == 0) probe.stim_amplitude_pA = min_val;
            else if (param_type == 1) probe.stim_duration_ms = min_val;
            else if (param_type == 2) probe.inject_amount_mM = min_val;
        }

        show_probe_panel_ = true;
        show_probe_graph_ = true;

        if (record) {
            char name_buf[128];
            snprintf(name_buf, sizeof(name_buf), "%s (пакет %d/%d)",
                     loaded_experiment_.meta.name.c_str(), 1, runs);
            experiment_manager_.startRecording(model_, name_buf,
                loaded_experiment_.meta.description.c_str(),
                loaded_experiment_.meta.cell_type.c_str());
        }

        pending_sim_start_ = true;
        batch_.current_run = 1;

        snprintf(status_text_, sizeof(status_text_),
                 "Пакетный повтор: запуск 1/%d (%.1f)", runs, min_val);
    };

    // ── Experiment panel: repeat from browser ────────────────────────
    experiment_panel_.on_repeat_from_browser = [this](const char* bexp_path) {
        std::string load_err;
        if (experiment_manager_.loadFromFile(bexp_path, loaded_experiment_, load_err)) {
            if (experiment_player_.Load(loaded_experiment_)) {
                show_experiment_player_ = true;
                // Авто-загрузка модели если нужно
                std::string bion_path = ExperimentManager::ResolveBionPath(
                    loaded_experiment_.meta, bexp_path);
                if (!bion_path.empty() && bion_path != model_.bion_filename) {
                    NetworkModel new_model;
                    std::string load_bion_err;
                    if (studio_load_bion(bion_path.c_str(), &new_model, load_bion_err) == 0) {
                        if (sim_bridge_.isRunning()) {
                            sim_bridge_.stop();
                            model_.simulating = false;
                            model_.paused = false;
                        }
                        bool saved_hm = model_.show_vm_heatmap, saved_net = model_.show_network;
                        VisualMode saved_vis = model_.visual_mode;
                        HistologyMode saved_hist = model_.histology_mode;
                        float saved_step = model_.activity_step_mv;
                        ActivitySource saved_src = model_.activity_source;
                        bool saved_smooth = model_.show_smooth_joints;
                        model_ = std::move(new_model);
                        model_.show_vm_heatmap = saved_hm; model_.show_network = saved_net;
                        model_.visual_mode = saved_vis; model_.histology_mode = saved_hist;
                        model_.show_smooth_joints = saved_smooth;
                        model_.activity_step_mv = saved_step; model_.activity_source = saved_src;
                        model_.bion_filename = bion_path;
                        model_.dirty = false;
                        rebuild_neuron_tree(model_);
                        segment_histories_.clear();
                        probe_manager_.onModelChanged(model_);
                        viewport_.FitCameraToModel(model_);
                        // Core загрузится при подтверждении повтора
                    }
                }
                // Останавливаем симуляцию
                if (sim_bridge_.isRunning()) {
                    sim_bridge_.stop();
                    model_.simulating = false;
                    model_.paused = false;
                }
                ExperimentManager::ApplyExperimentSetup(model_, loaded_experiment_);
                probe_manager_.onModelChanged(model_);
                experiment_panel_.OpenRepeatDialog(loaded_experiment_);
            }
        } else {
            snprintf(status_text_, sizeof(status_text_),
                     "Ошибка загрузки: %s", load_err.c_str());
        }
    };

    // ── Головастик: регистрация 3D-рендера во вьюпорте ──────────────────
    viewport_.AddSceneRenderer("tadpole", [this](const glm::mat4& view, const glm::mat4& proj) {
        if (!show_test_subjects_) return; // только когда панель открыта
        auto& t = external_interface_.tadpole();
        if (t.show_body || t.show_habitat) {
            if (!t.initialized_) {
                t.body.Init();
                t.habitat.Init();
                t.initialized_ = true;
            }
            t.Render3D(view, proj);
        }
    });

    // ── Головастик: привязка эмуляции к панели ──────────────────────
    test_subjects_panel_.tadpole_emu = &external_interface_.tadpole();
    test_subjects_panel_.sim_bridge = &sim_bridge_;

    // Онтогенез: перезагрузка Core после роста сети
    external_interface_.tadpole().on_network_grown = [this]() {
        if (sim_bridge_.isRunning()) sim_bridge_.stop();
        sim_bridge_.loadNetwork("network.bion");
        sim_bridge_.start();
    };

    // Стимулы головастика через Core (segment_id, amplitude_pA, duration_ms)
    external_interface_.tadpole().on_apply_stimulus = [this](uint32_t seg_id, float amp_pA, float dur_ms) {
        if (sim_bridge_.isRunning())
            sim_bridge_.addCurrentStimulus(seg_id, amp_pA, dur_ms, 0.0f);
    };

    // Voltage clamp головастика через Core (segment_id, target_mV, duration_ms)
    external_interface_.tadpole().on_apply_clamp = [this](uint32_t seg_id, float target_mV, float dur_ms) {
        if (sim_bridge_.isRunning())
            sim_bridge_.addVoltageClamp(seg_id, target_mV, dur_ms);
    };

    // Механо-мост (task #46): отдельный канал стимула через core_add_mechano_stimulus.
    external_interface_.tadpole().on_set_modifier_state = [this](uint32_t seg_id, uint8_t mod_type, int state_idx, float value) {
        if (sim_bridge_.isRunning())
            sim_bridge_.addMechanoStimulus(seg_id, mod_type, state_idx, value);
    };

    test_subjects_panel_.on_start_emulation = [this]() {
        ::SaveNetwork(model_, "network.bion");
        model_.bion_filename = "network.bion";
        pending_sim_start_ = true;
    };
}

// ── Пакетный повтор: следующий запуск ────────────────────────────────────
void Application::HandleBatchNext() {
    if (!batch_.active) return;

    // Сохраняем результат предыдущего запуска
    if (batch_.record_each && experiment_manager_.isRecording()) {
        experiment_manager_.stopRecording();
        char auto_path[512];
        snprintf(auto_path, sizeof(auto_path), "%s/%s_run%02d.bexp",
                 ExperimentManager::getDefaultExperimentsDir().c_str(),
                 loaded_experiment_.meta.name.c_str(),
                 batch_.current_run);
        experiment_manager_.saveToFile(auto_path);
        experiment_manager_.updateIndex(
            ExperimentManager::getDefaultExperimentsDir().c_str());
    }

    // Следующее значение
    batch_.current_val += batch_.step;
    batch_.current_run++;

    if (batch_.current_val > batch_.max_val + 0.0001f || batch_.current_run > batch_.total_runs) {
        // Серия завершена
        batch_.active = false;
        snprintf(status_text_, sizeof(status_text_),
                 "Пакетный повтор завершён: %d запусков", batch_.total_runs);
        return;
    }

    // Применяем новое значение
    if (batch_.probe_index < (int)model_.probes.size()) {
        auto& probe = model_.probes[batch_.probe_index];
        if (batch_.param_type == 0)
            probe.stim_amplitude_pA = batch_.current_val;
        else if (batch_.param_type == 1)
            probe.stim_duration_ms = batch_.current_val;
        else if (batch_.param_type == 2)
            probe.inject_amount_mM = batch_.current_val;
    }

    // Запускаем следующий
    if (batch_.record_each) {
        char name_buf[128];
        snprintf(name_buf, sizeof(name_buf), "%s (пакет %d/%d)",
                 loaded_experiment_.meta.name.c_str(),
                 batch_.current_run, batch_.total_runs);
        experiment_manager_.startRecording(model_, name_buf,
            loaded_experiment_.meta.description.c_str(),
            loaded_experiment_.meta.cell_type.c_str());
    }

    pending_batch_next_ = true;

    snprintf(status_text_, sizeof(status_text_),
             "Пакетный повтор: запуск %d/%d (%.1f)",
             batch_.current_run, batch_.total_runs, batch_.current_val);
}

// ── Проверка загрузки Core перед симуляцией ──────────────────────────────
void Application::EnsureCoreLoaded() {
    if (sim_bridge_.isNetworkLoaded()) return;

    // IPC-режим: проверить что демон запущен, если нет — авто-запуск
    if (sim_bridge_.getTransport() == SimulationBridge::Transport::IPC) {
        if (!sim_bridge_.ipcBridge().isConnected()) {
            snprintf(status_text_, sizeof(status_text_), "Core daemon not connected, trying auto-start...");
            if (!tryAutoStartDaemon()) {
                snprintf(status_text_, sizeof(status_text_), "Core daemon not found. Install or start manually.");
                return;
            }
        }
        // Загружаем сеть на демон
        if (!model_.bion_filename.empty()) {
            if (!sim_bridge_.loadNetwork(model_.bion_filename.c_str())) {
                snprintf(status_text_, sizeof(status_text_), "Failed to load network on daemon");
                return;
            }
        } else {
            snprintf(status_text_, sizeof(status_text_), "No network to load");
            return;
        }
    } else {
        // STATIC-режим (без изменений)
        if (!model_.bion_filename.empty()) {
            sim_bridge_.loadNetwork(model_.bion_filename.c_str());
        }
    }
}

// ── Поиск бинарника демона в системе ─────────────────────────────────────
static std::string findDaemonBinary() {
    // 1. Системный путь (.deb установка)
    const char* system_paths[] = {
        "/usr/bin/biocore-daemon",
        "/usr/local/bin/biocore-daemon",
        "/opt/biocore/bin/biocore-daemon",
    };
    for (const char* p : system_paths) {
        if (access(p, X_OK) == 0) return p;
    }

    // 2. PATH (which biocore-daemon)
    FILE* which = popen("which biocore-daemon 2>/dev/null", "r");
    if (which) {
        char buf[512];
        if (fgets(buf, sizeof(buf), which)) {
            size_t len = strlen(buf);
            if (len > 0 && buf[len-1] == '\n') buf[len-1] = '\0';
            pclose(which);
            if (access(buf, X_OK) == 0) return buf;
        } else {
            pclose(which);
        }
    }

    // 3. Рядом с бинарником Studio (портабельная установка)
    char self_path[512];
    ssize_t n = readlink("/proc/self/exe", self_path, sizeof(self_path) - 1);
    if (n > 0) {
        self_path[n] = '\0';
        char* slash = strrchr(self_path, '/');
        if (slash) {
            *slash = '\0';
            std::string beside = std::string(self_path) + "/biocore-daemon";
            if (access(beside.c_str(), X_OK) == 0) return beside;
        }
    }

    // 4. Dev-сборка: {ResolveCorePath()}/build/biocore-daemon
    // (Application::ResolveCorePath() недоступна из static-функции, инлайн)
    return ""; // не найдено
}

// ── Авто-запуск демона (IPC-режим) ──────────────────────────────────────
bool Application::tryAutoStartDaemon() {
    // 0. Проверить, не запущен ли уже systemd-сервис или процесс
    // Если сокет уже существует и демон отвечает — просто подключаемся
    if (sim_bridge_.connectToDaemon()) {
        LOG("info", "[auto-daemon] Daemon already running, connected");
        return true;
    }

    // 1. Проверить systemd-сервис
    FILE* systemctl = popen("systemctl is-active biocore-daemon 2>/dev/null", "r");
    if (systemctl) {
        char status[64];
        if (fgets(status, sizeof(status), systemctl)) {
            if (strncmp(status, "active", 6) == 0 || strncmp(status, "activating", 10) == 0) {
                pclose(systemctl);
                // Сервис активен или активируется — ждём сокет и подключаемся
                LOG("info", "[auto-daemon] systemd service active, waiting for socket...");
                struct stat st;
                for (int i = 0; i < 40; i++) {
                    if (stat(sim_bridge_.ipcBridge().unix_path.c_str(), &st) == 0) break;
                    usleep(100000);
                }
                if (sim_bridge_.connectToDaemon()) {
                    LOG("info", "[auto-daemon] Connected to systemd daemon");
                    return true;
                }
            }
        }
        pclose(systemctl);
    }

    // 2. Найти бинарник
    std::string daemon_bin = findDaemonBinary();

    // 3. Dev-фолбек
    if (daemon_bin.empty()) {
        std::string core_path = ResolveCorePath();
        if (!core_path.empty()) {
            std::string dev_path = core_path + "/build/biocore-daemon";
            if (access(dev_path.c_str(), X_OK) == 0) daemon_bin = dev_path;
        }
    }

    if (daemon_bin.empty()) {
        LOG("info", "[auto-daemon] daemon binary not found in system paths");
        return false;
    }

    LOG("info", "[auto-daemon] Starting daemon: %s", daemon_bin.c_str());

    // Удалить старый сокет если есть
    std::string sock_path = sim_bridge_.ipcBridge().unix_path;
    unlink(sock_path.c_str());

    pid_t pid = fork();
    if (pid < 0) {
        LOG("info", "[auto-daemon] fork failed");
        return false;
    }

    if (pid == 0) {
        // Закрываем лишние fd
        for (int fd = 3; fd < 256; fd++) close(fd);
        execl(daemon_bin.c_str(), "biocore-daemon", "--config", "/etc/biocore/biocore.conf", nullptr);
        _exit(1);
    }

    // Ждём появления сокета (до 5 секунд)
    struct stat st;
    for (int i = 0; i < 100; i++) {
        if (stat(sock_path.c_str(), &st) == 0 && S_ISSOCK(st.st_mode)) {
            usleep(50000);
            break;
        }
        usleep(50000);
    }

    if (!sim_bridge_.connectToDaemon()) {
        LOG("info", "[auto-daemon] connect failed after start");
        kill(pid, SIGTERM);
        return false;
    }

    LOG("info", "[auto-daemon] Daemon started (pid=%d), connected", pid);
    return true;
}

// ── Обновление GUI из симуляции ──────────────────────────────────────────
void Application::UpdateGUIFromSimulation() {
    if (!sim_bridge_.isRunning()) return;

    // static — сохраняем capacity между кадрами, избегаем 192 MB×60fps переаллокаций
    static std::vector<SegmentSnapshot> liveSegments;
    static std::vector<SynapseSnapshot> liveSynapses;
    static size_t lastSegCount = 0;

    sim_bridge_.getSegmentsSnapshot(liveSegments);
    sim_bridge_.getSynapsesSnapshot(liveSynapses);

    // При смене сети — освобождаем static-буферы (swap-идиома гарантирует возврат памяти ОС).
    // Без этого capacity навсегда залипает на самой большой когда-либо загруженной сети.
    if (liveSegments.size() != lastSegCount) {
        lastSegCount = liveSegments.size();
        std::vector<SegmentSnapshot>().swap(liveSegments);
        std::vector<SynapseSnapshot>().swap(liveSynapses);
        sim_bridge_.getSegmentsSnapshot(liveSegments);
        sim_bridge_.getSynapsesSnapshot(liveSynapses);
    }

    // Диагностика: первые 3 значения V_m
    static int diag_count = 0;
    if (diag_count < 3 && !liveSegments.empty()) {
        LOG("info", "[UpdateGUI] V_m sample:"); fflush(stdout);
        for (size_t i = 0; i < std::min(liveSegments.size(), (size_t)5); i++)
            LOG("info", "[%zu]=%.1f", i, liveSegments[i].V_m);
        diag_count++;
    }

    // Обновление только динамических полей (V_m, ионы и т.д.),
    // сохраняя позиции и геометрию из модели (редактор)
    for (size_t i = 0; i < liveSegments.size() && i < model_.segments.size(); i++) {
        model_.segments[i].V_m = liveSegments[i].V_m;
        memcpy(model_.segments[i].intra_ions, liveSegments[i].intra_ions, sizeof(liveSegments[i].intra_ions));
        memcpy(model_.segments[i].neurotransmitters, liveSegments[i].neurotransmitters, sizeof(liveSegments[i].neurotransmitters));
        model_.segments[i].modifier_count = liveSegments[i].modifier_count;
        for (int j = 0; j < liveSegments[i].modifier_count; j++) {
            model_.segments[i].modifiers[j] = liveSegments[i].modifiers[j];
        }
    }
    // Синапсы — обновление только динамических полей (без полной копии вектора)
    for (size_t i = 0; i < liveSynapses.size() && i < model_.synapses.size(); i++) {
        model_.synapses[i].weight = liveSynapses[i].weight;
        model_.synapses[i].release_probability = liveSynapses[i].release_probability;
        model_.synapses[i].release_amount = liveSynapses[i].release_amount;
        model_.synapses[i].facilitation = liveSynapses[i].facilitation;
        model_.synapses[i].depression = liveSynapses[i].depression;
        model_.synapses[i].tau_clearance = liveSynapses[i].tau_clearance;
        model_.synapses[i].refractory = liveSynapses[i].refractory;
        model_.synapses[i].RRP = liveSynapses[i].RRP;
        model_.synapses[i].RRP_max = liveSynapses[i].RRP_max;
        memcpy(model_.synapses[i].cleft_nt, liveSynapses[i].cleft_nt,
               sizeof(liveSynapses[i].cleft_nt));
        model_.synapses[i].pre_autoreceptor_count = liveSynapses[i].pre_autoreceptor_count;
        for (int j = 0; j < liveSynapses[i].pre_autoreceptor_count; j++)
            model_.synapses[i].pre_autoreceptors[j] = liveSynapses[i].pre_autoreceptors[j];
        model_.synapses[i].post_receptor_count = liveSynapses[i].post_receptor_count;
        for (int j = 0; j < liveSynapses[i].post_receptor_count; j++)
            model_.synapses[i].post_receptors[j] = liveSynapses[i].post_receptors[j];
    }

    // Обновление истории для графиков
    size_t nSegs = model_.segments.size();
    if (segment_histories_.size() < nSegs) {
        segment_histories_.resize(nSegs);
    }
    uint32_t tick = sim_bridge_.getCurrentTick();
    model_.current_tick = tick;

    for (size_t i = 0; i < nSegs; i++) {
        segment_histories_[i].addDataPoint(
            tick,
            model_.segments[i].V_m,
            model_.segments[i].intra_ions[0],
            model_.segments[i].intra_ions[1],
            model_.segments[i].intra_ions[2],
            model_.segments[i].intra_ions[3]
        );
    }

    // Запись данных с пробов после обновления модели
    probe_manager_.onPostTick(model_);

    // Запись эксперимента
    if (experiment_manager_.isRecording()) {
        experiment_manager_.recordTick(model_, probe_manager_, tick);
    }

    // ── Шаг эмуляции (каждый симуляционный тик = 0.1ms) ──────────────
    if (last_emu_tick_ == 0) last_emu_tick_ = tick;
    float sim_dt_ms = (float)(tick - last_emu_tick_) * 0.1f;
    if (sim_dt_ms > 0.0f) {
        external_interface_.StepEmulations(sim_dt_ms, &model_);
        last_emu_tick_ = tick;
    }

    // ── Cell Parameters Panel callbacks ───────────────────────────────
    cell_params_panel_.on_get_nucleus = [this](uint32_t neuron_idx) -> NucleusSnapshot {
        NucleusSnapshot ns;
        ns.neuron_id = neuron_idx;
        // Запрашиваем данные ядра из Core через opaque API
        size_t nuc_size = core_nucleus_size();
        std::vector<uint8_t> buf(nuc_size);
        int ok = core_get_nucleus_snapshot(neuron_idx, buf.data());
        if (ok) {
            NucleusToSnapshot(buf.data(), ns);
        }
        return ns;
    };
    cell_params_panel_.on_get_neuron_count = [this](uint32_t) -> int {
        return (int)model_.neurons.size();
    };
    cell_params_panel_.on_set_interval = [this](uint32_t ticks) {
        core_set_consolidation_interval(ticks);
    };
    cell_params_panel_.on_get_interval = [this]() -> uint32_t {
        return core_get_consolidation_interval();
    };
    cell_params_panel_.on_get_pending = [this]() -> uint32_t {
        return (uint32_t)core_get_pending_consolidation_events();
    };
    cell_params_panel_.on_reset_genes = [this]() {
        sim_bridge_.resetGeneExpression();
    };
    cell_params_panel_.on_start_consolidation = [this]() {
        sim_bridge_.startConsolidation();
    };
    cell_params_panel_.on_stop_consolidation = [this]() {
        sim_bridge_.stopConsolidation();
    };
}

// ── Меню ─────────────────────────────────────────────────────────────────
void Application::RenderMenuBar() {
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu(TR("menu.file"))) {
            if (ImGui::MenuItem(TR("menu.file.new"), "Ctrl+N")) NewNetwork();
            if (ImGui::MenuItem(TR("menu.file.open_bion"), "Ctrl+O")) OpenNetwork();
            ImGui::Separator();
            if (ImGui::MenuItem(TR("dialog.save.save"), "Ctrl+S")) SaveNetwork();
            if (ImGui::MenuItem(TR("menu.file.save_as"), "Ctrl+Shift+S")) SaveNetworkAs();
            ImGui::Separator();
            if (current_file_.empty()) {
                ImGui::BeginDisabled();
                ImGui::MenuItem(TR("menu.file.checkpoint"), nullptr, false, false);
                ImGui::EndDisabled();
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                    ImGui::SetTooltip(TR("menu.file.checkpoint_tooltip"));
            } else if (ImGui::BeginMenu(TR("menu.file.checkpoint"))) {
                if (ImGui::MenuItem(TR("dialog.save.save"))) {
                    SaveCheckpoint();
                }
                bool has_cp = CheckpointExists();
                if (!has_cp) ImGui::BeginDisabled();
                if (ImGui::MenuItem(TR("settings.btn_load"))) {
                    LoadCheckpoint();
                }
                if (!has_cp) ImGui::EndDisabled();
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::BeginMenu(TR("menu.file.import"))) {
                if (ImGui::MenuItem(TR("menu.file.export.neuroml"))) {
                    char filename[512] = {};
                    std::string cmd = "zenity --file-selection --title="
                        + shell_escape(TR("dialog.import.neuroml_title"));
                    cmd += " --file-filter="
                        + shell_escape("NeuroML files (*.xml *.nml) | *.xml *.nml *.XML *.NML");
                    cmd += " 2>/dev/null";
                    FILE* f = popen(cmd.c_str(), "r");
                    if (f) {
                        if (fgets(filename, sizeof(filename), f)) {
                            size_t len = strlen(filename);
                            while (len > 0 && (filename[len-1] == '\n' || filename[len-1] == '\r'))
                                filename[--len] = '\0';
                            if (len > 0) {
                                model_ = NetworkModel{};
                                std::string err;
                                if (ImportNeuroML(filename, model_, err)) {
                                    snprintf(status_text_, sizeof(status_text_),
                                             TR("status.msg.neuroml_import_ok"),
                                             model_.segments.size(), model_.synapses.size());
                                    model_.dirty = true;
                                } else {
                                    snprintf(status_text_, sizeof(status_text_),
                                             TR("status.msg.neuroml_import_err"), err.c_str());
                                }
                            }
                        }
                        pclose(f);
                    }
                }
                if (ImGui::MenuItem(TR("menu.file.export.swc"))) {
                    char filename[512] = {};
                    std::string cmd = "zenity --file-selection --title="
                        + shell_escape(TR("dialog.import.swc_title"));
                    cmd += " --file-filter="
                        + shell_escape("SWC files (*.swc) | *.swc *.SWC");
                    cmd += " 2>/dev/null";
                    FILE* f = popen(cmd.c_str(), "r");
                    if (f) {
                        if (fgets(filename, sizeof(filename), f)) {
                            size_t len = strlen(filename);
                            while (len > 0 && (filename[len-1] == '\n' || filename[len-1] == '\r'))
                                filename[--len] = '\0';
                            if (len > 0) {
                                auto morph = swc_parse(filename);
                                if (!morph.points.empty()) {
                                    model_ = NetworkModel{};
                                    converter_.convertSwcToModel(model_, morph);
                                    snprintf(status_text_, sizeof(status_text_),
                                             TR("status.msg.swc_import_ok"), model_.segments.size());
                                    model_.dirty = true;
                                } else {
                                    snprintf(status_text_, sizeof(status_text_),
                                             TR("status.msg.swc_import_err"), morph.error_msg.c_str());
                                }
                            }
                        }
                        pclose(f);
                    }
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(TR("menu.file.export"))) {
                if (ImGui::MenuItem(TR("menu.file.export.neuroml"))) {
                    if (model_.segments.empty()) {
                        snprintf(status_text_, sizeof(status_text_), TR("status.msg.empty_export"));
                    } else {
                        char filename[512] = {};
                        std::string cmd = "zenity --file-selection --save --confirm-overwrite --title="
                            + shell_escape(TR("dialog.export.neuroml_title"));
                        cmd += " --file-filter=" + shell_escape("NeuroML files (*.nml) | *.nml *.xml");
                        cmd += " 2>/dev/null";
                        FILE* f = popen(cmd.c_str(), "r");
                        if (f) {
                            if (fgets(filename, sizeof(filename), f)) {
                                size_t len = strlen(filename);
                                while (len > 0 && (filename[len-1] == '\n' || filename[len-1] == '\r'))
                                    filename[--len] = '\0';
                                if (len > 0) {
                                    std::string err;
                                    if (ExportNeuroML(model_, filename, err))
                                        snprintf(status_text_, sizeof(status_text_), TR("status.msg.neuroml_export_ok"), filename);
                                    else
                                        snprintf(status_text_, sizeof(status_text_), TR("status.msg.neuroml_export_err"), err.c_str());
                                }
                            }
                            pclose(f);
                        }
                    }
                }
                if (ImGui::MenuItem(TR("menu.file.export.swc"))) {
                    if (model_.segments.empty()) {
                        snprintf(status_text_, sizeof(status_text_), TR("status.msg.empty_export"));
                    } else {
                        char filename[512] = {};
                        std::string cmd = "zenity --file-selection --save --confirm-overwrite --title="
                            + shell_escape(TR("dialog.export.swc_title"));
                        cmd += " --file-filter=" + shell_escape("SWC files (*.swc) | *.swc");
                        cmd += " 2>/dev/null";
                        FILE* f = popen(cmd.c_str(), "r");
                        if (f) {
                            if (fgets(filename, sizeof(filename), f)) {
                                size_t len = strlen(filename);
                                while (len > 0 && (filename[len-1] == '\n' || filename[len-1] == '\r'))
                                    filename[--len] = '\0';
                                if (len > 0) {
                                    std::string err;
                                    if (ExportSWC(model_, filename, err))
                                        snprintf(status_text_, sizeof(status_text_), TR("status.msg.swc_export_ok"), filename);
                                    else
                                        snprintf(status_text_, sizeof(status_text_), TR("status.msg.swc_export_err"), err.c_str());
                                }
                            }
                            pclose(f);
                        }
                    }
                }
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(TR("menu.file.exit"), "Alt+F4")) {
                if (MaybeSave()) glfwSetWindowShouldClose(window_, GLFW_TRUE);
                else pending_action_ = PendingAction::Close;
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu(TR("menu.edit"))) {
            if (ImGui::MenuItem(TR("menu.edit.undo"), "Ctrl+Z", false, !undo_stack_.empty())) {
                performUndo();
            }
            if (ImGui::MenuItem(TR("panel.experiment.repeat"), "Ctrl+Y", false, !redo_stack_.empty())) {
                performRedo();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(TR("menu.edit.copy"), "Ctrl+C", false, model_.selected_id != 0)) {
                copySelected();
            }
            if (ImGui::MenuItem(TR("menu.edit.paste"), "Ctrl+V", false, clipboard_type_ != ClipboardType::None)) {
                pasteSelected();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(TR("panel.experiment.delete"), "Del", false, model_.selected_id != 0)) {
                pushUndo();
                if (model_.selected_id) {
                    property_panel_.on_delete_segment(model_.selected_id);
                }
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu(TR("menu.view"))) {
            // ── Структурный режим (сброс всех визуализаций) ────────────
            bool structural = !model_.show_vm_heatmap
                           && !model_.show_ions[0] && !model_.show_ions[1]
                           && !model_.show_ions[2] && !model_.show_ions[3];
            bool any_nt = false;
            for (int i = 0; i < NT_COUNT; i++) if (model_.show_nts[i]) any_nt = true;
            structural = structural && !any_nt;

            if (ImGui::RadioButton(TR("data.visual_mode.structural"), structural)) {
                model_.visual_mode = VisualMode::VIS_STRUCTURAL;
                model_.show_vm_heatmap = false;
                for (int i = 0; i < ION_COUNT; i++) model_.show_ions[i] = false;
                for (int i = 0; i < NT_COUNT; i++) model_.show_nts[i] = false;
            }

            ImGui::Separator();
            ImGui::TextUnformatted(TR("menu.view.histology_label"));

            if (ImGui::RadioButton(TR("menu.view.histology.actual"),
                    model_.histology_mode == HistologyMode::HISTO_ACTUAL)) {
                model_.histology_mode = HistologyMode::HISTO_ACTUAL;
            }
            if (ImGui::RadioButton(TR("menu.view.histology.minimalistic"),
                    model_.histology_mode == HistologyMode::HISTO_MINIMALISTIC)) {
                model_.histology_mode = HistologyMode::HISTO_MINIMALISTIC;
            }
            if (ImGui::RadioButton(TR("menu.view.histology.biological"),
                    model_.histology_mode == HistologyMode::HISTO_BIOLOGICAL)) {
                model_.histology_mode = HistologyMode::HISTO_BIOLOGICAL;
            }

            ImGui::Separator();

            if (ImGui::MenuItem(TR("menu.view.virtual_histology"), nullptr, histo_cfg_.active)) {
                histo_cfg_.active = !histo_cfg_.active;
            }

            ImGui::Separator();

            if (ImGui::Checkbox(TR("data.visual_mode.vm_heatmap"), &model_.show_vm_heatmap)) {
                if (model_.show_vm_heatmap) {
                    for (int i = 0; i < ION_COUNT; i++) model_.show_ions[i] = false;
                    for (int i = 0; i < NT_COUNT; i++) model_.show_nts[i] = false;
                }
            }

            // ── Плотность модификатора ──────────────────────────────
            bool mod_density = (model_.visual_mode == VisualMode::VIS_MODIFIER_DENSITY);
            if (ImGui::RadioButton("Плотность модификатора", mod_density)) {
                model_.visual_mode = VisualMode::VIS_MODIFIER_DENSITY;
                model_.show_vm_heatmap = false;
                for (int i = 0; i < ION_COUNT; i++) model_.show_ions[i] = false;
                for (int i = 0; i < NT_COUNT; i++) model_.show_nts[i] = false;
            }
            if (mod_density) {
                ImGui::SameLine();
                ImGui::SetNextItemWidth(200);
                static int mod_combo = 0;
                static bool names_init = false;
                static const char* mod_names[MOD_TYPE_COUNT];
                if (!names_init) {
                    for (int i = 0; i < MOD_TYPE_COUNT; i++) mod_names[i] = ModifierName(static_cast<ModifierType>(i));
                    names_init = true;
                }
                if (ImGui::Combo("##modsel", &mod_combo, mod_names, MOD_TYPE_COUNT))
                    model_.heatmap_modifier_type = (uint8_t)mod_combo;
            }

            ImGui::Separator();
            ImGui::TextUnformatted(TR("menu.view.ion_concentration"));

            for (int i = 0; i < ION_COUNT; i++) {
                Color c = IonBaseColor(i);
                ImVec4 col(c.r, c.g, c.b, 1.0f);
                ImGui::PushStyleColor(ImGuiCol_Text, col);
                bool changed = ImGui::Checkbox(IonName(i), &model_.show_ions[i]);
                ImGui::PopStyleColor();
                if (changed) {
                    model_.show_vm_heatmap = false;
                    for (int j = 0; j < NT_COUNT; j++) model_.show_nts[j] = false;
                }
            }

            ImGui::Separator();
            ImGui::TextUnformatted(TR("menu.view.nt_concentration"));

            for (int i = 0; i < NT_COUNT; i++) {
                Color c = NtBaseColor(i);
                ImVec4 col(c.r, c.g, c.b, 1.0f);
                ImGui::PushStyleColor(ImGuiCol_Text, col);
                bool changed = ImGui::Checkbox(NeurotransmitterName(i), &model_.show_nts[i]);
                ImGui::PopStyleColor();
                if (changed) {
                    model_.show_vm_heatmap = false;
                    for (int j = 0; j < ION_COUNT; j++) model_.show_ions[j] = false;
                }
            }

            ImGui::Separator();
            ImGui::Checkbox(TR("menu.view.wireframe"), &model_.show_wireframe);
            ImGui::Checkbox(TR("menu.view.grid"), &model_.show_grid);
            ImGui::MenuItem(TR("menu.view.smooth_joints"), nullptr, &model_.show_smooth_joints);
            if (ImGui::MenuItem(TR("menu.view.reset_camera"))) {
                viewport_.Camera() = CameraState{};
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu(TR("settings.simulation_header"))) {
            // ── Управление ──────────────────────────────────────────
            if (!sim_bridge_.isRunning()) {
                if (ImGui::MenuItem(TR("menu.simulation.start"))) {
                    pending_sim_start_ = true;
                }
            } else {
                const char* pause_label = sim_bridge_.isPaused() ? TR("menu.simulation.resume") : TR("menu.simulation.pause");
                if (ImGui::MenuItem(pause_label)) {
                    sim_bridge_.pause();
                    model_.paused = sim_bridge_.isPaused();
                }
                if (ImGui::MenuItem(TR("menu.simulation.stop"))) {
                    sim_bridge_.stop();
                    model_.simulating = false;
                    model_.paused = false;
                    model_.current_tick = 0;
                    // Авто-сохранение / пакетный повтор
                    if (batch_.active) {
                        pending_batch_next_ = true;
                    } else if (auto_save_experiment_ && experiment_manager_.isRecording()) {
                        experiment_manager_.stopRecording();
                        auto_save_experiment_ = false;
                        LaunchZenitySave();
                    }
                }
            }
            bool step_ok = !sim_bridge_.isRunning() || sim_bridge_.isPaused();
            if (ImGui::MenuItem(TR("menu.simulation.step"), nullptr, false, step_ok)) {
                sim_bridge_.step();
                UpdateGUIFromSimulation();
            }
            ImGui::Separator();

            // ── Скорость ───────────────────────────────────────────
            if (ImGui::BeginMenu(TR("menu.simulation.speed_menu"))) {
                const char* speeds[] = {TR("menu.simulation.speed_2x"), TR("menu.simulation.speed_1x"), TR("menu.simulation.speed_2tps"), TR("menu.simulation.speed_1tps"), TR("menu.simulation.speed_1t2s"), TR("menu.simulation.speed_1t5s")};
                float hz = sim_bridge_.getSpeedHz();
                int cur;
                if (hz > 0.0f) {
                    if (hz >= 2.0f) cur = 2; else if (hz >= 1.0f) cur = 3;
                    else if (hz >= 0.5f) cur = 4; else cur = 5;
                } else {
                    float m = sim_bridge_.getSpeedMultiplier();
                    cur = (m >= 2.0f) ? 0 : 1;
                }
                for (int i = 0; i < 6; i++) {
                    if (ImGui::RadioButton(speeds[i], cur == i)) {
                        switch (i) {
                            case 0: sim_bridge_.setSpeedMultiplier(2.0f); break;
                            case 1: sim_bridge_.setSpeedMultiplier(1.0f); break;
                            case 2: sim_bridge_.setSpeedHz(2.0f); break;
                            case 3: sim_bridge_.setSpeedHz(1.0f); break;
                            case 4: sim_bridge_.setSpeedHz(0.5f); break;
                            case 5: sim_bridge_.setSpeedHz(0.2f); break;
                        }
                        settings_.set_int(SettingsManager::KEY_SIM_SPEED, cur);
                    }
                }
                ImGui::EndMenu();
            }

            // ── Бэкенд CPU/GPU ─────────────────────────────────────
            if (sim_bridge_.isGpuAvailable() && ImGui::BeginMenu(TR("menu.simulation.backend"))) {
                auto cur = sim_bridge_.getBackend();
                bool is_cpu = (cur == SimulationBridge::Backend::CPU);
                if (ImGui::MenuItem("CPU", nullptr, &is_cpu)) {
                    sim_bridge_.setBackendAsync(SimulationBridge::Backend::CPU);
                    settings_.set_int(SettingsManager::KEY_SIM_BACKEND, 0);
                    UpdateGUIFromSimulation();
                    snprintf(status_text_, sizeof(status_text_), "%s", TR("status.msg.backend_switched_cpu"));
                }
                if (sim_bridge_.isIntelAvailable()) {
                    bool is_intel = (cur == SimulationBridge::Backend::GPU_INTEL);
                    if (ImGui::MenuItem("GPU Intel (oneAPI)", nullptr, &is_intel)) {
                        sim_bridge_.setBackendAsync(SimulationBridge::Backend::GPU_INTEL);
                        settings_.set_int(SettingsManager::KEY_SIM_BACKEND, 1);
                        UpdateGUIFromSimulation();
                        snprintf(status_text_, sizeof(status_text_), "%s", TR("status.msg.backend_switched_intel"));
                    }
                }
                if (sim_bridge_.isCudaAvailable()) {
                    bool is_cuda = (cur == SimulationBridge::Backend::GPU_CUDA);
                    if (ImGui::MenuItem("GPU NVIDIA (CUDA)", nullptr, &is_cuda)) {
                        sim_bridge_.setBackendAsync(SimulationBridge::Backend::GPU_CUDA);
                        settings_.set_int(SettingsManager::KEY_SIM_BACKEND, 2);
                        UpdateGUIFromSimulation();
                        snprintf(status_text_, sizeof(status_text_), "%s", TR("status.msg.backend_switched_cuda"));
                    }
                }
                ImGui::EndMenu();
            }
            ImGui::Separator();

            if (ImGui::MenuItem(TR("menu.simulation.reset"))) {
                sim_bridge_.reset();
                UpdateGUIFromSimulation();
                for (auto& h : segment_histories_) h.clear();
                snprintf(status_text_, sizeof(status_text_), TR("status.msg.sim_reset"));
            }
            ImGui::Separator();
            if (ImGui::MenuItem(TR("toolbar.stimulus"))) {
                stimulus_dialog_.open = true;
            }

            // ── Информация ─────────────────────────────────────────
            ImGui::Separator();
            model_.current_tick = sim_bridge_.getCurrentTick();
            ImGui::TextDisabled(TR("toolbar.tick"), model_.current_tick);

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu(TR("menu.laboratory"))) {
            // ── Инструменты ──────────────────────────────────────────
            if (ImGui::BeginMenu(TR("menu.laboratory.tools"))) {
                ImGui::MenuItem(TR("panel.probe.title"), nullptr, &show_probe_panel_);
                ImGui::MenuItem(TR("panel.probe.graph_title"), nullptr, &show_probe_graph_);
                ImGui::MenuItem(TR("panel.detection.title"), nullptr, &show_detection_panel_);
                ImGui::EndMenu();
            }
            // ── Эксперименты ─────────────────────────────────────────
            if (ImGui::BeginMenu(TR("menu.laboratory.experiment_menu"))) {
                ImGui::MenuItem(TR("menu.laboratory.experiment.overview"), nullptr, &show_experiment_panel_);
                if (ImGui::MenuItem(TR("menu.laboratory.experiment.start_recording"), nullptr, false,
                        !experiment_manager_.isRecording())) {
                    experiment_panel_.show_new_experiment_dialog_ = true;
                    experiment_panel_.AutoDetectCellType(model_);
                }
                if (experiment_manager_.isRecording()) {
                    const char* pause_label = experiment_manager_.isPaused()
                        ? TR("menu.laboratory.video.resume") : TR("menu.laboratory.experiment.pause_recording");
                    if (ImGui::MenuItem(pause_label)) {
                        if (experiment_manager_.isPaused())
                            experiment_manager_.resumeRecording();
                        else
                            experiment_manager_.pauseRecording();
                    }
                }
                if (ImGui::MenuItem(TR("menu.laboratory.video.stop"), nullptr, false,
                        experiment_manager_.isRecording())) {
                    experiment_manager_.stopRecording();
                    if (!experiment_manager_.activeExperiment().empty()) {
                        LaunchZenitySave();
                    }
                }
                ImGui::Separator();
                if (ImGui::MenuItem(TR("panel.experiment.player_title"), nullptr, &show_experiment_player_,
                        experiment_player_.IsLoaded())) {
                    if (!show_experiment_player_ && experiment_player_.IsLoaded()) {
                        experiment_player_.Unload();
                    }
                }
                ImGui::EndMenu();
            }
            // ── Видео ─────────────────────────────────────────────────
            if (ImGui::BeginMenu(TR("menu.laboratory.video_menu"))) {
                bool rec = viewport_recorder_.IsRecording();
                bool paused = viewport_recorder_.IsPaused();
                if (ImGui::MenuItem(TR("menu.laboratory.video.start"), nullptr, false, !rec)) {
                    char path[512];
                    const char* dir = settings_.get(settings_.KEY_VIDEO_OUTPUT_DIR, "~/Видео/MindCopy");
                    snprintf(path, sizeof(path), "%s/tadpole_%ld.avi", dir, (long)time(nullptr));
                    viewport_recorder_.StartRecording(path, 1280, 720, 30.0f, RecordFormat::AVI_MJPEG);
                }
                if (rec && ImGui::MenuItem(paused ? TR("menu.laboratory.video.resume") : TR("status.paused"))) {
                    if (paused) viewport_recorder_.Resume();
                    else viewport_recorder_.Pause();
                }
                if (ImGui::MenuItem(TR("menu.laboratory.video.stop"), nullptr, false, rec))
                    viewport_recorder_.StopRecording();
                ImGui::Separator();
                static int rec_fmt = 1;
                ImGui::RadioButton(TR("menu.laboratory.video.avi_uncompressed"), &rec_fmt, 0);
                ImGui::RadioButton(TR("menu.laboratory.video.avi_mjpeg"), &rec_fmt, 1);
                if (rec_fmt != (int)viewport_recorder_.Format()) {
                }
                ImGui::EndMenu();
            }
            // ── Шаблоны экспериментов + авто-детекция ────────────────
            auto apply_template = [this](const char* name, auto build_fn) {
                pushUndo();
                model_ = NetworkModel{};
                model_.bion_mode = BION_MODE_BIOLOGICAL;
                template_has_detection_ = false;
                build_fn();
                ::SaveNetwork(model_, "network.bion");
                model_.bion_filename = "network.bion";
                probe_manager_.onModelChanged(model_);
                viewport_.FitCameraToModel(model_);
                model_.dirty = true;
                // Авто-верификация модификаторов
                verify_ok_ = verify_template_modifiers(model_, template_verify_type_,
                                                       verify_report_, sizeof(verify_report_));
                if (template_has_detection_ && template_detection_.output_segment_id) {
                    // Авто-проб на выходном сегменте
                    Probe p; p.type = ProbeType::ELECTRODE;
                    p.id = (uint32_t)model_.probes.size() + 1;
                    p.segment_id = template_detection_.output_segment_id;
                    const char* lbl = template_detection_.probe_label
                                      ? template_detection_.probe_label : "Detector";
                    strncpy(p.label, lbl, 31); p.label[31] = '\0';
                    p.record_vm = true;
                    p.color[0] = 0.2f; p.color[1] = 1.0f; p.color[2] = 0.2f;
                    model_.probes.push_back(p);
                    probe_manager_.onModelChanged(model_);
                }
                rebuild_neuron_tree(model_);
                snprintf(status_text_, sizeof(status_text_), "%s | %s",
                         name, verify_ok_ ? "Модификаторы: OK" : verify_report_);
            };
            if (ImGui::BeginMenu(TR("panel.experiment.title"))) {
#if 0
                // ──────────────────────────────────────────────────────────
                // Эти 4 эксперимента перенесены в формат .bexp (рецепты).
                // Код НЕ УДАЛЯТЬ — он используется для генерации сетей.
                // Эксперименты доступны как .bexp файлы в examples/experiments/graduate/:
                //   motion_detection.bexp + README
                //   direction_selective.bexp + README
                //   stdp_ltp.bexp + README
                //   stdp_ltd.bexp + README
                // Загрузить: Эксперимент → Загрузить → выбрать .bexp
                // ──────────────────────────────────────────────────────────
                if (ImGui::MenuItem("1. Детектор движения (лагер. торможение)")) {
                    apply_template("Детектор движения", [this]() {
                        template_verify_type_ = 1;
                        uint32_t out_id = build_motion_detection_network(model_, &template_detection_);
                        model_.selected_id = out_id;
                        template_has_detection_ = true;
                    });
                }
                if (ImGui::MenuItem("2. Селектор направления (delay-line)")) {
                    apply_template("Селектор направления", [this]() {
                        template_verify_type_ = 2;
                        uint32_t out_id = build_direction_selective_network(model_, &template_detection_);
                        model_.selected_id = out_id;
                        template_has_detection_ = true;
                    });
                }
                if (ImGui::MenuItem("3. STDP LTP (Hebb-обучение)")) {
                    apply_template("STDP LTP", [this]() {
                        template_verify_type_ = 3;
                        uint32_t pre_id, post_id, syn_id;
                        build_stdp_ltp_network(model_, pre_id, post_id, syn_id, &template_detection_);
                        model_.selected_id = post_id;
                        template_has_detection_ = true;
                    });
                }
                if (ImGui::MenuItem("4. STDP LTD (анти-Hebb)")) {
                    apply_template("STDP LTD", [this]() {
                        template_verify_type_ = 4;
                        uint32_t pre_id, post_id, syn_id;
                        build_stdp_ltd_network(model_, pre_id, post_id, syn_id, &template_detection_);
                        model_.selected_id = post_id;
                        template_has_detection_ = true;
                    });
                }
#endif
                // Вместо них: загрузите .bexp файл через Меню → Эксперимент → Загрузить
                ImGui::MenuItem("📁 .bexp эксперименты в examples/experiments/", nullptr, false, false);
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(TR("panel.cell_library.title"), nullptr, &cell_library_.show)) {}
            if (ImGui::BeginMenu(TR("menu.laboratory.test_subjects"))) {
                if (ImGui::MenuItem(TR("panel.test_subjects.title"), nullptr, &show_test_subjects_)) {
                    if (show_test_subjects_) test_subjects_panel_.show_tadpole_panel = true;
                }
                ImGui::EndMenu();
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu(TR("menu.window"))) {
            ImGui::MenuItem(TR("panel.network_tree.title"), nullptr, &show_network_tree_);
            ImGui::MenuItem(TR("panel.build.title"), nullptr, &show_build_panel_);
            ImGui::MenuItem(TR("panel.properties.title"), nullptr, &show_property_panel_);
            ImGui::MenuItem(TR("panel.cell_params.title"), nullptr, &show_cell_params_);
            ImGui::Separator();
            ImGui::MenuItem(TR("panel.plot.title"), nullptr, &show_plot_window_);
            ImGui::MenuItem(TR("menu.window.text_log"), nullptr, &show_text_log_);
            ImGui::MenuItem(TR("menu.window.sycl_console"), nullptr, &show_sycl_console_);
            ImGui::MenuItem(TR("panel.external_interfaces.title"), nullptr, &show_external_interfaces_);
            ImGui::MenuItem(TR("menu.window.converter"), nullptr, &show_converter_);
            ImGui::MenuItem("Оркестратор", nullptr, &show_orch_panel_);
            ImGui::MenuItem("Облачное хранилище", nullptr, &show_cloud_panel_);
            if (ImGui::MenuItem(TR("menu.help.updates"))) {
                if (update_checker_.HasCredentials()) {
                    update_checker_.StartBackgroundCheck();
                }
                update_dialog_.show_ = true;
            }
            if (ImGui::MenuItem("Лицензия")) {
                license_dlg_.show_ = true;
            }
            if (ImGui::MenuItem("Право собственности")) {
                show_ownership_ = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem(TR("menu.window.settings"))) {
                show_settings_ = true;
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu(TR("panel.converter.help"))) {
            if (ImGui::MenuItem(TR("menu.help.reference"))) {
                reference_panel_.Show();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(TR("menu.help.about"))) {
                show_about_ = true;
            }
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }
}

// ── Тулбар ───────────────────────────────────────────────────────────────
void Application::RenderToolbar() {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x, vp->Pos.y + ImGui::GetFrameHeight()));
    ImGui::SetNextWindowSize(ImVec2(vp->Size.x, 36));
    ImGui::Begin("##toolbar", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar |
                 ImGuiWindowFlags_NoResize);

    if (!sim_bridge_.isRunning()) {
        if (ImGui::Button(TR("menu.simulation.start"))) {
            pending_sim_start_ = true;
            model_.paused = false;
        }
    } else {
        if (sim_bridge_.isPaused()) {
            if (ImGui::Button(TR("menu.simulation.resume"))) sim_bridge_.pause();
        } else {
            if (ImGui::Button(TR("menu.simulation.pause"))) sim_bridge_.pause();
        }
        ImGui::SameLine();
        if (ImGui::Button(TR("menu.simulation.stop"))) {
            sim_bridge_.stop();
            UpdateGUIFromSimulation();
            model_.simulating = false;
            model_.paused = false;
            model_.current_tick = 0;
            // Авто-сохранение / пакетный повтор
            if (batch_.active) {
                pending_batch_next_ = true;
            } else if (auto_save_experiment_ && experiment_manager_.isRecording()) {
                experiment_manager_.stopRecording();
                auto_save_experiment_ = false;
                LaunchZenitySave();
            }
        }
    }
    ImGui::SameLine();
    if (ImGui::Button(TR("menu.simulation.step"))) {
        sim_bridge_.step();
        UpdateGUIFromSimulation();
    }
    ImGui::SameLine();
    if (ImGui::Button("↺ Сброс")) {
        sim_bridge_.reset();
        UpdateGUIFromSimulation();
        for (auto& h : segment_histories_) h.clear();
    }

    ImGui::SameLine();
    ImGui::Separator();
    ImGui::SameLine();

    const char* speeds[] = {TR("menu.simulation.speed_2x"), TR("menu.simulation.speed_1x"), TR("menu.simulation.speed_2tps"), TR("menu.simulation.speed_1tps"), TR("menu.simulation.speed_1t2s"), TR("menu.simulation.speed_1t5s")};
    // Синхронизация: читаем фактическую скорость из симуляции
    int currentSpeed;
    float hz = sim_bridge_.getSpeedHz();
    if (hz > 0.0f) {
        if (hz >= 2.0f) currentSpeed = 2; else if (hz >= 1.0f) currentSpeed = 3;
        else if (hz >= 0.5f) currentSpeed = 4; else currentSpeed = 5;
    } else {
        float m = sim_bridge_.getSpeedMultiplier();
        currentSpeed = (m >= 2.0f) ? 0 : 1;
    }
    ImGui::SetNextItemWidth(100);
    if (ImGui::Combo(TR("toolbar.speed_combo"), &currentSpeed, speeds, 6)) {
        switch (currentSpeed) {
            case 0: sim_bridge_.setSpeedMultiplier(2.0f); break;
            case 1: sim_bridge_.setSpeedMultiplier(1.0f); break;
            case 2: sim_bridge_.setSpeedHz(2.0f);        break;
            case 3: sim_bridge_.setSpeedHz(1.0f);        break;
            case 4: sim_bridge_.setSpeedHz(0.5f);        break;
            case 5: sim_bridge_.setSpeedHz(0.2f);        break;
        }
        settings_.set_int(SettingsManager::KEY_SIM_SPEED, currentSpeed);
    }

    ImGui::SameLine();
    // ── Индикатор BIO/MIX (библиотеки модификаторов) ─────────────────
    {
        bool has_user = model_.has_arbitrary_formulas;
        ImVec4 ind_color = has_user ? ImVec4(0.1f, 0.3f, 0.6f, 1.0f)   // синий — есть usr-модификаторы
                                    : ImVec4(0.1f, 0.5f, 0.1f, 1.0f);  // зелёный — только био
        ImGui::TextColored(ind_color, "%s", has_user ? "MIX" : "BIO");
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip(has_user
                ? "Смешанный: есть пользовательские модификаторы (usr_*).\nБиологические работают как база, пользовательские — поверх."
                : TR("toolbar.bio_tooltip"));
        }
    }

    ImGui::SameLine();
    ImGui::Separator();
    ImGui::SameLine();

    // ── Кнопка переключения CPU/GPU (асинхронная, фоновая загрузка) ──
    if (sim_bridge_.isGpuAvailable() && sim_bridge_.isGpuInitDone()) {
        auto cur = sim_bridge_.getBackend();
        bool has_intel = sim_bridge_.isIntelAvailable();
        bool has_cuda  = sim_bridge_.isCudaAvailable();
        int gpu_n = sim_bridge_.gpuEntryCount();
        bool has_multi = (gpu_n > 1);
        // GPU All доступен также через оркестратор (≥2 GPU в кластере)
        // Оркестратор регистрирует ноду со всеми GPU — если подключён, GPU доступны.
        // getGpus() может быть пустым сразу после connect (poll ещё не отработал).
        bool orch_available = orch_panel_.isConnected();
        // Предупреждение если GPU < 2 (но кнопка GPU_ALL доступна)
        bool orch_gpus_ok = orch_panel_.getGpus().size() >= 2;
        bool can_gpu_all = has_multi || orch_available;
        bool switching = sim_bridge_.isBackendSwitchPending();

        ImVec4 btn_color;
        const char* label;
        const char* tooltip;
        SimulationBridge::Backend next;

        if (switching) {
            float pulse = (sinf(ImGui::GetTime() * 5.0f) + 1.0f) * 0.5f;
            btn_color = ImVec4(0.55f + pulse * 0.2f, 0.45f + pulse * 0.15f, 0.05f, 1.0f);
            label = "...";
            tooltip = nullptr;
            next = sim_bridge_.getPendingBackend();
        } else {
            switch (cur) {
                case SimulationBridge::Backend::GPU_INTEL:
                    btn_color = ImVec4(0.0f, 0.4f, 0.8f, 1.0f);
                    label = "GPU Intel";
                    tooltip = has_intel ? "Intel GPU — icpx/oneAPI"
                         : "Intel GPU НЕ НАЙДЕН! Используется CPU";
                    next = has_cuda ? SimulationBridge::Backend::GPU_CUDA
                         : can_gpu_all ? SimulationBridge::Backend::GPU_ALL
                         : SimulationBridge::Backend::CPU;
                    break;
                case SimulationBridge::Backend::GPU_CUDA:
                    btn_color = ImVec4(0.0f, 0.55f, 0.15f, 1.0f);
                    label = "GPU NVIDIA";
                    tooltip = has_cuda ? "NVIDIA GPU — nvcc/CUDA sm_75"
                         : "NVIDIA GPU НЕ НАЙДЕН! Используется CPU";
                    next = can_gpu_all ? SimulationBridge::Backend::GPU_ALL
                         : SimulationBridge::Backend::CPU;
                    break;
                case SimulationBridge::Backend::GPU_ALL:
                    btn_color = ImVec4(0.45f, 0.0f, 0.65f, 1.0f);
                    label = "GPU All";
                    if (orch_available)
                        tooltip = "Оркестратор: оба GPU параллельно";
                    else if (has_multi)
                        tooltip = "Все GPU последовательно\n(c) Оркестратор не подключён — нет параллельности";
                    else
                        tooltip = "GPU ALL недоступен:\n- Нет нескольких GPU\n- Оркестратор не подключён";
                    next = SimulationBridge::Backend::CPU;
                    break;
                default:  // CPU
                    btn_color = ImVec4(0.28f, 0.28f, 0.28f, 1.0f);
                    label = "CPU";
                    tooltip = "CPU — GCC (всегда доступен)";
                    next = has_intel ? SimulationBridge::Backend::GPU_INTEL
                         : has_cuda  ? SimulationBridge::Backend::GPU_CUDA
                         : SimulationBridge::Backend::CPU;
                    break;
            }
        }

        ImGui::PushStyleColor(ImGuiCol_Button, btn_color);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(btn_color.x*1.2f, btn_color.y*1.2f, btn_color.z*1.2f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(btn_color.x*0.8f, btn_color.y*0.8f, btn_color.z*0.8f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

        bool sim_active = sim_bridge_.isRunning();
        if (ImGui::Button(label)) {
            if (sim_active) {
                snprintf(status_text_, sizeof(status_text_), "Остановите симуляцию перед сменой бекенда");
            } else if (!switching) {
                // GPU All через оркестратор — отправляем задачу на кластер
                if (next == SimulationBridge::Backend::GPU_ALL && orch_panel_.isConnected()
                    && orch_panel_.getGpus().size() >= 2) {
                    // Экспортировать текущую сеть во временный файл
                    std::string tmp_bion = "/tmp/orch_task_" + std::to_string(time(nullptr)) + ".bion";
                    if (::SaveNetwork(model_, tmp_bion.c_str())) {
                        uint32_t task_id = 0;
                        std::string err;
                        std::string params = "{\"duration_ticks\":50000}";
                        if (orch_panel_.launchExperiment(tmp_bion.c_str(), params.c_str(), 0, task_id, err)) {
                            snprintf(status_text_, sizeof(status_text_),
                                "GPU All: задача #%u отправлена в оркестратор", task_id);
                        } else {
                            snprintf(status_text_, sizeof(status_text_),
                                "GPU All: ошибка — %s", err.c_str());
                        }
                    } else {
                        snprintf(status_text_, sizeof(status_text_), "GPU All: не удалось сохранить сеть");
                    }
                } else {
                    // Локальный путь
                    int save_val = 0;
                    switch (next) {
                        case SimulationBridge::Backend::GPU_INTEL: save_val = 1; break;
                        case SimulationBridge::Backend::GPU_CUDA:  save_val = 2; break;
                        case SimulationBridge::Backend::GPU_ALL:   save_val = 3; break;
                        default: save_val = 0; break;
                    }
                    settings_.set_int(SettingsManager::KEY_SIM_BACKEND, save_val);
                    snprintf(status_text_, sizeof(status_text_), "Переключение на %s...", SimulationBridge::backendName(next));
                    sim_bridge_.setBackendAsync(next);
                }
            }
        }
        ImGui::PopStyleColor(4);

        if (ImGui::IsItemHovered() && !switching) {
            if (sim_active)
                ImGui::SetTooltip("Остановите симуляцию перед сменой бекенда");
            else
                ImGui::SetTooltip("%s\nСледующий: %s", tooltip, SimulationBridge::backendName(next));
        }
    } else if (sim_bridge_.isGpuAvailable()) {
        // GPU найдены, но инициализация ещё не завершена — показываем загрузку
        float pulse = (sinf(ImGui::GetTime() * 3.0f) + 1.0f) * 0.5f;
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.5f, 0.2f + pulse * 0.3f, 1.0f));
        ImGui::Text("GPU...");
        ImGui::PopStyleColor();
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Обнаружение GPU...\nПожалуйста, подождите.");
    } else {
        // GPU недоступен — показываем серую кнопку CPU
        if (sim_bridge_.isGpuInitPending()) {
            float pulse = (sinf(ImGui::GetTime() * 3.0f) + 1.0f) * 0.5f;
            ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.2f + pulse*0.3f, 1.0f), "GPU?...");
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Поиск GPU-бекендов...");
        } else {
            ImGui::TextDisabled("CPU");
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("GPU-бэкенд недоступен.\n"
                                  "Соберите libbiocore_gpu_backend_intel.so (icpx) и/или\n"
                                  "libbiocore_gpu_backend_cuda.so (nvcc)\n"
                                  "и поместите рядом с бинарником.");
        }
    }

    ImGui::SameLine();
    model_.current_tick = sim_bridge_.getCurrentTick();
    ImGui::Text(TR("toolbar.tick"), model_.current_tick);

    ImGui::SameLine();
    if (ImGui::Button(TR("toolbar.stimulus"))) {
        stimulus_dialog_.open = true;
    }

    ImGui::End();
}

// ── Статус-бар ───────────────────────────────────────────────────────────
void Application::RenderStatusBar() {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x, vp->Pos.y + vp->Size.y - 28));
    ImGui::SetNextWindowSize(ImVec2(vp->Size.x, 28));

    ImGui::Begin("##StatusBar", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar |
                 ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoBringToFrontOnFocus);

    const char* status;
    if (loading_network_ || pending_action_ == PendingAction::Open || pending_sim_start_) {
        status = TR("status.loading");
    } else if (sim_bridge_.isRunning()) {
        status = sim_bridge_.isPaused() ? TR("status.paused") : TR("settings.simulation_header");
    } else {
        status = TR("status.ready");
    }

    const char* mix_label = model_.has_arbitrary_formulas ? "MIX" : "BIO";
    const char* backend_label = SimulationBridge::backendName(sim_bridge_.getBackend());
    const char* dirty_mark = model_.dirty ? " *" : "";

    const char* core_ver = core_version_from_file_[0] ? core_version_from_file_
                                                       : core_version_string();

    const char* sdk_ver = sdk_version_from_file_[0] ? sdk_version_from_file_ : "-";

    if (loading_network_ || pending_action_ == PendingAction::Open) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.3f, 1.0f, 0.3f, 1.0f));
        ImGui::Text(TR("status.format_loading"),
                    studio_version_, core_ver, sdk_ver,
                    status, backend_label, mix_label,
                    pending_open_path_[0] ? pending_open_path_ : "...",
                    model_.current_tick, ImGui::GetIO().Framerate, status_text_);
        ImGui::PopStyleColor();
    } else {
        ImGui::Text(TR("status.format"),
                    studio_version_, core_ver, sdk_ver,
                    status, backend_label, mix_label,
                    model_.bion_filename.empty() ? TR("status.new_network") : model_.bion_filename.c_str(),
                    dirty_mark, model_.current_tick, ImGui::GetIO().Framerate, status_text_);
    }

    // Индикатор лицензии
    ImGui::SameLine();
    auto licState = license_mgr_.GetState();
    if (licState == LicenseState::Active) {
        int dl = license_mgr_.DaysLeft();
        if (dl < 0) {
            ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f), "[LIC:OK]");
        } else if (dl <= 30) {
            ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.3f, 1.0f), "[LIC:%dд]", dl);
        } else {
            ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f), "[LIC:OK]");
        }
    } else if (licState == LicenseState::Expired || licState == LicenseState::Revoked) {
        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "[LIC:!]");
    } else {
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "[LIC:--]");
    }
    if (ImGui::IsItemClicked()) {
        license_dlg_.show_ = true;
    }

    // Индикатор подключения к Core
    ImGui::SameLine();
    auto transport = sim_bridge_.getTransport();
    if (transport == SimulationBridge::Transport::STATIC) {
        ImGui::TextColored(ImVec4(0.3f, 0.8f, 0.3f, 1.0f), "[Core:local]");
    } else if (transport == SimulationBridge::Transport::IPC && sim_bridge_.ipcBridge().isConnected()) {
        auto t = sim_bridge_.ipcBridge().transport();
        if (t == IpcClient::Transport::UNIX)
            ImGui::TextColored(ImVec4(0.3f, 0.5f, 0.8f, 1.0f), "[Core:unix]");
        else if (t == IpcClient::Transport::TCP)
            ImGui::TextColored(ImVec4(0.8f, 0.6f, 0.2f, 1.0f), "[Core:tcp]");
    } else if (transport == SimulationBridge::Transport::IPC) {
        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "[Core:off]");
    }

    ImGui::End();
}

// ── Основной layout ──────────────────────────────────────────────────────
void Application::RenderMainLayout() {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    float menu_h = ImGui::GetFrameHeight();
    float toolbar_h = 36;
    float top_y = vp->Pos.y + menu_h + toolbar_h;
    float bottom_h = 28;  // Статус-бар
    float panel_h = vp->Size.y - top_y - bottom_h;

    const float left_w = 260;
    const float right_w = 340;
    bool show_left = show_network_tree_ || show_build_panel_;
    float actual_left_w = show_left ? left_w : 0;
    float actual_right_w = show_property_panel_ ? right_w : 0;

    // Левая панель (верх): дерево иерархии
    if (show_network_tree_) {
        float nt_h = show_build_panel_ ? panel_h * 0.55f : panel_h;
        ImGui::SetNextWindowPos(ImVec2(vp->Pos.x, top_y));
        ImGui::SetNextWindowSize(ImVec2(left_w, nt_h));
        network_tree_.Render(model_);
    }

    // Левая панель (низ): панель сборки
    if (show_build_panel_) {
        float bp_top = show_network_tree_ ? top_y + panel_h * 0.55f : top_y;
        float bp_h = show_network_tree_ ? panel_h * 0.45f : panel_h;
        ImGui::SetNextWindowPos(ImVec2(vp->Pos.x, bp_top));
        ImGui::SetNextWindowSize(ImVec2(left_w, bp_h));
        build_panel_.Render(model_);
    }

    // Правая панель: свойства
    if (show_property_panel_) {
        ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x - right_w, top_y));
        ImGui::SetNextWindowSize(ImVec2(right_w, panel_h));
        property_panel_.Render(model_);
    }

    // Центральная область: 3D Viewport
    float center_x = vp->Pos.x + actual_left_w;
    float center_w = vp->Size.x - actual_left_w - actual_right_w;
    ImGui::SetNextWindowPos(ImVec2(center_x, top_y));
    ImGui::SetNextWindowSize(ImVec2(center_w, panel_h));

    ImGui::Begin(TR("app.viewport.title"), nullptr,
                 ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImVec2 vp_size = ImGui::GetContentRegionAvail();
    if (vp_size.x > 0 && vp_size.y > 0) {
        // V_m уже обновлён в UpdateGUIFromSimulation() (вызывается перед рендером).
        // Дублирующий getSegmentsSnapshot удалён — утечка 192 MB/кадр исправлена.

        // Live-обновление V_m из кадров воспроизведения эксперимента
        if (experiment_player_.IsLoaded() && experiment_player_.IsPlaying()) {
            const auto& exp_data = experiment_player_.GetData();
            uint32_t frame_idx = experiment_player_.GetCurrentFrame();
            const float* f = exp_data.frame_data(frame_idx);
            if (f && exp_data.frame_stride > 1) {
                uint32_t off = 1; // пропускаем tick
                for (const auto& probe : exp_data.probes) {
                    if (off >= exp_data.frame_stride) break;
                    if (probe.record_vm) {
                        float V_m = f[off++];
                        auto* seg = model_.find_segment(probe.segment_id);
                        if (seg) seg->V_m = V_m;
                    }
                    // Пропускаем ионные каналы этого проба
                    for (int i = 0; i < ION_COUNT; i++)
                        if (probe.record_ions[i] && off < exp_data.frame_stride) off++;
                }
            }
        }

        bool live_activity = sim_bridge_.isRunning()
                          || (experiment_player_.IsLoaded() && experiment_player_.IsPlaying());
        viewport_.Render(model_, (int)vp_size.x, (int)vp_size.y, live_activity, &histo_cfg_);

        // ── Захват кадра для записи видео ──────────────────────────
        if (viewport_recorder_.IsRecording() && !viewport_recorder_.IsPaused()) {
            int vw = (int)vp_size.x, vh = (int)vp_size.y;
            if (vw > 0 && vh > 0) {
                auto& cap_buf = viewport_recorder_.capture_buf();
                cap_buf.resize((size_t)vw * vh * 3);
                if (viewport_.CapturePixels(vw, vh, cap_buf.data())) {
                    float sim_time = sim_bridge_.getCurrentTick() * 0.0001f;
                    viewport_recorder_.CaptureFrame(cap_buf.data(), vw, vh, sim_time);
                }
            }
        }

        // Сохраняем V_m → prev_V_m для dV/dt на следующем кадре
        if (live_activity) {
            for (auto& seg : model_.segments)
                seg.prev_V_m = seg.V_m;
        }

        // Клавиатурные сокращения в области viewport
        if (ImGui::IsItemHovered()) {
            if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_A)) {
                if (!model_.segments.empty()) {
                    model_.selected_id = model_.segments[0].id;
                }
            }
            if (ImGui::IsKeyPressed(ImGuiKey_F)) {
                auto* seg = model_.find_segment(model_.selected_id);
                if (seg) {
                    viewport_.Camera().target_x = seg->position.x + seg->direction.x * seg->length * 0.5f;
                    viewport_.Camera().target_y = seg->position.y + seg->direction.y * seg->length * 0.5f;
                    viewport_.Camera().target_z = seg->position.z + seg->direction.z * seg->length * 0.5f;
                }
            }
        }
    }
    ImGui::End();
}

// ── Действия с файлами ───────────────────────────────────────────────────
void Application::NewNetwork() {
    if (!MaybeSave()) { pending_action_ = PendingAction::New; return; }

    sim_bridge_.stop();
    model_ = NetworkModel{};
    model_.bion_mode = BION_MODE_BIOLOGICAL;
    current_file_.clear();
    model_.bion_filename.clear();
    model_.dirty = false;
    segment_histories_.clear();
    probe_manager_.onModelChanged(model_);
    snprintf(status_text_, sizeof(status_text_), TR("status.msg.new_network"));
}

static std::string g_last_file;  // полный путь последнего открытого файла

static std::string shell_escape(const std::string& s) {
    std::string r = "'";
    for (char c : s) {
        if (c == '\'') r += "'\\''";
        else r += c;
    }
    r += '\'';
    return r;
}

static bool NativeFileDialog(char* out, size_t out_size) {
    std::string cmd = "zenity --file-selection --title="
        + shell_escape(TR("dialog.open.title"));
    // --filename с полным путём к файлу: GTK открывает верную папку и
    // предвыделяет файл; с путём-директорией GTK интерпретирует последний
    // компонент как имя файла и уходит на папку выше.
    if (!g_last_file.empty()) {
        cmd += " --filename=" + shell_escape(g_last_file);
    }
    cmd += " --file-filter=" + shell_escape("BION files (*.bion) | *.bion *.BION");
    cmd += " 2>/dev/null";
    LOG("info", "NativeFileDialog: cmd=%s", cmd.c_str());
    FILE* f = popen(cmd.c_str(), "r");
    if (!f) return false;
    bool ok = false;
    if (fgets(out, static_cast<int>(out_size), f)) {
        size_t len = strlen(out);
        while (len > 0 && (out[len-1] == '\n' || out[len-1] == '\r')) out[--len] = '\0';
        ok = (len > 0);
        if (ok) {
            g_last_file = out;
            LOG("info", "NativeFileDialog: saved last_file=%s", g_last_file.c_str());
        }
    }
    int rc = pclose(f);
    LOG("info", "NativeFileDialog: result=%d ok=%d out=%s", rc, (int)ok, ok ? out : "(none)");
    return ok;
}

void Application::OpenNetwork() {
    LOG("info", "OpenNetwork: opening file dialog");
    char filename[512] = {};
    if (NativeFileDialog(filename, sizeof(filename))) {
        LOG("info", "OpenNetwork: selected '%s'", filename);
        if (!MaybeSave()) {
            strncpy(pending_open_path_, filename, sizeof(pending_open_path_) - 1);
            pending_action_ = PendingAction::Open;
            return;
        }
        // Отложенная загрузка — чтобы не блокировать GUI
        strncpy(pending_open_path_, filename, sizeof(pending_open_path_) - 1);
        pending_action_ = PendingAction::Open;
        return;
    }
    LOG("info", "OpenNetwork: fallback to text dialog");
    show_open_dialog_ = true;
}

// ── Загрузка файла .bion по указанному пути ─────────────────────────────
void Application::OpenFile(const char* path, bool force) {
    LOG("info", "OpenFile: path='%s'", path ? path : "(null)");
    if (!path || !path[0]) {
        snprintf(status_text_, sizeof(status_text_), "Укажите имя файла");
        return;
    }

    if (!MaybeSave()) {
        strncpy(pending_open_path_, path, sizeof(pending_open_path_) - 1);
        pending_action_ = PendingAction::Open;
        return;
    }

    // Предварительная проверка заголовка (для версии)
    BionNetworkHeader header;
    int check = studio_check_bion(path, &header);
    if (check != 0) {
        LOG("error", "OpenFile: studio_check_bion failed code=%d", check);
        snprintf(status_text_, sizeof(status_text_),
                 TR("status.msg.file_not_found"), check);
        return;
    }
    LOG("info", "OpenFile: magic=0x%08X ver=%u segs=%u conns=%u syns=%u neurons=%u",
        header.magic, header.version, header.num_segments,
        header.num_intra_connections, header.num_synapses, header.num_neurons);

    if (header.magic != BION_MAGIC) {
        LOG("error", "OpenFile: bad magic");
        snprintf(status_text_, sizeof(status_text_),
                 TR("status.msg.bad_magic"),
                 header.magic, BION_MAGIC);
        return;
    }

    if (!force && header.version != BION_VERSION) {
        if (header.version < BION_VERSION_MIN || header.version > BION_VERSION_MAX) {
            snprintf(status_text_, sizeof(status_text_),
                     TR("status.msg.unsupported_version"), header.version, BION_VERSION_MIN, BION_VERSION_MAX);
            return;
        }
        LOG("warn", "OpenFile: version mismatch (file=%d expected=%d)", header.version, BION_VERSION);
        import_dialog_.active = true;
        import_dialog_.filename = path;
        import_dialog_.file_version = header.version;
        import_dialog_.expected_version = BION_VERSION;
        return;
    }

    // Валидация структуры
    if (header.num_segments == 0 || header.num_segments > 500000) {
        LOG("error", "OpenFile: bad segment count %u", header.num_segments);
        snprintf(status_text_, sizeof(status_text_),
                 TR("status.msg.invalid_bion_segments"),
                 header.num_segments);
        return;
    }
    if (header.num_intra_connections > 1000000) {
        LOG("error", "OpenFile: too many connections %u", header.num_intra_connections);
        snprintf(status_text_, sizeof(status_text_),
                 "Некорректный .bion: connections=%u (макс. 1000000)",
                 header.num_intra_connections);
        return;
    }

    // Загрузка в модель (сегменты, соединения, синапсы, нейроны)
    std::string err;
    NetworkModel new_model;
    if (studio_load_bion(path, &new_model, err) != 0) {
        LOG("error", "OpenFile: studio_load_bion failed: %s", err.c_str());
        snprintf(status_text_, sizeof(status_text_),
                 "Ошибка загрузки: %s", err.c_str());
        return;
    }
    LOG("info", "OpenFile: studio_load_bion OK — %zu segs, %zu conns, %zu syns",
        new_model.segments.size(), new_model.connections.size(), new_model.synapses.size());

    // Обновляем модель ДО моста — чтобы 3D viewport показал сеть
    // даже если симуляционный бридж не сможет загрузить файл
    {
        bool saved_hm = model_.show_vm_heatmap, saved_net = model_.show_network;
        VisualMode saved_vis = model_.visual_mode;
        HistologyMode saved_hist = model_.histology_mode;
        float saved_step = model_.activity_step_mv;
        ActivitySource saved_src = model_.activity_source;
        model_ = std::move(new_model);
        model_.show_vm_heatmap = saved_hm; model_.show_network = saved_net;
        model_.visual_mode = saved_vis; model_.histology_mode = saved_hist;
        model_.activity_step_mv = saved_step; model_.activity_source = saved_src;
    }
    current_file_ = path;
    model_.bion_filename = path;
    model_.dirty = false;
    settings_.set(SettingsManager::KEY_LAST_FILE, path);
    settings_.save();
    model_.selected_id = model_.segments.empty() ? 0 : model_.segments[0].id;
    rebuild_neuron_tree(model_);
    segment_histories_.clear();
    probe_manager_.onModelChanged(model_);

    // Авто-фит камеры под всю модель
    viewport_.FitCameraToModel(model_);

    // Загрузка в симуляционный бридж (модель уже отображается)
    if (!sim_bridge_.loadNetwork(path)) {
        LOG("error", "OpenFile: sim_bridge_.loadNetwork FAILED (model displayed, sim unavailable)");
        snprintf(status_text_, sizeof(status_text_),
                 "Загружено: %s (сегментов: %u) — симуляция недоступна", path, header.num_segments);
        return;
    }
    LOG("info", "OpenFile: bridge loaded OK");

    snprintf(status_text_, sizeof(status_text_),
             TR("status.msg.file_loaded"),
             path, header.num_segments, header.num_intra_connections, header.num_synapses);
}

void Application::SaveNetwork() {
    if (current_file_.empty()) {
        SaveNetworkAs();
        return;
    }
    if (studio_save_bion(current_file_.c_str(), &model_) == 0) {
        model_.bion_filename = current_file_;
        model_.dirty = false;
        snprintf(status_text_, sizeof(status_text_), "Сохранено: %s", current_file_.c_str());
    } else {
        snprintf(status_text_, sizeof(status_text_), "Ошибка сохранения!");
    }
}

void Application::SaveNetworkAs() {
    char filename[512] = {};
    std::string cmd = "zenity --file-selection --save --confirm-overwrite --title="
        + shell_escape("Сохранить .bion")
        + " --file-filter=" + shell_escape("BION files (*.bion) | *.bion");
    if (!current_file_.empty()) {
        cmd += " --filename=" + shell_escape(current_file_);
    }
    cmd += " 2>/dev/null";
    FILE* f = popen(cmd.c_str(), "r");
    if (f) {
        if (fgets(filename, sizeof(filename), f)) {
            size_t len = strlen(filename);
            while (len > 0 && (filename[len-1] == '\n' || filename[len-1] == '\r'))
                filename[--len] = '\0';
        }
        pclose(f);
    }
    if (filename[0] == '\0') {
        snprintf(filename, sizeof(filename), "network.bion");
    }
    current_file_ = filename;
    if (studio_save_bion(current_file_.c_str(), &model_) == 0) {
        model_.bion_filename = current_file_;
        model_.dirty = false;
        settings_.set(SettingsManager::KEY_LAST_FILE, current_file_.c_str());
        settings_.save();
        snprintf(status_text_, sizeof(status_text_), "Сохранено как: %s", current_file_.c_str());
    }
}

// ── Чекпоинты ───────────────────────────────────────────────────────────

std::string Application::GetCheckpointDir() const {
    if (current_file_.empty()) return "";
    size_t pos = current_file_.find_last_of("/\\");
    if (pos == std::string::npos) return "checkpoint/";
    return current_file_.substr(0, pos + 1) + "checkpoint/";
}

std::string Application::CheckpointBaseName() const {
    std::string base = current_file_;
    size_t pos = base.find_last_of("/\\");
    if (pos != std::string::npos) base = base.substr(pos + 1);
    pos = base.rfind(".bion");
    if (pos != std::string::npos && pos == base.size() - 5)
        base = base.substr(0, pos);
    return base;
}

bool Application::CheckpointExists() const {
    if (current_file_.empty()) return false;
    std::string dir = GetCheckpointDir();
    std::string prefix = CheckpointBaseName() + "_tick";
    DIR* d = opendir(dir.c_str());
    if (!d) return false;
    bool found = false;
    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
        if (strncmp(ent->d_name, prefix.c_str(), prefix.size()) == 0) {
            found = true;
            break;
        }
    }
    closedir(d);
    return found;
}

std::string Application::FindCheckpointPath() const {
    std::string dir = GetCheckpointDir();
    std::string prefix = CheckpointBaseName() + "_tick";
    DIR* d = opendir(dir.c_str());
    if (!d) return "";
    std::string found;
    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
        if (strncmp(ent->d_name, prefix.c_str(), prefix.size()) == 0) {
            found = std::string(dir) + ent->d_name;
            break;
        }
    }
    closedir(d);
    return found;
}

bool Application::ParseCheckpointTick(const std::string& path, uint32_t& tick) const {
    size_t pos = path.rfind("_tick");
    if (pos == std::string::npos) return false;
    std::string rest = path.substr(pos + 5);
    size_t end = rest.rfind(".bion");
    if (end != std::string::npos) rest = rest.substr(0, end);
    tick = (uint32_t)strtoul(rest.c_str(), nullptr, 10);
    return tick > 0;
}

std::string Application::MakeCheckpointPath() const {
    std::string dir = GetCheckpointDir();
    std::string base = CheckpointBaseName();
    char buf[512];
    snprintf(buf, sizeof(buf), "%s%s_tick%u.bion",
             dir.c_str(), base.c_str(), model_.current_tick);
    return std::string(buf);
}

void Application::SaveCheckpoint() {
    std::string dir = GetCheckpointDir();
    mkdir(dir.c_str(), 0755);
    checkpoint_tick_ = model_.current_tick;
    checkpoint_filename_ = MakeCheckpointPath();
    sim_bridge_.saveCheckpoint(checkpoint_filename_.c_str());
    snprintf(status_text_, sizeof(status_text_),
             "Чекпоинт сохранён: %s (тик %u)",
             checkpoint_filename_.c_str(), checkpoint_tick_);
}

void Application::LoadCheckpoint() {
    std::string cp_path = FindCheckpointPath();
    if (cp_path.empty()) {
        snprintf(status_text_, sizeof(status_text_),
                 "Чекпоинт не найден для текущей сети");
        return;
    }
    uint32_t restore_tick = 0;
    if (!ParseCheckpointTick(cp_path, restore_tick)) {
        snprintf(status_text_, sizeof(status_text_),
                 "Ошибка: не удалось определить тик из имени чекпоинта");
        return;
    }

    // Останавливаем симуляцию перед загрузкой
    if (model_.simulating) {
        sim_bridge_.stop();
        model_.simulating = false;
        model_.paused = false;
    }

    // Загружаем чекпоинт через OpenFile (загружает и модель, и бридж)
    OpenFile(cp_path.c_str());

    // Восстанавливаем счётчик тиков
    model_.current_tick = restore_tick;
    sim_bridge_.setTickCounter(restore_tick);
    checkpoint_tick_ = restore_tick;
    checkpoint_filename_ = cp_path;

    snprintf(status_text_, sizeof(status_text_),
             "Чекпоинт загружен: тик %u", restore_tick);
}

bool Application::MaybeSave() {
    if (!model_.dirty) return true;
    show_save_dialog_ = true;
    return false;
}

void Application::ExecutePendingAction() {
    switch (pending_action_) {
    case PendingAction::New:
        sim_bridge_.stop();
        model_ = NetworkModel{};
        model_.bion_mode = BION_MODE_BIOLOGICAL;
        current_file_.clear();
        model_.bion_filename.clear();
        model_.dirty = false;
        segment_histories_.clear();
        probe_manager_.onModelChanged(model_);
        snprintf(status_text_, sizeof(status_text_), TR("status.msg.new_network"));
        break;
    case PendingAction::Open:
        snprintf(status_text_, sizeof(status_text_), "Загрузка %s...", pending_open_path_);
        loading_network_ = true;
        OpenFile(pending_open_path_);
        loading_network_ = false;
        break;
    case PendingAction::Close:
        glfwSetWindowShouldClose(window_, GLFW_TRUE);
        break;
    case PendingAction::None:
        break;
    }
    pending_action_ = PendingAction::None;
}

// ── Справка ────────────────────────────────────────────────────────────────

void Application::ShowHelpForModifier(int type_id) {
    reference_panel_.ShowModifier(type_id);
}

// ── Диалог настроек ──────────────────────────────────────────────────────
void Application::RenderSettingsDialog() {
    if (!show_settings_) return;

    ImGui::SetNextWindowSize(ImVec2(540, 560), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(TR("settings.title"), &show_settings_)) {
        return;
    }

    ImGui::TextUnformatted(TR("settings.paths"));
    ImGui::Separator();

    // Путь к ядру (Core)
    static char core_path_buf[512];
    bool core_auto = false;
    {
        const char* val = settings_.get(SettingsManager::KEY_CORE_PATH, "");
        if (!val || !val[0]) {
            std::string resolved = ResolveCorePath();
            strncpy(core_path_buf, resolved.c_str(), sizeof(core_path_buf) - 1);
            core_path_buf[sizeof(core_path_buf) - 1] = '\0';
            core_auto = true;
        } else {
            strncpy(core_path_buf, val, sizeof(core_path_buf) - 1);
        }
    }
    ImGui::TextUnformatted(TR("settings.core_path_label"));
    ImGui::SetNextItemWidth(-1);
    if (core_auto) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
    }
    if (ImGui::InputText("##core_path", core_path_buf, sizeof(core_path_buf))) {
        settings_.set(SettingsManager::KEY_CORE_PATH, core_path_buf);
    }
    if (core_auto) {
        ImGui::PopStyleColor();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Корневая директория BioNeuronCore.\n"
                          "Ядро линкуется статически (libbiocore_gcc.a).\n"
                          "Путь используется для VERSION, плагинов, утилит.\n"
                          "Если оставить пустым — автоопределение от бинарника:\n"
                          "  {бинарник}/../../BioNeuronCore\n"
                          "Серым показан авто-путь (не сохранён в конфиг).");
    }

    // Путь к плагинам
    static char plugins_path_buf[512];
    bool plugins_auto = false;
    {
        const char* val = settings_.get(SettingsManager::KEY_PLUGINS_PATH, "");
        if (!val || !val[0]) {
            // Автоопределение: показываем результирующий путь
            std::string resolved = ResolvePluginsPath();
            strncpy(plugins_path_buf, resolved.c_str(), sizeof(plugins_path_buf) - 1);
            plugins_path_buf[sizeof(plugins_path_buf) - 1] = '\0';
            plugins_auto = true;
        } else {
            strncpy(plugins_path_buf, val, sizeof(plugins_path_buf) - 1);
        }
    }
    ImGui::TextUnformatted(TR("settings.plugins_path_label"));
    ImGui::SetNextItemWidth(-1);
    if (plugins_auto) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
    }
    if (ImGui::InputText("##plugins_path", plugins_path_buf, sizeof(plugins_path_buf))) {
        settings_.set(SettingsManager::KEY_PLUGINS_PATH, plugins_path_buf);
    }
    if (plugins_auto) {
        ImGui::PopStyleColor();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Директория с .so и .desc файлами плагинов.\n"
                          "Если оставить пустым — автоопределение:\n"
                          "  {core_path}/plugins/\n"
                          "Серым показан авто-путь (не сохранён в конфиг).");
    }

    // Путь к утилитам
    static char utils_path_buf[512];
    {
        const char* val = settings_.get(SettingsManager::KEY_UTILITIES_PATH,
                                        SettingsManager::DEFAULT_UTILITIES_PATH);
        strncpy(utils_path_buf, val, sizeof(utils_path_buf) - 1);
    }
    ImGui::TextUnformatted(TR("settings.utils_path_label"));
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##utils_path", utils_path_buf, sizeof(utils_path_buf))) {
        settings_.set(SettingsManager::KEY_UTILITIES_PATH, utils_path_buf);
    }

    // Путь к SDK
    static char sdk_path_buf[512];
    bool sdk_auto = false;
    {
        const char* val = settings_.get(SettingsManager::KEY_SDK_PATH, "");
        if (!val || !val[0]) {
            std::string resolved = ResolveSdkPath();
            strncpy(sdk_path_buf, resolved.c_str(), sizeof(sdk_path_buf) - 1);
            sdk_path_buf[sizeof(sdk_path_buf) - 1] = '\0';
            sdk_auto = true;
        } else {
            strncpy(sdk_path_buf, val, sizeof(sdk_path_buf) - 1);
        }
    }
    ImGui::TextUnformatted(TR("settings.sdk_path_label"));
    ImGui::SetNextItemWidth(-1);
    if (sdk_auto) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
    }
    if (ImGui::InputText("##sdk_path", sdk_path_buf, sizeof(sdk_path_buf))) {
        settings_.set(SettingsManager::KEY_SDK_PATH, sdk_path_buf);
    }
    if (sdk_auto) {
        ImGui::PopStyleColor();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Путь к BioNeuronSDK (plugin-devkit.h, biocore-gen-dispatch.py).\n"
                          "Нужен для кнопки «Пересобрать dispatch» и VERSION.\n"
                          "Если оставить пустым — автоопределение от бинарника:\n"
                          "  {бинарник}/../../BioNeuronSDK\n"
                          "Серым показан авто-путь (не сохранён в конфиг).");
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextUnformatted(TR("settings.simulation_header"));
    ImGui::Separator();

    // Скорость по умолчанию
    {
        int spd = settings_.get_int(SettingsManager::KEY_SIM_SPEED, 1);
        const char* speeds[] = {TR("menu.simulation.speed_2x"), TR("menu.simulation.speed_1x"), TR("menu.simulation.speed_2tps"), TR("menu.simulation.speed_1tps"), TR("menu.simulation.speed_1t2s"), TR("menu.simulation.speed_1t5s")};
        ImGui::TextUnformatted(TR("settings.default_speed_label"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120);
        if (ImGui::Combo("##sim_speed", &spd, speeds, 6)) {
            settings_.set_int(SettingsManager::KEY_SIM_SPEED, spd);
        }
    }

    // Бэкенд по умолчанию
    {
        int backend_val = settings_.get_int(SettingsManager::KEY_SIM_BACKEND, 0);
        const char* items[4];
        int item_vals[4];
        int n = 0;
        items[n] = "CPU"; item_vals[n] = 0; n++;
        if (sim_bridge_.isIntelAvailable()) { items[n] = "GPU Intel (oneAPI)"; item_vals[n] = 1; n++; }
        if (sim_bridge_.isCudaAvailable())  { items[n] = "GPU NVIDIA (CUDA)"; item_vals[n] = 2; n++; }
        if (sim_bridge_.isGpuAvailable())   { items[n] = "All available GPUs"; item_vals[n] = 3; n++; }
        int combo_idx = 0;
        for (int i = 0; i < n; i++) if (item_vals[i] == backend_val) { combo_idx = i; break; }
        ImGui::TextUnformatted(TR("settings.default_backend_label"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(200);
        if (ImGui::Combo("##sim_backend", &combo_idx, items, n)) {
            int val = item_vals[combo_idx];
            settings_.set_int(SettingsManager::KEY_SIM_BACKEND, val);
            // Асинхронное применение
            SimulationBridge::Backend bk;
            switch (val) {
                case 3:  bk = sim_bridge_.isIntelAvailable() ? SimulationBridge::Backend::GPU_INTEL : (sim_bridge_.isCudaAvailable() ? SimulationBridge::Backend::GPU_CUDA : SimulationBridge::Backend::CPU); break;
                case 2:  bk = SimulationBridge::Backend::GPU_CUDA; break;
                case 1:  bk = SimulationBridge::Backend::GPU_INTEL; break;
                default: bk = SimulationBridge::Backend::CPU; break;
            }
            sim_bridge_.setBackendAsync(bk);
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextUnformatted("Core Connection");
    ImGui::Separator();

    // Транспорт: STATIC / Unix / TCP
    std::string conn_str = settings_.get(SettingsManager::KEY_CORE_CONNECTION, "static");
    {
        static const char* conn_modes[] = {"Static Link (local)", "Unix Socket (local)", "TCP (remote)"};
        int conn_val = 0;
        if (conn_str == "unix") conn_val = 1;
        else if (conn_str == "tcp") conn_val = 2;

        ImGui::TextUnformatted("Transport:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(200);
        if (ImGui::Combo("##core_connection", &conn_val, conn_modes, 3)) {
            settings_.set(SettingsManager::KEY_CORE_CONNECTION,
                          conn_val == 1 ? "unix" : (conn_val == 2 ? "tcp" : "static"));
            if (conn_val == 0) {
                sim_bridge_.setTransport(SimulationBridge::Transport::STATIC);
            } else {
                sim_bridge_.setTransport(SimulationBridge::Transport::IPC);
            }
        }
    }

    // Unix socket path
    if (conn_str == "unix") {
        char unix_buf[256];
        std::string upath = settings_.get(SettingsManager::KEY_CORE_UNIX_PATH, "/tmp/biocore.sock");
        strncpy(unix_buf, upath.c_str(), sizeof(unix_buf) - 1);
        unix_buf[sizeof(unix_buf) - 1] = '\0';
        ImGui::TextUnformatted("Socket path:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(250);
        if (ImGui::InputText("##unix_path", unix_buf, sizeof(unix_buf))) {
            settings_.set(SettingsManager::KEY_CORE_UNIX_PATH, unix_buf);
        }
    }

    // TCP host + port
    if (conn_str == "tcp") {
        char host_buf[128];
        std::string host = settings_.get(SettingsManager::KEY_CORE_TCP_HOST, "127.0.0.1");
        strncpy(host_buf, host.c_str(), sizeof(host_buf) - 1);
        host_buf[sizeof(host_buf) - 1] = '\0';
        ImGui::TextUnformatted("Host:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(150);
        if (ImGui::InputText("##tcp_host", host_buf, sizeof(host_buf))) {
            settings_.set(SettingsManager::KEY_CORE_TCP_HOST, host_buf);
        }

        int port = settings_.get_int(SettingsManager::KEY_CORE_TCP_PORT, 9876);
        ImGui::SameLine();
        ImGui::TextUnformatted("Port:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(80);
        if (ImGui::InputInt("##tcp_port", &port)) {
            settings_.set_int(SettingsManager::KEY_CORE_TCP_PORT, port);
        }
    }

    // Connect/Disconnect button for IPC mode
    if (conn_str != "static") {
        if (sim_bridge_.ipcBridge().isConnected()) {
            ImGui::TextColored(ImVec4(0.3f, 0.8f, 0.3f, 1.0f), "Connected");
            ImGui::SameLine();
            if (ImGui::Button("Disconnect")) {
                sim_bridge_.ipcBridge().disconnect();
            }
        } else {
            ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "Disconnected");
            ImGui::SameLine();
            if (ImGui::Button("Connect")) {
                sim_bridge_.connectToDaemon();
            }
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextUnformatted(TR("settings.plugins_header"));
    ImGui::Separator();

    // Статистика загруженных плагинов
    int plugin_count = core_plugin_count();
    ImGui::Text(TR("settings.plugins.loaded_count"), plugin_count);

    if (plugin_count > 0) {
        ImGui::TextUnformatted(TR("settings.plugins.list_header"));
        ImGui::Indent(16.0f);
        for (int i = 0; i < plugin_count; i++) {
            const char* name = core_plugin_name(i);
            int mod_count = core_plugin_modifier_count(i);
            bool is_open = ImGui::TreeNodeEx((const void*)(intptr_t)i,
                                             ImGuiTreeNodeFlags_SpanFullWidth,
                                             "%s (%d модиф.)", name ? name : "?", mod_count);
            if (is_open) {
                for (int j = 0; j < mod_count; j++) {
                    uint8_t mid = core_plugin_modifier_id(i, j);
                    const char* mname = core_plugin_modifier_name(i, j);
                    const char* mcat  = core_plugin_modifier_category(i, j);
                    ImGui::BulletText("[%u] %s (%s)", mid, mname ? mname : "?", mcat ? mcat : "?");
                }
                ImGui::TreePop();
            }
        }
        ImGui::Unindent(16.0f);
    } else {
        ImGui::TextDisabled(TR("settings.plugins.no_plugins"));
    }

    ImGui::Spacing();

    // Кнопка «Пересобрать dispatch»
    if (ImGui::Button(TR("settings.rebuild_dispatch"))) {
        std::string sdk_resolved = ResolveSdkPath();
        std::string core_resolved = ResolveCorePath();
        std::string plugins_resolved = ResolvePluginsPath();

        char cmd[2048];
        snprintf(cmd, sizeof(cmd),
                 "python3 \"%s/src/biocore-gen-dispatch.py\" "
                 "\"%s\" "
                 "-o \"%s/src/dispatch_generated.cpp\" 2>&1",
                 sdk_resolved.c_str(), plugins_resolved.c_str(), core_resolved.c_str());

        // Проверяем существование скрипта
        char script_path[512];
        snprintf(script_path, sizeof(script_path),
                 "%s/src/biocore-gen-dispatch.py", sdk_resolved.c_str());

        FILE* test = fopen(script_path, "r");
        if (!test) {
            int path_len = (int)strlen(script_path);
            int prefix_len = 25;  // "SDK не найден: ... ..."
            if (path_len > (int)sizeof(status_text_) - prefix_len - 30) {
                path_len = (int)sizeof(status_text_) - prefix_len - 30;
            }
            snprintf(status_text_, sizeof(status_text_),
                     "SDK не найден: %.*s... Проверьте путь SDK.", path_len, script_path);
        } else {
            fclose(test);

            // Запускаем генератор
            FILE* pipe = popen(cmd, "r");
            if (pipe) {
                char result_buf[512];
                size_t total = 0;
                while (fgets(result_buf + total, sizeof(result_buf) - total - 1, pipe)) {
                    total = strlen(result_buf);
                    if (total >= sizeof(result_buf) - 2) break;
                }
                int rc = pclose(pipe);
                if (rc == 0) {
                    snprintf(status_text_, sizeof(status_text_),
                             "dispatch_generated.cpp пересобран. %s", result_buf);
                } else {
                    snprintf(status_text_, sizeof(status_text_),
                             "Ошибка генерации (код %d). Проверьте пути и наличие Python 3.", rc);
                }
            } else {
                snprintf(status_text_, sizeof(status_text_),
                         "Не удалось запустить python3.");
            }
        }
    }
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Запускает biocore-gen-dispatch.py для генерации\n"
                          "dispatch_generated.cpp из .desc файлов.\n"
                          "Требуется пересборка BioNeuronCore после этого.\n"
                          "SDK-путь должен указывать на BioNeuronSDK.");
    }

    // Кнопка перезагрузки плагинов
    ImGui::SameLine();
    if (ImGui::Button(TR("settings.reload_plugins"))) {
        std::string ppath = ResolvePluginsPath();
        sim_bridge_.reloadPlugins(ppath.c_str());
        snprintf(status_text_, sizeof(status_text_),
                 "Плагины перезагружены из: %s", ppath.c_str());
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextUnformatted(TR("settings.logging_header"));
    ImGui::Separator();

    // Директория логов (read-only)
    ImGui::Text(TR("settings.log_dir"), log_dir());
    ImGui::Text(TR("settings.log_size"), (long)(log_current_size() / 1024));

    // Максимальный размер лога
    {
        int size_mb = settings_.get_int(SettingsManager::KEY_LOG_MAX_SIZE, 10);
        ImGui::TextUnformatted(TR("settings.log_max_size"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(100);
        if (ImGui::InputInt("##log_max_size", &size_mb, 1, 10)) {
            if (size_mb < 1) size_mb = 1;
            if (size_mb > 1000) size_mb = 1000;
            settings_.set_int(SettingsManager::KEY_LOG_MAX_SIZE, size_mb);
            log_update_settings((int64_t)size_mb * 1024 * 1024, -1);
        }
    }

    // Максимальное количество файлов
    {
        int max_files = settings_.get_int(SettingsManager::KEY_LOG_MAX_FILES, 5);
        ImGui::TextUnformatted(TR("settings.log_keep_files"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(100);
        if (ImGui::InputInt("##log_max_files", &max_files, 1, 5)) {
            if (max_files < 2) max_files = 2;
            if (max_files > 20) max_files = 20;
            settings_.set_int(SettingsManager::KEY_LOG_MAX_FILES, max_files);
            log_update_settings(-1, max_files);
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextUnformatted(TR("settings.visualization_header"));
    ImGui::Separator();

    {
        int step = (int)(model_.activity_step_mv + 0.5f);
        ImGui::SliderInt(TR("settings.activity_step"), &step, 1, 20);
        model_.activity_step_mv = (float)step;

        const char* src_names[] = {TR("settings.activity_source_vm"), TR("settings.activity_source_dvdt")};
        int src_idx = static_cast<int>(model_.activity_source);
        ImGui::Combo(TR("settings.activity_source"), &src_idx, src_names, 2);
        model_.activity_source = static_cast<ActivitySource>(src_idx);

        ImGui::TextDisabled("Band-ы через %d mV. dV/dt показывает фронт волны даже под миелином", step);
    }

    // ── Компоненты (оркестратор, ноды, daemon, агенты) ──────────────
        ImGui::Spacing();
        ImGui::Separator();
        bool comp_expanded = ImGui::CollapsingHeader(TR("settings.components_header"),
            ImGuiTreeNodeFlags_DefaultOpen);
        if (comp_expanded) {
            ImGui::TextWrapped(TR("settings.components_desc"));

            // ── Оркестратор ──
            if (ImGui::TreeNodeEx(TR("settings.components_orch"), ImGuiTreeNodeFlags_DefaultOpen)) {
                static char orch_host_buf[128] = {};
                static int orch_port = -1;
                if (orch_port < 0) {
                    const char* saved = settings_.get(SettingsManager::KEY_ORCH_HOST, "127.0.0.1");
                    strncpy(orch_host_buf, saved, sizeof(orch_host_buf) - 1);
                    orch_port = settings_.get_int(SettingsManager::KEY_ORCH_PORT, 8765);
                }
                ImGui::SetNextItemWidth(200);
                if (ImGui::InputText(TR("settings.orch_host"), orch_host_buf, sizeof(orch_host_buf))) {
                    settings_.set(SettingsManager::KEY_ORCH_HOST, orch_host_buf);
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(100);
                if (ImGui::InputInt(TR("settings.orch_port"), &orch_port, 1, 100)) {
                    if (orch_port < 1) orch_port = 1;
                    if (orch_port > 65535) orch_port = 65535;
                    settings_.set_int(SettingsManager::KEY_ORCH_PORT, orch_port);
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip(TR("settings.orch_port"));
                ImGui::TreePop();
            }

            // ── Помошник построения ключей ноды ──
            auto nodeKey = [](int idx, const char* field, char* buf, size_t bufsz) {
                snprintf(buf, bufsz, "node_%d_%s", idx, field);
            };

            // ── Чтение поля ноды (безопасное — копия в std::string) ──
            auto nodeGetStr = [&](int idx, const char* field, const char* def) -> std::string {
                char key[64];
                nodeKey(idx, field, key, sizeof(key));
                return std::string(settings_.get(key, def));
            };
            auto nodeGetInt = [&](int idx, const char* field, int def) -> int {
                char key[64];
                nodeKey(idx, field, key, sizeof(key));
                return settings_.get_int(key, def);
            };
            auto nodeSetStr = [&](int idx, const char* field, const std::string& val) {
                char key[64];
                nodeKey(idx, field, key, sizeof(key));
                settings_.set(key, val.c_str());
            };
            auto nodeSetInt = [&](int idx, const char* field, int val) {
                char key[64];
                nodeKey(idx, field, key, sizeof(key));
                settings_.set_int(key, val);
            };

            // ── Умолчания для новых нод ──
            auto loadNodeDefaults = [&](int& daemon_port, int& daemon_sessions, int& daemon_idle,
                                         char* agent_wd, size_t wd_sz, int& agent_hb) {
                daemon_port = settings_.get_int(SettingsManager::KEY_DAEMON_DEFAULT_PORT, 9876);
                daemon_sessions = settings_.get_int(SettingsManager::KEY_DAEMON_DEFAULT_SESSIONS, 8);
                daemon_idle = settings_.get_int(SettingsManager::KEY_DAEMON_DEFAULT_IDLE_TIMEOUT, 300);
                agent_hb = settings_.get_int(SettingsManager::KEY_AGENT_DEFAULT_HEARTBEAT, 30);
                const char* wd = settings_.get(SettingsManager::KEY_AGENT_DEFAULT_WORK_DIR, "/var/tmp/mindcopy-agent");
                strncpy(agent_wd, wd, wd_sz - 1);
                agent_wd[wd_sz - 1] = '\0';
            };

            // ── Ноды (серверы) ──
            static int node_count = -1;
            static int selected_node = -1;
            if (node_count < 0) {
                node_count = settings_.get_int(SettingsManager::KEY_NODE_COUNT, 0);
            }
            bool nodes_changed = false;

            if (ImGui::TreeNodeEx(TR("settings.components_nodes"), ImGuiTreeNodeFlags_DefaultOpen)) {
                if (node_count == 0) {
                    ImGui::TextDisabled("%s", TR("settings.nodes_empty"));
                }

                int remove_idx = -1;
                for (int i = 0; i < node_count; i++) {
                    char key[64], name_buf[128] = {}, host_buf[128] = {};
                    char label[256];

                    // Загрузка
                    nodeKey(i, "name", key, sizeof(key));
                    const char* saved_name = settings_.get(key, "");
                    strncpy(name_buf, saved_name, sizeof(name_buf) - 1);
                    nodeKey(i, "host", key, sizeof(key));
                    const char* saved_host = settings_.get(key, "127.0.0.1");
                    strncpy(host_buf, saved_host, sizeof(host_buf) - 1);
                    nodeKey(i, "active", key, sizeof(key));
                    bool active = settings_.get_int(key, 1) != 0;
                    nodeKey(i, "has_daemon", key, sizeof(key));
                    bool has_daemon = settings_.get_int(key, 1) != 0;
                    nodeKey(i, "has_agent", key, sizeof(key));
                    bool has_agent = settings_.get_int(key, 1) != 0;

                    // Строка-заголовок
                    const char* display_name = name_buf[0] ? name_buf : host_buf;
                    const char* daemon_tag = has_daemon ? "D" : "-";
                    const char* agent_tag = has_agent ? "A" : "-";
                    snprintf(label, sizeof(label), "[%s] %-20s | %-18s | %s %s",
                             active ? "x" : " ", display_name, host_buf, daemon_tag, agent_tag);

                    bool is_selected = (selected_node == i);
                    ImGuiTreeNodeFlags node_flags = ImGuiTreeNodeFlags_OpenOnArrow |
                        ImGuiTreeNodeFlags_SpanAvailWidth;
                    if (is_selected) node_flags |= ImGuiTreeNodeFlags_Selected;

                    bool node_open = ImGui::TreeNodeEx((void*)(intptr_t)i, node_flags, "%s", label);
                    if (ImGui::IsItemClicked()) selected_node = i;

                    // Кнопка удаления справа
                    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 20);
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.6f, 0.1f, 0.1f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.8f, 0.15f, 0.15f, 1.0f));
                    char del_id[32];
                    snprintf(del_id, sizeof(del_id), "X##del_%d", i);
                    if (ImGui::SmallButton(del_id)) remove_idx = i;
                    ImGui::PopStyleColor(2);

                    if (node_open) {
                        bool changed = false;

                        // Активность
                        if (ImGui::Checkbox(TR("settings.node_active"), &active)) {
                            nodeKey(i, "active", key, sizeof(key));
                            settings_.set_int(key, active ? 1 : 0);
                        }
                        ImGui::SameLine(120);
                        // Имя
                        ImGui::SetNextItemWidth(200);
                        if (ImGui::InputText(TR("settings.node_name"), name_buf, sizeof(name_buf))) {
                            nodeKey(i, "name", key, sizeof(key));
                            settings_.set(key, name_buf);
                        }
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip(TR("settings.node_name_hint"));

                        // Хост
                        ImGui::SetNextItemWidth(200);
                        if (ImGui::InputText(TR("settings.node_host"), host_buf, sizeof(host_buf))) {
                            nodeKey(i, "host", key, sizeof(key));
                            settings_.set(key, host_buf);
                        }
                        if (host_buf[0] == '\0') {
                            ImGui::SameLine();
                            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.2f, 1.0f), "!");
                            if (ImGui::IsItemHovered()) ImGui::SetTooltip(TR("settings.node_host_required"));
                        }

                        ImGui::Separator();

                        // Daemon
                        if (ImGui::Checkbox(TR("settings.node_has_daemon"), &has_daemon)) {
                            nodeKey(i, "has_daemon", key, sizeof(key));
                            settings_.set_int(key, has_daemon ? 1 : 0);
                        }
                        if (has_daemon) {
                            ImGui::Indent(16);
                            int dport = 0, dsess = 0, didle = 0;
                            nodeKey(i, "daemon_port", key, sizeof(key));
                            dport = settings_.get_int(key, 9876);
                            ImGui::SetNextItemWidth(100);
                            if (ImGui::InputInt(TR("settings.node_daemon_port"), &dport, 1, 100)) {
                                if (dport < 1) dport = 1; if (dport > 65535) dport = 65535;
                                settings_.set_int(key, dport);
                            }
                            ImGui::SameLine();
                            nodeKey(i, "daemon_max_sessions", key, sizeof(key));
                            dsess = settings_.get_int(key, 8);
                            ImGui::SetNextItemWidth(100);
                            if (ImGui::InputInt(TR("settings.node_daemon_sessions"), &dsess, 1, 8)) {
                                if (dsess < 1) dsess = 1; if (dsess > 256) dsess = 256;
                                settings_.set_int(key, dsess);
                            }
                            nodeKey(i, "daemon_idle_timeout", key, sizeof(key));
                            didle = settings_.get_int(key, 300);
                            ImGui::SetNextItemWidth(100);
                            if (ImGui::InputInt(TR("settings.node_daemon_idle"), &didle, 10, 600)) {
                                if (didle < 10) didle = 10;
                                settings_.set_int(key, didle);
                            }
                            if (ImGui::IsItemHovered()) ImGui::SetTooltip(TR("settings.node_daemon_idle_hint"));
                            ImGui::Unindent(16);
                        }

                        // Agent
                        if (ImGui::Checkbox(TR("settings.node_has_agent"), &has_agent)) {
                            nodeKey(i, "has_agent", key, sizeof(key));
                            settings_.set_int(key, has_agent ? 1 : 0);
                        }
                        if (has_agent) {
                            ImGui::Indent(16);
                            char awd[256] = {};
                            nodeKey(i, "agent_work_dir", key, sizeof(key));
                            const char* saved_awd = settings_.get(key, "/var/tmp/mindcopy-agent");
                            strncpy(awd, saved_awd, sizeof(awd) - 1);
                            ImGui::SetNextItemWidth(-1);
                            if (ImGui::InputText(TR("settings.node_agent_workdir"), awd, sizeof(awd))) {
                                settings_.set(key, awd);
                            }
                            if (ImGui::IsItemHovered()) ImGui::SetTooltip(TR("settings.node_agent_workdir_hint"));
                            int ahb = 0;
                            nodeKey(i, "agent_heartbeat", key, sizeof(key));
                            ahb = settings_.get_int(key, 30);
                            ImGui::SetNextItemWidth(100);
                            if (ImGui::InputInt(TR("settings.node_agent_heartbeat"), &ahb, 5, 120)) {
                                if (ahb < 5) ahb = 5;
                                settings_.set_int(key, ahb);
                            }
                            if (ImGui::IsItemHovered()) ImGui::SetTooltip(TR("settings.node_agent_heartbeat_hint"));
                            ImGui::Unindent(16);
                        }

                        ImGui::Spacing();
                        if (ImGui::Button(TR("settings.node_test"))) {
                            char key_tmp[64];
                            int test_port = 0;
                            if (has_daemon) {
                                nodeKey(i, "daemon_port", key_tmp, sizeof(key_tmp));
                                test_port = settings_.get_int(key_tmp, 9876);
                            }
                            snprintf(status_text_, sizeof(status_text_),
                                     "%s %s%s%d...", TR("settings.node_testing"),
                                     host_buf, test_port > 0 ? ":" : "", test_port > 0 ? test_port : 0);
                        }
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip(TR("settings.node_test_hint"));

                        ImGui::TreePop();
                    }
                }

                // Удаление ноды (безопасный сдвиг через std::string)
                if (remove_idx >= 0 && remove_idx < node_count) {
                    for (int i = remove_idx; i < node_count - 1; i++) {
                        // Строковые поля — копируем через std::string
                        const char* str_fields[] = {"name","host","agent_work_dir", nullptr};
                        for (int f = 0; str_fields[f]; f++) {
                            std::string val = nodeGetStr(i + 1, str_fields[f], "");
                            nodeSetStr(i, str_fields[f], val);
                        }
                        // Числовые поля
                        const char* int_fields[] = {"active","has_daemon","daemon_port",
                            "daemon_max_sessions","daemon_idle_timeout",
                            "has_agent","agent_heartbeat", nullptr};
                        for (int f = 0; int_fields[f]; f++) {
                            nodeSetInt(i, int_fields[f], nodeGetInt(i + 1, int_fields[f], 0));
                        }
                    }
                    // Очистка последней ноды
                    const char* clear_str[] = {"name","host","agent_work_dir", nullptr};
                    for (int f = 0; clear_str[f]; f++) nodeSetStr(node_count - 1, clear_str[f], "");
                    const char* clear_int[] = {"active","has_daemon","daemon_port",
                        "daemon_max_sessions","daemon_idle_timeout",
                        "has_agent","agent_heartbeat", nullptr};
                    for (int f = 0; clear_int[f]; f++) nodeSetInt(node_count - 1, clear_int[f], 0);
                    node_count--;
                    if (selected_node >= node_count) selected_node = node_count - 1;
                    settings_.set_int(SettingsManager::KEY_NODE_COUNT, node_count);
                }

                ImGui::Spacing();
                if (ImGui::Button(TR("settings.node_add"))) {
                    char buf[64];
                    int dport, dsess, didle, ahb;
                    char awd[256];
                    loadNodeDefaults(dport, dsess, didle, awd, sizeof(awd), ahb);

                    nodeKey(node_count, "name", buf, sizeof(buf)); settings_.set(buf, "");
                    nodeKey(node_count, "host", buf, sizeof(buf)); settings_.set(buf, "127.0.0.1");
                    nodeKey(node_count, "active", buf, sizeof(buf)); settings_.set_int(buf, 1);
                    nodeKey(node_count, "has_daemon", buf, sizeof(buf)); settings_.set_int(buf, 1);
                    nodeKey(node_count, "daemon_port", buf, sizeof(buf)); settings_.set_int(buf, dport);
                    nodeKey(node_count, "daemon_max_sessions", buf, sizeof(buf)); settings_.set_int(buf, dsess);
                    nodeKey(node_count, "daemon_idle_timeout", buf, sizeof(buf)); settings_.set_int(buf, didle);
                    nodeKey(node_count, "has_agent", buf, sizeof(buf)); settings_.set_int(buf, 1);
                    nodeKey(node_count, "agent_work_dir", buf, sizeof(buf)); settings_.set(buf, awd);
                    nodeKey(node_count, "agent_heartbeat", buf, sizeof(buf)); settings_.set_int(buf, ahb);
                    node_count++;
                    settings_.set_int(SettingsManager::KEY_NODE_COUNT, node_count);
                    selected_node = node_count - 1;
                }

                if (node_count > 0) {
                    ImGui::SameLine();
                    ImGui::TextDisabled("%s %d", TR("settings.node_total"), node_count);
                }

                // ── Умолчания для новых нод ──
                ImGui::Spacing();
                if (ImGui::TreeNodeEx(TR("settings.node_defaults"), 0)) {
                    int dport, dsess, didle, ahb;
                    char awd[256];
                    loadNodeDefaults(dport, dsess, didle, awd, sizeof(awd), ahb);

                    ImGui::TextUnformatted(TR("settings.node_defaults_hint"));
                    ImGui::Spacing();

                    ImGui::TextUnformatted(TR("settings.components_daemon"));
                    ImGui::SetNextItemWidth(100);
                    if (ImGui::InputInt(TR("settings.node_daemon_port"), &dport, 1, 100)) {
                        if (dport < 1) dport = 1; if (dport > 65535) dport = 65535;
                        settings_.set_int(SettingsManager::KEY_DAEMON_DEFAULT_PORT, dport);
                    }
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(100);
                    if (ImGui::InputInt(TR("settings.node_daemon_sessions"), &dsess, 1, 8)) {
                        if (dsess < 1) dsess = 1; if (dsess > 256) dsess = 256;
                        settings_.set_int(SettingsManager::KEY_DAEMON_DEFAULT_SESSIONS, dsess);
                    }
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(100);
                    if (ImGui::InputInt(TR("settings.node_daemon_idle"), &didle, 10, 600)) {
                        if (didle < 10) didle = 10;
                        settings_.set_int(SettingsManager::KEY_DAEMON_DEFAULT_IDLE_TIMEOUT, didle);
                    }

                    ImGui::TextUnformatted(TR("settings.components_agent"));
                    ImGui::SetNextItemWidth(-1);
                    if (ImGui::InputText(TR("settings.node_agent_workdir"), awd, sizeof(awd))) {
                        settings_.set(SettingsManager::KEY_AGENT_DEFAULT_WORK_DIR, awd);
                    }
                    ImGui::SetNextItemWidth(100);
                    if (ImGui::InputInt(TR("settings.node_agent_heartbeat"), &ahb, 5, 120)) {
                        if (ahb < 5) ahb = 5;
                        settings_.set_int(SettingsManager::KEY_AGENT_DEFAULT_HEARTBEAT, ahb);
                    }
                    ImGui::TreePop();
                }

                ImGui::TreePop();
            }
        }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextUnformatted(TR("settings.core_info_header"));
    ImGui::Separator();

    ImGui::Text("Версия Studio:   %s", studio_version_);
    ImGui::Text("Версия Core (API): %s", core_version_string());
    if (core_version_from_file_[0]) {
        ImGui::Text("Версия Core (файл): %s", core_version_from_file_);
    }
    if (sdk_version_from_file_[0]) {
        ImGui::Text("Версия SDK (файл):  %s", sdk_version_from_file_);
    }
    ImGui::Text("Мажор:           %u", core_version_major());
    ImGui::Text("Минор:           %u", core_version_minor());
    ImGui::Text("Патч:            %u", core_version_patch());
    ImGui::Text("Файл конфига:    %s", settings_.path().c_str());

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextUnformatted(TR("settings.lang_header"));
    ImGui::Separator();

    ImGui::TextUnformatted(TR("settings.lang_label"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(200);

    int current_lang_idx = static_cast<int>(i18n_language());
    const char* lang_names[] = {
        i18n_language_name(Language::RU),
        i18n_language_name(Language::EN),
        i18n_language_name(Language::ZH)
    };

    if (ImGui::Combo("##language", &current_lang_idx, lang_names, static_cast<int>(Language::COUNT))) {
        Language new_lang = static_cast<Language>(current_lang_idx);
        if (new_lang == Language::ZH && !cjk_font_available_) {
            snprintf(status_text_, sizeof(status_text_),
                     TR("settings.cjk_font_missing"));
        } else {
            Language old_lang = i18n_language();
            i18n_set_language(new_lang);
            settings_.set_int(SettingsManager::KEY_LANGUAGE, current_lang_idx);
            settings_.save();
            // Перестройка шрифта при переходе на/с ZH (меняется набор глифов)
            if (new_lang == Language::ZH || old_lang == Language::ZH) {
                pending_font_rebuild_ = true;
            }
        }
    }

    ImGui::Spacing();
    ImGui::Separator();

    // ── Обновления ─────────────────────────────────────────────────
    ImGui::TextUnformatted(TR("settings.update_header"));
    ImGui::Separator();

    ImGui::TextUnformatted(TR("settings.update_email"));
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##upd_email", update_dialog_.email_buf_, sizeof(update_dialog_.email_buf_));

    ImGui::TextUnformatted(TR("settings.update_api_key"));
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##upd_api_key", update_dialog_.api_key_buf_,
                     sizeof(update_dialog_.api_key_buf_), ImGuiInputTextFlags_Password);

    ImGui::TextUnformatted(TR("settings.update_enc_key"));
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##upd_enc_key", update_dialog_.enc_key_buf_,
                     sizeof(update_dialog_.enc_key_buf_), ImGuiInputTextFlags_Password);

    ImGui::TextUnformatted(TR("settings.update_api_url"));
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##upd_api_url", update_dialog_.api_url_buf_,
                     sizeof(update_dialog_.api_url_buf_));

    ImGui::Spacing();
    ImGui::TextUnformatted("License API URL");
    ImGui::SetNextItemWidth(-1);
    static char lic_api_url_buf[256] = {};
    if (lic_api_url_buf[0] == '\0') {
        const char* saved = settings_.get(SettingsManager::KEY_LICENSE_API_URL, "https://mindcopy.ru/api/license/");
        strncpy(lic_api_url_buf, saved, sizeof(lic_api_url_buf) - 1);
    }
    ImGui::InputText("##lic_api_url", lic_api_url_buf, sizeof(lic_api_url_buf));
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("URL основного API для активации и проверки лицензий");

    bool auto_check = settings_.get_bool(SettingsManager::KEY_UPDATE_AUTO_CHECK, false);
    if (ImGui::Checkbox(TR("settings.update_auto_check"), &auto_check)) {
        settings_.set_bool(SettingsManager::KEY_UPDATE_AUTO_CHECK, auto_check);
    }

    if (ImGui::Button(TR("settings.update_check_now"))) {
        // Сохраняем учётные данные
        settings_.set(SettingsManager::KEY_UPDATE_EMAIL, update_dialog_.email_buf_);
        settings_.set(SettingsManager::KEY_UPDATE_API_KEY, update_dialog_.api_key_buf_);
        settings_.set(SettingsManager::KEY_UPDATE_ENC_KEY, update_dialog_.enc_key_buf_);
        settings_.set(SettingsManager::KEY_UPDATE_API_URL, update_dialog_.api_url_buf_);
        settings_.set(SettingsManager::KEY_LICENSE_API_URL, lic_api_url_buf);
        settings_.save();
        license_mgr_.SetApiBaseUrl(lic_api_url_buf);
        // Настраиваем и запускаем проверку
        update_checker_.SetCredentials(update_dialog_.email_buf_,
                                        update_dialog_.api_key_buf_,
                                        update_dialog_.enc_key_buf_);
        update_checker_.SetApiBaseUrl(update_dialog_.api_url_buf_);
        update_checker_.SetVersions(studio_version_,
                                     core_version_from_file_,
                                     sdk_version_from_file_,
                                     orch_version_from_file_);
        std::string cert = ResolveCorePath() + "/cert.pem";
        if (access(cert.c_str(), R_OK) == 0)
            update_checker_.SetCertPath(cert);
        else
            update_checker_.SetSkipSslVerify(true);
        update_checker_.StartBackgroundCheck();
        update_dialog_.show_ = true;
    }

    // ── Оркестратор ──────────────────────────────────────────────────
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextUnformatted("Оркестратор");
    ImGui::Separator();

    orch_panel_.drawConnectionSettings();
    ImGui::Spacing();

    ImGui::Separator();

    // Кнопки + обратная связь
    static int save_feedback = 0;  // 0=none, 1=ok, -1=error
    static double save_feedback_time = 0;

    if (ImGui::Button(TR("dialog.save.save"))) {
        orch_panel_.saveSettings(settings_);  // сохранить Orch URL/API key/TLS/auto-connect
        if (settings_.save()) {
            save_feedback = 1; save_feedback_time = ImGui::GetTime();
            snprintf(status_text_, sizeof(status_text_),
                     TR("settings.save_ok"), settings_.path().c_str());
        } else {
            save_feedback = -1; save_feedback_time = ImGui::GetTime();
            snprintf(status_text_, sizeof(status_text_), TR("settings.save_error"));
        }
    }
    ImGui::SameLine();
    // Цветной индикатор результата сохранения (виден 3 секунды)
    if (save_feedback != 0) {
        if (ImGui::GetTime() - save_feedback_time > 3.0) { save_feedback = 0; }
        else {
            ImGui::PushStyleColor(ImGuiCol_Text,
                save_feedback > 0 ? ImVec4(0.2f, 0.9f, 0.2f, 1.0f) : ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
            ImGui::TextUnformatted(save_feedback > 0 ? " \xe2\x9c\x93 " : " \xe2\x9c\x97 ");
            ImGui::PopStyleColor();
            ImGui::SameLine();
        }
    }
    if (ImGui::Button(TR("settings.btn_load"))) {
        if (settings_.load()) {
            save_feedback = 1; save_feedback_time = ImGui::GetTime();
            snprintf(status_text_, sizeof(status_text_),
                     TR("settings.load_ok"), settings_.path().c_str());
        } else {
            save_feedback = -1; save_feedback_time = ImGui::GetTime();
            snprintf(status_text_, sizeof(status_text_),
                     TR("settings.load_default"));
        }
    }
    ImGui::SameLine();
    if (ImGui::Button(TR("settings.btn_default"))) {
        settings_.set(SettingsManager::KEY_CORE_PATH, "");
        settings_.set(SettingsManager::KEY_PLUGINS_PATH, "");
        settings_.set(SettingsManager::KEY_UTILITIES_PATH, SettingsManager::DEFAULT_UTILITIES_PATH);
        settings_.set(SettingsManager::KEY_SDK_PATH, "");
        settings_.set_int(SettingsManager::KEY_DEFAULT_MODE, 0);
        settings_.set_int(SettingsManager::KEY_SIM_SPEED, 5);
        settings_.set(SettingsManager::KEY_ORCH_HOST, "127.0.0.1");
        settings_.set_int(SettingsManager::KEY_ORCH_PORT, 8765);
        settings_.set_int(SettingsManager::KEY_NODE_COUNT, 0);
        settings_.set_int(SettingsManager::KEY_DAEMON_DEFAULT_PORT, 9876);
        settings_.set_int(SettingsManager::KEY_DAEMON_DEFAULT_SESSIONS, 8);
        settings_.set_int(SettingsManager::KEY_DAEMON_DEFAULT_IDLE_TIMEOUT, 300);
        settings_.set(SettingsManager::KEY_AGENT_DEFAULT_WORK_DIR, "/var/tmp/mindcopy-agent");
        settings_.set_int(SettingsManager::KEY_AGENT_DEFAULT_HEARTBEAT, 30);
        snprintf(status_text_, sizeof(status_text_), TR("settings.reset_ok"));
    }

    ImGui::End();
}

// ── Асинхронный zenity-диалог для сохранения эксперимента ──────────────────
void Application::LaunchZenitySave() {
    if (zenity_pipe_fd_ != -1) return;  // уже запущен

    int pipefd[2];
    if (pipe(pipefd) == -1) return;

    pid_t pid = fork();
    if (pid == -1) {
        close(pipefd[0]);
        close(pipefd[1]);
        return;
    }

    if (pid == 0) {
        // Дочерний процесс: запускаем zenity, вывод — в pipe
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);

        execlp("zenity", "zenity",
               "--file-selection", "--save", "--confirm-overwrite",
               "--title", TR("dialog.save_experiment_title"),
               "--file-filter", "BEXP files (*.bexp) | *.bexp",
               nullptr);
        _exit(1);
    }

    // Родительский процесс
    close(pipefd[1]);

    // Неблокирующий режим на read-конце pipe
    int flags = fcntl(pipefd[0], F_GETFL, 0);
    fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK);

    zenity_pid_ = pid;
    zenity_pipe_fd_ = pipefd[0];
}

void Application::PollZenityResult() {
    if (zenity_pipe_fd_ == -1) return;

    char buf[512];
    ssize_t n = read(zenity_pipe_fd_, buf, sizeof(buf) - 1);

    if (n > 0) {
        buf[n] = '\0';
        size_t len = strlen(buf);
        while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
            buf[--len] = '\0';

        if (buf[0]) {
            experiment_manager_.saveToFile(buf);
            experiment_manager_.updateIndex(
                ExperimentManager::getDefaultExperimentsDir().c_str());
            snprintf(status_text_, sizeof(status_text_),
                     TR("status.msg.experiment_saved"), buf);
        }

        close(zenity_pipe_fd_);
        zenity_pipe_fd_ = -1;
        waitpid(zenity_pid_, nullptr, 0);
        zenity_pid_ = 0;
    } else if (n == 0) {
        // EOF — пользователь отменил диалог
        close(zenity_pipe_fd_);
        zenity_pipe_fd_ = -1;
        waitpid(zenity_pid_, nullptr, 0);
        zenity_pid_ = 0;
    } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
        // Ошибка
        close(zenity_pipe_fd_);
        zenity_pipe_fd_ = -1;
        waitpid(zenity_pid_, nullptr, 0);
        zenity_pid_ = 0;
    }
    // EAGAIN/EWOULDBLOCK — данных пока нет, попробуем в следующем кадре
}

// ── Главный цикл ─────────────────────────────────────────────────────────
void Application::Run() {
    last_frame_time_ = glfwGetTime();

    while (!glfwWindowShouldClose(window_)) {
        glfwPollEvents();

        double now = glfwGetTime();
        float dt = (float)(now - last_frame_time_);
        last_frame_time_ = now;
        if (dt > 0.5f) dt = 0.016f;

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ImGuizmo::BeginFrame();

        // Отложенная перестройка шрифта при смене языка
        if (pending_font_rebuild_) {
            pending_font_rebuild_ = false;
            RebuildFontAtlas(i18n_language());
        }

        current_frame_++;

        // Периодический возврат памяти ОС (борьба с glibc-фрагментацией)
        if (current_frame_ % 3600 == 0) malloc_trim(0);

        // Обновление данных из симуляции (история для графиков)
        UpdateGUIFromSimulation();

        // Меню
        RenderMenuBar();

        // Тулбар
        RenderToolbar();

        // Диалог импорта (версионное предупреждение)
        if (import_dialog_.active) {
            bool open_anyway = ShowVersionMismatchDialog(
                import_dialog_.filename.c_str(),
                import_dialog_.file_version,
                import_dialog_.expected_version);

            if (open_anyway) {
                OpenFile(import_dialog_.filename.c_str(), true);
                import_dialog_.active = false;
            }
        }

        // Основной layout (панели + viewport)
        RenderMainLayout();

        // Статус-бар
        RenderStatusBar();

        // ── Окно графиков ──────────────────────────────────────────
        if (show_plot_window_) {
            plot_window_.Render(model_, segment_histories_, sim_bridge_.isRunning());
        }

        // ── Панель канюль/электродов ──────────────────────────────
        if (show_probe_panel_) {
            probe_panel_.Render(model_, probe_manager_);
        }

        // ── Графики пробов ─────────────────────────────────────────
        if (show_probe_graph_) {
            probe_graph_.Render(model_, probe_manager_, sim_bridge_.getCurrentTick(),
                               sim_bridge_.isRunning());
        }

        // ── Панель детекторов ──────────────────────────────────────
        if (show_detection_panel_) {
            ImGui::SetNextWindowSize(ImVec2(460, 340), ImGuiCond_FirstUseEver);
            if (ImGui::Begin(TR("panel.detection.title"), &show_detection_panel_)) {
                // Хелпер: текст + (?) с тултипом
                auto help_marker = [](const char* key) {
                    ImGui::SameLine(0, 4);
                    ImGui::TextDisabled("(?)");
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
                        ImGui::BeginTooltip();
                        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
                        ImGui::TextUnformatted(TR(key));
                        ImGui::PopTextWrapPos();
                        ImGui::EndTooltip();
                    }
                };
                if (!template_has_detection_) {
                    ImGui::TextWrapped("%s", TR("panel.detection.no_template"));
                    ImGui::BulletText("%s", TR("panel.detection.hint"));
                } else {
                    auto& d = template_detection_;
                    if (d.description) {
                        ImGui::TextWrapped("%s", d.description);
                        help_marker("panel.detection.help.description");
                    }
                    ImGui::Separator();
                    // Метрика
                    ImGui::Text("%s: %s", TR("panel.detection.metric"), d.metric_name ? d.metric_name : "—");
                    help_marker("panel.detection.help.metric");
                    // Условие
                    ImGui::Text("%s: %s", TR("panel.detection.condition"), d.condition ? d.condition : "—");
                    help_marker("panel.detection.help.condition");
                    // Ожидаемый диапазон
                    ImGui::Text("%s: [%.2f, %.2f]", TR("panel.detection.expected_range"),
                               d.expected_min, d.expected_max);
                    help_marker("panel.detection.help.expected_range");
                    // Авто-проб
                    if (d.probe_label) {
                        ImGui::Text("%s: %s (seg #%u)", TR("panel.detection.probe"),
                                   d.probe_label, d.output_segment_id);
                        help_marker("panel.detection.help.probe");
                    }
                    ImGui::Separator();
                    // Верификация
                    ImGui::TextColored(verify_ok_ ? ImVec4(0,1,0,1) : ImVec4(1,0.3f,0,1),
                                      "%s: %s", TR("panel.detection.verification"), verify_report_);
                    help_marker("panel.detection.help.verification");
                    if (!verify_ok_) {
                        ImGui::SameLine();
                        if (ImGui::Button(TR("panel.detection.recheck"))) {
                            verify_ok_ = verify_template_modifiers(model_, template_verify_type_,
                                                                   verify_report_, sizeof(verify_report_));
                        }
                        help_marker("panel.detection.help.recheck");
                    }
                }
            }
            ImGui::End();
        }

        // ── Панель экспериментов ──────────────────────────────────
        if (show_experiment_panel_) {
            experiment_panel_.Render(experiment_manager_);
        }

        // ── Воспроизведение эксперимента ───────────────────────────
        if (show_experiment_player_ && experiment_player_.IsLoaded()) {
            experiment_player_.Render(dt);
        }

        // ── Параметры клетки ───────────────────────────────────────
        if (show_cell_params_) {
            cell_params_panel_.Render(&show_cell_params_);
        }

        // Асинхронный zenity-диалог (сохранение эксперимента)
        PollZenityResult();

        // ── Диалог стимуляции ──────────────────────────────────────
        stimulus_dialog_.Render(&sim_bridge_, model_.selected_id);

        // ── Диалог сохранения изменений ─────────────────────────────
        if (show_save_dialog_) {
            ImGui::OpenPopup("Сохранить изменения?##SaveDialog");
            show_save_dialog_ = false;
        }
        if (ImGui::BeginPopupModal("Сохранить изменения?##SaveDialog", nullptr,
                                   ImGuiWindowFlags_AlwaysAutoResize)) {
            const char* fname = current_file_.empty() ? "Новая сеть.bion" : current_file_.c_str();
            ImGui::Text(TR("dialog.save.prompt"), fname);
            ImGui::Separator();
            if (ImGui::Button(TR("dialog.save.save"), ImVec2(120, 0))) {
                SaveNetwork();
                ImGui::CloseCurrentPopup();
                ExecutePendingAction();
            }
            ImGui::SameLine();
            if (ImGui::Button(TR("dialog.save.discard"), ImVec2(120, 0))) {
                ImGui::CloseCurrentPopup();
                ExecutePendingAction();
            }
            ImGui::SameLine();
            if (ImGui::Button(TR("dialog.open.cancel"), ImVec2(120, 0))) {
                ImGui::CloseCurrentPopup();
                pending_action_ = PendingAction::None;
            }
            ImGui::EndPopup();
        }

        // Отложенные действия без диалога сохранения (чистая модель или нет изменений)
        if (pending_action_ != PendingAction::None && !show_save_dialog_)
            ExecutePendingAction();

        // ── Справка (ReferencePanel) ────────────────────────────────
        reference_panel_.Render();

        // ── Виртуальная гистология ───────────────────────────────────
        histo_panel_.Render(histo_cfg_, model_);

        // ── Диалог «О программе» ─────────────────────────────────────
        if (show_about_) {
            ImGui::OpenPopup("О программе##About");
            show_about_ = false;
        }
        if (ImGui::BeginPopupModal("О программе##About", nullptr,
                                   ImGuiWindowFlags_AlwaysAutoResize)) {
            // Логотипы — слева и справа, одинаковая высота
            const float logo_h = 80.0f;
            if (logo_texture_left_)
                ImGui::Image((ImTextureID)(intptr_t)logo_texture_left_,
                             ImVec2(logo_left_w_ * logo_h / logo_left_h_, logo_h));
            if (logo_texture_right_) {
                float lw = logo_right_w_ * logo_h / logo_right_h_;
                ImGui::SameLine();
                ImGui::SetCursorPosX(ImGui::GetWindowWidth() - lw - ImGui::GetStyle().WindowPadding.x);
                ImGui::Image((ImTextureID)(intptr_t)logo_texture_right_, ImVec2(lw, logo_h));
            }
            ImGui::Separator();
            ImGui::Text(TR("app.about.version"), studio_version_);
            ImGui::Text(TR("app.about.core_version"), core_version_from_file_[0] ? core_version_from_file_ : "(неизвестно)");
            ImGui::Text("SDK: %s", sdk_version_from_file_[0] ? sdk_version_from_file_ : "(неизвестно)");
            ImGui::Spacing();
            ImGui::TextUnformatted("Научная среда визуального моделирования");
            ImGui::TextUnformatted("биологически-реалистичных нейронных сетей.");
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::TextUnformatted("Программный комплекс MindCopy: BioNeuronStudio,");
            ImGui::TextUnformatted("BioNeuronCore, BioNeuronSDK, BioNeuronOrchestrator,");
            ImGui::TextUnformatted("StudioTestBench, Installs, Examples.");
            ImGui::TextUnformatted("посвящается светлой памяти моего отца,");
            ImGui::TextUnformatted("Фешина Александра Петровича (1954–2026).");
            ImGui::Separator();
            ImGui::Spacing();
            ImGui::TextUnformatted(TR("app.about.copyright"));
            ImGui::TextUnformatted("Краснодар, Россия. Все права защищены.");
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::TextDisabled("E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru");
            ImGui::TextDisabled("Тел.: +7(918)345-75-18");
            ImGui::Spacing();
            ImGui::Spacing();
            if (ImGui::Button(TR("app.about.license_btn"), ImVec2(140, 0))) {
                show_license_ = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("OK", ImVec2(120, 0))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // ── Диалог «Лицензия» ────────────────────────────────────────
        if (show_license_) {
            ImGui::OpenPopup(TR("app.about.license_title"));
            show_license_ = false;
        }
        if (ImGui::BeginPopupModal(TR("app.about.license_title"), nullptr,
                                   ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("BioNeuronStudio — MindCopy Platform");
            ImGui::Separator();
            // Загружаем текст лицензии на текущем языке
            static char license_text[16384] = {};
            static Language cached_lang = Language::COUNT;
            Language cur_lang = i18n_language();
            if (license_text[0] == '\0' || cached_lang != cur_lang) {
                cached_lang = cur_lang;
                const char* lang_suffix = (cur_lang == Language::RU) ? "ru"
                    : (cur_lang == Language::ZH) ? "zh" : "en";
                char path[512];
                std::string bin_dir = GetBinaryDir();
                snprintf(path, sizeof(path), "%s/license/license_%s.txt",
                         bin_dir.c_str(), lang_suffix);
                FILE* lf = fopen(path, "r");
                if (lf) {
                    size_t n = fread(license_text, 1, sizeof(license_text) - 1, lf);
                    license_text[n] = '\0';
                    fclose(lf);
                } else {
                    // Fallback: краткий embedded текст
                    snprintf(license_text, sizeof(license_text),
                        "%s\n\n%s",
                        TR("app.about.copyright"),
                        "All rights reserved. Commercial use without permission is prohibited.\n"
                        "The Software is provided \"AS IS\", without warranty of any kind.\n"
                        "Full license: see LICENSE file in the installation directory.");
                }
            }
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 55.0f);
            ImGui::TextUnformatted(license_text);
            ImGui::PopTextWrapPos();
            ImGui::Separator();
            if (ImGui::Button("OK", ImVec2(120, 0))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // ── Диалог «Право собственности» ───────────────────────────
        if (show_ownership_) {
            ImGui::OpenPopup("Право собственности##Ownership");
            show_ownership_ = false;
        }
        if (ImGui::BeginPopupModal("Право собственности##Ownership", nullptr,
                                   ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Программный комплекс MindCopy");
            ImGui::Separator();
            if (prava_texture_) {
                float img_h = 320.0f;
                float img_w = prava_w_ * img_h / prava_h_;
                ImGui::Image((ImTextureID)(intptr_t)prava_texture_, ImVec2(img_w, img_h));
            }
            ImGui::Separator();
            ImGui::TextWrapped("Свидетельство о государственной регистрации программы для ЭВМ № 727894");
            ImGui::TextWrapped("Правообладатель и автор: Фешин Виталий Александрович.");
            ImGui::TextWrapped("Федеральный институт промышленной собственности (ФИПС / Роспатент).");
            ImGui::Spacing();
            ImGui::Separator();
            if (ImGui::Button("OK", ImVec2(120, 0))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // ── Диалог обновлений ──────────────────────────────────────
        update_dialog_.Render(update_checker_,
                              studio_version_,
                              core_version_from_file_,
                              sdk_version_from_file_);

        // ── Диалог лицензии ────────────────────────────────────────
        license_dlg_.Render(license_mgr_, studio_version_);

        // ── Диалог открытия файла ──────────────────────────────────
        if (show_open_dialog_) {
            ImGui::OpenPopup(TR("dialog.open.title"));
            show_open_dialog_ = false;
        }
        if (ImGui::BeginPopupModal(TR("dialog.open.title"), nullptr,
                                   ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted(TR("dialog.open.filename_label"));
            ImGui::SetNextItemWidth(400);
            ImGui::InputText("##open_filename", open_filename_buf_,
                             sizeof(open_filename_buf_));
            ImGui::Spacing();

            if (ImGui::Button(TR("dialog.open.browse"), ImVec2(120, 0))) {
                char filename[512] = {};
                if (NativeFileDialog(filename, sizeof(filename))) {
                    strncpy(open_filename_buf_, filename, sizeof(open_filename_buf_) - 1);
                }
            }
            ImGui::SameLine();
            if (ImGui::Button(TR("dialog.open.open"), ImVec2(120, 0))) {
                ImGui::CloseCurrentPopup();
                // Отложенная загрузка — чтобы не блокировать GUI
                strncpy(pending_open_path_, open_filename_buf_, sizeof(pending_open_path_) - 1);
                pending_action_ = PendingAction::Open;
            }
            ImGui::SameLine();
            if (ImGui::Button(TR("dialog.open.cancel"), ImVec2(120, 0))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // ── Диалог соединения (snap) ────────────────────────────────
        if (show_connect_dialog_) {
            ImGui::OpenPopup("##ConnectDialog");
            show_connect_dialog_ = false;
        }

        // ── Контекстное меню viewport (правый клик) ─────────────────
        if (show_viewport_context_) {
            ImGui::OpenPopup("##ViewportContext");
            show_viewport_context_ = false;
        }
        if (ImGui::BeginPopup("##ViewportContext")) {
            ImGui::Text("Сегмент #%u", viewport_context_seg_id_);
            ImGui::Separator();

            // Поиск PRE↔POST IntraConnection для преобразования в синапс
            auto* ctx_seg = model_.find_segment(viewport_context_seg_id_);
            uint32_t pre_id = 0, post_id = 0, conn_id_for_syn = 0;
            if (ctx_seg) {
                for (const auto& conn : model_.connections) {
                    uint32_t other = 0;
                    if (conn.segment_a == viewport_context_seg_id_) other = conn.segment_b;
                    else if (conn.segment_b == viewport_context_seg_id_) other = conn.segment_a;
                    if (other) {
                        auto* other_seg = model_.find_segment(other);
                        if (other_seg) {
                            if (ctx_seg->type == SegmentType::PRESYNAPSE && other_seg->type == SegmentType::POSTSYNAPSE) {
                                pre_id = viewport_context_seg_id_; post_id = other; conn_id_for_syn = conn.id; break;
                            }
                            if (ctx_seg->type == SegmentType::POSTSYNAPSE && other_seg->type == SegmentType::PRESYNAPSE) {
                                pre_id = other; post_id = viewport_context_seg_id_; conn_id_for_syn = conn.id; break;
                            }
                        }
                    }
                }
            }
            if (pre_id && post_id && ImGui::MenuItem(TR("viewport.context.convert_to_synapse"))) {
                auto* syn = model_.create_synapse(pre_id, post_id, SynapseType::CHEMICAL);
                if (syn) {
                    model_.connections.erase(
                        std::remove_if(model_.connections.begin(), model_.connections.end(),
                            [conn_id_for_syn](const IntraConnection& c) { return c.id == conn_id_for_syn; }),
                        model_.connections.end());
                    model_.dirty = true;
                    snprintf(status_text_, sizeof(status_text_),
                             "Создан синапс #%u: сегмент #%u → #%u", syn->id, pre_id, post_id);
                }
            }

            if (ImGui::MenuItem(TR("viewport.context.disconnect"))) {
                model_.connections.erase(
                    std::remove_if(model_.connections.begin(), model_.connections.end(),
                        [this](const IntraConnection& c) {
                            return c.segment_a == viewport_context_seg_id_
                                || c.segment_b == viewport_context_seg_id_;
                        }),
                    model_.connections.end());
                model_.dirty = true;
                snprintf(status_text_, sizeof(status_text_),
                         TR("status.msg.segment_disconnected"), viewport_context_seg_id_);
            }
            ImGui::Separator();
            if (ImGui::MenuItem(TR("viewport.context.place_electrode"))) {
                Probe p;
                p.id = (uint32_t)model_.probes.size() + 1;
                p.type = ProbeType::ELECTRODE;
                p.segment_id = viewport_context_seg_id_;
                snprintf(p.label, sizeof(p.label), "Electrode %u", p.id);
                p.color[0] = 1.0f; p.color[1] = 0.6f; p.color[2] = 0.1f;
                model_.probes.push_back(p);
                probe_manager_.onModelChanged(model_);
                model_.dirty = true;
            }
            if (ImGui::MenuItem(TR("viewport.context.place_cannula"))) {
                Probe p;
                p.id = (uint32_t)model_.probes.size() + 1;
                p.type = ProbeType::CANNULE;
                p.segment_id = viewport_context_seg_id_;
                snprintf(p.label, sizeof(p.label), "Cannula %u", p.id);
                p.color[0] = 0.1f; p.color[1] = 0.8f; p.color[2] = 0.3f;
                p.record_ions[0] = true;
                model_.probes.push_back(p);
                probe_manager_.onModelChanged(model_);
                model_.dirty = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem(TR("panel.experiment.delete"))) {
                pushUndo();
                property_panel_.on_delete_segment(viewport_context_seg_id_);
                rebuild_neuron_tree(model_);
            }
            ImGui::EndPopup();
        }
        if (ImGui::BeginPopupModal("##ConnectDialog", nullptr,
                                   ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text(TR("dialog.connect.question"), pending_conn_a_, pending_conn_b_);
            ImGui::Separator();
            if (ImGui::Button(TR("dialog.connect.yes"), ImVec2(80, 0))) {
                // Проверить дубликат ещё раз
                bool duplicate = false;
                for (const auto& conn : model_.connections) {
                    if ((conn.segment_a == pending_conn_a_ && conn.segment_b == pending_conn_b_) ||
                        (conn.segment_a == pending_conn_b_ && conn.segment_b == pending_conn_a_)) {
                        duplicate = true;
                        break;
                    }
                }
                if (!duplicate) {
                    IntraConnection ic;
                    ic.id = model_.next_id++;
                    ic.segment_a = pending_conn_a_;
                    ic.segment_b = pending_conn_b_;
                    model_.connections.push_back(ic);
                    model_.dirty = true;
                    rebuild_neuron_tree(model_);
                    snprintf(status_text_, sizeof(status_text_),
                             TR("status.msg.connection_created"),
                             pending_conn_a_, pending_conn_b_, ic.id);
                } else {
                    snprintf(status_text_, sizeof(status_text_),
                             TR("status.msg.already_connected"), pending_conn_a_, pending_conn_b_);
                }
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(TR("dialog.connect.no"), ImVec2(80, 0))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // ── Внешние интерфейсы ────────────────────────────────────
        if (show_external_interfaces_) {
            external_interface_.Render(model_, dt);
        }

        for (auto& port : external_interface_.output_ports) {
            port.record(&model_);
        }
        for (auto& port : external_interface_.input_ports) {
            if (port.active) port.apply(&model_, dt);
        }

        if (show_external_interfaces_)
            external_interface_.RenderAllVisualizations();

        // ── Текстовый лог ─────────────────────────────────────────
        if (show_text_log_) {
            log_viewer_.Refresh();

            ImGui::Begin(TR("menu.window.text_log"), &show_text_log_);
            ImGui::Checkbox("Автоскролл", &log_viewer_.auto_scroll);
            ImGui::SameLine();
            if (ImGui::Button("Очистить")) {
                log_viewer_.Clear();
            }
            ImGui::SameLine();
            ImGui::TextDisabled("строк: %zu", log_viewer_.lines.size());
            ImGui::Separator();

            ImGui::BeginChild("##log_scroll", ImVec2(0, 0), false,
                              ImGuiWindowFlags_HorizontalScrollbar);
            for (const auto& line : log_viewer_.lines) {
                ImGui::TextUnformatted(line.c_str());
            }
            if (log_viewer_.auto_scroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 10.0f) {
                // already at bottom
            }
            if (log_viewer_.auto_scroll && !log_viewer_.lines.empty()) {
                ImGui::SetScrollHereY(1.0f);
            }
            ImGui::EndChild();
            ImGui::End();
        }

        // ── Консоль SYCL ──────────────────────────────────────────
        if (show_sycl_console_) {
            ImGui::Begin(TR("menu.window.sycl_console"), &show_sycl_console_);

            auto backend = sim_bridge_.getBackend();
            const char* name = SimulationBridge::backendName(backend);

            ImGui::Text("Бэкенд: %s", name);
            ImGui::SameLine();
            ImVec4 active_color = (backend != SimulationBridge::Backend::CPU)
                ? ImVec4(0.3f, 1.0f, 0.3f, 1.0f) : ImVec4(0.7f, 0.7f, 0.7f, 1.0f);
            ImGui::TextColored(active_color, "  активно");

            ImGui::Separator();

            // Intel backend status
            ImGui::Text("Intel GPU: %s", sim_bridge_.isIntelAvailable() ? "загружен" : "недоступен");
            if (sim_bridge_.isIntelAvailable())
                ImGui::TextDisabled("  libbiocore_gpu_backend_intel.so (icpx/oneAPI)");

            // NVIDIA backend status
            ImGui::Text("NVIDIA GPU: %s", sim_bridge_.isCudaAvailable() ? "загружен" : "недоступен");
            if (sim_bridge_.isCudaAvailable())
                ImGui::TextDisabled("  libbiocore_gpu_backend_cuda.so (nvcc/CUDA sm_75)");

            if (!sim_bridge_.isGpuAvailable()) {
                ImGui::TextDisabled("Сборка GPU: cmake .. && make в BioNeuronCore/build");
            }

            ImGui::Separator();
            ImGui::TextDisabled("Текущий тик: %u", sim_bridge_.getCurrentTick());
            ImGui::TextDisabled("Симуляция: %s", sim_bridge_.isRunning() ?
                                (sim_bridge_.isPaused() ? "пауза" : "активна") : "остановлена");

            ImGui::End();
        }

        // ── Настройки ───────────────────────────────────────────
        RenderSettingsDialog();

        // ── Фоновая проверка обновлений (тихая) ─────────────────
        if (update_background_pending_) {
            update_checker_.StartBackgroundCheck();
            update_background_pending_ = false;
        }

        // ── Подопытные ────────────────────────────────────────
        if (show_test_subjects_) test_subjects_panel_.Render(model_);
        // ── Конвертер ───────────────────────────────────────────
        if (show_converter_) converter_.Render(model_);
        // ── Оркестратор ─────────────────────────────────────────
        if (show_orch_panel_) orch_panel_.Render(&show_orch_panel_);
        if (show_cloud_panel_) cloud_panel_.Render(&show_cloud_panel_);

        // ── Библиотека клеток ────────────────────────────────────
        if (cell_library_.show) cell_library_.Render(model_);

        // ── Завершение фоновой загрузки симуляции ───────────────
        if (sim_start_ready_) {
            if (sim_load_thread_.joinable()) sim_load_thread_.join();
            sim_start_ready_ = false;
            sim_bridge_.clearAllStimuli();
            probe_manager_.onPreTick(model_, sim_bridge_);
            loading_network_ = false;
            sim_bridge_.start();
            model_.simulating = true;
            model_.paused = false;
            snprintf(status_text_, sizeof(status_text_), "Симуляция запущена");
        }

        // ── Отложенные действия (вне Render-контекста) ────────────
        if (pending_sim_start_) {
            pending_sim_start_ = false;
            // Загружаем .bion в Core в фоновом потоке — UI не зависает
            snprintf(status_text_, sizeof(status_text_), TR("status.msg.sim_starting"));
            loading_network_ = true;
            if (sim_bridge_.isRunning()) sim_bridge_.stop();
            std::string path = model_.bion_filename.empty() ? "network.bion" : model_.bion_filename;
            sim_load_path_ = path;
            if (sim_load_thread_.joinable()) sim_load_thread_.join();
            sim_load_thread_ = std::thread([this, path]() {
                sim_bridge_.loadNetwork(path.c_str());
                sim_start_ready_ = true;
            });
        }
        if (pending_batch_next_) {
            pending_batch_next_ = false;
            HandleBatchNext();
        }

        // Рендер
        ImGui::Render();
        int w, h;
        glfwGetFramebufferSize(window_, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window_);
    }
}

// ── Чтение версии ядра из VERSION-файла ───────────────────────────────────
void Application::ReadCoreVersionFromFile() {
    std::string core_path = ResolveCorePath();
    if (core_path.empty()) {
        return;
    }

    char version_path[512];
    snprintf(version_path, sizeof(version_path), "%s/VERSION", core_path.c_str());

    FILE* f = fopen(version_path, "r");
    if (!f) {
        // VERSION-файл не найден — используем core_version_string() из API
        return;
    }

    // Читаем первую строку (обрезаем пробелы и перевод строки)
    if (fgets(core_version_from_file_, sizeof(core_version_from_file_), f)) {
        size_t len = strlen(core_version_from_file_);
        while (len > 0 && (core_version_from_file_[len-1] == '\n' ||
                           core_version_from_file_[len-1] == '\r' ||
                           core_version_from_file_[len-1] == ' ')) {
            core_version_from_file_[--len] = '\0';
        }
    }
    fclose(f);
}

// ── Чтение версии SDK из VERSION-файла ─────────────────────────────────────
void Application::ReadSdkVersionFromFile() {
    std::string sdk_path = ResolveSdkPath();
    if (sdk_path.empty()) {
        return;
    }

    char version_path[512];
    snprintf(version_path, sizeof(version_path), "%s/VERSION", sdk_path.c_str());

    FILE* f = fopen(version_path, "r");
    if (!f) {
        return;
    }

    if (fgets(sdk_version_from_file_, sizeof(sdk_version_from_file_), f)) {
        size_t len = strlen(sdk_version_from_file_);
        while (len > 0 && (sdk_version_from_file_[len-1] == '\n' ||
                           sdk_version_from_file_[len-1] == '\r' ||
                           sdk_version_from_file_[len-1] == ' ')) {
            sdk_version_from_file_[--len] = '\0';
        }
    }
    fclose(f);
}

void Application::ReadOrchVersionFromFile() {
    std::string orch_path = ResolveOrchPath();
    if (orch_path.empty()) return;
    char version_path[512];
    snprintf(version_path, sizeof(version_path), "%s/VERSION", orch_path.c_str());
    FILE* f = fopen(version_path, "r");
    if (!f) return;
    if (fgets(orch_version_from_file_, sizeof(orch_version_from_file_), f)) {
        size_t len = strlen(orch_version_from_file_);
        while (len > 0 && (orch_version_from_file_[len-1] == '\n' ||
                           orch_version_from_file_[len-1] == '\r' ||
                           orch_version_from_file_[len-1] == ' '))
            orch_version_from_file_[--len] = '\0';
    }
    fclose(f);
}

// ── Директория бинарника ──────────────────────────────────────────────────
std::string Application::GetBinaryDir() {
    char exe_path[4096];
    ssize_t len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
    if (len <= 0) return "";
    exe_path[len] = '\0';
    char* slash = strrchr(exe_path, '/');
    if (slash) *slash = '\0';
    return std::string(exe_path);
}

// ── Поиск sibling-директории от бинарника вверх ──────────────────────────
std::string Application::AutoDetectSibling(const char* name) {
    std::string bin_dir = GetBinaryDir();
    if (bin_dir.empty()) return "";

    // Проверяем несколько уровней вверх: ../, ../../, ../../../
    std::string base = bin_dir;
    for (int level = 0; level < 4; level++) {
        char candidate[512];
        snprintf(candidate, sizeof(candidate), "%s/%s", base.c_str(), name);

        // Проверяем существование VERSION-файла в candidate
        char version_path[512];
        snprintf(version_path, sizeof(version_path), "%s/VERSION", candidate);
        FILE* f = fopen(version_path, "r");
        if (f) {
            fclose(f);
            return std::string(candidate);
        }

        // Поднимаемся на уровень выше
        char* slash = strrchr(&base[0], '/');
        if (!slash) break;
        *slash = '\0';
    }
    return "";
}

// ── Разрешённый путь к Core ───────────────────────────────────────────────
std::string Application::ResolveCorePath() {
    const char* cfg = settings_.get(SettingsManager::KEY_CORE_PATH, "");
    if (cfg && cfg[0]) return std::string(cfg);
    return AutoDetectSibling("BioNeuronCore");
}

// ── Разрешённый путь к SDK ────────────────────────────────────────────────
std::string Application::ResolveSdkPath() {
    const char* cfg = settings_.get(SettingsManager::KEY_SDK_PATH, "");
    if (cfg && cfg[0]) return std::string(cfg);
    return AutoDetectSibling("BioNeuronSDK");
}

std::string Application::ResolveOrchPath() {
    const char* cfg = settings_.get("orch_path", "");
    if (cfg && cfg[0]) return std::string(cfg);
    return AutoDetectSibling("BioNeuronOrchestrator");
}

// ── Определение пути к плагинам ──────────────────────────────────────────
std::string Application::ResolvePluginsPath() {
    const char* cfg = settings_.get(SettingsManager::KEY_PLUGINS_PATH, "");
    if (cfg && cfg[0]) {
        return std::string(cfg);              // явно задан в настройках
    }
    // Автоопределение: {core_path}/plugins/
    std::string core = ResolveCorePath();
    if (!core.empty()) {
        return core + "/plugins";
    }
    // Installed package: /opt/mindcopy/plugins (бинарник в /opt/mindcopy/bin,
    // sibling BioNeuronCore отсутствует — иначе fallback «plugins» не находит директорию)
    struct stat st;
    if (stat("/opt/mindcopy/plugins", &st) == 0) {
        return "/opt/mindcopy/plugins";
    }
    return "plugins";                        // последний fallback
}

#ifdef STUDIO_MCP_SERVER
// ═══════════════════════════════════════════════════════════════════════════════
// MCP Server Callbacks
// ═══════════════════════════════════════════════════════════════════════════════

#include "imgui_internal.h"   // ImGuiContext, ImGuiWindow — для studio_get_state (widgets)
#include "stb_image_write.h"

static void png_write_callback(void* context, void* data, int size) {
    auto* out = (std::vector<uint8_t>*)context;
    uint8_t* bytes = (uint8_t*)data;
    out->insert(out->end(), bytes, bytes + size);
}

void Application::setupMcpCallbacks() {
    // ── studio_screenshot ────────────────────────────────────────────
    mcp_server_.on_screenshot = [this](int w, int h) -> std::vector<uint8_t> {
        std::vector<uint8_t> rgb(w * h * 3);
        if (!viewport_.CapturePixels(w, h, rgb.data())) return {};

        // Переворачиваем (OpenGL bottom-up → PNG top-down)
        int row_size = w * 3;
        std::vector<uint8_t> flipped(w * h * 3);
        for (int row = 0; row < h; row++)
            memcpy(flipped.data() + row * row_size, rgb.data() + (h - 1 - row) * row_size, row_size);

        // PNG через stb
        std::vector<uint8_t> png;
        stbi_write_png_to_func(png_write_callback, &png, w, h, 3, flipped.data(), w * 3);
        return png;
    };

    // ── studio_get_state ─────────────────────────────────────────────
    mcp_server_.on_get_state = [this](const std::string& what) -> mcp::Json {
        mcp::Json result;
        result.set("tick", mcp::Json((double)sim_bridge_.getCurrentTick()));

        // Сегмент по ID
        if (what.find("segment:") == 0) {
            uint32_t seg_id = (uint32_t)strtoul(what.c_str() + 8, nullptr, 10);
            std::vector<SegmentSnapshot> segs;
            sim_bridge_.getSegmentsSnapshot(segs);
            for (auto& s : segs) {
                if (s.id == seg_id) {
                    mcp::Json seg;
                    seg.set("id", mcp::Json((double)s.id));
                    seg.set("V_m", mcp::Json((double)s.V_m));
                    seg.set("I_buffer", mcp::Json((double)s.I_buffer));
                    seg.set("radius", mcp::Json((double)s.radius));
                    seg.set("length", mcp::Json((double)s.length));
                    seg.set("modifier_count", mcp::Json(s.modifier_count));
                    seg.set("x", mcp::Json((double)s.position.x));
                    seg.set("y", mcp::Json((double)s.position.y));
                    seg.set("z", mcp::Json((double)s.position.z));
                    result.set("segment", std::move(seg));
                    return result;
                }
            }
            result.set("error", mcp::Json("segment not found"));
            return result;
        }

        // Симуляция — первые 100 сегментов
        if (what == "simulation" || what == "all") {
            std::vector<SegmentSnapshot> segs;
            sim_bridge_.getSegmentsSnapshot(segs);
            mcp::Json arr; arr.tag = mcp::Json::Array; arr.arr = new std::vector<mcp::Json>();
            size_t limit = std::min(segs.size(), (size_t)100);
            for (size_t i = 0; i < limit; i++) {
                auto& s = segs[i];
                mcp::Json seg;
                seg.set("id", mcp::Json((double)s.id));
                seg.set("V_m", mcp::Json((double)s.V_m));
                arr.arr->push_back(std::move(seg));
            }
            result.set("segments", std::move(arr));
            result.set("total_segments", mcp::Json((double)segs.size()));
        }

        // Виджеты — список активных ImGui-окон
        if (what == "widgets" || what == "all") {
            mcp::Json wins; wins.tag = mcp::Json::Array; wins.arr = new std::vector<mcp::Json>();
            ImGuiContext* ctx = ImGui::GetCurrentContext();
            if (ctx) {
                for (ImGuiWindow* win : ctx->Windows) {
                    if (!win || !win->Active || win->Hidden) continue;
                    mcp::Json w;
                    w.set("name", mcp::Json(win->Name));
                    w.set("pos_x", mcp::Json((double)win->Pos.x));
                    w.set("pos_y", mcp::Json((double)win->Pos.y));
                    w.set("size_w", mcp::Json((double)win->Size.x));
                    w.set("size_h", mcp::Json((double)win->Size.y));
                    wins.arr->push_back(std::move(w));
                }
            }
            result.set("windows", std::move(wins));
        }

        return result;
    };

    // ── studio_click ─────────────────────────────────────────────────
    mcp_server_.on_click = [this](double x, double y, const char* btn) -> bool {
        GLFWwindow* win = glfwGetCurrentContext();
        if (!win) return false;
        glfwSetCursorPos(win, x, y);
        int glfw_btn = GLFW_MOUSE_BUTTON_LEFT;
        if (strcmp(btn, "right") == 0) glfw_btn = GLFW_MOUSE_BUTTON_RIGHT;
        else if (strcmp(btn, "middle") == 0) glfw_btn = GLFW_MOUSE_BUTTON_MIDDLE;
        // Инжектируем событие через ImGui
        ImGuiIO& io = ImGui::GetIO();
        io.AddMouseButtonEvent(glfw_btn, true);
        io.AddMouseButtonEvent(glfw_btn, false);
        return true;
    };

    // ── studio_key ───────────────────────────────────────────────────
    mcp_server_.on_key = [this](const char* key, const char* mods) -> bool {
        GLFWwindow* win = glfwGetCurrentContext();
        if (!win) return false;

        // Парсим GLFW key name в код
        struct KeyMap { const char* name; int code; };
        static const KeyMap km[] = {
            {"Escape",256},{"Enter",257},{"Tab",258},{"Backspace",259},
            {"Space",32},{"Left",263},{"Right",262},{"Up",265},{"Down",264},
            {"F1",290},{"F2",291},{"F3",292},{"F4",293},{"F5",294},
            {"Delete",261},{"Home",268},{"End",269},{"PageUp",266},{"PageDown",267},
        };
        int glfw_key = (int)key[0]; // по умолчанию — ASCII
        if (key[0] >= 'A' && key[0] <= 'Z' && key[1] == '\0') glfw_key = key[0];
        for (auto& k : km) if (strcmp(key, k.name) == 0) { glfw_key = k.code; break; }

        ImGuiIO& io = ImGui::GetIO();
        if (strstr(mods, "ctrl")) io.AddKeyEvent(ImGuiKey_LeftCtrl, true);
        if (strstr(mods, "shift")) io.AddKeyEvent(ImGuiKey_LeftShift, true);

        io.AddKeyEvent((ImGuiKey)glfw_key, true);
        io.AddKeyEvent((ImGuiKey)glfw_key, false);

        if (strstr(mods, "ctrl")) io.AddKeyEvent(ImGuiKey_LeftCtrl, false);
        if (strstr(mods, "shift")) io.AddKeyEvent(ImGuiKey_LeftShift, false);
        return true;
    };

    // ── studio_menu ──────────────────────────────────────────────────
    mcp_server_.on_menu = [this](const char* path_json) -> bool {
        auto cmd = mcp::Json::parse(path_json);
        if (!cmd.is_array() || cmd.arr_size() == 0) return false;

        // Первый элемент — команда, остальные — аргументы
        std::string action = cmd[0].as_string();

        // ── file/open <путь> ─────────────────────────────────────────
        if (action == "file" && cmd.arr_size() >= 2) {
            std::string sub = cmd[1].as_string();
            if (sub == "open" && cmd.arr_size() >= 3) {
                std::string path_str = cmd[2].as_string();
                strncpy(pending_open_path_, path_str.c_str(), sizeof(pending_open_path_) - 1);
                pending_action_ = PendingAction::Open;
                return true;
            }
        }

        // ── simulation/start | stop | pause ──────────────────────────
        if (action == "simulation" && cmd.arr_size() >= 2) {
            std::string sub = cmd[1].as_string();
            if (sub == "start") { sim_bridge_.start(); return true; }
            if (sub == "stop")  { sim_bridge_.stop();  return true; }
            if (sub == "pause") { sim_bridge_.pause(); return true; }
            if (sub == "backend" && cmd.arr_size() >= 3) {
                std::string be = cmd[2].as_string();
                if (be == "cpu")       sim_bridge_.setBackend(SimulationBridge::Backend::CPU);
                if (be == "gpu_intel") sim_bridge_.setBackend(SimulationBridge::Backend::GPU_INTEL);
                if (be == "gpu_cuda")  sim_bridge_.setBackend(SimulationBridge::Backend::GPU_CUDA);
                if (be == "gpu_all")   sim_bridge_.setBackend(SimulationBridge::Backend::GPU_ALL);
                return true;
            }
        }

        // ── view/show_network true|false ─────────────────────────────
        if (action == "view" && cmd.arr_size() >= 3) {
            std::string sub = cmd[1].as_string();
            if (sub == "show_network") {
                model_.show_network = (cmd[2].as_string() == std::string("true"));
                return true;
            }
            if (sub == "reset_camera") {
                viewport_.FitCameraToModel(model_);
                return true;
            }
        }

        // ── record/start | stop ──────────────────────────────────────
        if (action == "record" && cmd.arr_size() >= 2) {
            std::string sub = cmd[1].as_string();
            if (sub == "start") {
                int vw = 1280, vh = 720;
                char path[512];
                snprintf(path, sizeof(path), "/tmp/mcp_record_%ld.avi", (long)time(nullptr));
                viewport_recorder_.StartRecording(path, vw, vh, 30.0f, RecordFormat::AVI_MJPEG);
                return true;
            }
            if (sub == "stop") {
                viewport_recorder_.StopRecording();
                return true;
            }
        }

        return false;  // неизвестная команда
    };
}
#endif // STUDIO_MCP_SERVER
