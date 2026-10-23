# Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
# E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
# Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

cmake_minimum_required(VERSION 3.20)
project(BioNeuronStudio VERSION 0.1.0 LANGUAGES CXX)

# ── C++17 ──────────────────────────────────────────────────────────────────
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ── Опции сборки ──────────────────────────────────────────────────────────
option(BION_BUILD_TESTS "Собрать тесты" ON)
option(STUDIO_MCP_SERVER "Embedded MCP JSON-RPC server for AI agent integration" OFF)

# ── Зависимости: OpenGL, GLFW ─────────────────────────────────────────────
find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(CURL REQUIRED)
find_package(OpenSSL REQUIRED)

# ── GLM ───────────────────────────────────────────────────────────────────
find_package(glm QUIET)
if(NOT glm_FOUND)
    include(FetchContent)
    FetchContent_Declare(glm
        GIT_REPOSITORY  https://github.com/g-truc/glm.git
        GIT_TAG         1.0.1
        GIT_SHALLOW     TRUE
    )
    FetchContent_MakeAvailable(glm)
endif()

# ── Dear ImGui + ImGuizmo ─────────────────────────────────────────────────
include(FetchContent)

# --- ImGui (docking branch) ---
FetchContent_Declare(imgui
    GIT_REPOSITORY  https://github.com/ocornut/imgui.git
    GIT_TAG         docking
    GIT_SHALLOW     TRUE
)
FetchContent_MakeAvailable(imgui)

# --- ImGuizmo (только загрузка, без авто-сборки) ---
FetchContent_Declare(imguizmo
    GIT_REPOSITORY  https://github.com/CedricGuillemet/ImGuizmo.git
    GIT_TAG         master
    GIT_SHALLOW     TRUE
)
FetchContent_GetProperties(imguizmo)
if(NOT imguizmo_POPULATED)
    FetchContent_Populate(imguizmo)
endif()

# --- ImPlot ---
FetchContent_Declare(implot
    GIT_REPOSITORY  https://github.com/epezent/implot.git
    GIT_TAG         master
    GIT_SHALLOW     TRUE
)
FetchContent_GetProperties(implot)
if(NOT implot_POPULATED)
    FetchContent_Populate(implot)
endif()

# ── Исходные файлы проекта ────────────────────────────────────────────────
set(BION_SOURCES
    src/main.cpp
    src/app.cpp
    src/i18n.cpp
    src/viewport_3d.cpp
    src/segment_model.cpp
    src/viewport_recorder.cpp
    src/color_maps.cpp
    src/simulation_bridge.cpp
    src/settings.cpp
    src/property_panel.cpp
    src/modifier_params.cpp
    src/build_panel.cpp
    src/reference_panel.cpp
    src/histology_panel.cpp
    src/serialization.cpp
    src/network_tree.cpp
    src/dialog_import.cpp
    src/plot_window.cpp
    src/external_interface.cpp
    src/virtual_retina.cpp
    src/virtual_body.cpp
    src/chemical_env.cpp
    src/input_output_ports.cpp
    src/stimulus_dialog.cpp
    src/swc_parser.cpp
    src/converter_panel.cpp
    src/neuroml_import.cpp
    src/neuroml_export.cpp
    src/swc_export.cpp
    src/cell_library_panel.cpp
    src/probe_panel.cpp
    src/experiment_manager.cpp
    src/experiment_panel.cpp
    src/experiment_player.cpp
    src/experiment_templates.cpp
    src/cell_params_panel.cpp
    # Test Subjects / Tadpole
    src/test_subjects/tadpole/tadpole_develop.cpp
    src/test_subjects/tadpole/tadpole_debug_network.cpp
    src/test_subjects/tadpole/tadpole_cpg_bridge.cpp
    src/test_subjects/tadpole/tadpole_sensors.cpp
    src/test_subjects/tadpole/tadpole_body_3d.cpp
    src/test_subjects/tadpole/tadpole_habitat_3d.cpp
    src/test_subjects/tadpole/tadpole_emulation.cpp
    src/test_subjects/tadpole/tadpole_myotome.cpp
    # Система обновлений
    src/update_checker.cpp
    src/update_dialog.cpp
    src/update_api.cpp
    src/net_util.cpp
    # Система лицензирования
    src/license_manager.cpp
    src/license_dialog.cpp
    # Оркестратор
    src/orchestrator_client.cpp
    src/orchestrator_panel.cpp
    # Облачное хранилище
    src/cloud_panel.cpp
    src/test_subjects/test_subjects_panel.cpp
)

