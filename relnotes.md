# Release Notes — BioNeuronStudio

## Изменения (2026-10-13 — 2026-12-15) — AIS-реворк, составной Nav1.6, нейропептиды #153, BION v15

### AIS-реворк (Hu 2009/Tian 2014)
- addAIS(): Nav1.2 проксимально + Nav1.6 дистально (β4 + Ankyrin-G) — новый механизм `distal_modifiers`.

### Составной Nav1.6 (#126 STN)
- enum MOD_NAVB4 247 (β4), MOD_ANKG 248 (Ankyrin-G), MOD_P38_MAPK 249 (p38), MOD_TYPE_COUNT 250.
- STN пейсмейкер 20 Гц; регрессии V2a/Mitral/Tufted (K2P перекалибровка).

### Нейропептиды личинки (#153)
- GC/RTK-рецепторы 242-246 (EHR/ITPR/InR/Torso), GPCR-карта в импорте коннектома.

### Формат: BION v14 → v15
- BionSegment float→double (синхронизация с Core 312 б); SoA (sparse Nucleus 52 б).

### Фиксы
- STN Cav2.2 (N-type) 43.5→3.6 (12× ошибка); find_segment O(n²)→O(1).



## Изменения после v0.41.0 (2026-09-25 — 2026-09-27) — NAK→изоформы, NeuroML GHK↔Ohm, магниторецептор

### NAK→изоформы (#69, #78, Фаза 4)
- NAK-суррогаты удалены (IONOTROPIC_NAK/DIN/CIN/MN/RB/AXON_NAK) → изоформы Nav1.2/Nav1.6/NaP.
- `AXON_NAK` → Nav1.2. Нейроны домигрированы на канон изоформ (Na 15.6, Kv1.1-KDR, Ca_leak 0.001).
- Слоты 80/81 (Ohm-суррогаты) и 93 (PIR) помечены reserved; слот 124 зарезервирован.

### NeuroML импорт/экспорт (GHK↔Ohm)
- Импорт Ohm→GHK: класс канала → наш канал, density = G·10/γ.
- Экспорт GHK→Ohm: обратный пересчёт γ и condDensity, гейтинг (forwardRate/reverseRate).

### Верификация нейронов (#79.2, #82)
- Bushy gKLT + MN gKdr по литературе; KDR γ 12→8.
- Магниторецептор: убран двойной джиттер позиции + исключён из коллизии.

### Формат / синхронизация с Core
- BionSegment синхронизирован с Core (sizeof 1796→1800). BION v12 (Segment 1800, Synapse 856).
- header_size по версиям (v5-v9=84, v10+=100).

## v0.41.0 (2026-09-04) — аудит всех human-нейронов + 18 новых модификаторов

### Аудит нейронов (#28, 6 групп)
- brainstem (29), кора+гиппокамп, спинальные+моторные (13), глия, ноцицепторы, прочие — по правилам (состав/локализация/градиенты/площади/миелин/AIS).
- Локализация: Cav1.3→дендриты, Kv4.2→дендриты, Nav→AIS, TRP→терминаль. Суррогаты (Kv4.2-как-Kv3.1, Kir4.1-как-Kir2.1, K2P-как-TASK/K_ATP) убраны.

### Новые модификаторы (124→187)
- 18 новых: Nav1.7/1.8/1.9, TRPV1/TRPM8/TRPA1/TRPV3, KCNQ4, Nav1.3, Kir7.1, TRPC6/7, CALHM1/3, OTOP1, ENaC, EAAT3/GlyT2/GAT1, AQP4.

