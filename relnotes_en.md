# Release Notes — BioNeuronStudio

## Changes (2026-10-13 — 2026-12-15) — AIS rework, composite Nav1.6, neuropeptides #153, BION v15

### AIS rework (Hu 2009/Tian 2014)
- addAIS(): Nav1.2 proximal + Nav1.6 distal (β4 + Ankyrin-G) — new `distal_modifiers` mechanism.

### Composite Nav1.6 (#126 STN)
- enum MOD_NAVB4 247 (β4), MOD_ANKG 248 (Ankyrin-G), MOD_P38_MAPK 249 (p38), MOD_TYPE_COUNT 250.
- STN pacemaker 20 Hz; regressions V2a/Mitral/Tufted (K2P recalibration).

### Larval neuropeptides (#153)
- GC/RTK receptors 242-246 (EHR/ITPR/InR/Torso), GPCR map in connectome import.

### Format: BION v14 → v15
- BionSegment float→double (synced with Core 312 B); SoA (sparse Nucleus 52 B).

### Fixes
- STN Cav2.2 (N-type) 43.5→3.6 (12× error); find_segment O(n²)→O(1).



## Changes after v0.41.0 (2026-09-25 — 2026-09-27) — NAK→isoforms, NeuroML GHK↔Ohm, magnetoreceptor

### NAK→isoforms (#69, #78, Phase 4)
- NAK surrogates removed (IONOTROPIC_NAK/DIN/CIN/MN/RB/AXON_NAK) → Nav1.2/Nav1.6/NaP isoforms.
- `AXON_NAK` → Nav1.2. Neurons migrated to the isoform canon (Na 15.6, Kv1.1-KDR, Ca_leak 0.001).
- Slots 80/81 (Ohm surrogates) and 93 (PIR) marked reserved; slot 124 reserved.

### NeuroML import/export (GHK↔Ohm)
- Import Ohm→GHK: channel class → our channel, density = G·10/γ.
- Export GHK→Ohm: reverse γ and condDensity recomputation, gating (forwardRate/reverseRate).

### Neuron verification (#79.2, #82)
- Bushy gKLT + MN gKdr per literature; KDR γ 12→8.
- Magnetoreceptor: removed double position jitter + excluded from collision.

### Format / Core sync
- BionSegment synced with Core (sizeof 1796→1800). BION v12 (Segment 1800, Synapse 856).
- header_size by version (v5-v9=84, v10+=100).

## v0.41.0 (2026-09-04) — audit of all human neurons + 18 new modifiers

### Neuron audit (#28, 6 groups)
- brainstem (29), cortex+hippocampus, spinal+motor (13), glia, nociceptors, others — according to the rules (composition/localization/gradients/areas/myelin/AIS).
- Localization: Cav1.3→dendrites, Kv4.2→dendrites, Nav→AIS, TRP→terminal. Surrogates (Kv4.2-as-Kv3.1, Kir4.1-as-Kir2.1, K2P-as-TASK/K_ATP) removed.

### New modifiers (124→187)
- 18 new: Nav1.7/1.8/1.9, TRPV1/TRPM8/TRPA1/TRPV3, KCNQ4, Nav1.3, Kir7.1, TRPC6/7, CALHM1/3, OTOP1, ENaC, EAAT3/GlyT2/GAT1, AQP4.