set(BION_HEADERS
    src/app.h
    src/data_model.h
    src/bion_format.h
    src/viewport_3d.h
    src/color_maps.h
    src/simulation_bridge.h
    src/settings.h
    src/property_panel.h
    src/build_panel.h
    src/network_tree.h
    src/dialog_import.h
    src/serialization.h
    src/plot_window.h
    src/history_buffer.h
    src/external_interface.h
    src/emulation_base.h
    src/virtual_retina.h
    src/virtual_body.h
    src/chemical_env.h
    src/stimulus_dialog.h
    src/input_output_ports.h
    src/swc_parser.h
    src/converter_panel.h
    src/neuroml_import.h
    src/neuroml_export.h
    src/swc_export.h
    src/probe_panel.h
    src/experiment_data.h
    src/experiment_manager.h
    src/experiment_panel.h
    src/experiment_player.h
    src/cloud_panel.h
)

# ── Библиотека общих исходников (без GUI) ─────────────────────────────────
add_library(bion_core STATIC
    src/color_maps.cpp
    src/serialization.cpp
    src/swc_parser.cpp
    src/neuroml_import.cpp
    src/neuroml_export.cpp
    src/settings.cpp
    src/i18n.cpp
    src/modifier_params.cpp
    src/data_model.h
    src/bion_format.h
    src/color_maps.h
    src/serialization.h
    src/swc_parser.h
    src/settings.h
    src/history_buffer.h
    src/experiment_data.h
    src/simulation_core_api.cpp
    src/update_api.cpp
    src/version_compare.h
    src/update_api.h
    src/license_manager.cpp
    src/license_manager.h
    src/license_dialog.h
    src/net_util.cpp
    src/ipc_client.cpp
    src/ipc_client.h
    src/ipc_protocol.h
    src/ipc_bridge.cpp
    src/ipc_bridge.h
)
target_include_directories(bion_core PUBLIC ${CMAKE_SOURCE_DIR}/src)
	target_include_directories(bion_core PRIVATE ${CMAKE_SOURCE_DIR}/../BioNeuronCore/include)
target_compile_features(bion_core PUBLIC cxx_std_17)
target_link_libraries(bion_core PUBLIC OpenSSL::Crypto CURL::libcurl)

# ── Исполняемый файл ──────────────────────────────────────────────────────
add_executable(BioNeuronStudio ${BION_SOURCES} ${BION_HEADERS})

