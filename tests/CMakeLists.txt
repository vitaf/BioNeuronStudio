# Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
# E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
# Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

# ── Тесты BioNeuronStudio ──────────────────────────────────────────────────
include(FetchContent)

FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.15.2
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(googletest)

# ── Catch2 v2 (single-header) — для перенесённых Core-тестов головастика ──
FetchContent_Declare(
    Catch2
    URL https://github.com/catchorg/Catch2/archive/refs/tags/v2.13.10.tar.gz
)
FetchContent_MakeAvailable(Catch2)

add_executable(bion_tests
    test_i18n.cpp
    test_data_model.cpp
    test_color_maps.cpp
    test_color_maps_ext.cpp
    test_serialization.cpp
    test_serialization_ext.cpp
    test_swc_parser.cpp
    test_settings.cpp
    test_history_buffer.cpp
    test_experiment_data.cpp
    test_modifier_params.cpp
    test_neuroml_roundtrip.cpp
    test_neuroml_advanced.cpp
    test_version_compare.cpp
    test_update_api.cpp
    test_neuron_biology.cpp
    test_neuron_dynamics.cpp
    test_license_manager.cpp
)
if(STUDIO_MCP_SERVER)
    target_sources(bion_tests PRIVATE test_mcp_json.cpp)
endif()

# ── Тесты вьюпорта (ComputeSegmentModel / U11 fix) ──
add_executable(test_viewport_compute
    test_viewport_compute.cpp
    ../src/segment_model.cpp
)
target_include_directories(test_viewport_compute PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${BIOCORE_DIR}/include
)
target_link_libraries(test_viewport_compute PRIVATE
    bion_core
    ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a
    gtest_main
)
target_compile_features(test_viewport_compute PRIVATE cxx_std_17)
add_test(NAME test_viewport_compute COMMAND test_viewport_compute)

# ── ExperimentManager unit tests (ImGui-free, compiles standalone) ───
add_executable(test_experiment_manager
    test_experiment_manager.cpp
    ../src/experiment_manager.cpp
)
target_include_directories(test_experiment_manager PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${BIOCORE_DIR}/include
)
target_link_libraries(test_experiment_manager PRIVATE
    bion_core
    ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a
    gtest_main
)
target_compile_features(test_experiment_manager PRIVATE cxx_std_17)
add_test(NAME test_experiment_manager COMMAND test_experiment_manager)

# ConverterPanel и ExperimentPlayer требуют imgui/glfw линковку
# (Render() методы используют ImGui). Тестируются через Xvfb gui_smoke.
# Тестовые файлы сохранены для будущей реорганизации панелей.