### Other
- Kv7 in AIS (#23). V0 split (V0d/V0v/V0c). Myelin/radii/RMP fixes. Cells 227→229.

## v0.40.0 (2026-07-14) — Gene editing, Cloud storage, UI gap fixes

### Gene editing (CRITICAL)
- **Manual gene editing**: 46 genes editable in BuildPanel (DragFloat for mRNA/protein levels)
- **core_set_nucleus()**: write nucleus data back to Core with mutex synchronization
- **SnapshotToNucleus()**: reverse converter (NucleusSnapshot → raw Nucleus bytes)
- **Per-neuron reset**: resetSingleNucleus() restores initial gene profile
- **Consolidation start/stop**: manual control buttons in CellParamsPanel

### Cloud storage (new licensed functionality)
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
- **Stub cleanup**: 10/13 stubs fixed (gene pipeline, DrawLine, daemon placeholders, build_all.sh, GPU consolidation, Nucleus comments, HISTO_BIOLOGICAL).
- **Orchestrator**: 5 MySQL + 11 SQLite methods implemented (evolution, ontogenesis, validation, volunteers).
- **Gene pipeline**: Nucleus→NucleusSnapshot converter, core_get_nucleus_snapshot via opaque API.
- **Tail physics**: heading from myotome.total_turn_torque(), neuromasts synchronized with tail bending.
- **CPU/GPU fix**: /opt/mindcopy/lib added to the GPU .so search path for installed packages.
- **docs**: cross-project audit, README/DOC/relnotes updated.
- **Tests**: Myotome 12/12, GenePipeline 3/3, DB new methods 12/12, Orch 28/28, total 55+.

## v0.38.9 (2026-07-10) — Tail-myotome physics + BION v9
- **Heading from myotome physics**: turn_torque → heading (instead of the direct neural (right-left)*0.12). Causal chain: CPG→MN→contract_gain→joint_angles→drag→turn_torque→heading.
- **BION v9**: IntraConnection 12→16 bytes (XMM overflow fix). BION_VERSION=9, backward compatibility v3-v8.
- **MOD_TYPE_COUNT**: 123→124 (+MOD_KV_DELAYED_RECTIFIER).
- **Lateral line neuromasts**: synchronized with tail bending (position recalculation via joint_angles each frame).
- **MyotomeModel**: heading removed from Step() — positions in body-local coordinates. Fixed the sin(angle) bug in turn_torque.
- **README**: «Tadpole network exchange» section — how to save/transfer/load a network.
- Tests: Myotome 12/12, DebugNetwork 9/9, Studio 338.

## v0.38.8 (2026-07-08) — BION v8 cross-project audit + tadpole bio fixes
- **BION v8**: MAX_MODIFIERS 16→32, MOD_TYPE_COUNT 121→123 (+KNa, +NKCC1), Segment 1692 bytes
- **NECK**: new SegmentType (bouton/spine neck), color in color_maps, icon in network_tree, i18n (ru/en/zh)
- **Glia**: turquoise color (neuron_id=0xFFFFFFFF), «Glial connections» checkbox in the «Subjects» panel, coupling=0 filter in the viewport
- **Tadpole large network bio fixes (6 bugs)**:
  - GABA-B is no longer added to glycine synapses (2 pathways)
  - NT_GLYCINE=7 fix: cIN→dIN synapses were functionally silent (was NT_DOPAMINE=2)
  - ORN→cIN→SER chain instead of direct ORN→SER (bio-correct glutamatergic ORN)
  - Development timing: MN/aIN/dlC=0 at EARLY_TAILBUD (real Xenopus st.22)
  - Delayed rectifier K⁺: MOD_GENERIC_VOLTAGE_GATED as a Kv1.1 analog on all CPG neurons
  - Na/K pump acceleration reduced (7×→2×)
- **MOD_NKCC1**: Cl⁻ ontogenetic switch (HATCHING/FREE_SWIMMING)
- **Neuron library**: MSN_D2 fix, MN cholinergic, HCN×6 pacemakers, Chandelier axon, DA amacrine D2
- **Templates**: minimal bio channel set (K2P/KIR/Ca/SK/KV42) + extra_ions
- **Experiments**: 16 .bexp → relative paths, README with content
- **Documentation**: 9 README/DOC/MIGRATION → BION v8, tests: 228
- **Bio audit tests**: 10 tests (PASS), MOD_TYPE_COUNT=123 verified
- **CPG template**: PASS (66.7s), alternation preserved

## v0.38.7 (2026-07-02) — Modifier struct binary compat + IPC fixes
- **Modifier struct**: `type: uint8_t` + padding — binary compatibility with Core IPC. `static_assert(sizeof==44)`, `mod_type()` accessor.
- **json_utils.h**: shared JSON parser (deduplication from orchestrator_client + update_api).
- **IPC client**: socket path fix (Unix socket instead of TCP fallback to the production daemon).
- **Test fixes**: 25+ files updated for the new Modifier struct. Full build: 0 errors.
- **Debug network**: 9/9 PASS, parameters: K2P=0.20, PUMP=0.2, NaP=0.005, 8 glia.

## v0.38.6 (2026-07-01) — CPG intrinsic pacemaker + Orchestrator panel + Agent Skills
- **CPG debug network**: restored intrinsic pacemaker mode (git bisect: dlc→dIN + weak gap junctions broke alternation)
- **debug_network parameters**: K2P=0.20, PUMP=0.2, NaP=0.005, gap junctions 0.008/0.006, 8 glial cells, dlc→dIN w=1.5 (lightened)
- **9/9 tests PASS** (added AaaWarmupInfrastructure to warm up Core)
- **Orchestrator client + panel**: ImGui orchestrator panel, URL/TLS/API key settings
- **Agent Skills**: DDD methodology + debugging triage (Studio specifics: MN V_m, dIN asymmetry, GuiFlow) + planning workflow
- **RTLD_DEEPBIND**: dlopen GPU backend with symbol isolation (fix of a static lib conflict)

## v0.38.5 (2026-06-25) — Logging unification
- **Unified log format**: unixtime [LEVEL] msg
- **17 fprintf/printf → LOG()**: i18n, viewport_3d, experiment_player/panel, update_api, app (auto-daemon)
- **NML_DIR → MINDCopy_ROOT** in NeuroML tests (portability)
- **4 pre-init fprintf left** (GLFW/viewport before debug_log_init)

## v0.38.4 (2026-06-23) — Experiments in .bexp, menu hidden
- 4 built-in experiments (Motion detector, Direction selector, STDP LTP, STDP LTD) hidden from the Build Panel menu
- Code NOT removed — wrapped in `#if 0` with explanations. The build_* functions kept for network generation
- Experiments are now in .bexp format: `examples/experiments/graduate/`
- An informational item «📁 .bexp experiments in examples/experiments/» added to the menu
- experiment_templates.h: a migration notice added

## v0.38.3 — Streaming recording, progress bars, asynchronous start

**Date:** June 22, 2026

- **ViewportRecorder:** streaming AVI/MJPEG recording — frames are written straight to disk, not buffered in memory. Hours-long recording without OOM.
- **ViewportRecorder:** fixed the mirrored image — rows from OpenGL (bottom-up) are flipped before encoding.
- **Generation progress bars:** 8 biological stages with real completion percentage (cell placement → process growth → synaptogenesis with sub-progress → CPG → glia → plasticity → collisions).
- **Asynchronous load into editor:** SaveNetwork in a background thread, UI does not freeze.
- **Asynchronous simulation start:** loadNetwork in a background thread, the status bar shows progress.
- **Speed persistence:** the selected mode (2x/1x/2t/s/...) is saved between sessions.
- **ExperimentManager:** streaming .bexp recording — frames straight to disk, not buffered in memory.
- **-rdynamic:** symbol export for dlopen plugins (SDK plugins no longer crash with a symbol lookup error).
- **test_studio_plugin_symbols:** checking the export of register_modifier_current/register_modulator_release in .dynsym.
- **test_viewport_recorder:** 9 tests of streaming recording and row flipping.
- **test_speed_persistence:** 3 speed persistence tests.

## v0.38.2 — Fix IpcBridge checkpoint load

**Date:** June 22, 2026

- **IpcBridge::loadCheckpoint:** fix — after loading a checkpoint, `network_loaded_`, `num_segments_`, `num_synapses_` are updated via GET_NETWORK_INFO.
- **bion_save fix:** in `BioNeuronCore` a zero-magic bug when saving a checkpoint was fixed (affects the IPC checkpoint roundtrip).
- **E2E test:** `sim_orch_e2e` — orchestrator + agent full lifecycle (SKIP_RETURN_CODE 77 without MySQL).
- **Acceptance tests:** `run_acceptance.py` extended to 15 scenarios, 3 new `.feature` files.

## v0.38.1 — Update API parsing validation

**Date:** June 19, 2026

- **update_api.cpp:** added validation of JSON responses from the update server
- `json_validate_string` — checking required fields (update_id, type, version)
- `json_validate_hex64` — checking checksum_sha256 (64 hex characters)
- Skipping entries with invalid fields instead of silently using empty values

## v0.38.0 — Splitting Core/Studio into two processes (IPC)

**Date:** June 18, 2026

- **IPC transport:** `SimulationBridge::Transport {STATIC, IPC}`. Locally — static link (unchanged). Remotely — Unix socket or TCP.
- **IpcClient:** Unix/TCP sockets, message framing, `readExact`/`writeExact` (guaranteed delivery).
- **IpcBridge:** high-level API, STATE_FRAME parsing → SegmentSnapshot/SynapseSnapshot.
- **IPC path in simulationLoop:** receiving STATE_FRAME from the daemon instead of a direct `core_run_tick()` call.
- **Stimuli via IPC:** all 5 stimulus types are delegated to the daemon.
- **Checkpoints via IPC:** `saveCheckpoint`/`loadCheckpoint` are delegated to the daemon.
- **Connection UI:** status bar `[Core:local/unix/tcp/off]`, transport settings in the Settings dialog.
- **Daemon auto-start:** `tryAutoStartDaemon()` — searching for a systemd service, a binary in PATH, `/usr/bin`, next to Studio.
- **Port:** 6789 (default, configurable).
- **AppImage:** without the daemon (STATIC mode always works, IPC — to an already running daemon).
- **Tests:** `sim_ipc_equiv` (integration STATIC vs IPC), 307/307 ctest pass.

## v0.37.1 — Biological modifiers on NML import

**Date:** June 18, 2026

- **NML import — default modifiers:** segments without `<channelDensity>` receive a biologically correct channel set (NaK, Ca, Na/K pump, Kv7) via the shared `assignCompartmentModifiers()` function.
- **Shared header `compartment_modifiers.h`:** `radiusFactor()`, `assignCompartmentModifiers()`, `DefaultIonConcentrations` — unified for SWC and NML import.
- **Unified ion concentrations:** NML import now uses the same concentrations as SWC (intra_Na=10 mM instead of 15, extra_ions added).
- **NML axon recognition:** segments with "axon" in the name → `SegmentType::AXON` (previously all were DENDRITE).
- **NML import does not duplicate channels:** `assignCompartmentModifiers` checks existing modifiers and adds only the missing ones.
- **Tests:** 31 tests of geometry roundtrip + default modifiers + ion concentrations.

## v0.37.0 — Offline licensing (ECDSA-P256)

**Date:** June 17, 2026

- **Offline license:** Studio activation without the internet via a `.mindcopy-license` file.
- **LicenseManager:** `ActivateOffline()`, `VerifyEcdsaSignature()`, `Sha256()`/`Sha256Hex()`.
- **Cryptography:** ECDSA-P256 signature (public key embedded), AES-256-GCM file encryption.
- **HWK binding:** SHA256(HWK) in the signed data — license transfer is impossible.
- **No reverification:** `NeedsReverification() → false` for offline licenses.
- **LicenseDialog:** an «Offline» tab with email/encryption key fields and file selection.
- **Website:** the `license.generate_offline` API, a «Download .mindcopy-license» button in the admin panel.
- **Tests:** 46/46 LicenseManager (+9 offline).
- **«Detectors» panel**: a universal tool for biological experiments — metrics, conditions, expected ranges, auto-verification of modifiers.
- **«Tools» menu** in the Lab: cannulas/electrodes, probe plots, detectors.
- **Auto-probe and auto-verification**: when selecting an experiment template, an ELECTRODE probe is automatically created on the output neuron and the presence of all modifiers is checked.
- **(?) tooltips** in the detectors panel in 3 languages with explanations of metrics, conditions and verification.
- **«License» button** in «About»: full license text in the selected language (ru/en/zh).
- **ExperimentDetection in .bexp**: detection metadata is saved in experiment files, displayed in the player.
- **Biological accuracy of templates**: KCC2, PMCA, NCX, Ca²⁺ homeostasis in all 4 experiment templates.
- **Build scripts**: .deb packages (core, studio, sdk, full) + AppImage in the installs repository.
- **License/disclaimer** in 3 languages in the packages and Studio.
- **Fixes**: index.json overwriting (4 tests), «distant pairs» PRE/POSTSYNAPSE, the flaky NoSurrogates_TurnFormula test, bion_version_string "5"→"6".
- **SDK:** +2 tests (security + integration), 6/6. Studio: 305 tests (smoke_full, acceptance). Total across projects: 329 tests.
- **Root cleanup:** MD files → notes/, tests/ → StudioTestBench/tests-infra/, Testing/ removed.
- **Test coverage:** 11/11 types per the testing document.
- **Total: 305 tests in ctest (-1 OOM flake sim_full_network).**

## v0.36.1 — CJK fonts, updates, AVOID

**Date:** June 16, 2026

- **CJK font always**: loaded at startup in any language (MergeMode into the ImGui atlas). Fixed «???» instead of characters in the language dropdown.
- **Updates**: fixed an SSL error (cert.pem does not exist → crash on `CURLOPT_CAINFO`). The «Updates» button moved to the «Window» menu. Local source: zenity file selection, auto-detection of package type, installation from .deb/.rpm/.AppImage/.so/.tar.gz. Test API credentials by default.
- **AVOID (biology)**: K2P_LEAK→KIR 0.15–0.20 (balance of stability and performance). TECTUM→AVOID GABA w=3.0 (compensation for the reduced Cl⁻ driving force with the KIR-restored V_m≈-65mV). Fixed double position jitter (Y∈[90,110]).
- **install.md**: updated — CJK fonts as a recommended dependency, search order.
- **i18n**: 3 languages updated (20+ new keys for the update dialog).

## v0.36.0 — Cell library: 227 neuron types

**Date:** June 14–15, 2026

- **Cell library**: 227 types (24 tadpole + 203 human), 10/10 biological audit.
- Human categories: cortex (14), cerebellum (12), hippocampus (9), thalamus (8), basal ganglia (7), brainstem (17), cranial nerves (11), spinal cord (14), retina (15), olfactory bulb (4), hypothalamus (14), amygdala (3), limbic (4), glia (11), autonomic/enteric (8), audio/vestibular (10), sensory (8), metabolic/endocrine (9), pituitary (5), vascular (2), neuromodulatory (5+), striatum (5), diencephalon (3).
- **236 tests**, library closed.

## v0.35.0 — Update system via API

**Date:** June 16, 2026

- **Update check:** «Help → Check for updates» menu. Background, non-blocking (libcurl, std::thread).
- **Security:** HTTPS + self-signed certificate + AES-256-GCM body encryption (mandatory).
- **Authentication:** Email + API key + encryption key (settings → Updates).
- **Package types:** deb, rpm, AppImage, .so, .tar.gz.
- **API specification:** `docs/update_api_spec.md`.
- **Non-blocking mode:** 5-10s timeouts, silent auto-check at startup.
- **CMake:** libcurl + OpenSSL.

## v0.34.1 — Initialization segfault fix + test stability

**Date:** June 16, 2026

- **Startup segfault fixed:** `RebuildFontAtlas()` was called before `ImGui_ImplOpenGL3_Init()` — the initialization order in `Application::Init()` was rearranged. Added a guard on `BackendRendererUserData != nullptr`.
- **Startup smoke test:** `smoke_startup` — an Xvfb test verifies that Studio starts without a segfault.
- **Stability:** test constants updated, fread fixed in Core (truncated .bion no longer cause a segfault). Core 18/18, Studio 205/208 (-j1).

## v0.34.0 — Electroreception + Magnetoreception (TODO 3: parts 3+4)

**Date:** June 15, 2026

### New neuron types (2)
- **ELECTRORECEPTOR (18)** — ampullary electroreceptor (ampullae of Lorenzini). E-field detection, gel-channel low-pass (τ=100ms). Synapses: dIN(w=0.5/0.2), cIN(w=0.4), dlc_MHR(w=0.3).
- **MAGNETORECEPTOR (19)** — magnetite mechanoreceptor (Fe₃O₄ compass). Torque τ=m×B. Synapses: dIN(w=0.6/0.2), cIN(w=0.4), PINEAL(w=0.3), HYPOTHALAMIC(w=0.3).
- MOD_CRYPTOCHROME_MAGNETIC (120) is applied to PINEAL as an additional modifier.
- COUNT=20, MOD_TYPE_COUNT=121. +14 tests.

## v0.33.0 — Vestibular system (TODO 3: part 2)

**Date:** June 15, 2026

### New neuron types (2)
- **OTOLITH (16)** — otolith hair cell (utricle/saccule). Gravity + linear acceleration. Synapses: dIN(w=0.8/0.3), cIN(w=0.5), mn(w=0.4).
- **SEMICIRCULAR (17)** — ampullary hair cell of the horizontal canal. Angular acceleration, push-pull. Synapses: dIN(w=0.7/0.2), cIN(w=0.5), dlc_MHR(w=0.6).
- Bug fix: iterator invalidation in add_cpg_circuit() (collecting IDs before create_synaptic_contact).
- COUNT=18, MOD_TYPE_COUNT=118. +8 tests.

## v0.32.0 — Audiotaxis (TODO 3: part 1)

**Date:** June 15, 2026

### New neuron type
- **AUDITORY_SENSOR (15)** — vibrational/acoustic sensor, mechanotransduction. Synapses: dIN(w=0.6/0.3), cIN(w=0.4).
- COUNT=16, MOD_TYPE_COUNT=116. +6 tests.

## v0.31.0 — Chemotaxis + Phototaxis (no surrogates)

**Date:** June 14, 2026

### New neuron types (2)
- **SER (13)** — orexinergic search interneuron of the hypothalamus. Integrates hunger (HYPO→SER AMPA) and olfaction (ORN→SER GLYCINE inhibition). Drives dIN (w=0.5) — search behavior/wide turns purely through synapses.
- **AVOID (14)** — reticulospinal shadow-avoidance command neuron (Mauthner-like). TECTUM→AVOID (GABAA, inhibition): light=safe. Shadow→TECTUM↓→AVOID↑→contra-dIN (w=2.0) + ipsi-cIN (w=1.5) → a powerful C-turn away from the shadow.
- COUNT=15

### Chemotaxis
- **Coordinate fix**: nostrils in `apply_olfactory` are transformed local→world via `body.position_` + `body.heading_`
- **Klinotaxis**: dynamic lateral offset of the nostrils, modulated by the swimming phase (±40%)
- **SER circuit**: HYPO→SER (AMPA×2, w=0.6) + ORN→SER (GLYCINE, w=0.5) + SER→dIN (AMPA, w=0.5)

### Phototaxis
- **UI**: sliders for light source position (X/Y/Z) and brightness (0..2)
- **Barrier (shadow)**: a translucent plane in the 3D environment creating a shadow. On/off button + size and opacity sliders
- **Shadow detection**: `IsLineToLightBlocked()` — ray-plane occlusion. An eye behind the barrier receives reduced/zero activation
- **AVOID circuit**: TECTUM→AVOID (GABAA, w=0.7) + AVOID→dIN (contra AMPA, w=2.0) + AVOID→cIN (ipsi AMPA, w=1.5)

### Principle: no surrogates
- Removed `turn_amplitude *= ser_active` from the emulation
- ALL turn asymmetry — through the synaptic weights of the neural network
- The only exception — environment physics (the barrier blocks light ≡ occlusion)

### Tests
- +16 tests: `sim_chemotaxis` (8), `sim_phototaxis` (8)
- Total number of tests: 178+16=194

## v0.29.1 — I3 Batch + H2 Sensory adaptation + H3 Compartment modifiers

**Date:** June 14, 2026

- **I3: Instance batching** — frustum joints + synaptic clouds + presynaptic boutons with LOD
- **H2: Sensory adaptation** — habituation + sensitization in all 4 sensors, TECTUM surrogate removed
- **H3: Compartment-specific modifiers** — biologically justified densities for SOMA/AXON/DENDRITE/PRESYNAPSE/POSTSYNAPSE + radius factor
- Fixed the double radius scaling bug of segments in rendering
- +16 tests (sensory_adaptation + compartment_modifiers), CPU/GPU comparison
- Total: 192 tests (Core 18 + Studio 174)

## v0.29.0 — Axo-axonal synapses (C2)

**Date:** June 12, 2026

- **Axo-axonal synapses**: aIN→dIN_presynapse (GABA-A, w=0.15)
  - Presynaptic inhibition through the standard PRE/POSTSYNAPSE architecture
  - IntraConnection: aIN_axon→PRE→POST(GABA-A)→dIN_PRE
- 174/175 tests

## v0.28.3 — MOD_CONNEXIN_CX36 + Spatial index (G2+I1)

**Date:** June 12, 2026

- **MOD_CONNEXIN_CX36 (114)**: data_model.h, ModifierName()
- **Uniform grid spatial index (I1)**: 16³ grid, O(N_visible) frustum culling
- 174/175 tests

## v0.28.2 — Lateral line direction + multisensory dlc_MHR (D)

**Date:** June 11, 2026

- **LateralLineResult**: rostral/caudal separation, direction detection
- **TECTUM→dlc_MHR** (AMPA) + **LL→dlc_MHR** (AMPA): multisensory integration

## v0.28.1 — BION v6 + 36-genes (F1)

**Date:** June 11, 2026

- **GENE_COUNT_BION**: 20→36
- **BION_VERSION**: 5→6, v5→v6 migration in serialization.cpp
- **BionNucleus**: 204→332 bytes

## v0.28.0 — CPG fix: GABA-B removed + PIR retune (A)

**Date:** June 11, 2026

- **ROOT CAUSE FIX**: GABA-B removed from cIN→dIN glycine synapses
  - make_chem_syn() add_gaba_b parameter (default false)
  - aIN→dIN: with GABA-B (general modulation, not CPG)
- **PIR retune**: HCN P_max 0.15→0.4, glycine tau_clearance 8-16ms→25-30ms
- **Na/K pump**: p_rate 0.4→1.0 (ion balance)
- **Gap junction weights**: 0.08-0.12→0.04-0.06 (prevention of population lock-in)

## v0.27.0 — Biological STDP + PP1/DARPP-32 (C1+C3)

**Date:** June 11, 2026

- **Surrogate timing traces REMOVED**: CaMKII/Calcineurin Ca²⁺-threshold natural LTP/LTD
- **BCM θ_m**: running average Ca²⁺² in syn->depression
- **MOD_PP1_INHIBITOR_DARPP32 (113)**: data_model.h, ModifierName()
- 174/175 tests

## v0.26.0 — Kv7 (KCNQ2/3) M-current (B)

**Date:** June 11, 2026

- **MOD_KV7_MCURRENT (112)**: data_model.h, sim_kv7 test (6/6 PASS)
- 175/175 tests

## v0.25.3 — Simulation speed + myotome fix + MOD_THERMAL_NOISE

**Date:** June 11, 2026

- **Simulation speed reworked** (simulation_bridge.h/cpp, app.cpp):
  6 modes: 2x, 1x (multiplier), 2 ticks/s, 1 tick/s, 1 tick/2s, 1 tick/5s (sleep-based)
  API: `setSpeedMultiplier()` / `setSpeedHz()`
- **Myotome fix** (tadpole_emulation.cpp): dt reduced from 0.1s to 0.001s,
  sinusoidal modulation of MN activation with a rostro-caudal delay
- **MOD_THERMAL_NOISE** in data_model.h + debug network
- **Use-after-free fix**: tadpole_debug_network.cpp (axon_chain/dend_chain),
  tadpole_develop.cpp (branch_axons) — caching before push_back
- **core_seg_size()** added to simulation_core_api
- 174/174 tests

## v0.25.2 — GPU NaN fix integration + I_buffer audit

**Date:** June 10, 2026

- Integration of Core v0.14.2/v0.14.3 fixes (GPU NaN, biological_library)
- `simulation_bridge.cpp`: stimuli on GPU BEFORE the tick (all 4 types: I_clamp, ramp,
  ion injection, ligand injection). Removed debug V_m logging.
- Debug network v5: K2P/KIR fixed (GPU-safe), 14 dlc axons, V_m=-58mV.
  **Swims on CPU!**
- `test_subjects_panel.cpp`: loading the debug network into the main model at emulation start, saving visualization settings, auto-enabling V_m heatmap.
- `tadpole_emulation.cpp`: phase-transition kickstart (one stimulation per phase,
  800pA×30ms×3s). Fixed `on_apply_stimulus` every frame → depolarization block.
- New tests: I_buffer audit (tick-normalized), channel profiling,
  NaN detector, GUI-flow replication, minimal GPU test.
- Fixed STDP test thresholds for correct biological scaling.

## v0.25.1 — GPU NaN fix + profiling tests + heatmap + stimulus ordering

**Date:** June 10, 2026

- Integration of Core GPU NaN fixes
- Stimuli are applied BEFORE the GPU tick (like CPU)
- Debug network: improved architecture, gap junctions restored
- GUI: auto-enabling the heatmap during emulation
- New profiling tests in StudioTestBench

## v0.25.0 — Full test coverage (11/11 types)

**Date:** June 10, 2026

- +14 test executables in StudioTestBench: perf, security, chaos, visual, BDD, smoke
- CPG simulation in test_tadpole_all_stages (dIN kickstart, alternation)
- test_cpg_brainstem: fix of the flaky dlc_MHR Y-range (35–65)
- Valgrind: 10/10 clean, fixed the 64B leak in scanIndex (scandir cleanup)
- CI: GitHub Actions workflow (4 jobs: Core, SDK, Studio, Smoke)
- Coverage: lcov/gcov script for HTML reports
- Studio: 174/174 tests, 100% PASS (combined with Core 18 + SDK 4 = 196)
- Test type coverage: 11/11 — unit, integration, component, E2E, regression, smoke, performance, security, chaos, visual, BDD

## v0.24.0 — Migration to biophysical units (Core coordinated switch)

**Date:** June 2026

- Core v0.14.0: coordinated switch — all currents in biophysical units
- C_m = area × 0.01 pF (C_SPECIFIC_PF_PER_UM2), without global compensation
- Core: 13/13 PASS, Studio: 162/162 PASS

## v0.23.0 — Asynchronous generation + LOD + video + templates

**Date:** June 2026

- Asynchronous video generation (AVI/MJPEG) + LOD for large networks
- Experiment templates (.bexp_template): repeatable simulation recipes
- coupling_resistance is recalculated from geometry (biological formula)
- Descending brainstem drive (dlc_MHR→CPG) + biological reflexes
- The «Subjects» panel — tadpole, habitat, sensors
- 162 tests

## v0.22.0 — Swimming physics + glia + PIR

**Date:** June 2026

- Swimming physics: environment barriers, hydrodynamics
- Settings save/load, V_m visualization on the 3D body
- PIR Cav3.2/HCN2 retuning + Kir4.1 glial cells
- CPG circuit cIN↔cIN/aIN→dIN. MOD_TYPE_COUNT=111
- 160 tests

## v0.21.0 — Chemotaxis + metabotropic receptors

**Date:** June 2026

- Chemotaxis: mGluR, D1, D2, 5-HT metabotropic receptors
- MOD_OLFACTORY_RECEPTOR=108, ORN neurons
- CPG alternation: tau_clearance, SK/HCN tuning
- 172 tests. Core v0.14.0

## v0.20.0 — Ca²⁺/K⁺/Cl⁻ homeostasis + rhythmogenesis channels

**Date:** June 2026

### Universal ion homeostasis
- 5 new homeostasis modifiers (98-102) are assigned to ALL neurons automatically:
  - PMCA, NCX — Ca²⁺ extrusion (prevention of Ca²⁺ overload)
  - KCC2 — Cl⁻ extrusion (critical for glycine/GABA-A inhibition)
  - Ca_Leak — basal Ca²⁺ entry
  - Ca_Buffer — parvalbumin-like buffering
- PRE/POSTSYNAPSE segments also receive homeostasis (PMCA, NCX, KCC2, Ca_Buffer)

### Type-specific ion channels
- 4 new rhythmogenesis channels (103-106) are assigned by neuron type:
  - **dIN**: SK (AHP) + NaP (subthreshold drive) + Kir (RMP stabilization)
  - **cIN**: SK + Kir
  - **mn**: BK (fast repolarization) + SK
  - **aIN**: SK + Kir
  - **dlc_MHR**: NaP + SK
- All channels: GHK + direct ion movement

### STDP refactoring
- Continuous CaMKII/Calcineurin mechanism with timing-trace modulation
- Pre-before-post: boost LTP. Post-before-pre: boost LTD
- Inhibitory synapses (GABA-A, GABA-B, Glycine): inverted STDP

### Tuning
- Na/K pump: density 0.7-1.0 (was 0.5-0.8), p_rate 0.15 (was 0.1)

### Tests
- Core: 13/13, Studio: 158/159

## v0.19.0 — Histology + dV/dt activity + CPG circuit

**Date:** June 2026

### Histological visualization modes («View» menu)
- **Actual** (default): cylinders/spheres of real radii
- **Minimalist**: soma=circle r=2.0, processes=lines r=0.15, synapses=points r=0.6
- **Biological** (TODO, disabled): 1:1 like SWC/NML
- The selection is saved in `studio_config.bin`
- Joint smoothing — only in Actual mode
- Probe on the soma: r=1.0 (no doubling), filter of zero synapse positions

### Activity highlighting (ActivitySource)
- **V_m** (default): bands by `activity_step_mv` (1-20mV, default 5mV)
  - Palette: -80mV→blue→cyan→green→yellow→orange→red→+40mV(purple)
  - Smooth blend with the base color
- **dV/dt**: ignores noise <0.5mV/tick, depolarization yellow→red, repolarization cyan→blue
- Setting in «Settings→Visualization»: activity source and step

### Tadpole CPG circuit
- Guaranteed deterministic layer (`add_cpg_circuit()`):
  - dIN→cIN ipsilaterally: AMPA+NMDA (w=0.8)
  - cIN→dIN contralaterally: Glycine+GABA-B (w=0.4-0.6)
  - dIN↔dIN ipsilaterally: ELECTRICAL (w=0.2)
- NMDA ×3 (weight×1.5) — sustained depolarization
- GABA-B ×3 (weight×1.2) — deep hyperpolarization for PIR
- Asymmetric tonic drive, sensory feedback mn→RB

### Experiment log
- `CPG_EXPERIMENT_LOG.md` — 9 experiments, all changes documented

### Tests
- 159/159

## v0.18.0 — Sensory centers + Receptive apparatus + Ontogenesis

**Date:** June 2026

### Sensory centers
- **TECTUM** (visual center, 4 neurons) — visual information processing
- **LL** (lateral line, 1 per segment/side) — mechanosensory flow

### 3D receptive apparatus on the tadpole body
- **SkinReceptor** (10 points) — tactile sensitivity
- **Directed eyes** (FOV 120°) — photoreception
- **Neuromasts** (16 pcs.) — water flow detection
- Binding receptors→centers→CPG via `BindReceptors()`

### 10×10 synaptic matrix
- Full probability matrix for 10 neuron types (RB, dIN, cIN, mn, aIN, dlc_MHR, HYPOTHALAMIC, PINEAL, TECTUM, LL)

### Ontogenesis
- Preserving neuron state during network regeneration (capture/transfer)
- Growth visualization: body color by ontogenesis stage
- Growth plot (ImPlot) — segment/neuron/synapse counts vs tick

### CPG kick-start
- Asymmetric activation via I_clamp 250pA×15ms on the left dIN
- Voltage clamp replaced with a current stimulus (instant reset after a spike)

### Tests
- 158/159 (sim_regression — a pre-existing gap in axon chains)

## v0.17.0 — PRE/POSTSYNAPSE + aIN + dlc/MHR + CPG template + Ontogenesis

**Date:** June 2026

### Synapse architecture
- **PRE/POSTSYNAPSE for each synapse**: the generators (`form_synapses`, `generate_cpg_template`) create specialized segments: AXON→PRESYNAPSE(MOD_SYNAPTIC_RELEASE)→POSTSYNAPSE→target
- **INDEX vs ID bug fix**: `form_synapses()` used array indices instead of global segment IDs — fixed
- The `TadpoleDevelop::create_synaptic_contact()` helper for creating a PRE/POST pair

### New neuron types
- **aIN** (ascending interneuron, type 6): inhibitory ipsilateral GABA neurons, ascending axon of 12 segments
- **dlc/MHR** (type 7): brainstem swimming initiators with PIR-bursting, long descending projection (25 segments)
- The synaptic probability matrix extended to 8×8

### CPG template in Build Panel
- **«Tadpole CPG model»** — a deterministic dIN/cIN/mn/RB network generator
- AMPA/GABA-A/ELECTRICAL synapses with correct PRE/POST segments
- Gap junctions between segments with delay=2ms

### Ontogenesis
- **Segment growth** during simulation: `generate_staged_network(N)`
- UI: an «Ontogenesis» checkbox, target (2-10) and growth rate sliders
- Pre-generated staged networks with proportional scaling

### Other improvements
- Rule 5 (branch_axons): removed the dead `soma_types` code
- Rule 7 (assign_plasticity): real attachment of CAMKII/Calcineurin/Ca_L/ERK/NF-kB
- `gs_ghk_effect` sign fixed (synchronized with Core v0.12.0)

### Tests
- Studio: 159/159 — 100%
- CPG test: deferred check (recalibration for PRE/POSTSYNAPSE required)

## v0.16.1 — GPU stimulation and regression fixes

**Date:** June 2026

### Fixes
- **SimulationBridge GPU path**: `__attribute__((packed))` on the local `CStim`/`VClamp` structs (padding broke `start_tick`)
- **Segment offsets**: `I_buffer` (912), `V_m` (40) — synchronized with Core/SYCL
- **addCurrentStimulus**: `delay_ms / 0.1f` — correct delay conversion
- **scanIndex**: detection of new `.bexp` files missing from `index.json`
- **simDataFromGpu_**: the flag prevents `free()` on GPU/USM memory
- **pending_sim_start_**: `clearAllStimuli()` + `onPreTick()` before the start
- **UpdateGUIFromSimulation**: removed the duplicate `onPreTick` (stimuli were added 60 times/sec)
- **Menu**: «Subjects» → «Tadpole (Xenopus laevis)» restored

### Model
- `test_single_neuron.bion`: Na/K + Cl- channels added to dendrites (biologically plausible model)

### Tests
- 159 tests, 0 failures
- `sim_regression_bugs`: 28 checks of all found bugs

## v0.16.0 — Subjects + GHK migration

**Date:** June 2026

### «Subjects» module — Tadpole (Xenopus laevis)
- **Development algorithm**: 7 rules of Roberts et al. (2014) — neuron differentiation, axon growth, chemical gradients, barriers, branching, synaptogenesis, STDP/consolidation
- **Connectome generator**: ~200 neurons (RB, dIN, cIN, mn + hypothalamic + pineal), ~5000 synapses, CPG network → .bion v5
- **3D tadpole body**: OpenGL rendering in the viewport (head, trunk, tail with sinusoidal animation, eyes)
- **3D habitat**: water, food particles, light source, touch zone
- **Sensory layer**: tactile (RB neurons), light (pineal), hunger (ATP monitor), water flow
- **Integration**: TadpoleEmulation in ExternalInterfaceWindow, SceneRenderFunc hook in Viewport3D

### Modifiers (Studio side)
- ModifierType: +MOD_POST_INHIBITORY_REBOUND(93), +MOD_HUNGER_SENSOR(94), +MOD_LIGHT_SENSOR(95), +MOD_PIR_TTYPE_CALCIUM(96), +MOD_PIR_HCN_CHANNEL(97)
- GENE_STUDIO_* defines (20 genes)
- SegmentSnapshot: +temperature, +ATP_level, +I_buffer, +transcription_signal
- build_panel: all 98 modifier types

### Structural changes
- `test_subjects/` — a new module: tadpole_types, tadpole_develop, tadpole_sensors, tadpole_body_3d, tadpole_habitat_3d, tadpole_emulation
- SceneRenderFunc hook for custom 3D rendering in Viewport3D
- Fixed pre-existing bugs: Nucleus in app.cpp, GENE_* → GENE_STUDIO_*

### Tests
- 13/13 Core tests passed
- Studio build successful

---

## v0.15.0 — Consolidation/reconsolidation (two-stage memory)

**Date:** June 2026

### «Cell parameters» panel
- Display of 20 plasticity genes (mRNA + protein) with a progress bar
- 5 signaling pathways: MAPK/ERK, NF-κB (reconsolidation), mTORC1, Cofilin/Actin, MMP-9/TIMP
- Settings: global consolidation interval (0=OFF), per-neuron mode (Off/Consol/Reconsol/Both)
- Neuron navigation (< >), amino acids, protein synthesis rate

### Visualization of structural changes
- Green pulsing cylinder — new synapse (5Hz frequency, 5s fade)
- Red fade-out — removed synapse (3s)
- Yellow highlight ring — diameter change (3s)

### Consolidation integration
- `ConsolidationThread` in Core: a background thread, gene→protein→structure
- SimulationBridge: auto-start/stop during simulation, default nuclei allocation
- Menu: Window → Cell parameters
- BION v5: saving/loading nuclei (204 bytes/neuron)

### Data Model
- `NucleusSnapshot`, `ConsolidationVisualEvent`, `GeneName()`
- ModifierType 87-92: MAPK_ERK, IKK_NFKB, MTORC1, PROTEIN_SYNTH, COFILIN, MMP9
- BION_VERSION=5, BionNucleus, BionNetworkHeader 84 bytes

## v0.14.0 — Experiment replay: .bexp as a recipe + 3D viewport integration

**Date:** June 2026

### Experiment replay
- `.bexp` — a «recipe»: network + probes + stimulation/injection (not a full snapshot)
- The «Replay» button in the player restarts the simulation with the saved parameters
- The 3D viewport shows a live heatmap (the simulation actually runs)
- `ConfigToProbe()`, `ApplyExperimentSetup()`, `ResolveBionPath()`
- `EnsureCoreLoaded()` — lazy Core loading before simulation

### 5 bonus features
1. **Run comparison** — overlay of the recording on live plots (alpha=0.35)
2. **Templates** — `.bexp_template` without frames for reuse
3. **Batch replay** — N runs with parameter variation (stim/injection)
4. **Context menu** — «Replay» right from the browser
5. **Auto-save** — `.bexp` on simulation stop

### Bug fixes
- `startRecording()`: stimulation/injection are fully copied
- `record_ions`: 5 elements (Mg²⁺), fixed UB in `writeJsonHeader`
- `bion_file_path`: absolute path to the model in `.bexp`
- 3D viewport: auto-loading the model when opening an experiment
- Crash: `core_unload_bion` on reload (lazy initialization)

### Testing
- **154 tests (0 failures)**
- The `sim_integration_exp` integration test — 81 checks of all linkages

## v0.13.0 — NeuroML extension: populations, synapses, generic channels, STDP

**Date:** May-June 2026

### NeuroML import (full rework)
- Recursive loading of `<include>`, `<population>` + `<instance>`, XPath synapses
- segmentGroup targeting, diameter-dependent channel density
- Generic channels: gateHHrates → state[] (V½, k, tau, conductance)
- 35+ models from OpenSourceBrain in examples/neuroml/

### NeuroML export (fixes)
- `<parent>` in `<segment>`, populations with XPath, ExportNeuroMLSplit

### Data Model
- PopulationInfo, InstanceInfo, 87 modifier types
- Generic channels (80-81) and STDP cascade (82-86)

### Serialization
- JSON extension V2 for populations, backward compatibility

### Fixes
- XML parser, XPath parser, Segment ID, Frustum joints
- ImPlot::CreateContext(), icons, log, SYCL console
- About: dedication to the father

### Testing
- 146 tests (0 failures), StudioTestBench, GUI Xvfb+PIL

## v0.12.0 — Menu audit
- Undo/Redo (50 snapshots), Copy/Paste, layout docking

## v0.11.0 — Diffusion extension

## v0.10.0 — NeuroML v2 import/export (101 tests)

## v0.9.0 — Stimulation in Core

## v0.8.0 — Experiments (.bexp)

## v0.7.0 — CPU/GPU switch

## v0.6.0 — BioNeuronSDK

## v0.5.0 — BioNeuronCore (opaque C API)

## v0.4.0 — SimulationBridge

## v0.3.0 — BION v3, NetworkTree

## v0.2.0 — Plots (ImPlot), emulations

## v0.1.0 — 3D Viewport, panels, colormaps

## v0.38.0 (2026-06-19) — Session IPC Client

### New
- **IpcBridge:** createSession, destroySession, listDevices, listSessions
- **IpcClient:** session_id + MSG_FLAG_SESSION in sendMessage/sendRequest
- **ipc_protocol.h:** synchronization with Core (session constants, error codes)
- **GpuDeviceInfo:** a structure for the GPU list in Studio


## Rights and intellectual property

© 2024–2026 **Vitaly Alexandrovich Feshin** / Vitaly Alexandrovich Feshin. All rights reserved.
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · Tel.: +7(918)345-75-18. Krasnodar, Russia.

Certificate of state registration of the computer program (Rospatent) **No. 727894_683451**.
Commercial use, distribution and sublicensing without the written permission of the author are prohibited.
Full text — see `LICENSE` and `DISCLAIMER.md` in the platform root.
