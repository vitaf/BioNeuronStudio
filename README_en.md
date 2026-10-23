# BioNeuronStudio

**Visual constructor, editor and monitor of bio-inspired neural networks for the `.bion` v12 format.**

**Version:** v0.41.0 | **Tests:** 338 | **Modifiers:** 197 | **MAX_MODIFIERS:** 32 | **Genes:** 46 | **Cells:** 229

---

## Table of Contents

1. [Overview](#overview)
2. [System architecture](#system-architecture)
3. [Binary `.bion` format](#binary-bion-format)
4. [Segments and modifiers concept](#segments-and-modifiers-concept)
5. [Neurons and intra-neuronal connections](#neurons-and-intra-neuronal-connections)
6. [Synapses and neurotransmitters](#synapses-and-neurotransmitters)
7. [Operating modes: BIOLOGICAL and ARBITRARY](#operating-modes-biological-and-arbitrary)
8. [Ion dynamics and membrane potential](#ion-dynamics-and-membrane-potential)
9. [3D Viewport visual modes](#3d-viewport-visual-modes)
10. [Plot window (ImPlot)](#plot-window-implot)
11. [Tree hierarchy of the network](#tree-hierarchy-of-the-network)
12. [Simulation (SimulationBridge)](#simulation-simulationbridge)
13. [Stimulation](#stimulation)
14. [External emulations](#external-emulations)
15. [Input/output interface](#inputoutput-interface)

---

## Overview

BioNeuronStudio is a C++17 GUI application for visually constructing, editing and monitoring bio-inspired neural networks. The application works with the `.bion` v5 binary format (with Nucleus support for consolidation) and uses **BioNeuronCore** as the computational simulation engine. It supports visualization of memory consolidation/reconsolidation. It provides a full cycle: network creation, modifier assignment, launching a simulation (CPU or GPU through Core), plot analysis, interaction with external emulations. It supports modifier plugins (`.so`) for extending the library of ion channels and receptors.

### New in v0.37.0 (June 17, 2026)

**Offline licensing:** Studio activation without the internet via a `.mindcopy-license` file. The administrator generates a signed (ECDSA-P256) file on the develop.mindcopy.ru website, the user loads it in the "License → Offline" dialog. HWK binding (SHA256) prevents transfer to another machine. No reverification — the server's ECDSA signature guarantees authenticity.

**46 LicenseManager tests** (37 online + 9 offline). Total: 257 tests, 100% PASS.

### New in v0.36.0 (June 16, 2026)

**Cell library:** 222 neuron types. **Update system:** online Studio update through the develop.mindcopy.ru API (libcurl + AES-256-GCM). **CJK fonts:** automatic download.

### New in v0.25.0 (June 10, 2026)

**Full test coverage:** 11/11 test types implemented and verified — unit, integration, component, E2E, regression, smoke (4 checks), performance (6 tests: CPU/GPU tick, generation, save/load), security (8 tests: 200-mutation fuzzing, .desc JSON), chaos (5 tests), visual regression (1280×720 baseline), BDD (behave, 3 scenarios).

**174 tests, 100% PASS.** Valgrind: 10/10 clean (fixed a 64B leak in scanIndex). CI/CD: GitHub Actions (4 jobs). Coverage: lcov/gcov script.

**Combined with BioNeuronCore 18 + BioNeuronSDK 4 = 196 tests.**

### New in v0.24.0

**Biophysical units (coordinated switch):** Core was migrated to the biophysical system of units — C_m = 0.01 pF/µm², all currents in biophysical units without global compensation. 38+ files converted.

**"Subjects" module — tadpole:** connectome generator based on 7 development rules (Roberts et al. 2014), 3D body and habitat, sensory layer.

**GHK migration:** all currents through the Goldman-Hodgkin-Katz equation with direct ion movement. E_rev from the permeability ratio.

**Key features:**
- 3D visualization of the neural network with an orbital camera and ray-casting selection
- **Golden halo** around the selected segment (3px threshold: click = selection, drag = camera)
- **Segment direction** (Vec3 direction) — placement at an arbitrary angle, rotation via Guizmo (R key)
- **Snapping** of endpoints with a 2.0 unit threshold, connection confirmation dialog
- **Joint movement** of connected segments
- **Disconnect** via the context menu, Property Panel and right-click in the viewport
- Full catalog of **107 modifier types** (ion channels, receptors, pumps, myelin, NB_ models, signaling cascades, Ca²⁺/K⁺/Cl⁻ homeostasis, rhythmogenesis channels)
- Support for **14 neurotransmitters** and **5 ions** (Na⁺, K⁺, Ca²⁺, Cl⁻, Mg²⁺)
- **NeuroML v2 import/export** — compatibility with ModelDB, Open Source Brain
- **Multiple selection** of ions/NT via checkboxes with color marking and blending
- Two interpretation modes: **BIOLOGICAL** (Hodgkin-Huxley formulas) and **ARBITRARY** (user formulas), toolbar switch
- Tree hierarchy: Network → Neuron → Segment → Modifier
- Synapses with pre- and postsynaptic receptor arrays
- **Live simulation** in a separate thread: HH dynamics, synaptic transmission, 5 speeds
- **Spike highlighting** in the 3D Viewport: the segment flashes red when V_m > −20 mV
- **Stimulation dialog**: current injection (I_clamp), repeated series, presets
- **History buffer** (10000 points): time series of V_m, Na⁺, K⁺, Ca²⁺, Cl⁻ with CSV export
- Oscilloscopes, raster plots and current plots via ImPlot
- External emulations: virtual retina, virtual body, chemical environment
- **Probe system**: cannulas (intra- and extracellular ion injection/detection) and electrodes (current stimulation), V_m/ion recording with a ring buffer
- **Experiment recording and playback**: `.bexp` format (JSON + binary frames), browser with sorting/search, player with plots and cursor
- **NeuroML v2 compatibility** — import of models from ModelDB/Open Source Brain and export for publication
- Compatibility with **BioNeuronCore** — the C++/SYCL simulation core

---

## System architecture

```
BioNeuronStudio (GUI, C++17)
├── 3D Viewport (OpenGL 3.3, orbital camera, selection halo, spike highlighting)
├── Hierarchy panel (tree display: Network → Neuron → Segment → Modifier)
├── Property panel (editing of segments/synapses/modifiers, DragFloat 60px)
├── Build panel (modifier catalog, templates)
├── Toolbar (▶/⏸/⏹/→/↺, speed, BIO/ARB switch, ⚡ stimulation)
├── Plot window (ImPlot: V_m, Ions time-series, Spike raster, Currents, CSV export)
├── Stimulation dialog (I_clamp: amplitude, duration, delay, repeat, presets)
├── External Interfaces window (input/output ports, emulations)
├── SimulationBridge (streaming simulation: HH dynamics, synapses, stimuli in Core, checkpoints, consolidation)
├── Cell parameters panel (genes, proteins, signaling pathways, consolidation settings)
├── History buffer (ring, 10000 points per segment: V_m, Na⁺, K⁺, Ca²⁺, Cl⁻, Mg²⁺)
├── .bion v6 serialization (full compatibility with BioNeuronCore, backward compatibility with v3/v4)
└── NeuroML import/export (recursive top-down XML parser, zenity dialogs)
```

The application is built on **Dear ImGui** (docking branch) + **ImGuizmo** + **ImPlot** + **OpenGL 3.3** via **GLFW**. Build — **CMake** with `FetchContent` for all dependencies.

---

## Binary `.bion` format

`.bion` is the **single** project configuration file. Format version 12 is designed for zero-copy deserialization and compatibility with FPGA/HLS in the future. Backward compatibility with v3-v11 (default segment direction {0,1,0}).

### File structure

| Section | Element size | Description |
|--------|-----------------|----------|
| `NetworkHeader` | 100 bytes | magic (`0x42494F4E`="BION"), version=12, mode, counts, timestamp, build_id, num_nuclei, file_sz_* |
| `Neuron[]` | 24 bytes × N | Neurons (id, segment_start, segment_count, soma_index, threshold) |
| `Segment[]` | 1800 bytes × N | Segments with modifiers (32×44=1408 bytes), ions, neurotransmitters, direction |
| `IntraConnection[]` | 16 bytes × N | Intra-neuronal connections (segment_a, segment_b, coupling_resistance, _pad) |
| `Synapse[]` | 856 bytes × N | Synapses with pre-/post-receptors, cleft neurotransmitters |
| `Nucleus[]` | 412 bytes × N | Nuclei: 46 genes (mRNA+protein), signaling caches, consolidation settings |
| `StudioExtension` | ~40 bytes | Studio extension: visual settings, selected segment |

All structures use dense packing (`#pragma pack(1)`) with explicit padding fields for exact binary correspondence between Studio and Core.

### Integrity check

When opening a file the following is checked:
- Magic signature (`0x42494F4E`)
- Format version (12, with backward compatibility with v3-v11)
- Segment count > 0
- Validity of IntraConnection and Synapse indices
- Modifier/receptor counts do not exceed limits

On a version mismatch, a warning dialog is shown with the option to force-open.

### Consolidation/reconsolidation (v0.15.0)

A `Nucleus[]` section — the gene system of each neuron — was added to .bion v6. During simulation the background `ConsolidationThread` models two-stage memory:

- **"Cell parameters" panel** (Window → Cell parameters): levels of 20 genes (mRNA), proteins, 5 signaling pathways (MAPK/ERK, NF-κB, mTORC1, Cofilin, MMP-9), consolidation interval settings (0=OFF)
- **3D visualization:** green pulse — new synapse, red fade — removed, yellow ring — diameter change

---

## Segments and modifiers concept

### Segment — the basic unit

A segment is a cylindrical compartment of a neuron with geometry (position, direction, length, radius) and physiological parameters (V_m, ion concentrations, neurotransmitters). Segment types:

| Type | Purpose | Default color |
|-----|-----------|-------------------|
| **SOMA** | Neuron body, signal integration | Red |
| **DENDRITE** | Receives signals from other neurons | Blue |
| **AXON** | Action potential conduction | Yellow |
| **PRESYNAPSE** | Neurotransmitter release | Green |
| **POSTSYNAPSE** | Neurotransmitter reception | Purple |

### The membrane as a passive container

Key architectural principle: **the membrane is a passive insulating barrier**. All active electrical properties are provided by **modifiers** embedded in the membrane. Ion concentrations (Na⁺, K⁺, Ca²⁺, Cl⁻, Mg²⁺, A⁻) and neurotransmitters (15 types) are stored in the segment as passive arrays. Modifiers create ionic currents and change concentrations.

### Modifiers (197 types)

Each modifier is characterized by a type (0–196) and a density (`density` from 0 to 1). In BIOLOGICAL mode the current is computed by the formula:

```
I_mod = density × area × gating(V_m, state) × (V_m - E_rev)
```

Modifiers are grouped into 5 categories:

#### Basic (8)
`MOD_IONOTROPIC_NAK`, `MOD_CAV13`, `MOD_IONOTROPIC_CL`, `MOD_METABOTROPIC`, `MOD_MYELIN`, `MOD_SYNAPTIC_RELEASE`, `MOD_PHYSICAL_SENSOR`, `MOD_PUMP_NAK`

Ion channels (Na/K, Ca, Cl), Na/K-ATPase pump, myelination, synaptic release, physical sensor.

#### Ionotropic receptors (9)
`AMPA`, `NMDA`, `Kainate`, `GABA-A`, `Glycine`, `Nicotinic`, `5-HT3`, `P2X`, `TRPV1`

Fast ligand-gated ion channels. They open upon neurotransmitter binding, providing fast depolarization (AMPA, NMDA — glutamate) or hyperpolarization (GABA-A, Glycine — Cl⁻ entry).

#### Metabotropic Gi/o (24)
`GABA-B`, `5-HT1A/1B/1D/1F`, `D2/D3/D4`, `M2/M4`, `A1/A3`, `mGluR2/3/4/6/7/8`, `α2`, `CB1/CB2`, `H3`, `MT1/MT2`

Inhibitory receptors coupled to G_i/o proteins. They lower cAMP, open GIRK channels (K⁺ outflow → hyperpolarization), close Ca²⁺ channels. They participate in presynaptic inhibition of neurotransmitter release.

#### Metabotropic Gs (11)
`5-HT4/6/7`, `D1/D5`, `A2A/A2B`, `β1/β2`, `H2`, `TAAR1`

Excitatory receptors coupled to G_s proteins. They raise cAMP, activate PKA, potentiate Ca²⁺ currents, modulate HCN channels. D1 receptors are critical for synaptic plasticity.

#### Metabotropic Gq/11 (11)
`5-HT2A/2B/2C`, `α1A/α1B`, `M1/M3/M5`, `mGluR1/5`, `H1`

Excitatory receptors via the IP3/DAG pathway. They raise intracellular Ca²⁺ through IP3 receptors of the ER, activate PKC. mGluR1/5 are important for slow synaptic transmission and LTD/LTP.

### Density and dynamic area change

Density (`density`) scales the effectiveness of the modifier (0 = absent, 1 = full activity). In biological mode the membrane area is computed from the segment geometry (cylinder). Metabotropic modifiers can dynamically change the effective area through receptor endocytosis/exocytosis.

---

## Neurons and intra-neuronal connections

### Neuron

A neuron is a container combining a group of segments. Each neuron has:
- A unique identifier (`neuron_id`)
- A spike generation threshold (`threshold`, default −40 mV)
- A somatic segment (`soma_index`)
- A name (e.g., "Pyramidal", "Interneuron")

### IntraConnection — axial connections

Segments of one neuron are connected by bidirectional axial connections. Current flows in both directions:

```
I_axial = (V_a − V_b) / R_coupling
```

This provides passive potential propagation along the neuron (cable theory). Myelination (`MOD_MYELIN`) increases membrane resistance, accelerating conduction (saltatory conduction between nodes of Ranvier).

Connections are created via **snapping** (attraction of segment endpoints with a 2.0 unit threshold) with a confirmation dialog. They are visualized as turquoise dashed lines between the nearest endpoints. Connected segments **move together** (joint movement) when any of them is moved. Disconnection — via the context menu, Property Panel or right-click in the viewport.

---

## Synapses and neurotransmitters

### Synapse types

| Type | Mechanism | Visualization |
|-----|---------|-------------|
| **CHEMICAL** (0) | Neurotransmitter release into the cleft, receptor binding | Solid line |
| **ELECTRICAL** (1) | Direct electrical contact through a gap junction | Dashed line |
| **Dendritic BRIDGE** (2) | Dendritic bridge | Double line |

### Pre- and postsynaptic receptors

A synapse contains two modifier arrays:

- **Presynaptic autoreceptors** (up to 8) — located on the presynaptic membrane, modulate neurotransmitter release. For example, 5-HT1A reduces serotonin release (negative feedback).
- **Postsynaptic receptors** (up to 8) — located on the postsynaptic membrane, generate a postsynaptic current upon neurotransmitter binding.

Each receptor is a full modifier (type + density + state variables).

### 14 neurotransmitters

| Index | Neurotransmitter | Main function |
|--------|--------------|------------------|
| 0 | **Glutamate** | Main excitatory CNS transmitter |
| 1 | **GABA** | Main inhibitory CNS transmitter |
| 2 | **Dopamine** | Reward, motivation, movement |
| 3 | **Serotonin** | Mood, sleep, appetite |
| 4 | **Acetylcholine** | Attention, memory, muscle contraction |
| 5 | **Adenosine** | Sleep, fatigue, neuroprotection |
| 6 | **Noradrenaline** | Alertness, stress response |
| 7 | **Glycine** | Inhibitory spinal cord transmitter |
| 8 | **Histamine** | Sleep-wake cycle |
| 9 | **Endocannabinoid** | Retrograde signal, appetite |
| 10 | **ATP** | Energy, co-transmitter |
| 11 | **Melatonin** | Circadian rhythms |

### Synaptic cleft

Neurotransmitter concentrations in the cleft (`cleft_nt[12]`) are updated on release and cleared with the time constant `tau_clearance`. The `facilitation` and `depression` parameters model short-term plasticity. `release_probability` determines the probability of vesicle release on a spike.

---

## Operating modes: BIOLOGICAL and ARBITRARY

The `.bion` file stores only **data** (network structure, modifiers, parameters), but not the formulas for processing them. The same network can be run in two modes:

### BIOLOGICAL (MODE=0)
- Biologically accurate Hodgkin-Huxley formulas are used for each modifier
- Ionic currents: `I_Na`, `I_K`, `I_Ca`, `I_Cl` with gating mechanisms (m, h, n, etc.)
- Metabotropic cascades: G-protein → adenylate cyclase → cAMP → PKA → channel phosphorylation
- Physical constants: Faraday constant (96485 C/mol), gas constant (8.314), temperature 37°C

### ARBITRARY (MODE=1)
- The user can replace any formula via `set_arbitrary_modulator()`
- Convenient for: hypothesis testing, model comparison, non-biological computations
- Same network structure, different equations

**Important:** the same `.bion` can be loaded in both modes — only the interpretation (formulas) changes, not the structure or modifier parameters.

---

## Ion dynamics and membrane potential

### 5 ions

| Index | Ion | Intracellular concentration (resting) | Extracellular | Equilibrium potential (37°C) |
|--------|-----|--------------------------------------|-------------|------------------------------|
| 0 | **Na⁺** | 15 mM | 145 mM | +60 mV |
| 1 | **K⁺** | 140 mM | 5 mM | −90 mV |
| 2 | **Ca²⁺** | 0.0001 mM | 2 mM | +130 mV |
| 3 | **Cl⁻** | 10 mM | 110 mM | −65 mV |
| 4 | **Mg²⁺** | 1 mM | 2 mM | +9 mV |

### Nernst equation

The equilibrium potential for each ion:

```
E_rev = (RT / zF) × ln([ion]_out / [ion]_in)
```

where R = 8.314 J/(mol·K), T = 310.15 K (37°C), F = 96485 C/mol.

### Membrane potential (V_m)

Resting potential: **−70 mV**. Spike threshold: **−40 mV** (default, configurable per neuron). V_m is updated each simulation tick as the sum of all ionic currents through the membrane:

```
dV_m/dt = (Σ I_mod + I_axial + I_syn) / C_m
```

---

## 3D Viewport visual modes

Visual modes are switched via the "View" menu with color-marked checkboxes:

| Mode | Description |
|-------|---------|
| **Structural** | Segments are colored by type (dendrite=blue, soma=red, axon=yellow, pre=green, post=purple) |
| **V_m heatmap** | Membrane potential heatmap: blue (< −80 mV) → cyan → white → yellow → orange → red (> 0 mV) |
| **Ions (5)** | Na⁺ (orange), K⁺ (purple), Ca²⁺ (green), Cl⁻ (cyan), Mg²⁺ (pink) — checkboxes, several can be selected simultaneously |
| **Neurotransmitters (12)** | 12 colors — checkboxes with individual coloring, multiple selection |

- When several ions are selected, colors are blended (weighted blend by relative concentration)
- Same for neurotransmitters
- Priority: V_m heatmap > ions > neurotransmitters > structural
- Selecting an ion/NT automatically clears conflicting modes

### Camera and segment control
- **Camera rotation:** left mouse button (with a 3px threshold — a click without movement = selection)
- **Panning:** Shift + left button or Ctrl + right button
- **Zoom:** mouse wheel
- **Focus on object:** F key
- **Camera reset:** View menu → Reset camera
- **Segment movement:** Guizmo (dragging by the arrows)
- **Segment rotation:** R key (switch to rotation mode) + Guizmo
- **Snapping:** attraction of endpoints (2.0 unit threshold) during movement
- **Segment context menu:** right-click → Disconnect / Delete

### Segment selection
- **Click** on a segment in the 3D Viewport — selection via ray-casting
- The selected segment is highlighted with a **golden translucent halo** (radius ×1.5, alpha 0.35)
- A click without mouse movement (≤ 3px) is guaranteed to select rather than rotate the camera

### Additional display modes
- **Wireframe** (`show_wireframe`) — rendering without fill
- **Coordinate grid** (`show_grid`) — reference plane

---

## Plot window (ImPlot)

4 tabs for analyzing network activity:

### V_m — Oscilloscope
Time series of the membrane potential of the selected segment from the history buffer (up to 10000 points). Two reference lines: resting potential (−70 mV) and spike threshold (−20 mV). Auto-follow of the current tick, configurable history window (50–5000 ticks). The **Export CSV** button saves the data to a file.

### Ions — Ion concentrations
Time series of Na⁺, K⁺, Ca²⁺ (×10⁵), Cl⁻ for the selected segment from the history buffer. With no history — a bar chart of the current values. **Export CSV** button.

### Spike raster — Raster plot
Each point is a segment with V_m > −20 mV (spike) at the given tick. Allows seeing activation patterns of the entire network.

### Currents — Ionic currents
Bar chart of the computed currents: I_Na, I_K, I_Cl, I_pump for the selected segment.

---

## Tree hierarchy of the network

The left panel displays the full network hierarchy as a tree:

```
📁 Network "MyNetwork"                    [BIOLOGICAL]
├── 🧠 Neuron 0 "Pyramidal"              (threshold: −40 mV)
│   ├── 📍 Segment 0 (soma)              V_m=−65.3
│   │   ├── 🧩 MOD_IONOTROPIC_NAK        d=1.0
│   │   └── 🧩 MOD_PUMP_NAK              d=1.0
│   ├── 📍 Segment 1 (dendrite)          V_m=−65.1
│   │   ├── 🧩 MOD_IONOTROPIC_NAK        d=0.5
│   │   └── 🧩 MOD_NT_RECEPTOR_AMPA      d=0.5
│   ├── 📍 Segment 2 (axon)              V_m=−65.0
│   │   └── 🧩 MOD_MYELIN                d=1.0
│   └── 📍 Segment 3 (node)              V_m=−64.8
│       └── 🧩 MOD_IONOTROPIC_NAK        d=2.0
├── 🧠 Neuron 1 "Interneuron"            (threshold: −45 mV)
│   └── ...
└── 🔗 Synapses (2)
    ├── Synapse 0: Seg_2 → Seg_10        chemical
    │   ├── 📥 Pre: 5-HT1A               d=0.3 [modulator]
    │   └── 📤 Post: AMPA                d=0.5
    │   └── 📤 Post: NMDA                d=0.2
    └── Synapse 1: Seg_10 → Seg_5        chemical
        └── 📤 Post: GABAA               d=0.8
```

- **Click** on an element — selection in the 3D Viewport and display of properties
- **Yellow highlight** — the selected element
- **V_m updates in real time** during a running simulation
- **Context menu** (right-click) — disconnect, delete, focus

---

## External emulations (VirtualRetina / VirtualBody / ChemicalEnvironment)

A subsystem for emulating external sensory and motor systems connected to the neural network.

### VirtualRetina
- Generates a test pattern (moving bar + sinusoidal modulation)
- Applies brightness to segments with the `MOD_PHYSICAL_SENSOR` modifier
- Visualization: pixel grid (grayscale shades), configurable size

### VirtualBody
- Body model: a sphere + 4 limbs
- Each limb is controlled by a motor neuron (motor_neuron_id)
- On a motor neuron spike (> −20 mV) activation grows and the limb contracts
- Without a spike activation decays, the limb returns to rest
- Visualization: 2D view — a body circle with colored limb lines (red = active)
- The motion trajectory is saved

### ChemicalEnvironment
- 3D voxel grid (`grid_size³`) with neurotransmitter diffusion
- Each voxel stores concentrations of 14 NT and 5 ions
- Diffusion: 6-neighbor Laplacian with `diffusion_rate`
- Projection of synaptic clefts onto the voxel grid
- History saving (up to 500 layers)
- Visualization: 2D slice with color coding (green→yellow→red), substance selection, history slider

---

## Input/output interface

### Input ports (stimuli)

| Type | Parameters | Application |
|-----|----------|-----------|
| **I-Clamp** | Amplitude (pA), duration, delay, interval | Current injection into a segment |
| **NT Wave** | Amplitude (mM), duration, NT type (12 options) | Neurotransmitter wave |
| **Mechanical** | Force, direction (3D) | Mechanical action (for MOD_PHYSICAL_SENSOR) |
| **Temperature** | Temperature (K, 273–400) | Thermal stimulus (affects V_m via the Nernst equation) |
| **Light** | Intensity, wavelength (nm, 300–800) | Optogenetic stimulation |

### Output ports (monitors)

| Type | Purpose |
|-----|-----------|
| **Spike Detector** | Spike detection (V_m > threshold), CSV recording |
| **V_m Monitor** | Monitoring of the membrane potential of a segment, CSV recording |
| **Ion Monitor** | Monitoring of ion concentration in a segment |

---

## Simulation (SimulationBridge)

### Architecture
- A separate thread (`std::thread`) with mutex-protected data buffer
- Two separate data sets: working (simSegments) and GUI buffer (segmentBuffer)
- Copying to the GUI buffer occurs after each simulation frame
- `loadNetwork()` — loading from `.bion`, `reset()` — return to the initial state
- `saveCheckpoint()` — saving the current simulation state to `.bion`

### Control
- ▶ **Start** / ⏸ **Pause** / ⏹ **Stop** / → **Step** / ↺ **Reset**
- 5 speeds: 1/10×, 1/2×, 1× (normal), 2×, 10×
- Break protection: maximum 100 ticks per frame
- The "Simulation" menu duplicates all toolbar commands + "Save checkpoint"

### Tick pipeline (dt = 0.1 ms)

1. **Applying stimuli** — active stimuli add current to the I_buffer of target segments
2. **HH dynamics of segments**:
   - Na⁺ current: `I_Na = g_Na × m³ × h × (V_m − E_Na)`, E_Na = +55 mV
   - K⁺ current: `I_K = g_K × n⁴ × (V_m − E_K)`, E_K = −90 mV
   - Leak current: `I_leak = g_leak × (V_m − E_leak)`, E_leak = −65 mV
   - Gating variables: m_inf, h_inf, n_inf — steady-state functions of V_m
   - Na/K pump: slow return of concentrations to equilibrium
   - Myelination (`MOD_MYELIN`): slows dV/dt ×0.3
3. **Synaptic transmission**:
   - On a presynaptic spike (V_m > −20 mV): neurotransmitter release = `release_probability × release_amount`
   - Refractory period (5 ticks)
   - NT decay in the cleft: `[NT] × (1 − dt/tau_clearance)`
   - Postsynaptic effect: EPSP = `weight × Σ[NT] × receptor_gain × 2 × dt`
   - Receptor_gain accounts for the density of all postsynaptic receptors
4. **Ion update** — Na⁺ enters on depolarization, K⁺ exits, Ca²⁺ enters at V_m > −30 mV, Cl⁻ drifts toward equilibrium

### Status bar
```
Status: Simulation  |  Mode: BIOLOGICAL  |  File: network.bion  |  Tick: 1523  |  FPS: 60  |  Selected segment #1
```

### Live Viewport update
- During a running simulation the viewport receives data directly from `sim_bridge_.getSegmentsSnapshot()`
- **Spike highlight**: if V_m > −20 mV, the segment is rendered bright red (`#FF0000`) regardless of the selected color map

---

## Stimulation

The "Stimulation" dialog (⚡ in the toolbar or Simulation menu → Stimulation) allows delivering current pulses into the selected segment.

### Parameters
| Parameter | Description | Range |
|----------|---------|----------|
| **Amplitude** | Current strength in pA | 1–10000 pA |
| **Duration** | Pulse duration in ms | 0.1–100 ms |
| **Delay** | Delayed start in ms | 0–1000 ms |
| **Repeat** | Periodic stimulation | on/off |
| **Interval** | Repetition period in ms | 1–1000 ms |
| **Count** | Number of pulses in a series | 1–100 |

### Presets
| Button | Amplitude | Duration | Effect |
|--------|----------|-------------|--------|
| **Subthreshold** | 50 pA | 2 ms | Local V_m bump without a spike |
| **Suprathreshold** | 500 pA | 2 ms | Spike generation |
| **Spike** | 1 nA | 1 ms | Guaranteed spike with a sharp peak |

### Mechanics
- Stimuli are passed to Core via the `core_add_*` API and processed inside `core_run_tick()`
- Stimulus types: current injection (I_clamp), voltage clamp, rising/falling current (ramp), ion injection, ligand injection
- Static buffers in Core (`MAX_PENDING_STIMULI=256`) with thread-safe access
- Voltage clamp is applied AFTER the V_m update (correct ordering)
- The "Clear all stimuli" button calls `core_clear_stimuli()`

---

## Tadpole network exchange

A generated tadpole network can be saved and passed to another person, who can run it with working sensors, motorics and swimming.

### Export

1. Generate the network in the **"Subjects"** panel (the "Generate connectome" button)
2. Press **"Load into editor"** — the network goes into the main viewport
3. **File → Save as** (Ctrl+Shift+S) — choose a name and path for the `.bion` file

### Import and launch

1. **File → Open** (Ctrl+O) — choose the received `.bion` file
2. Open the **"Subjects"** panel (Window → Subjects)
3. Press **"▶ Start emulation + simulation"**

After that the tadpole will swim with full sensory input and motor output.

### How it works

The network and the 3D body are linked through a **shared spatial coordinate system**. On launch the emulation scans neurons by their positions (X/Y/Z) and modifiers:

| Component | Neurons | Position | Modifiers |
|-----------|---------|---------|-------------|
| Eyes (light) | PINEAL | Y ≥ 95 | MOD_LIGHT_SENSOR |
| Skin (touch) | RB | Y ∈ [85, 95] | — |
| Lateral line (flow) | LL | Y ∈ [78, 85] | — |
| Motor neurons left | MN | Y ∈ [10, 25], X < −1 | — |
| Motor neurons right | MN | Y ∈ [10, 25], X > +1 | — |
| CPG (rhythm) | dIN | Y ∈ [60, 80] | MOD_PIR_HCN_CHANNEL |
| CPG (inhibition) | cIN | Y ∈ [38, 55] | MOD_SK_CHANNEL |
| Brainstem drive | dlc_MHR | Y ∈ [40, 60], Z ≥ 200 | MOD_POST_INHIBITORY_REBOUND |

**Important:** you must not change the spatial coordinates (X, Y, Z) of neurons in the editor before saving — this breaks receptor binding and the motor output. If you need to change the network geometry — regenerate it with different parameters.

### What is saved in .bion

The `.bion` file contains a **full snapshot of the network**: all segments (positions, types, modifiers, ion concentrations), all synapses (PINEAL→dIN, TECTUM→dIN, cIN↔dIN, dIN→mn, SER/AVOID→dIN, all sensory pathways), all intra-neuronal connections. Generation parameters (stage, neuron count) are not saved — they are not needed, since everything is already materialized in the network structure.

## Technical specifications

| Parameter | Value |
|----------|---------|
| Language | C++17 |
| GUI | Dear ImGui (docking) + ImGuizmo + ImPlot |
| 3D | OpenGL 3.3 Core (GLFW) |
| Build | CMake ≥ 3.20 |
| Dependencies | GLFW3, OpenGL, GLM (FetchContent: ImGui, ImGuizmo, ImPlot, GoogleTest) |
| Serialization | `.bion` v4 (zero-copy, HLS-compatible POD structures, backward compatibility with v3) |
| Simulation | Streaming: HH dynamics, 5 speeds, stimulation, checkpoints |
| History buffer | Ring, 10000 points/segment, CSV export |
| Compatibility | BioNeuronCore (C++17/SYCL simulation core) |
| Performance | 60 FPS for a network up to 10 000 segments (structural mode) |

---

## Integration with BioNeuronCore

BioNeuronStudio is a visual constructor. **BioNeuronCore** is the computational core. Both projects use the unified `.bion` v4 format. A typical workflow:

1. Create/edit a network in **BioNeuronStudio**
2. Save to `.bion`
3. Run a high-performance simulation in **BioNeuronCore** (CPU/SYCL GPU)
4. Open the results in **BioNeuronStudio** for visual analysis

The file format is designed so that BioNeuronCore can map the file into memory (mmap) and use the structures directly — zero-copy deserialization.

---

## Rights and intellectual property

© 2024–2026 **Vitaly Alexandrovich Feshin** / Vitaly Alexandrovich Feshin. All rights reserved.
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · Tel.: +7(918)345-75-18. Krasnodar, Russia.

Certificate of state registration of the computer program (Rospatent) **No. 727894_683451**.
Commercial use, distribution and sublicensing without the written permission of the author are prohibited.
Full text — see `LICENSE` and `DISCLAIMER.md` in the platform root.