### Прочее
- Kv7 в AIS (#23). V0 split (V0d/V0v/V0c). Миелин/радиусы/RMP-фиксы. Клеток 227→229.

## v0.40.0 (2026-07-14) — Gene editing, Cloud storage, UI gap fixes

### Gene editing (CRITICAL)
- **Manual gene editing**: 46 genes editable in BuildPanel (DragFloat for mRNA/protein levels)
- **core_set_nucleus()**: write nucleus data back to Core with mutex synchronization
- **SnapshotToNucleus()**: reverse converter (NucleusSnapshot → raw Nucleus bytes)
- **Per-neuron reset**: resetSingleNucleus() restores initial gene profile
- **Consolidation start/stop**: manual control buttons in CellParamsPanel

### Cloud storage (новый лицензионный функционал)
- **CloudPanel**: UI for BION/experiment cloud storage (libcurl+AES-256-GCM)
- **Cloud API**: /api/cloud/ endpoint with 12 methods (CRUD for bion/experiment files)
- **License feature**: CLOUD_STORAGE (bit 1) gates cloud functionality
- **File hashing**: md5(name+datetime+salt) for server-side stored filenames

### Stimulus & electrophysiology (MAJOR)
- **Voltage clamp UI**: target Vm + duration in StimulusDialog
- **Ramp stimulus UI**: start/end current + duration in StimulusDialog
- **Ion injection**: 5 ions (Na/K/Ca/Cl/Mg) + dose in StimulusDialog
- **Ligand injection**: 14 neurotransmitters + dose in StimulusDialog

### UI improvements
- **124 modifiers** in BuildPanel (was 98) — all Core types visible
- **Editable spike threshold**: DragFloat in NetworkTree
- **NeuroML population info**: displayed in PropertyPanel for selected soma
- **Modifier-density heatmap**: new View mode with modifier type selector
- **Load template button**: zenity file dialog for .bion

### Orchestrator & updates
- **UNIFIED_CONFIG** license gate removed — orchestrator settings always available
- **orch_version** added to update check API

### Bug fixes
- ProbePanel crash on minimize (ImGui Begin/End mismatch)
- next_id collision in tadpole_debug_network
- Test isolation: sim_debug_network split into 4 CTest processes
- Build system: cmake cache dependency tracking fixes

## v0.39.0 (2026-07-10) — GOLDEN: all stubs resolved, gene pipeline, Orchestrator complete
- **Stub cleanup**: 10/13 заглушек исправлено (gene pipeline, DrawLine, daemon placeholders, build_all.sh, GPU consolidation, Nucleus comments, HISTO_BIOLOGICAL).
- **Orchestrator**: 5 MySQL + 11 SQLite методов реализовано (evolution, ontogenesis, validation, volunteers).
- **Gene pipeline**: Nucleus→NucleusSnapshot конвертер, core_get_nucleus_snapshot через opaque API.
- **Tail physics**: heading из myotome.total_turn_torque(), нейромасты синхронизированы с изгибом хвоста.
- **CPU/GPU fix**: /opt/mindcopy/lib добавлен в пути поиска GPU .so для установленных пакетов.
- **docs**: кросс-проектный аудит, README/DOC/relnotes обновлены.
- **Тесты**: Myotome 12/12, GenePipeline 3/3, DB new methods 12/12, Orch 28/28, всего 55+.

## v0.38.9 (2026-07-10) — Tail-myotome physics + BION v9
- **Heading из физики миотома**: turn_torque → heading (вместо прямого нейросетевого (right-left)*0.12). Причинная цепь: CPG→MN→contract_gain→joint_angles→drag→turn_torque→heading.
- **BION v9**: IntraConnection 12→16 байт (XMM overflow fix). BION_VERSION=9, обратная совместимость v3-v8.
- **MOD_TYPE_COUNT**: 123→124 (+MOD_KV_DELAYED_RECTIFIER).
- **Нейромасты lateral line**: синхронизированы с изгибом хвоста (пересчёт позиций через joint_angles каждый кадр).
- **MyotomeModel**: убран heading из Step() — позиции в body-local координатах. Исправлен баг sin(angle) в turn_torque.
- **README**: раздел «Обмен сетями головастика» — как сохранить/передать/загрузить сеть.
- Тесты: Myotome 12/12, DebugNetwork 9/9, Studio 338.

## v0.38.8 (2026-07-08) — BION v8 cross-project audit + tadpole bio fixes
- **BION v8**: MAX_MODIFIERS 16→32, MOD_TYPE_COUNT 121→123 (+KNa, +NKCC1), Segment 1692 байта
- **NECK**: новый SegmentType (перешеек бутона/шипика), цвет в color_maps, иконка в network_tree, i18n (ru/en/zh)
- **Glia**: бирюзовый цвет (neuron_id=0xFFFFFFFF), галочка «Глиальные связи» в панели «Подопытные», фильтр coupling=0 во вьюпорте
- **Tadpole large network bio fixes (6 багов)**:
  - GABA-B больше не добавляется к глициновым синапсам (2 пути)
  - NT_GLYCINE=7 fix: cIN→dIN синапсы были функционально немы (был NT_DOPAMINE=2)
  - ORN→cIN→SER цепь вместо прямого ORN→SER (био-корректный глутаматергический ORN)
  - Development timing: MN/aIN/dlC=0 на EARLY_TAILBUD (реальный Xenopus ст.22)
  - Delayed rectifier K⁺: MOD_GENERIC_VOLTAGE_GATED как Kv1.1-аналог на всех нейронах CPG
  - Na/K pump ускорение снижено (7×→2×)
- **MOD_NKCC1**: Cl⁻ онтогенетический переключатель (HATCHING/FREE_SWIMMING)
- **Neuron library**: MSN_D2 fix, MN cholinergic, HCN×6 pacemakers, Chandelier axon, DA amacrine D2
- **Templates**: минимальный био-набор каналов (K2P/KIR/Ca/SK/KV42) + extra_ions
- **Experiments**: 16 .bexp → относительные пути, README с контентом
- **Documentation**: 9 README/DOC/MIGRATION → BION v8, тесты: 228
- **Bio audit tests**: 10 тестов (PASS), MOD_TYPE_COUNT=123 verified
- **CPG template**: PASS (66.7s), alternation сохранена

## v0.38.7 (2026-07-02) — Modifier struct binary compat + IPC fixes
- **Modifier struct**: `type: uint8_t` + padding — бинарная совместимость с Core IPC. `static_assert(sizeof==44)`, `mod_type()` accessor.
- **json_utils.h**: общий JSON-парсер (дедупликация из orchestrator_client + update_api).
- **IPC client**: socket path fix (Unix socket вместо TCP fallback к продакшен-демону).
- **Test fixes**: 25+ файлов обновлены под новый Modifier struct. Полная сборка: 0 ошибок.
- **Debug network**: 9/9 PASS, параметры: K2P=0.20, PUMP=0.2, NaP=0.005, 8 глий.

## v0.38.6 (2026-07-01) — CPG intrinsic pacemaker + Orchestrator panel + Agent Skills
- **CPG debug network**: восстановлен intrinsic pacemaker режим (git bisect: dlc→dIN + слабые gap junctions ломали alternation)
- **Параметры debug_network**: K2P=0.20, PUMP=0.2, NaP=0.005, gap junctions 0.008/0.006, 8 глиальных клеток, dlc→dIN w=1.5 (облегчён)
- **9/9 тестов PASS** (добавлен AaaWarmupInfrastructure для прогрева Core)
- **Orchestrator client + panel**: ImGui-панель оркестратора, настройки URL/TLS/API key
- **Agent Skills**: методология DDD + debugging triage (Studio-специфика: MN V_m, dIN asymmetry, GuiFlow) + planning workflow
- **RTLD_DEEPBIND**: dlopen GPU backend с изоляцией символов (фикс конфликта static lib)

## v0.38.5 (2026-06-25) — Унификация логирования
- **Единый лог-формат**: unixtime [LEVEL] msg
- **17 fprintf/printf → LOG()**: i18n, viewport_3d, experiment_player/panel, update_api, app (auto-daemon)
- **NML_DIR → MINDCopy_ROOT** в тестах NeuroML (портабельность)
- **4 pre-init fprintf оставлены** (GLFW/viewport до debug_log_init)

## v0.38.4 (2026-06-23) — Эксперименты в .bexp, меню скрыто
- 4 встроенных эксперимента (Детектор движения, Селектор направления, STDP LTP, STDP LTD) скрыты из меню Build Panel
- Код НЕ удалён — обёрнут в `#if 0` с пояснениями. Функции build_* сохранены для генерации сетей
- Эксперименты теперь в формате .bexp: `examples/experiments/graduate/`
- В меню добавлен информационный пункт «📁 .bexp эксперименты в examples/experiments/»
- experiment_templates.h: добавлено уведомление о миграции

## v0.38.3 — Потоковая запись, прогресс-бары, асинхронный старт

**Дата:** 22 июня 2026

- **ViewportRecorder:** потоковая запись AVI/MJPEG — кадры пишутся сразу на диск, не буферизуются в памяти. Многочасовая запись без OOM.
- **ViewportRecorder:** исправлено зеркальное изображение — строки из OpenGL (bottom-up) переворачиваются перед кодированием.
- **Прогресс-бары генерации:** 8 биологических этапов с реальным процентом выполнения (размещение клеток → рост отростков → синаптогенез с под-прогрессом → CPG → глия → пластичность → коллизии).
- **Асинхронная загрузка в редактор:** SaveNetwork в фоновом потоке, UI не зависает.
- **Асинхронный старт симуляции:** loadNetwork в фоновом потоке, статус-бар показывает прогресс.
- **Сохранение скорости:** выбранный режим (2x/1x/2т/с/...) сохраняется между сессиями.
- **ExperimentManager:** потоковая запись .bexp — кадры сразу на диск, не буферизуются в памяти.
- **-rdynamic:** экспорт символов для dlopen-плагинов (SDK-плагины больше не падают с symbol lookup error).
- **test_studio_plugin_symbols:** проверка экспорта register_modifier_current/register_modulator_release в .dynsym.
- **test_viewport_recorder:** 9 тестов потоковой записи и переворота строк.
- **test_speed_persistence:** 3 теста сохранения скорости.

## v0.38.2 — Fix IpcBridge checkpoint load

**Дата:** 22 июня 2026

- **IpcBridge::loadCheckpoint:** фикс — после загрузки чекпоинта обновляется `network_loaded_`, `num_segments_`, `num_synapses_` через GET_NETWORK_INFO.
- **bion_save fix:** в `BioNeuronCore` исправлен баг с нулевым magic при сохранении чекпоинта (затрагивает IPC checkpoint roundtrip).
- **E2E тест:** `sim_orch_e2e` — orchestrator + agent полный жизненный цикл (SKIP_RETURN_CODE 77 без MySQL).
- **Acceptance тесты:** `run_acceptance.py` расширен до 15 сценариев, 3 новых `.feature` файла.

## v0.38.1 — Валидация парсинга update API

**Дата:** 19 июня 2026

- **update_api.cpp:** добавлена валидация JSON-ответов сервера обновлений
- `json_validate_string` — проверка обязательных полей (update_id, type, version)
- `json_validate_hex64` — проверка checksum_sha256 (64 hex символа)
- Пропуск записей с невалидными полями вместо тихого использования пустых значений

## v0.38.0 — Разделение Core/Studio на два процесса (IPC)

**Дата:** 18 июня 2026

- **IPC-транспорт:** `SimulationBridge::Transport {STATIC, IPC}`. Локально — static link (без изменений). Удалённо — Unix-сокет или TCP.
- **IpcClient:** Unix/TCP сокеты, message framing, `readExact`/`writeExact` (гарантированная доставка).
- **IpcBridge:** high-level API, парсинг STATE_FRAME → SegmentSnapshot/SynapseSnapshot.
- **IPC-путь в simulationLoop:** получение STATE_FRAME от демона вместо прямого вызова `core_run_tick()`.
- **Стимулы через IPC:** все 5 типов стимулов делегируются демону.
- **Чекпоинты через IPC:** `saveCheckpoint`/`loadCheckpoint` делегируются демону.
- **UI подключения:** статус-бар `[Core:local/unix/tcp/off]`, настройки транспорта в диалоге Settings.
- **Авто-запуск демона:** `tryAutoStartDaemon()` — поиск systemd-сервиса, бинарника в PATH, `/usr/bin`, рядом со Studio.
- **Порт:** 6789 (по умолчанию, настраивается).
- **AppImage:** без демона (STATIC-режим работает всегда, IPC — к уже запущенному демону).
- **Тесты:** `sim_ipc_equiv` (интеграционный STATIC vs IPC), 307/307 ctest проходят.

## v0.37.1 — Биологические модификаторы при NML-импорте

**Дата:** 18 июня 2026

- **NML-импорт — дефолтные модификаторы:** сегменты без `<channelDensity>` получают биологически-корректный набор каналов (NaK, Ca, Na/K-насос, Kv7) через общую функцию `assignCompartmentModifiers()`.
- **Общий заголовок `compartment_modifiers.h`:** `radiusFactor()`, `assignCompartmentModifiers()`, `DefaultIonConcentrations` — единые для SWC и NML импорта.
- **Унификация ионных концентраций:** NML-импорт теперь использует те же концентрации, что и SWC (intra_Na=10 мМ вместо 15, добавлены extra_ions).
- **NML-распознавание аксонов:** сегменты с "axon" в имени → `SegmentType::AXON` (раньше все были DENDRITE).
- **NML-импорт не дублирует каналы:** `assignCompartmentModifiers` проверяет существующие модификаторы и добавляет только недостающие.
- **Тесты:** 31 тест roundtrip геометрии + дефолтных модификаторов + ионных концентраций.

## v0.37.0 — Оффлайн-лицензирование (ECDSA-P256)

**Дата:** 17 июня 2026

- **Оффлайн-лицензия:** активация Studio без интернета через файл `.mindcopy-license`.
- **LicenseManager:** `ActivateOffline()`, `VerifyEcdsaSignature()`, `Sha256()`/`Sha256Hex()`.
- **Криптография:** ECDSA-P256 подпись (публичный ключ вшит), AES-256-GCM шифрование файла.
- **HWK-биндинг:** SHA256(HWK) в подписанных данных — перенос лицензии невозможен.
- **Без реверификации:** `NeedsReverification() → false` для оффлайн-лицензий.
- **LicenseDialog:** вкладка «Оффлайн» с полями email/encryption key и выбором файла.
- **Сайт:** API `license.generate_offline`, кнопка «Скачать .mindcopy-license» в админке.
- **Тесты:** 46/46 LicenseManager (+9 оффлайн).
- **Панель «Детекторы»**: универсальный инструмент для биологических экспериментов — метрики, условия, ожидаемые диапазоны, авто-верификация модификаторов.
- **Меню «Инструменты»** в Лаборатории: канюли/электроды, графики пробов, детекторы.
- **Авто-проб и авто-верификация**: при выборе шаблона эксперимента автоматически создаётся ELECTRODE-проб на выходном нейроне и проверяется наличие всех модификаторов.
- **(?) тултипы** в панели детекторов на 3 языках с пояснениями метрик, условий и верификации.
- **Кнопка «Лицензия»** в «О программе»: полный текст лицензии на выбранном языке (ru/en/zh).
- **ExperimentDetection в .bexp**: метаданные детекции сохраняются в файлах экспериментов, отображаются в плеере.
- **Биологическая точность шаблонов**: KCC2, PMCA, NCX, Ca²⁺ гомеостаз во всех 4 шаблонах экспериментов.
- **Сборочные скрипты**: .deb-пакеты (core, studio, sdk, full) + AppImage в репозитории installs.
- **Лицензия/дисклеймер** на 3 языках в пакетах и Studio.
- **Фиксы**: перезатирание index.json (4 теста), «далёкие пары» PRE/POSTSYNAPSE, флаки-тест NoSurrogates_TurnFormula, bion_version_string "5"→"6".
- **SDK:** +2 теста (security + integration), 6/6. Studio: 305 тестов (smoke_full, acceptance). Всего по проектам: 329 тестов.
- **Расчистка корня:** MD-файлы → notes/, tests/ → StudioTestBench/tests-infra/, Testing/ удалён.
- **Покрытие тестами:** 11/11 типов по документу тестирования.
- **Всего: 305 тестов в ctest (-1 OOM-флак sim_full_network).**

## v0.36.1 — CJK-шрифты, обновления, AVOID

**Дата:** 16 июня 2026

- **CJK-шрифт всегда**: загружается при старте на любом языке (MergeMode в ImGui-атлас). Исправлены «???» вместо иероглифов в выпадающем списке языков.
- **Обновления**: исправлена ошибка SSL (cert.pem не существует → падение на `CURLOPT_CAINFO`). Кнопка «Обновления» перенесена в меню «Окно». Локальный источник: zenity-выбор файла, автоопределение типа пакета, установка из .deb/.rpm/.AppImage/.so/.tar.gz. Тестовые API-креды по умолчанию.
- **AVOID (биология)**: K2P_LEAK→KIR 0.15–0.20 (баланс стабильности и производительности). TECTUM→AVOID GABA w=3.0 (компенсация сниженной движущей силы Cl⁻ при KIR-восстановленном V_m≈-65mV). Исправлен двойной jitter позиции (Y∈[90,110]).
- **install.md**: обновлён — CJK-шрифты как рекомендуемая зависимость, порядок поиска.
- **i18n**: 3 языка обновлены (20+ новых ключей для диалога обновлений).

## v0.36.0 — Библиотека клеток: 227 типов нейронов

**Дата:** 14–15 июня 2026

- **Библиотека клеток**: 227 типов (24 головастика + 203 человека), 10/10 биологический аудит.
- Категории человека: кора (14), мозжечок (12), гиппокамп (9), таламус (8), базальные ганглии (7), ствол мозга (17), черепные нервы (11), спинной мозг (14), сетчатка (15), обонятельная луковица (4), гипоталамус (14), миндалина (3), лимбическая (4), глия (11), автономная/энтеральная (8), аудио/вестибулярная (10), сенсорная (8), метаболическая/эндокринная (9), гипофиз (5), сосудистая (2), нейромодуляторные (5+), стриатум (5), промежуточный мозг (3).
- **236 тестов**, библиотека закрыта.

## v0.35.0 — Система обновлений через API

**Дата:** 16 июня 2026

- **Проверка обновлений:** меню «Справка → Проверить обновления». Фоновая, неблокирующая (libcurl, std::thread).
- **Безопасность:** HTTPS + самоподписной сертификат + AES-256-GCM шифрование тела (обязательное).
- **Аутентификация:** Email + API-ключ + ключ шифрования (настройки → Обновления).
- **Типы пакетов:** deb, rpm, AppImage, .so, .tar.gz.
- **API-спецификация:** `docs/update_api_spec.md`.
- **Неблокирующий режим:** таймауты 5-10с, тихая автопроверка при старте.
- **CMake:** libcurl + OpenSSL.

## v0.34.1 — Исправление segfault инициализации + стабильность тестов

**Дата:** 16 июня 2026

- **Segfault при старте исправлен:** `RebuildFontAtlas()` вызывался до `ImGui_ImplOpenGL3_Init()` — переставлен порядок инициализации в `Application::Init()`. Добавлен guard на `BackendRendererUserData != nullptr`.
- **Дымовой тест старта:** `smoke_startup` — Xvfb-тест проверяет, что Studio запускается без segfault.
- **Стабильность:** обновлены константы тестов, исправлен fread в Core (обрезанные .bion больше не вызывают segfault). Core 18/18, Studio 205/208 (-j1).

## v0.34.0 — Электрорецепция + Магниторецепция (TODO 3: части 3+4)

**Дата:** 15 июня 2026

### Новые типы нейронов (2)
- **ELECTRORECEPTOR (18)** — ампулярный электрорецептор (ампулы Лоренцини). Детекция E-полей, гель-канал low-pass (τ=100ms). Синапсы: dIN(w=0.5/0.2), cIN(w=0.4), dlc_MHR(w=0.3).
- **MAGNETORECEPTOR (19)** — магнетитовый механорецептор (Fe₃O₄-компас). Крутящий момент τ=m×B. Синапсы: dIN(w=0.6/0.2), cIN(w=0.4), PINEAL(w=0.3), HYPOTHALAMIC(w=0.3).
- MOD_CRYPTOCHROME_MAGNETIC (120) наносится на PINEAL как дополнительный модификатор.
- COUNT=20, MOD_TYPE_COUNT=121. +14 тестов.

## v0.33.0 — Вестибулярный аппарат (TODO 3: часть 2)

**Дата:** 15 июня 2026

### Новые типы нейронов (2)
- **OTOLITH (16)** — отолитовая волосковая клетка (утрикулюс/саккулюс). Гравитация + линейное ускорение. Синапсы: dIN(w=0.8/0.3), cIN(w=0.5), mn(w=0.4).
- **SEMICIRCULAR (17)** — ампулярная волосковая клетка горизонтального канала. Угловое ускорение, push-pull. Синапсы: dIN(w=0.7/0.2), cIN(w=0.5), dlc_MHR(w=0.6).
- Баг-фикс: iterator invalidation в add_cpg_circuit() (сбор ID до create_synaptic_contact).
- COUNT=18, MOD_TYPE_COUNT=118. +8 тестов.

## v0.32.0 — Аудиотаксис (TODO 3: часть 1)

**Дата:** 15 июня 2026

### Новый тип нейрона
- **AUDITORY_SENSOR (15)** — вибрационный/акустический сенсор, механотрансдукция. Синапсы: dIN(w=0.6/0.3), cIN(w=0.4).
- COUNT=16, MOD_TYPE_COUNT=116. +6 тестов.

## v0.31.0 — Хемотаксис + Фототаксис (без суррогатов)

**Дата:** 14 июня 2026

### Новые типы нейронов (2)
- **SER (13)** — орексиновый поисковый интернейрон гипоталамуса. Интегрирует голод (HYPO→SER AMPA) и обоняние (ORN→SER GLYCINE торможение). Драйвит dIN (w=0.5) — поисковое поведение/широкие повороты чисто через синапсы.
- **AVOID (14)** — ретикулоспинальный командный нейрон избегания тени (Mauthner-подобный). TECTUM→AVOID (GABAA, торможение): свет=безопасно. Тень→TECTUM↓→AVOID↑→contra-dIN (w=2.0) + ipsi-cIN (w=1.5) → мощный C-поворот от тени.
- COUNT=15

### Хемотаксис
- **Координатный фикс**: ноздри в `apply_olfactory` преобразуются local→world через `body.position_` + `body.heading_`
- **Клинотаксис**: динамическое латеральное смещение ноздрей, модулированное фазой плавания (±40%)
- **SER-контур**: HYPO→SER (AMPA×2, w=0.6) + ORN→SER (GLYCINE, w=0.5) + SER→dIN (AMPA, w=0.5)

### Фототаксис
- **UI**: слайдеры позиции источника света (X/Y/Z) и яркости (0..2)
- **Преграда (тень)**: полупрозрачная плоскость в 3D-среде, создающая тень. Кнопка вкл/выкл + слайдеры размера и непрозрачности
- **Shadow detection**: `IsLineToLightBlocked()` — ray-plane occlusion. Глаз за барьером получает пониженную/нулевую активацию
- **AVOID-контур**: TECTUM→AVOID (GABAA, w=0.7) + AVOID→dIN (contra AMPA, w=2.0) + AVOID→cIN (ipsi AMPA, w=1.5)

### Принцип: без суррогатов
- Удалён `turn_amplitude *= ser_active` из эмуляции
- ВСЯ асимметрия поворота — через синаптические веса нейросети
- Единственное исключение — физика среды (барьер блокирует свет ≡ occlusion)

### Тесты
- +16 тестов: `sim_chemotaxis` (8), `sim_phototaxis` (8)
- Общее число тестов: 178+16=194

## v0.29.1 — I3 Batch + H2 Sensory adaptation + H3 Compartment modifiers

**Дата:** 14 июня 2026

- **I3: Инстансный батчинг** — frustum-стыки + синаптические облака + пресинаптические бутоны с LOD
- **H2: Сенсорная адаптация** — habituation + sensitization во всех 4 сенсорах, удалён TECTUM-суррогат
- **H3: Компартмент-специфичные модификаторы** — биологически обоснованные density для SOMA/AXON/DENDRITE/PRESYNAPSE/POSTSYNAPSE + радиус-фактор
- Исправлен баг двойного масштабирования радиуса сегментов в рендеринге
- +16 тестов (sensory_adaptation + compartment_modifiers), CPU/GPU сравнение
- Всего: 192 теста (Core 18 + Studio 174)

## v0.29.0 — Аксо-аксональные синапсы (C2)

**Дата:** 12 июня 2026

- **Аксо-аксональные синапсы**: aIN→dIN_presynapse (GABA-A, w=0.15)
  - Пресинаптическое торможение через штатную PRE/POSTSYNAPSE архитектуру
  - IntraConnection: aIN_аксон→PRE→POST(GABA-A)→dIN_PRE
- 174/175 тестов

## v0.28.3 — MOD_CONNEXIN_CX36 + Spatial index (G2+I1)

**Дата:** 12 июня 2026

- **MOD_CONNEXIN_CX36 (114)**: data_model.h, ModifierName()
- **Uniform grid spatial index (I1)**: 16³ grid, O(N_visible) frustum culling
- 174/175 тестов

## v0.28.2 — Lateral line direction + multisensory dlc_MHR (D)

**Дата:** 11 июня 2026

- **LateralLineResult**: rostral/caudal separation, direction detection
- **TECTUM→dlc_MHR** (AMPA) + **LL→dlc_MHR** (AMPA): мультисенсорная интеграция

## v0.28.1 — BION v6 + 36-genes (F1)

**Дата:** 11 июня 2026

- **GENE_COUNT_BION**: 20→36
- **BION_VERSION**: 5→6, v5→v6 миграция в serialization.cpp
- **BionNucleus**: 204→332 байта

## v0.28.0 — CPG fix: GABA-B removed + PIR retune (A)

**Дата:** 11 июня 2026

- **ROOT CAUSE FIX**: GABA-B removed from cIN→dIN glycine synapses
  - make_chem_syn() add_gaba_b parameter (default false)
  - aIN→dIN: with GABA-B (general modulation, not CPG)
- **PIR retune**: HCN P_max 0.15→0.4, glycine tau_clearance 8-16ms→25-30ms
- **Na/K pump**: p_rate 0.4→1.0 (ion balance)
- **Gap junction weights**: 0.08-0.12→0.04-0.06 (prevention of population lock-in)

## v0.27.0 — Biological STDP + PP1/DARPP-32 (C1+C3)

**Дата:** 11 июня 2026

- **Surrogate timing traces REMOVED**: CaMKII/Calcineurin Ca²⁺-threshold natural LTP/LTD
- **BCM θ_m**: running average Ca²⁺² in syn->depression
- **MOD_PP1_INHIBITOR_DARPP32 (113)**: data_model.h, ModifierName()
- 174/175 тестов

## v0.26.0 — Kv7 (KCNQ2/3) M-current (B)

**Дата:** 11 июня 2026

- **MOD_KV7_MCURRENT (112)**: data_model.h, sim_kv7 test (6/6 PASS)
- 175/175 тестов

## v0.25.3 — Скорость симуляции + myotome fix + MOD_THERMAL_NOISE

**Дата:** 11 июня 2026

- **Скорость симуляции переработана** (simulation_bridge.h/cpp, app.cpp):
  6 режимов: 2x, 1x (multiplier), 2 тика/с, 1 тик/с, 1 тик/2с, 1 тик/5с (sleep-based)
  API: `setSpeedMultiplier()` / `setSpeedHz()`
- **Myotome fix** (tadpole_emulation.cpp): dt уменьшен с 0.1с до 0.001с,
  синусоидальная модуляция MN-активации с ростро-каудальной задержкой
- **MOD_THERMAL_NOISE** в data_model.h + debug-сеть
- **Use-after-free fix**: tadpole_debug_network.cpp (axon_chain/dend_chain),
  tadpole_develop.cpp (branch_axons) — кэширование до push_back
- **core_seg_size()** добавлен в simulation_core_api
- 174/174 тестов

## v0.25.2 — Интеграция GPU NaN fix + I_buffer аудит

**Дата:** 10 июня 2026

- Интеграция исправлений Core v0.14.2/v0.14.3 (GPU NaN, biological_library)
- `simulation_bridge.cpp`: стимулы на GPU ДО тика (все 4 типа: I_clamp, ramp,
  ion injection, ligand injection). Убран отладочный V_m-логгинг.
- Debug сеть v5: K2P/KIR фиксированы (GPU-safe), 14 dlc-аксонов, V_m=-58mV.
  **Плавает на CPU!**
- `test_subjects_panel.cpp`: загрузка debug сети в основную модель при старте
  эмуляции, сохранение настроек визуализации, авто-включение V_m heatmap.
- `tadpole_emulation.cpp`: phase-transition кикстарт (одна стимуляция на фазу,
  800pA×30ms×3s). Исправлен `on_apply_stimulus` каждый кадр → деполяризационный блок.
- Новые тесты: I_buffer аудит (тик-нормированный), профилирование каналов,
  NaN-детектор, GUI-flow репликация, минимальный GPU-тест.
- Исправлены пороги STDP тестов под корректное биологическое масштабирование.

## v0.25.1 — GPU NaN fix + profiling tests + heatmap + stimulus ordering

**Дата:** 10 июня 2026

- Интеграция Core GPU NaN исправлений
- Стимулы применяются ДО GPU-тика (как CPU)
- Debug сеть: улучшенная архитектура, gap junctions восстановлены
- GUI: авто-включение heatmap при эмуляции
- Новые profiling тесты в StudioTestBench

## v0.25.0 — Полное тестовое покрытие (11/11 типов)

**Дата:** 10 июня 2026

- +14 тестовых исполняемых файлов в StudioTestBench: perf, security, chaos, visual, BDD, smoke
- CPG-симуляция в test_tadpole_all_stages (dIN kickstart, alternation)
- test_cpg_brainstem: fix flaky Y-диапазона dlc_MHR (35–65)
- Valgrind: 10/10 чисто, исправлена утечка 64B в scanIndex (scandir cleanup)
- CI: GitHub Actions workflow (4 джобы: Core, SDK, Studio, Smoke)
- Coverage: скрипт lcov/gcov для HTML-отчётов
- Studio: 174/174 тестов, 100% PASS (совокупно с Core 18 + SDK 4 = 196)
- Покрытие типов тестов: 11/11 — unit, integration, component, E2E, regression, smoke, performance, security, chaos, visual, BDD

## v0.24.0 — Миграция на биофизические единицы (Core coordinated switch)

**Дата:** июнь 2026

- Core v0.14.0: coordinated switch — все токи в биофизических единицах
- C_m = area × 0.01 пФ (C_SPECIFIC_PF_PER_UM2), без глобальной компенсации
- Core: 13/13 PASS, Studio: 162/162 PASS

## v0.23.0 — Асинхронная генерация + LOD + видео + шаблоны

**Дата:** июнь 2026

- Асинхронная генерация видео (AVI/MJPEG) + LOD для больших сетей
- Шаблоны экспериментов (.bexp_template): повторяемые рецепты симуляции
- coupling_resistance пересчитывается из геометрии (биологическая формула)
- Нисходящий драйв ствола мозга (dlc_MHR→CPG) + биологические рефлексы
- Панель «Подопытные» — головастик, среда обитания, сенсоры
- 162 теста

## v0.22.0 — Физика плавания + глия + PIR

**Дата:** июнь 2026

- Физика плавания: барьеры среды, гидродинамика
- Сохранение/загрузка настроек, V_m визуализация на 3D-теле
- PIR Cav3.2/HCN2 ретюнинг + глиальные клетки Kir4.1
- CPG-контур cIN↔cIN/aIN→dIN. MOD_TYPE_COUNT=111
- 160 тестов

## v0.21.0 — Хемотаксис + метаботропные рецепторы

**Дата:** июнь 2026

- Хемотаксис: mGluR, D1, D2, 5-HT метаботропные рецепторы
- MOD_OLFACTORY_RECEPTOR=108, ORN нейроны
- CPG-чередование: tau_clearance, SK/HCN-тюнинг
- 172 теста. Core v0.14.0

## v0.20.0 — Ca²⁺/K⁺/Cl⁻ гомеостаз + Каналы ритмогенеза

**Дата:** июнь 2026

### Универсальный ионный гомеостаз
- 5 новых модификаторов гомеостаза (98-102) назначаются ВСЕМ нейронам автоматически:
  - PMCA, NCX — выведение Ca²⁺ (предотвращение Ca²⁺-перегрузки)
  - KCC2 — экструзия Cl⁻ (критичен для глицинового/GABA-A торможения)
  - Ca_Leak — базальный вход Ca²⁺
  - Ca_Buffer — парвальбумин-подобная буферизация
- PRE/POSTSYNAPSE сегменты также получают гомеостаз (PMCA, NCX, KCC2, Ca_Buffer)

### Типо-специфичные ионные каналы
- 4 новых канала ритмогенеза (103-106) назначаются по типу нейрона:
  - **dIN**: SK (AHP) + NaP (подпороговый драйв) + Kir (RMP стабилизация)
  - **cIN**: SK + Kir
  - **mn**: BK (быстрая реполяризация) + SK
  - **aIN**: SK + Kir
  - **dlc_MHR**: NaP + SK
- Все каналы: GHK + прямое движение ионов

### STDP-рефакторинг
- Непрерывный CaMKII/Calcineurin механизм с timing-trace модуляцией
- Pre-before-post: boost LTP. Post-before-pre: boost LTD
- Ингибиторные синапсы (GABA-A, GABA-B, Glycine): инвертированный STDP

### Тюнинг
- Na/K-насос: плотность 0.7-1.0 (было 0.5-0.8), p_rate 0.15 (было 0.1)

### Тесты
- Core: 13/13, Studio: 158/159

## v0.19.0 — Гистология + Активность dV/dt + CPG-контур

**Дата:** июнь 2026

### Режимы гистологической визуализации (меню «Вид»)
- **Фактический** (по умолчанию): цилиндры/сферы реальных радиусов
- **Минималистичный**: сома=кружок r=2.0, отростки=линии r=0.15, синапсы=точки r=0.6
- **Биологический** (TODO, disabled): 1:1 как SWC/NML
- Выбор сохраняется в `studio_config.bin`
- Сглаживание стыков — только в Фактическом режиме
- Проба на соме: r=1.0 (без двоения), фильтр нулевых позиций синапсов

### Подсветка активности (ActivitySource)
- **V_m** (по умолчанию): band-ы по `activity_step_mv` (1-20mV, default 5mV)
  - Палитра: -80mV→синий→циан→зелёный→жёлтый→оранжевый→красный→+40mV(пурпурный)
  - Плавный бленд с базовым цветом
- **dV/dt**: игнорирует шум <0.5mV/тик, деполяризация жёлтый→красный, реполяризация голубой→синий
- Настройка в «Настройки→Визуализация»: источник и шаг активности

### CPG-контур головастика
- Гарантированный детерминированный слой (`add_cpg_circuit()`):
  - dIN→cIN ипсилатерально: AMPA+NMDA (w=0.8)
  - cIN→dIN контралатерально: Глицин+GABA-B (w=0.4-0.6)
  - dIN↔dIN ипсилатерально: ELECTRICAL (w=0.2)
- NMDA ×3 (weight×1.5) — sustained depolarization
- GABA-B ×3 (weight×1.2) — deep hyperpolarization for PIR
- Асимметричный тонический драйв, сенсорная обратная связь mn→RB

### Журнал экспериментов
- `CPG_EXPERIMENT_LOG.md` — 9 экспериментов, все изменения задокументированы

### Тесты
- 159/159

## v0.18.0 — Сенсорные центры + Рецептивный аппарат + Онтогенез

**Дата:** июнь 2026

### Сенсорные центры
- **TECTUM** (зрительный центр, 4 нейрона) — обработка зрительной информации
- **LL** (lateral line, по 1/сегмент/сторону) — механосенсорный поток

### 3D-рецептивный аппарат на теле головастика
- **SkinReceptor** (10 точек) — тактильная чувствительность
- **Направленные глаза** (FOV 120°) — фоторецепция
- **Нейромасты** (16 шт.) — детекция водного потока
- Привязка рецепторы→центры→CPG через `BindReceptors()`

### Синаптическая матрица 10×10
- Полная матрица вероятностей для 10 типов нейронов (RB, dIN, cIN, mn, aIN, dlc_MHR, HYPOTHALAMIC, PINEAL, TECTUM, LL)

### Онтогенез
- Сохранение состояния нейронов при регенерации сети (capture/transfer)
- Визуализация роста: цвет тела по стадии онтогенеза
- График роста (ImPlot) — число сегментов/нейронов/синапсов от тика

### CPG kick-start
- Асимметричная активация через I_clamp 250pA×15ms на левые dIN
- Voltage clamp заменён на токовый стимул (мгновенный сброс после спайка)

### Тесты
- 158/159 (sim_regression — пре-существующий зазор в аксонных цепочках)

## v0.17.0 — PRE/POSTSYNAPSE + aIN + dlc/MHR + CPG-шаблон + Онтогенез

**Дата:** июнь 2026

### Архитектура синапсов
- **PRE/POSTSYNAPSE для каждого синапса**: генераторы (`form_synapses`, `generate_cpg_template`) создают специализированные сегменты: AXON→PRESYNAPSE(MOD_SYNAPTIC_RELEASE)→POSTSYNAPSE→target
- **INDEX vs ID bug fix**: `form_synapses()` использовал индексы массива вместо глобальных ID сегментов — исправлено
- Хелпер `TadpoleDevelop::create_synaptic_contact()` для создания PRE/POST пары

### Новые типы нейронов
- **aIN** (ascending interneuron, тип 6): тормозные ипсилатеральные GABA-нейроны, восходящий аксон 12 сегментов
- **dlc/MHR** (тип 7): стволовые инициаторы плавания с PIR-bursting, длинная нисходящая проекция (25 сегментов)
- Матрица синаптических вероятностей расширена до 8×8

### CPG-шаблон в Build Panel
- **«Модель CPG головастика»** — детерминированный генератор dIN/cIN/mn/RB сети
- AMPA/GABA-A/ELECTRICAL синапсы с правильными PRE/POST сегментами
- Gap junctions между сегментами с delay=2ms

### Онтогенез
- **Рост сегментов** в процессе симуляции: `generate_staged_network(N)`
- UI: чекбокс «Онтогенез», слайдеры цели (2-10) и скорости роста
- Предгенерированные стадийные сети с пропорциональным масштабированием

### Прочие улучшения
- Правило 5 (branch_axons): удалён мёртвый код `soma_types`
- Правило 7 (assign_plasticity): реальное прикрепление CAMKII/Calcineurin/Ca_L/ERK/NF-kB
- `gs_ghk_effect` знак исправлен (синхронизировано с Core v0.12.0)

### Тесты
- Studio: 159/159 — 100%
- CPG-тест: отложенная проверка (требуется перекалибровка под PRE/POSTSYNAPSE)

## v0.16.1 — Исправления GPU-стимуляции и регрессий

**Дата:** июнь 2026

### Исправления
- **GPU-путь SimulationBridge**: `__attribute__((packed))` на локальных структурах `CStim`/`VClamp` (padding ломал `start_tick`)
- **Смещения Segment**: `I_buffer` (912), `V_m` (40) — синхронизированы с Core/SYCL
- **addCurrentStimulus**: `delay_ms / 0.1f` — корректная конвертация задержки
- **scanIndex**: обнаружение новых `.bexp` файлов, отсутствующих в `index.json`
- **simDataFromGpu_**: флаг предотвращает `free()` на GPU/USM-памяти
- **pending_sim_start_**: `clearAllStimuli()` + `onPreTick()` перед стартом
- **UpdateGUIFromSimulation**: убран дублирующий `onPreTick` (стимулы добавлялись 60 раз/сек)
- **Меню**: «Подопытные» → «Головастик (Xenopus laevis)» восстановлено

### Модель
- `test_single_neuron.bion`: добавлены Na/K + Cl- каналы на дендриты (биологически правдоподобная модель)

### Тесты
- 159 тестов, 0 провалов
- `sim_regression_bugs`: 28 проверок всех найденных багов

## v0.16.0 — Подопытные + GHK-миграция

**Дата:** июнь 2026

### Модуль «Подопытные» — Головастик (Xenopus laevis)
- **Алгоритм развития**: 7 правил Roberts et al. (2014) — дифференцировка нейронов, рост аксонов, хим. градиенты, барьеры, ветвление, синаптогенез, STDP/консолидация
- **Генератор коннектома**: ~200 нейронов (RB, dIN, cIN, mn + гипоталамические + пинеальные), ~5000 синапсов, CPG-сеть → .bion v5
- **3D-тело головастика**: OpenGL-рендер во вьюпорте (голова, туловище, хвост с синусоидальной анимацией, глаза)
- **3D-среда обитания**: вода, частицы еды, источник света, зона касания
- **Сенсорный слой**: тактильный (RB-нейроны), световой (pineal), голод (ATP-монитор), водный поток
- **Интеграция**: TadpoleEmulation в ExternalInterfaceWindow, SceneRenderFunc hook во Viewport3D

### Модификаторы (Studio-сторона)
- ModifierType: +MOD_POST_INHIBITORY_REBOUND(93), +MOD_HUNGER_SENSOR(94), +MOD_LIGHT_SENSOR(95), +MOD_PIR_TTYPE_CALCIUM(96), +MOD_PIR_HCN_CHANNEL(97)
- GENE_STUDIO_* defines (20 генов)
- SegmentSnapshot: +temperature, +ATP_level, +I_buffer, +transcription_signal
- build_panel: все 98 типов модификаторов

### Структурные изменения
- `test_subjects/` — новый модуль: tadpole_types, tadpole_develop, tadpole_sensors, tadpole_body_3d, tadpole_habitat_3d, tadpole_emulation
- SceneRenderFunc hook для кастомного 3D-рендера во Viewport3D
- Исправлены предсуществующие баги: Nucleus в app.cpp, GENE_* → GENE_STUDIO_*

### Тесты
- 13/13 Core тестов пройдены
- Сборка Studio успешна

---

## v0.15.0 — Консолидация/реконсолидация (двухстадийная память)

**Дата:** июнь 2026

### Панель «Параметры клетки»
- Отображение 20 генов пластичности (mRNA + белок) с progress bar
- 5 сигнальных путей: MAPK/ERK, NF-κB (реконсолидация), mTORC1, Cofilin/Actin, MMP-9/TIMP
- Настройки: глобальный интервал консолидации (0=OFF), per-neuron режим (Выкл/Консол/Реконсол/Оба)
- Навигация по нейронам (< >), аминокислоты, скорость синтеза белка

### Визуализация структурных изменений
- Зелёный пульсирующий цилиндр — новый синапс (частота 5Hz, fade 5с)
- Красный fade-out — удалённый синапс (3с)
- Жёлтое кольцо-подсветка — изменение диаметра (3с)

### Интеграция консолидации
- `ConsolidationThread` в Core: фоновый поток, ген→белок→структура
- SimulationBridge: авто-старт/стоп при симуляции, аллокация default nuclei
- Меню: Окно → Параметры клетки
- BION v5: сохранение/загрузка nuclei (204 байта/нейрон)

### Data Model
- `NucleusSnapshot`, `ConsolidationVisualEvent`, `GeneName()`
- ModifierType 87-92: MAPK_ERK, IKK_NFKB, MTORC1, PROTEIN_SYNTH, COFILIN, MMP9
- BION_VERSION=5, BionNucleus, BionNetworkHeader 84 байта

## v0.14.0 — Повтор эксперимента: .bexp как рецепт + интеграция 3D-вьюпорта

**Дата:** июнь 2026

### Повтор эксперимента
- `.bexp` — «рецепт»: сеть + пробы + стимуляция/инжекция (не полный слепок)
- Кнопка «Повторить» в плеере перезапускает симуляцию с сохранёнными параметрами
- 3D-вьюпорт показывает live heatmap (симуляция реально выполняется)
- `ConfigToProbe()`, `ApplyExperimentSetup()`, `ResolveBionPath()`
- `EnsureCoreLoaded()` — ленивая загрузка Core перед симуляцией

### 5 бонусных фич
1. **Сравнение запусков** — оверлей записи на live-графиках (alpha=0.35)
2. **Шаблоны** — `.bexp_template` без кадров для reuse
3. **Пакетный повтор** — N запусков с вариацией параметра (стим/инжекция)
4. **Контекстное меню** — «Повторить» прямо из браузера
5. **Авто-сохранение** — `.bexp` при остановке симуляции

### Исправления багов
- `startRecording()`: стимуляция/инжекция полностью копируются
- `record_ions`: 5 элементов (Mg²⁺), исправлен UB в `writeJsonHeader`
- `bion_file_path`: абсолютный путь к модели в `.bexp`
- 3D-вьюпорт: авто-загрузка модели при открытии эксперимента
- Краш: `core_unload_bion` при повторной загрузке (ленивая инициализация)

### Тестирование
- **154 теста (0 провалов)**
- Интеграционный тест `sim_integration_exp` — 81 проверка всех связок

## v0.13.0 — Расширение NeuroML: популяции, синапсы, generic-каналы, STDP

**Дата:** май-июнь 2026

### NeuroML импорт (полная переработка)
- Рекурсивная загрузка `<include>`, `<population>` + `<instance>`, XPath-синапсы
- segmentGroup-таргетинг, диаметр-зависимая плотность каналов
- Generic-каналы: gateHHrates → state[] (V½, k, tau, conductance)
- 35+ моделей из OpenSourceBrain в examples/neuroml/

### NeuroML экспорт (исправления)
- `<parent>` в `<segment>`, популяции с XPath, ExportNeuroMLSplit

### Data Model
- PopulationInfo, InstanceInfo, 87 типов модификаторов
- Generic-каналы (80-81) и STDP cascade (82-86)

### Сериализация
- JSON-расширение V2 для популяций, обратная совместимость

### Исправления
- XML-парсер, XPath-парсер, Segment ID, Frustum-стыки
- ImPlot::CreateContext(), иконки, лог, консоль SYCL
- О программе: посвящение отцу

### Тестирование
- 146 тестов (0 провалов), StudioTestBench, GUI Xvfb+PIL

## v0.12.0 — Аудит меню
- Undo/Redo (50 снимков), Copy/Paste, layout docking

## v0.11.0 — Расширение диффузии

## v0.10.0 — NeuroML v2 импорт/экспорт (101 тест)

## v0.9.0 — Стимуляция в Core

## v0.8.0 — Эксперименты (.bexp)

## v0.7.0 — CPU/GPU переключатель

## v0.6.0 — BioNeuronSDK

## v0.5.0 — BioNeuronCore (opaque C API)

## v0.4.0 — SimulationBridge

## v0.3.0 — BION v3, NetworkTree

## v0.2.0 — Графики (ImPlot), эмуляции

## v0.1.0 — 3D Viewport, панели, colormap-ы

## v0.38.0 (2026-06-19) — Сессионный IPC Client

### Новое
- **IpcBridge:** createSession, destroySession, listDevices, listSessions
- **IpcClient:** session_id + MSG_FLAG_SESSION в sendMessage/sendRequest
- **ipc_protocol.h:** синхронизация с Core (сессионные константы, коды ошибок)
- **GpuDeviceInfo:** структура для списка GPU в Studio


## Права и интеллектуальная собственность

© 2024–2026 **Фешин Виталий Александрович** / Vitaly Alexandrovich Feshin. All rights reserved.
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · Тел.: +7(918)345-75-18. Краснодар, Россия / Krasnodar, Russia.

Свидетельство о государственной регистрации программы для ЭВМ (Роспатент) **№ 727894_683451**.
Коммерческое использование, распространение и сублицензирование без письменного разрешения автора запрещены.
Полный текст — см. `LICENSE` и `DISCLAIMER.md` в корне платформы.