target_include_directories(BioNeuronStudio PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(BioNeuronStudio PRIVATE bion_core)

# --- Определение для совместимости ImGui docking + ImGuizmo ---
target_compile_definitions(BioNeuronStudio PRIVATE IMGUI_DEFINE_MATH_OPERATORS)

# --- MCP Server (опционально, только для dev-сборок) ---
if(STUDIO_MCP_SERVER)
    target_compile_definitions(BioNeuronStudio PRIVATE STUDIO_MCP_SERVER)
    target_sources(BioNeuronStudio PRIVATE src/mcp_server.cpp)
    message(STATUS "MCP Server: ENABLED (--mcp flag)")
else()
    message(STATUS "MCP Server: disabled (release build)")
endif()

# --- Подключаем ImGui (сборка из исходников) ---
target_sources(BioNeuronStudio PRIVATE
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(BioNeuronStudio PRIVATE
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${imguizmo_SOURCE_DIR}/src
)

# --- Добавляем ImGuizmo.cpp + ImPlot ---
target_sources(BioNeuronStudio PRIVATE
    ${imguizmo_SOURCE_DIR}/src/ImGuizmo.cpp
    ${implot_SOURCE_DIR}/implot.cpp
    ${implot_SOURCE_DIR}/implot_items.cpp
    ${implot_SOURCE_DIR}/implot_demo.cpp
)

target_include_directories(BioNeuronStudio PRIVATE
    ${implot_SOURCE_DIR}
)

target_link_libraries(BioNeuronStudio PRIVATE
    OpenGL::GL
    glfw
    CURL::libcurl
    OpenSSL::SSL
    OpenSSL::Crypto
)

# ── Подключаем BioNeuronCore ──────────────────────────────────────────
set(BIOCORE_DIR ${CMAKE_SOURCE_DIR}/../BioNeuronCore)
set(BIOCORE_BUILD_DIR ${BIOCORE_DIR}/build)

target_include_directories(BioNeuronStudio PRIVATE ${BIOCORE_DIR}/include)
target_link_libraries(BioNeuronStudio PRIVATE
    ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a
)

# Экспорт всех символов в динамическую таблицу — нужно для dlopen-плагинов,
# которые вызывают register_modifier_current() / register_modulator_release()
target_link_options(BioNeuronStudio PRIVATE "-rdynamic")

# ── Генератор сети головастика (headless, для тестирования) ─────────────
add_executable(gen_tadpole_network utilities/gen_tadpole_network.cpp
    src/test_subjects/tadpole/tadpole_develop.cpp
    src/test_subjects/tadpole/tadpole_debug_network.cpp
    src/test_subjects/tadpole/tadpole_cpg_bridge.cpp
    src/test_subjects/tadpole/tadpole_types.h
)
target_link_libraries(gen_tadpole_network PRIVATE bion_core)
target_include_directories(gen_tadpole_network PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${BIOCORE_DIR}/include)
target_compile_options(gen_tadpole_network PRIVATE -O2 -Wall)

# ── Проверка экспорта символов для dlopen-плагинов ──────────────────────
# SDK-плагины вызывают register_modifier_current/register_modulator_release —
# эти символы ДОЛЖНЫ быть в .dynsym (-rdynamic). Без них plugin_load()
# падает с "symbol lookup error" на пользовательских .so.
add_test(
    NAME test_studio_plugin_symbols
    COMMAND bash -c "nm -D $<TARGET_FILE:BioNeuronStudio> | grep -q 'T register_modifier_current' && nm -D $<TARGET_FILE:BioNeuronStudio> | grep -q 'T register_modulator_release' && echo 'PASS: plugin symbols exported' || (echo 'FAIL: -rdynamic is MISSING — SDK plugins will crash at init' >&2 && exit 1)"
)

# ── Тесты ─────────────────────────────────────────────────────────────────
if(BION_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Копируем GPU backend .so из Core build (если собраны)
add_custom_command(TARGET BioNeuronStudio POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${BIOCORE_BUILD_DIR}/libbiocore_gpu_backend_intel.so
        $<TARGET_FILE_DIR:BioNeuronStudio>/libbiocore_gpu_backend_intel.so
)
add_custom_command(TARGET BioNeuronStudio POST_BUILD
    COMMAND test -f ${BIOCORE_BUILD_DIR}/libbiocore_gpu_backend_cuda.so &&
        ${CMAKE_COMMAND} -E copy_if_different
        ${BIOCORE_BUILD_DIR}/libbiocore_gpu_backend_cuda.so
        $<TARGET_FILE_DIR:BioNeuronStudio>/libbiocore_gpu_backend_cuda.so
        || true
)
# Копируем i18n JSON в build (загружаются из директории рядом с бинарником)
add_custom_command(TARGET BioNeuronStudio POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        $<TARGET_FILE_DIR:BioNeuronStudio>/i18n
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/i18n/ru.json
        $<TARGET_FILE_DIR:BioNeuronStudio>/i18n/ru.json
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/i18n/en.json
        $<TARGET_FILE_DIR:BioNeuronStudio>/i18n/en.json
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/i18n/zh.json
        $<TARGET_FILE_DIR:BioNeuronStudio>/i18n/zh.json
)
# Копируем файлы лицензии/дисклеймера (3 языка) из installs/
add_custom_command(TARGET BioNeuronStudio POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        $<TARGET_FILE_DIR:BioNeuronStudio>/license
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/../installs/license/license_ru.txt
        $<TARGET_FILE_DIR:BioNeuronStudio>/license/license_ru.txt
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/../installs/license/license_en.txt
        $<TARGET_FILE_DIR:BioNeuronStudio>/license/license_en.txt
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/../installs/license/license_zh.txt
        $<TARGET_FILE_DIR:BioNeuronStudio>/license/license_zh.txt
    COMMAND ${CMAKE_COMMAND} -E make_directory
        $<TARGET_FILE_DIR:BioNeuronStudio>/disclaimer
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/../installs/disclaimer/disclaimer_ru.txt
        $<TARGET_FILE_DIR:BioNeuronStudio>/disclaimer/disclaimer_ru.txt
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/../installs/disclaimer/disclaimer_en.txt
        $<TARGET_FILE_DIR:BioNeuronStudio>/disclaimer/disclaimer_en.txt
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/../installs/disclaimer/disclaimer_zh.txt
        $<TARGET_FILE_DIR:BioNeuronStudio>/disclaimer/disclaimer_zh.txt
)