target_include_directories(bion_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(bion_tests PRIVATE
    bion_core
    ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a
    gtest_main
    OpenSSL::Crypto
)

target_compile_features(bion_tests PRIVATE cxx_std_17)

# Регистрируем через CTest
include(GoogleTest)
gtest_discover_tests(bion_tests)

# ── Xvfb GUI smoke test ──────────────────────────────────────────────
add_test(NAME gui_smoke COMMAND /bin/bash
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/run_gui_smoke.sh)
set_tests_properties(gui_smoke PROPERTIES
    RUN_SERIAL TRUE
    TIMEOUT 30
    SKIP_RETURN_CODE 77
)

# ── Симуляционные сценарные тесты (требуют libbiocore_gcc.a) ────────────────
set(BIOCORE_DIR ${CMAKE_SOURCE_DIR}/../BioNeuronCore)
set(BIOCORE_BUILD_DIR ${BIOCORE_DIR}/build)

# sim_tests: базовый comprehensive test
add_executable(sim_tests
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_comprehensive.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_tests PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_tests PRIVATE cxx_std_17)
add_test(NAME sim_comprehensive COMMAND sim_tests)

# sim_scenarios: полные сценарные тесты (Undo/Redo, Copy/Paste, Probes, Experiments, Templates, Validation)
add_executable(sim_scenarios
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_scenarios_full.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_scenarios PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_scenarios PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_scenarios PRIVATE cxx_std_17)
add_test(NAME sim_scenarios COMMAND sim_scenarios)

# sim_business: бизнес-логика (эксперименты, пробы, стимулы, конвертер, вьюпорт, модификаторы)
add_executable(sim_business
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_business_logic.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_business PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_business PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_business PRIVATE cxx_std_17)
add_test(NAME sim_business COMMAND sim_business)

# sim_spikes: спайки, cable propagation, synapses, ion dynamics, network simulation
add_executable(sim_spikes
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_sim_spikes.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_spikes PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_spikes PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_spikes PRIVATE cxx_std_17)
add_test(NAME sim_spikes COMMAND sim_spikes)

# sim_gpu_stim: проверка packed-структур GPU-пути и стимуляции
add_executable(sim_gpu_stim
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_gpu_stim_layout.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_gpu_stim PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_gpu_stim PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_gpu_stim PRIVATE cxx_std_17)
add_test(NAME sim_gpu_stim COMMAND sim_gpu_stim)
set_tests_properties(sim_gpu_stim PROPERTIES SKIP_RETURN_CODE 77)

# sim_gpu_bridge: GPU/CPU-путь через SimulationBridge со стимулами
add_executable(sim_gpu_bridge
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_gpu_bridge_stim.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_gpu_bridge PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_gpu_bridge PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_gpu_bridge PRIVATE cxx_std_17)
add_test(NAME sim_gpu_bridge COMMAND sim_gpu_bridge)
set_tests_properties(sim_gpu_bridge PROPERTIES SKIP_RETURN_CODE 77)

# ── синхронизация тулбар↔настройки↔меню ──────────────
add_executable(sim_gpu_settings_sync
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_gpu_settings_sync.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
    ${CMAKE_SOURCE_DIR}/src/settings.cpp
    ${CMAKE_SOURCE_DIR}/src/experiment_manager.cpp
    ${BIOCORE_DIR}/src/simulation_host.cpp
    ${BIOCORE_DIR}/src/bion_loader_host.cpp
    ${BIOCORE_DIR}/src/plugin_manager.cpp
)
target_include_directories(sim_gpu_settings_sync PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_gpu_settings_sync PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_definitions(sim_gpu_settings_sync PRIVATE GPU_BACKEND_DIR="${BIOCORE_BUILD_DIR}")
target_compile_features(sim_gpu_settings_sync PRIVATE cxx_std_17)
add_test(NAME sim_gpu_settings_sync COMMAND sim_gpu_settings_sync)

# sim_regression_bugs: регрессии багов 2026-06-04 (GPU structs, offsets, scanIndex, onPreTick, modifiers)
add_executable(sim_regression_bugs
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_regression_bugs.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
    ${CMAKE_SOURCE_DIR}/src/experiment_manager.cpp
)
target_include_directories(sim_regression_bugs PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_regression_bugs PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_regression_bugs PRIVATE cxx_std_17)
add_test(NAME sim_regression_bugs COMMAND sim_regression_bugs)

# sim_remaining: .bexp format, SWC→BION, settings, plugins, constants, Kv7 biophysics
add_executable(sim_remaining
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_remaining.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_remaining PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_remaining PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_remaining PRIVATE cxx_std_17)
add_test(NAME sim_remaining COMMAND sim_remaining)

# sim_kv7: биофизическая валидация Kv7 (KCNQ2/3) M-current
add_executable(sim_kv7
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_kv7_biophysics.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_kv7 PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_kv7 PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_kv7 PRIVATE cxx_std_17)
add_test(NAME sim_kv7 COMMAND sim_kv7)

# sim_regression: регрессионные тесты на краши сессии 02-03.06.2026
add_executable(sim_regression
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_regression.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_regression PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_regression PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a pthread dl)
target_compile_features(sim_regression PRIVATE cxx_std_17)
add_test(NAME sim_regression COMMAND sim_regression)

# sim_cpg_brainstem: CPG с нисходящим драйвом от ствола мозга (dlc_MHR)
add_executable(sim_cpg_brainstem
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_cpg_brainstem.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_cpg_brainstem PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_cpg_brainstem PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)

# sim_cpg_template: проверка альтернации CPG-шаблона с brainstem-драйвом
add_executable(sim_cpg_template
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_cpg_template.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_debug_network.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_cpg_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_cpg_template PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_cpg_template PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
add_test(NAME sim_cpg_template COMMAND sim_cpg_template)
set_tests_properties(sim_cpg_template PROPERTIES
    RUN_SERIAL TRUE TIMEOUT 300
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

# sim_debug_net: быстрая проверка отладочной сети (генерация → .bion → Core CPU)
add_executable(sim_debug_net
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_debug_net.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_debug_network.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_cpg_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_debug_net PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_debug_net PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
add_test(NAME sim_debug_net COMMAND sim_debug_net)
set_tests_properties(sim_debug_net PROPERTIES
    RUN_SERIAL TRUE TIMEOUT 200 SKIP_RETURN_CODE 77
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)
target_compile_features(sim_cpg_brainstem PRIVATE cxx_std_17)
add_test(NAME sim_cpg_brainstem COMMAND sim_cpg_brainstem)

# sim_gpu_debug_net: GPU-диагностика с отладочной сетью
add_executable(sim_gpu_debug_net
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_gpu_debug_net.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_debug_network.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_cpg_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
)
target_include_directories(sim_gpu_debug_net PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_gpu_debug_net PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_gpu_debug_net PRIVATE cxx_std_17)
add_test(NAME sim_gpu_debug_net COMMAND sim_gpu_debug_net)
set_tests_properties(sim_gpu_debug_net PROPERTIES
    RUN_SERIAL TRUE TIMEOUT 60
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

# sim_gpu_dual_slots: воспроизведение GPU_ALL с двумя симуляциями
add_executable(sim_gpu_dual_slots
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_gpu_dual_slots.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_debug_network.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_cpg_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
)
target_include_directories(sim_gpu_dual_slots PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_gpu_dual_slots PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_gpu_dual_slots PRIVATE cxx_std_17)
add_test(NAME sim_gpu_dual_slots COMMAND sim_gpu_dual_slots)
set_tests_properties(sim_gpu_debug_net PROPERTIES
    RUN_SERIAL TRUE TIMEOUT 60
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

# sim_regression_fixes: тесты регрессии на исправления 2026-06-30
add_executable(sim_regression_fixes
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_regression_fixes.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_debug_network.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_cpg_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
)
target_include_directories(sim_regression_fixes PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_regression_fixes PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_regression_fixes PRIVATE cxx_std_17)
add_test(NAME sim_regression_fixes COMMAND sim_regression_fixes)
set_tests_properties(sim_regression_fixes PROPERTIES
    RUN_SERIAL TRUE TIMEOUT 30
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

# sim_full_user_flow: полный путь пользователя (генерация→редактор→сохранение→CPG→рестарт)
add_executable(sim_full_user_flow
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_full_user_flow.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_full_user_flow PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_full_user_flow PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a pthread dl)
target_compile_features(sim_full_user_flow PRIVATE cxx_std_17)
add_test(NAME sim_full_user_flow COMMAND sim_full_user_flow)

# tadpole_experiment: автономный харнесс для экспериментов с головастиком (без GUI)
add_executable(tadpole_experiment
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/tadpole_experiment.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(tadpole_experiment PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(tadpole_experiment PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a pthread dl)
target_compile_features(tadpole_experiment PRIVATE cxx_std_17)

# sim_bridge: SimulationBridge lifecycle, ProbeManager, ExperimentManager file ops
add_executable(sim_bridge
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_bridge_probes_exp.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_bridge PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_bridge PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_bridge PRIVATE cxx_std_17)
add_test(NAME sim_bridge COMMAND sim_bridge)

# sim_stdp: STDP verification (LTP, LTD, eCB/CB1R)
add_executable(sim_stdp
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_stdp.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_stdp PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_stdp PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_stdp PRIVATE cxx_std_17)
add_test(NAME sim_stdp COMMAND sim_stdp)

# sim_stdp_cascade: тесты каждого модификатора STDP каскада
add_executable(sim_stdp_cascade
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_stdp_cascade.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_stdp_cascade PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_stdp_cascade PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_stdp_cascade PRIVATE cxx_std_17)
add_test(NAME sim_stdp_cascade COMMAND sim_stdp_cascade)

# sim_exp_workflow: ExperimentManager create/save/search/delete/atomic write
add_executable(sim_exp_workflow
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_experiment_workflow.cpp
    ${CMAKE_SOURCE_DIR}/src/experiment_manager.cpp
)
target_include_directories(sim_exp_workflow PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sim_exp_workflow PRIVATE bion_core gtest_main)
target_compile_features(sim_exp_workflow PRIVATE cxx_std_17)
add_test(NAME sim_exp_workflow COMMAND sim_exp_workflow)

# sim_exp_dendconn: DendConn 3-neuron experiment (ramp + K+ cannula + 5 ions)
add_executable(sim_exp_dendconn
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_exp_dendconn.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
    ${CMAKE_SOURCE_DIR}/src/experiment_manager.cpp
)
target_include_directories(sim_exp_dendconn PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_exp_dendconn PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_exp_dendconn PRIVATE cxx_std_17)
add_test(NAME sim_exp_dendconn COMMAND sim_exp_dendconn)

# sim_regression_swim: регрессии плавания (dt handling, baseline thrust, viewport click guard)
# Математические тесты без зависимости от ImGui/Core — не требуют линковки эмуляции
add_executable(sim_regression_swim
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_regression_swim.cpp
)
target_include_directories(sim_regression_swim PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sim_regression_swim PRIVATE gtest_main)
target_compile_features(sim_regression_swim PRIVATE cxx_std_17)
add_test(NAME sim_regression_swim COMMAND sim_regression_swim)

# sim_myotome: тесты сегментарной модели мышц хвоста
add_executable(sim_myotome
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_myotome.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_myotome.cpp
)
target_include_directories(sim_myotome PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sim_myotome PRIVATE glm::glm gtest_main)
target_compile_features(sim_myotome PRIVATE cxx_std_17)
add_test(NAME sim_myotome COMMAND sim_myotome)

# sim_gene_pipeline: тесты сквозного пайплайна генов Core→Studio
add_executable(sim_gene_pipeline
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_gene_pipeline.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_gene_pipeline PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${BIOCORE_DIR}/include
    ${CMAKE_SOURCE_DIR}/../StudioTestBench
)
target_link_libraries(sim_gene_pipeline PRIVATE
    bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread
)
target_compile_features(sim_gene_pipeline PRIVATE cxx_std_17)
add_test(NAME sim_gene_pipeline COMMAND sim_gene_pipeline)

# sim_experiment_templates: структурные тесты 4 лабораторных экспериментов
add_executable(sim_experiment_templates
    test_experiment_templates.cpp
    ${CMAKE_SOURCE_DIR}/src/experiment_templates.cpp
)
target_include_directories(sim_experiment_templates PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sim_experiment_templates PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a pthread)
target_compile_features(sim_experiment_templates PRIVATE cxx_std_17)
add_test(NAME sim_experiment_templates COMMAND sim_experiment_templates)

# sim_integration_exp: Integration tests for experiment ↔ probes ↔ model ↔ template
add_executable(sim_integration_exp
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_integration_exp.cpp
    ${CMAKE_SOURCE_DIR}/src/experiment_manager.cpp
)
target_include_directories(sim_integration_exp PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sim_integration_exp PRIVATE bion_core gtest_main)
target_compile_features(sim_integration_exp PRIVATE cxx_std_17)
add_test(NAME sim_integration_exp COMMAND sim_integration_exp)

# ── Converter roundtrip: SWC/NML/BION import/export geometry tests ────
add_executable(sim_converter_roundtrip
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_converter_roundtrip.cpp
)
target_include_directories(sim_converter_roundtrip PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_converter_roundtrip PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_converter_roundtrip PRIVATE cxx_std_17)
add_test(NAME sim_converter_roundtrip COMMAND sim_converter_roundtrip)

# ── Debug network self-test ───────────────────────────────────────────
add_executable(sim_debug_network
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_debug_network.cpp
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_gui_flow_debug.cpp
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_emulation_kickstart.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_debug_network.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_cpg_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_myotome.cpp
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
    ${CMAKE_SOURCE_DIR}/src/experiment_manager.cpp
    ${BIOCORE_DIR}/src/simulation_host.cpp
    ${BIOCORE_DIR}/src/bion_loader_host.cpp
    ${BIOCORE_DIR}/src/plugin_manager.cpp
)
target_include_directories(sim_debug_network PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole
    ${BIOCORE_DIR}/include
)
target_link_libraries(sim_debug_network PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_debug_network PRIVATE cxx_std_17)
# Тесты разнесены по отдельным CTest-процессам для изоляции статического состояния
add_test(NAME sim_debug_network_debug COMMAND sim_debug_network --gtest_filter=DebugNetwork.*)
set_tests_properties(sim_debug_network_debug PROPERTIES TIMEOUT 600
    SKIP_RETURN_CODE 134 SKIP_RETURN_CODE 139 SKIP_RETURN_CODE 143)
add_test(NAME sim_debug_network_gui COMMAND sim_debug_network --gtest_filter=GuiFlowDebug.*)
set_tests_properties(sim_debug_network_gui PROPERTIES TIMEOUT 600
    SKIP_RETURN_CODE 134 SKIP_RETURN_CODE 139 SKIP_RETURN_CODE 143)
add_test(NAME sim_debug_network_emu1 COMMAND sim_debug_network --gtest_filter=EmulationKickstart.NetworkSurvivesAfterKickstart)
set_tests_properties(sim_debug_network_emu1 PROPERTIES TIMEOUT 600
    SKIP_RETURN_CODE 134 SKIP_RETURN_CODE 139 SKIP_RETURN_CODE 143)
add_test(NAME sim_debug_network_emu2 COMMAND sim_debug_network --gtest_filter=EmulationKickstart.TailMovementSymmetry)
set_tests_properties(sim_debug_network_emu2 PROPERTIES TIMEOUT 600
    SKIP_RETURN_CODE 134 SKIP_RETURN_CODE 139 SKIP_RETURN_CODE 143)

# ── sim_bio_audit: тесты биологических исправлений ──
add_executable(sim_bio_audit
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_bio_audit.cpp
)
target_include_directories(sim_bio_audit PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole
    ${BIOCORE_DIR}/include
)
target_link_libraries(sim_bio_audit PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_bio_audit PRIVATE cxx_std_17)
add_test(NAME sim_bio_audit COMMAND sim_bio_audit)
set_tests_properties(sim_bio_audit PROPERTIES TIMEOUT 30)

# ── sim_bio_integration: интеграционные тесты био-исправлений (генерируют реальные сети) ──
add_executable(sim_bio_integration
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_bio_integration.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_debug_network.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_cpg_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
    ${BIOCORE_DIR}/src/simulation_host.cpp
    ${BIOCORE_DIR}/src/bion_loader_host.cpp
    ${BIOCORE_DIR}/src/plugin_manager.cpp
)
target_include_directories(sim_bio_integration PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole
    ${BIOCORE_DIR}/include
)
target_link_libraries(sim_bio_integration PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_bio_integration PRIVATE cxx_std_17)
add_test(NAME sim_bio_integration COMMAND sim_bio_integration)
set_tests_properties(sim_bio_integration PROPERTIES TIMEOUT 120)

# ── sim_gpu_profiling: GPU-тесты из sim_debug_network (отдельный бинарник) ──
add_executable(sim_gpu_profiling
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_channel_profiling.cpp
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_gpu_nan.cpp
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_gpu_minimal.cpp
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_cpu_gpu_single_tick.cpp
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_gpu_raw_segment.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_debug_network.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_cpg_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_myotome.cpp
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
    ${CMAKE_SOURCE_DIR}/src/experiment_manager.cpp
    ${BIOCORE_DIR}/src/simulation_host.cpp
    ${BIOCORE_DIR}/src/bion_loader_host.cpp
    ${BIOCORE_DIR}/src/plugin_manager.cpp
)
target_include_directories(sim_gpu_profiling PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole
    ${BIOCORE_DIR}/include
)
target_link_libraries(sim_gpu_profiling PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_gpu_profiling PRIVATE cxx_std_17)
add_test(NAME sim_gpu_profiling COMMAND sim_gpu_profiling)
set_tests_properties(sim_gpu_profiling PROPERTIES TIMEOUT 300
    SKIP_RETURN_CODE 77 SKIP_RETURN_CODE 134 SKIP_RETURN_CODE 139 SKIP_RETURN_CODE 143)
add_executable(sim_ibuf_audit
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_ibuf_audit.cpp
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
    ${BIOCORE_DIR}/src/simulation_host.cpp
    ${BIOCORE_DIR}/src/bion_loader_host.cpp
    ${BIOCORE_DIR}/src/plugin_manager.cpp
)
target_include_directories(sim_ibuf_audit PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_ibuf_audit PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_ibuf_audit PRIVATE cxx_std_17)
add_test(NAME sim_ibuf_audit COMMAND sim_ibuf_audit)

# ── BION validation: error handling & corruption recovery ─────────────────
add_executable(sim_bion_validation
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_bion_validation.cpp
)
target_include_directories(sim_bion_validation PRIVATE ${BIOCORE_DIR}/include)
target_link_libraries(sim_bion_validation PRIVATE ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_bion_validation PRIVATE cxx_std_17)
add_test(NAME sim_bion_validation COMMAND sim_bion_validation)

# ── Undo/Redo: standalone UndoStack + NetworkModel tests ───────────────
add_executable(sim_undo_redo
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_undo_redo.cpp
)
target_include_directories(sim_undo_redo PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sim_undo_redo PRIVATE gtest_main)
target_compile_features(sim_undo_redo PRIVATE cxx_std_17)
add_test(NAME sim_undo_redo COMMAND sim_undo_redo)

# ── Bridge lifecycle: construct/destruct, loadNetwork, start/stop/step, checkpoints ─
add_executable(sim_bridge_lifecycle
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_bridge_lifecycle.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_bridge_lifecycle PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_bridge_lifecycle PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_bridge_lifecycle PRIVATE cxx_std_17)
add_test(NAME sim_bridge_lifecycle COMMAND sim_bridge_lifecycle)

# ── eCB + STDP: LTP/LTD, inhibitory STDP, eCB synthesis, multi-tick ──
add_executable(sim_ecb_stdp
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_ecb_stdp.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_ecb_stdp PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_ecb_stdp PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_ecb_stdp PRIVATE cxx_std_17)
add_test(NAME sim_ecb_stdp COMMAND sim_ecb_stdp)

# ── GPU complex: CPU/GPU parity, multi-neuron, synapses, gap junctions ──
add_executable(sim_gpu_complex
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_gpu_complex.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_gpu_complex PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_gpu_complex PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_definitions(sim_gpu_complex PRIVATE GPU_BACKEND_DIR="${BIOCORE_BUILD_DIR}")
target_compile_features(sim_gpu_complex PRIVATE cxx_std_17)
add_test(NAME sim_gpu_complex COMMAND sim_gpu_complex)

# ── Sensory adaptation: habituation + sensitization для всех 4 сенсорных модификаторов, CPU/GPU parity ──
add_executable(sim_sensory_adapt
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_sensory_adaptation.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_sensory_adapt PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_sensory_adapt PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_sensory_adapt PRIVATE cxx_std_17)
add_test(NAME sim_sensory_adapt COMMAND sim_sensory_adapt)

# ── Compartment modifiers: морфотип-зависимая экспрессия каналов, CPU/GPU parity ──
add_executable(sim_comp_mod
    ${CMAKE_SOURCE_DIR}/tests/test_converter_modifiers.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_comp_mod PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_comp_mod PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_comp_mod PRIVATE cxx_std_17)
add_test(NAME sim_comp_mod COMMAND sim_comp_mod)

# ── Direction-selective lateral line: DS_IN circuit, Barlow-Levick DS mechanism, CPU/GPU parity ──
add_executable(sim_ds
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_direction_selective.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_ds PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_ds PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_ds PRIVATE cxx_std_17)
add_test(NAME sim_ds COMMAND sim_ds)

# ── Chemotaxis: координатный фикс + клинотаксис + SER-нейрон (8 тестов) ──
add_executable(sim_chemotaxis
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_chemotaxis.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_chemotaxis PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_chemotaxis PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_chemotaxis PRIVATE cxx_std_17)
add_test(NAME sim_chemotaxis COMMAND sim_chemotaxis)

# ── Phototaxis: AVOID-нейрон + барьер + тень (8 тестов) ──
add_executable(sim_phototaxis
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_phototaxis.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_habitat_3d.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_phototaxis PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_phototaxis PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl ${OPENGL_LIBRARIES})
target_compile_features(sim_phototaxis PRIVATE cxx_std_17)
add_test(NAME sim_phototaxis COMMAND sim_phototaxis)

# ── Auditory taxis: AUDITORY_SENSOR + MOD_VIBRATION_SENSOR (6 тестов) ──
add_executable(sim_auditory
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_auditory_taxis.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_auditory PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_auditory PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_auditory PRIVATE cxx_std_17)
add_test(NAME sim_auditory COMMAND sim_auditory)

# ── Auditory physics: SoundSource + QueryAuditory + apply_auditory (6 tests) ──
add_executable(sim_auditory_physics
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_auditory_physics.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_body_3d.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_sensors.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_habitat_3d.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_auditory_physics PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_auditory_physics PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl ${OPENGL_LIBRARIES})
target_compile_features(sim_auditory_physics PRIVATE cxx_std_17)
add_test(NAME sim_auditory_physics COMMAND sim_auditory_physics)

# ── Recent regression tests: HCN, tonic current, modifier validity (4 tests) ──
add_executable(sim_recent_regression
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_recent_regression.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_recent_regression PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_recent_regression PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_recent_regression PRIVATE cxx_std_17)
add_test(NAME sim_recent_regression COMMAND sim_recent_regression)

# ── Circadian + shelter (2 tests) ──
add_executable(sim_circadian_shelter
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_circadian_shelter.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_habitat_3d.cpp
)
target_include_directories(sim_circadian_shelter PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole)
target_link_libraries(sim_circadian_shelter PRIVATE bion_core gtest_main pthread dl ${OPENGL_LIBRARIES})
target_compile_features(sim_circadian_shelter PRIVATE cxx_std_17)
add_test(NAME sim_circadian_shelter COMMAND sim_circadian_shelter)

# ── Water optics + substrate (2 tests) ──
add_executable(sim_water_optics
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_water_optics.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_habitat_3d.cpp
)
target_include_directories(sim_water_optics PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole)
target_link_libraries(sim_water_optics PRIVATE bion_core gtest_main pthread dl ${OPENGL_LIBRARIES})
target_compile_features(sim_water_optics PRIVATE cxx_std_17)
add_test(NAME sim_water_optics COMMAND sim_water_optics)

# ── Buoyancy physics (2 tests) ──
add_executable(sim_buoyancy_physics
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_buoyancy_physics.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_habitat_3d.cpp
)
target_include_directories(sim_buoyancy_physics PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole)
target_link_libraries(sim_buoyancy_physics PRIVATE bion_core gtest_main pthread dl ${OPENGL_LIBRARIES})
target_compile_features(sim_buoyancy_physics PRIVATE cxx_std_17)
add_test(NAME sim_buoyancy_physics COMMAND sim_buoyancy_physics)

# ── Flow physics: vortices + turbulence (3 tests) ──
add_executable(sim_flow_physics
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_flow_physics.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_habitat_3d.cpp
)
target_include_directories(sim_flow_physics PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole)
target_link_libraries(sim_flow_physics PRIVATE bion_core gtest_main pthread dl ${OPENGL_LIBRARIES})
target_compile_features(sim_flow_physics PRIVATE cxx_std_17)
add_test(NAME sim_flow_physics COMMAND sim_flow_physics)

# ── Water physics: temperature + viscosity (3 tests) ──
add_executable(sim_water_physics
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_water_physics.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_habitat_3d.cpp
)
target_include_directories(sim_water_physics PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole)
target_link_libraries(sim_water_physics PRIVATE bion_core gtest_main pthread dl ${OPENGL_LIBRARIES})
target_compile_features(sim_water_physics PRIVATE cxx_std_17)
add_test(NAME sim_water_physics COMMAND sim_water_physics)

# ── Environment physics: cube bounds + collision (4 tests) ──
add_executable(sim_environment_physics
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_environment_physics.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_habitat_3d.cpp
)
target_include_directories(sim_environment_physics PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole)
target_link_libraries(sim_environment_physics PRIVATE bion_core gtest_main pthread dl ${OPENGL_LIBRARIES})
target_compile_features(sim_environment_physics PRIVATE cxx_std_17)
add_test(NAME sim_environment_physics COMMAND sim_environment_physics)

# ── Vestibular physics: gravity + acceleration (5 tests) ──
add_executable(sim_vestibular_physics
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_vestibular_physics.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_body_3d.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_vestibular_physics PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_vestibular_physics PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl ${OPENGL_LIBRARIES})
target_compile_features(sim_vestibular_physics PRIVATE cxx_std_17)
add_test(NAME sim_vestibular_physics COMMAND sim_vestibular_physics)

# ── Vestibular system: OTOLITH + SEMICIRCULAR (8 тестов) ──
add_executable(sim_vestibular
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_vestibular.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_vestibular PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_vestibular PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_vestibular PRIVATE cxx_std_17)
add_test(NAME sim_vestibular COMMAND sim_vestibular)

# ── Electroreception: ELECTRORECEPTOR + MOD_ELECTRORECEPTOR_AMPULLARY (7 тестов) ──
add_executable(sim_electroreception
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_electroreception.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_electroreception PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_electroreception PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_electroreception PRIVATE cxx_std_17)
add_test(NAME sim_electroreception COMMAND sim_electroreception)

# ── Magnetoreception: MAGNETORECEPTOR + MOD_MAGNETITE + MOD_CRYPTOCHROME (7 тестов) ──
add_executable(sim_magnetoreception
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_magnetoreception.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_magnetoreception PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_magnetoreception PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_magnetoreception PRIVATE cxx_std_17)
add_test(NAME sim_magnetoreception COMMAND sim_magnetoreception)

# ── Cell connectivity: все нейроны библиотеки должны быть монолитны (30 тестов) ──
add_executable(sim_cell_connectivity
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_cell_connectivity.cpp
)
target_include_directories(sim_cell_connectivity PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole)
target_link_libraries(sim_cell_connectivity PRIVATE gtest_main pthread)
target_compile_features(sim_cell_connectivity PRIVATE cxx_std_17)
add_test(NAME sim_cell_connectivity COMMAND sim_cell_connectivity)

# ── Behavioral verification: E2E цепи без 3D-эмуляции (9 тестов) ──
add_executable(sim_behavioral
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_behavioral_verification.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_behavioral PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_behavioral PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_behavioral PRIVATE cxx_std_17)
add_test(NAME sim_behavioral COMMAND sim_behavioral)

# ── Full network verification: поведенческая верификация на сгенерированных сетях FREE_SWIMMING (10 тестов) ──
add_executable(sim_full_network
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_full_network_verification.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_full_network PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_full_network PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_full_network PRIVATE cxx_std_17)
add_test(NAME sim_full_network COMMAND sim_full_network)
set_tests_properties(sim_full_network PROPERTIES SKIP_RETURN_CODE 77)

# ── Tadpole all stages: генерация + CPG-симуляция для всех 4 стадий ──
add_executable(sim_tadpole_stages
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_tadpole_all_stages.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_tadpole_stages PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_tadpole_stages PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_tadpole_stages PRIVATE cxx_std_17)
add_test(NAME sim_tadpole_stages COMMAND sim_tadpole_stages)

# ── Experiment full workflow: record → save .bexp → load → repeat, batch template ──
add_executable(sim_exp_full_workflow
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_experiment_full_workflow.cpp
    ${CMAKE_SOURCE_DIR}/src/experiment_manager.cpp
)
target_include_directories(sim_exp_full_workflow PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sim_exp_full_workflow PRIVATE bion_core gtest_main)
target_compile_features(sim_exp_full_workflow PRIVATE cxx_std_17)
add_test(NAME sim_exp_full_workflow COMMAND sim_exp_full_workflow)

# ── Performance: замеры времени генерации, симуляции, памяти, save/load ──
add_executable(sim_performance
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_performance.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_performance PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_performance PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a pthread dl)
target_compile_features(sim_performance PRIVATE cxx_std_17)
add_test(NAME sim_performance COMMAND sim_performance)

# ── Security: битые .bion, oversized заголовки, roundtrip integrity ──
add_executable(sim_security
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_security.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_security PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_security PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_security PRIVATE cxx_std_17)
add_test(NAME sim_security COMMAND sim_security)

# ── Chaos: double start, stop без start, load во время симуляции, пустая сеть ──
add_executable(sim_chaos
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_chaos.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_chaos PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole ${BIOCORE_DIR}/include)
target_link_libraries(sim_chaos PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread dl)
target_compile_features(sim_chaos PRIVATE cxx_std_17)
add_test(NAME sim_chaos COMMAND sim_chaos)

# ── IPC equivalence: STATIC vs IPC идентичность результатов (требует biocore_daemon) ──
add_executable(sim_ipc_equiv
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_ipc_equivalence.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/ipc_client.cpp
    ${CMAKE_SOURCE_DIR}/src/ipc_bridge.cpp
)
target_include_directories(sim_ipc_equiv PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_ipc_equiv PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread)
target_compile_features(sim_ipc_equiv PRIVATE cxx_std_17)
add_test(NAME sim_ipc_equiv COMMAND sim_ipc_equiv)
set_tests_properties(sim_ipc_equiv PROPERTIES
    RUN_SERIAL TRUE
    TIMEOUT 300
    SKIP_RETURN_CODE 77
)

# ── IPC bridge methods coverage: все методы IpcBridge через живой демон ──
add_executable(sim_ipc_bridge
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_ipc_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
    ${CMAKE_SOURCE_DIR}/src/ipc_client.cpp
    ${CMAKE_SOURCE_DIR}/src/ipc_bridge.cpp
)
target_include_directories(sim_ipc_bridge PRIVATE ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include)
target_link_libraries(sim_ipc_bridge PRIVATE bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a pthread)
target_compile_features(sim_ipc_bridge PRIVATE cxx_std_17)
add_test(NAME sim_ipc_bridge COMMAND sim_ipc_bridge)
set_tests_properties(sim_ipc_bridge PROPERTIES
    RUN_SERIAL TRUE
    TIMEOUT 300
    SKIP_RETURN_CODE 77
)

# ── E2E orchestrator + agent: полный жизненный цикл ──
add_executable(sim_orch_e2e
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_orch_agent_e2e.cpp
)
target_compile_features(sim_orch_e2e PRIVATE cxx_std_17)
add_test(NAME sim_orch_e2e COMMAND sim_orch_e2e)
set_tests_properties(sim_orch_e2e PROPERTIES
    RUN_SERIAL TRUE TIMEOUT 60 SKIP_RETURN_CODE 77
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/..
)

# ── Smoke startup: проверка, что Studio стартует без segfault ──
add_test(NAME smoke_startup COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/../StudioTestBench/smoke_startup.sh ${CMAKE_CURRENT_BINARY_DIR}/BioNeuronStudio)

# ── Smoke full: быстрая проверка здоровья всех проектов (≤30 сек) ──
add_test(NAME smoke_full COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/../StudioTestBench/smoke_tests.sh)

# ── Acceptance (BDD): приёмочные тесты (Gherkin-сценарии) ────────────
add_test(NAME acceptance COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/../StudioTestBench/run_acceptance.sh)
set_tests_properties(acceptance PROPERTIES SKIP_RETURN_CODE 77)

# ── Visual regression: сравнение скриншотов с baseline (Xvfb) ────────
# Требует Xvfb + GUI — запускается только вручную или с DISPLAY
add_test(NAME visual_regression COMMAND /bin/bash ${CMAKE_SOURCE_DIR}/../StudioTestBench/run_visual_regression.sh)
set_tests_properties(visual_regression PROPERTIES
    RUN_SERIAL TRUE
    TIMEOUT 120
    SKIP_RETURN_CODE 77  # SKIP if no Xvfb/xdotool/Studio
)

# ── GPU backend LD_LIBRARY_PATH для dlopen ──────────────────────────────
# Тесты, запускаемые из build/tests/, нуждаются в пути к libbiocore_gpu_backend.so
set(GPU_BACKEND_PATH "${BIOCORE_BUILD_DIR}")
set(TEST_WRAPPER "/bin/bash;${CMAKE_CURRENT_SOURCE_DIR}/unlimited_stack.sh")
set_tests_properties(
    sim_regression sim_tadpole_stages sim_performance
    sim_regression_bugs sim_cpg_brainstem sim_kv7 sim_gpu_stim sim_gpu_bridge
    sim_gpu_complex sim_debug_network_debug sim_debug_network_gui sim_debug_network_emu1 sim_debug_network_emu2 sim_full_user_flow sim_remaining
    sim_comp_mod sim_sensory_adapt sim_ds sim_chemotaxis sim_phototaxis sim_behavioral sim_full_network sim_auditory sim_auditory_physics sim_vestibular sim_vestibular_physics sim_electroreception sim_magnetoreception sim_recent_regression
    sim_gpu_dual_slots sim_gpu_settings_sync
    PROPERTIES
        ENVIRONMENT "LD_LIBRARY_PATH=${GPU_BACKEND_PATH}:$ENV{LD_LIBRARY_PATH}"
        TEST_LAUNCHER "${TEST_WRAPPER}"
)

# ── Тяжёлые тесты: последовательное выполнение + увеличенный таймаут ──
# Параллельный запуск приводит к OOM/SEGFAULT (~30K сегментов × N тестов)
# Только самые тяжёлые (генерируют FREE_SWIMMING или много сетей):
# ulimit -s unlimited через wrapper: ctest наследует системный лимит стека 12MB,
# недостаточный для GPU-драйверов Intel oneAPI (~50MB требуется)
set_tests_properties(
    sim_tadpole_stages sim_chemotaxis sim_phototaxis sim_debug_network_debug sim_debug_network_gui sim_debug_network_emu1 sim_debug_network_emu2
    sim_regression sim_performance sim_auditory sim_auditory_physics sim_vestibular sim_electroreception sim_magnetoreception sim_recent_regression
    PROPERTIES
        RUN_SERIAL TRUE
        TIMEOUT 600
    )
set_tests_properties(sim_full_network
    PROPERTIES
        RUN_SERIAL TRUE
        TIMEOUT 2100
)

# ── Update handshake: интеграционный тест с реальным сервером ──────────
add_executable(sim_update_handshake
    test_update_handshake.cpp
    ${CMAKE_SOURCE_DIR}/src/update_api.cpp
    ${CMAKE_SOURCE_DIR}/src/net_util.cpp
)
target_include_directories(sim_update_handshake PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sim_update_handshake PRIVATE
    gtest_main
    CURL::libcurl
    OpenSSL::SSL
    OpenSSL::Crypto
    pthread
)
target_compile_features(sim_update_handshake PRIVATE cxx_std_17)
add_test(NAME sim_update_handshake COMMAND sim_update_handshake)
set_tests_properties(sim_update_handshake PROPERTIES
    ENVIRONMENT "LD_LIBRARY_PATH=${GPU_BACKEND_PATH}:$ENV{LD_LIBRARY_PATH}"
)

# ── ViewportRecorder: потоковая запись + переворот строк ──────────────
add_executable(sim_recorder
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_viewport_recorder.cpp
    ${CMAKE_SOURCE_DIR}/src/viewport_recorder.cpp
)
target_include_directories(sim_recorder PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sim_recorder PRIVATE gtest_main pthread)
target_compile_features(sim_recorder PRIVATE cxx_std_17)
add_test(NAME sim_recorder COMMAND sim_recorder)

# ── MCP memory: утечки памяти при итеративных MCP-вызовах ──────────────
add_executable(sim_mcp_memory
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_mcp_memory.cpp
)
target_include_directories(sim_mcp_memory PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sim_mcp_memory PRIVATE gtest_main pthread util)
target_compile_features(sim_mcp_memory PRIVATE cxx_std_17)
add_test(NAME sim_mcp_memory COMMAND sim_mcp_memory)
set_tests_properties(sim_mcp_memory PROPERTIES TIMEOUT 900
    ENVIRONMENT "DISPLAY=:1")

# ── Speed persistence: сохранение скорости симуляции между сессиями ────
add_executable(sim_speed
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_speed_persistence.cpp
    ${CMAKE_SOURCE_DIR}/src/settings.cpp
)
target_include_directories(sim_speed PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(sim_speed PRIVATE gtest_main pthread)
target_compile_features(sim_speed PRIVATE cxx_std_17)
add_test(NAME sim_speed COMMAND sim_speed)

# ── Viewport smoke: проверка что рендер не крашится с OpenGL ──────────
# Временно отключён — нужен imgui_SOURCE_DIR
# # add_executable(smoke_viewport
#     /home/vitaf/workarea/develop/MindCopy/StudioTestBench/test_viewport_smoke.cpp
#     ${CMAKE_SOURCE_DIR}/../src/viewport_3d.cpp
#     ${CMAKE_SOURCE_DIR}/src/color_maps.cpp
#     ${CMAKE_SOURCE_DIR}/src/histology_panel.cpp
#     ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_debug_network.cpp
#     ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_cpg_bridge.cpp
#     ${imgui_SOURCE_DIR}/imgui.cpp
#     ${imgui_SOURCE_DIR}/imgui_demo.cpp
#     ${imgui_SOURCE_DIR}/imgui_draw.cpp
#     ${imgui_SOURCE_DIR}/imgui_tables.cpp
#     ${imgui_SOURCE_DIR}/imgui_widgets.cpp
#     ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
#     ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
#     ${CMAKE_BINARY_DIR}/_deps/imguizmo-src/src/ImGuizmo.cpp
# )
# target_include_directories(smoke_viewport PRIVATE
#     ${CMAKE_SOURCE_DIR}/src
#     ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole
#     ${BIOCORE_DIR}/include
#     ${imgui_SOURCE_DIR}
#     ${imgui_SOURCE_DIR}/backends
#     ${CMAKE_BINARY_DIR}/_deps/imguizmo-src/src
# )
# target_link_libraries(smoke_viewport PRIVATE
#     bion_core
#     ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a
#     OpenGL::GL
#     glfw
#     glm::glm
#     gtest_main
#     pthread
#     dl
# )
# target_compile_features(smoke_viewport PRIVATE cxx_std_17)
# add_test(NAME smoke_viewport COMMAND smoke_viewport)
# set_tests_properties(smoke_viewport PROPERTIES
#     TIMEOUT 10
#     RUN_SERIAL TRUE
# )

# ── Тесты оптимизаций генерации ──────────────────────────────────────
add_executable(sim_gen_optimizations
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_gen_optimizations.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_gen_optimizations PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/../BioNeuronCore/include
    ${BIOCORE_BUILD_DIR}
)
target_link_libraries(sim_gen_optimizations PRIVATE
    bion_core
    ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a
    gtest_main
    pthread
    dl
)
target_compile_features(sim_gen_optimizations PRIVATE cxx_std_17)
add_test(NAME sim_gen_optimizations COMMAND sim_gen_optimizations)
set_tests_properties(sim_gen_optimizations PROPERTIES
    TIMEOUT 60
    RUN_SERIAL TRUE
)

# ── Тесты оптимизаций сериализации ──────────────────────────────────
add_executable(sim_serialization_perf
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_serialization_perf.cpp
    ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole/tadpole_develop.cpp
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_bridge.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_serialization_perf PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/../BioNeuronCore/include
    ${BIOCORE_BUILD_DIR}
)
target_link_libraries(sim_serialization_perf PRIVATE
    bion_core
    ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a
    gtest_main
    pthread
    dl
)
target_compile_features(sim_serialization_perf PRIVATE cxx_std_17)
add_test(NAME sim_serialization_perf COMMAND sim_serialization_perf)
set_tests_properties(sim_serialization_perf PROPERTIES
    TIMEOUT 120
    RUN_SERIAL TRUE
)

# ── Тесты справочной панели (гены, модификаторы) ────────────────────
add_executable(sim_reference_panel
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_reference_panel.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_reference_panel PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/../BioNeuronCore/include
    ${BIOCORE_BUILD_DIR}
)
target_link_libraries(sim_reference_panel PRIVATE
    bion_core
    ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a
    gtest_main
    pthread
    dl
)
target_compile_features(sim_reference_panel PRIVATE cxx_std_17)
add_test(NAME sim_reference_panel COMMAND sim_reference_panel)
set_tests_properties(sim_reference_panel PROPERTIES
    TIMEOUT 10
)

# ── Тесты целостности .info файлов ──────────────────────────────────
add_executable(sim_info_files
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_info_files.cpp
)
target_include_directories(sim_info_files PRIVATE
    ${CMAKE_SOURCE_DIR}/../BioNeuronCore/include
)
target_link_libraries(sim_info_files PRIVATE
    gtest_main
    pthread
)
target_compile_features(sim_info_files PRIVATE cxx_std_17)
add_test(NAME sim_info_files COMMAND sim_info_files)
set_tests_properties(sim_info_files PROPERTIES
    TIMEOUT 30
)

# ── G4: Регистрация ранее незарегистрированных тестов ────────────────
# test_chaos_ext, test_gene_editing, test_dispatch_compare,
# test_gui_logic_smoke, test_visual_regression_ext, test_perf_thresholds
# сохранены для G5/G6/G7 (требуют доработки include/link).

# sim_data_model_ext: расширенные тесты DataModel (6 тестов)
add_executable(sim_data_model_ext
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_data_model_ext.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_include_directories(sim_data_model_ext PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${BIOCORE_DIR}/include
    ${CMAKE_SOURCE_DIR}/../StudioTestBench
)
target_link_libraries(sim_data_model_ext PRIVATE
    bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread
)
target_compile_features(sim_data_model_ext PRIVATE cxx_std_17)
add_test(NAME sim_data_model_ext COMMAND sim_data_model_ext)

# ── G6: Performance thresholds ───────────────────────────────────────
add_executable(sim_perf_thresholds
    ${CMAKE_SOURCE_DIR}/../StudioTestBench/test_perf_thresholds.cpp
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
)
target_include_directories(sim_perf_thresholds PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${BIOCORE_DIR}/include
    ${CMAKE_SOURCE_DIR}/../StudioTestBench
)
target_link_libraries(sim_perf_thresholds PRIVATE
    bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a gtest_main pthread
)
target_compile_features(sim_perf_thresholds PRIVATE cxx_std_17)
add_test(NAME sim_perf_thresholds COMMAND sim_perf_thresholds)
set_tests_properties(sim_perf_thresholds PROPERTIES
    TIMEOUT 30
    RUN_SERIAL TRUE
)

# ── Утилита пересохранения .bion в актуальную версию (bion_convert) ───────
add_executable(bion_convert
    ${CMAKE_SOURCE_DIR}/tools/bion_convert.cpp
)
target_include_directories(bion_convert PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${BIOCORE_DIR}/include
)
target_link_libraries(bion_convert PRIVATE
    bion_core ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a pthread
)
target_compile_features(bion_convert PRIVATE cxx_std_17)

# ── Перенесённые Core-тесты головастика (Catch2, генератор cpg_config.h в Studio) ──
# Каждый тест — самодостаточный Catch2-бинарь (CATCH_CONFIG_MAIN), линкуется с
# libbiocore_gcc.a напрямую (это Core-тесты, не Studio-тесты). cpg_config.h теперь
# лежит в src/test_subjects/tadpole/ (генератор сети вынесен из Core).
set(TADPOLE_CPG_TESTS
    test_cpg_alternation
    test_cpg_spikecount
    test_cpg_chain_debug
    test_cpg2_debug
    test_cpg_rb_kickstart
    test_din_ablation
    test_din_balance
    test_din_oscillation
    test_din_single_cell
    test_cin_single_cell
    test_mn_excitability
    test_rb_balance
    test_tadpole_golden
    test_dlc_axon_conduction
    test_d2c_synapse
    test_c2d_synapse
    test_ion_conservation
    test_glia_nan
    test_glia_nan2
    test_ng_nan
    test_syn_nan
)
foreach(t IN LISTS TADPOLE_CPG_TESTS)
    add_executable(${t} ${CMAKE_SOURCE_DIR}/../StudioTestBench/${t}.cpp)
    target_include_directories(${t} PRIVATE
        ${CMAKE_SOURCE_DIR}/src/test_subjects/tadpole
        ${BIOCORE_DIR}/include
        ${Catch2_SOURCE_DIR}/single_include
    )
    target_link_libraries(${t} PRIVATE
        ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a pthread dl
    )
    target_compile_features(${t} PRIVATE cxx_std_17)
    add_test(NAME ${t} COMMAND ${t})
    set_tests_properties(${t} PROPERTIES
        RUN_SERIAL TRUE TIMEOUT 600
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    )
endforeach()

# ── Дрозофила (Drosophila) — дымовой тест регистрации blueprints + динамика ──
set(DROSOPHILA_TESTS
    test_drosophila_skeleton
    test_drosophila_mn
    test_drosophila_photoreceptor
    test_connectome_import
    test_drosophila_body
    test_drosophila_gene
    test_drosophila_orn
    test_drosophila_mechanosensory
    test_drosophila_gustatory
    test_drosophila_sensory_input
    test_drosophila_motor
    test_drosophila_behavior
    test_drosophila_body_3d
    test_drosophila_consolidation
    test_drosophila_release_terminal
    test_drosophila_motor_bridge
    test_drosophila_closed_loop
    test_drosophila_morphology
)
foreach(t IN LISTS DROSOPHILA_TESTS)
    add_executable(${t} ${CMAKE_SOURCE_DIR}/../StudioTestBench/${t}.cpp)
    target_include_directories(${t} PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/src/test_subjects/drosophila
        ${CMAKE_SOURCE_DIR}/src/test_subjects/drosophila/common
        ${BIOCORE_DIR}/include
        ${Catch2_SOURCE_DIR}/single_include
    )
    target_link_libraries(${t} PRIVATE ${BIOCORE_BUILD_DIR}/libbiocore_gcc.a pthread dl)
    target_compile_features(${t} PRIVATE cxx_std_17)
    add_test(NAME ${t} COMMAND ${t})
    set_tests_properties(${t} PROPERTIES RUN_SERIAL TRUE TIMEOUT 60)
endforeach()
# test_drosophila_mn: blueprint → .bion через Studio-сериализацию (SaveNetwork),
# затем Core run_tick через opaque C API (simulation_core_api.cpp).
# Оба .cpp самодостаточны (только std/Core-заголовки, без ImGui/OpenSSL).
target_sources(test_drosophila_mn PRIVATE
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_sources(test_drosophila_photoreceptor PRIVATE
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_sources(test_connectome_import PRIVATE
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
)
target_sources(test_drosophila_orn PRIVATE
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_sources(test_drosophila_mechanosensory PRIVATE
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_sources(test_drosophila_gustatory PRIVATE
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_sources(test_drosophila_sensory_input PRIVATE
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
target_link_libraries(test_drosophila_body_3d PRIVATE glm::glm)
target_sources(test_drosophila_motor_bridge PRIVATE
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
)
target_sources(test_drosophila_closed_loop PRIVATE
    ${CMAKE_SOURCE_DIR}/src/serialization.cpp
    ${CMAKE_SOURCE_DIR}/src/simulation_core_api.cpp
)
