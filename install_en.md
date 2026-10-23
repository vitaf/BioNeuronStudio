# Installing and building BioNeuronStudio

## System requirements

| Component | Minimum version |
|-----------|-------------------|
| OS | Linux (Ubuntu 20.04+, Debian 11+, Fedora 36+) |
| Compiler | GCC 9+ or Clang 12+ (with C++17 support) |
| CMake | 3.20+ |
| OpenGL | 3.3 Core Profile |
| GLFW | 3.3+ |
| GLM | 0.9.9+ (pulled automatically if absent) |
| libcurl | 7.60+ (updates, licensing) |
| OpenSSL | 1.1+ (API encryption, ECDSA verification) |
| RAM | 4 GB |
| Video card | With OpenGL 3.3 support |

---

## Installing dependencies

### Ubuntu / Debian

```bash
sudo apt update
sudo apt install -y \
    build-essential \
    cmake \
    libglfw3-dev \
    libglm-dev \
    libgl1-mesa-dev \
    libxrandr-dev \
    libxinerama-dev \
    libxcursor-dev \
    libxi-dev \
    libcurl4-openssl-dev \
    libssl-dev
```

#### CJK fonts (recommended)

For correct display of the Chinese language and special characters it is recommended to install a CJK font. Studio automatically loads an available CJK font at startup (MergeMode into the ImGui atlas). If no font is found, Chinese characters are displayed as "???".

```bash
# Recommended package (Noto Sans CJK)
sudo apt install -y fonts-noto-cjk

# Alternatives (any of them):
sudo apt install -y fonts-droid-fallback     # DroidSansFallbackFull.ttf
sudo apt install -y fonts-wqy-zenhei         # WenQuanYi Zen Hei
sudo apt install -y fonts-wqy-microhei       # WenQuanYi Micro Hei
```

Font search order: `DroidSansFallbackFull.ttf` → `NotoSansCJK-Regular.ttc` → `wqy-zenhei.ttc` → `wqy-microhei.ttc`.

### Fedora

```bash
sudo dnf install -y \
    gcc-c++ \
    cmake \
    glfw-devel \
    glm-devel \
    mesa-libGL-devel \
    libXrandr-devel \
    libXinerama-devel \
    libXcursor-devel \
    libXi-devel
```

### Arch Linux

```bash
sudo pacman -S --needed \
    base-devel \
    cmake \
    glfw \
    glm \
    mesa \
    libxrandr \
    libxinerama \
    libxcursor \
    libxi
```

---

## Building

### Cloning the repository

```bash
git clone <repo-url> BioNeuronStudio
cd BioNeuronStudio
```

### Configuration and build

```bash
# Basic build (tests enabled by default)
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)

# Build without tests
cmake -B build -S . -DBION_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)

# Debug build
cmake -B build -S . -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j$(nproc)
```

> **Note:** On the first run CMake will automatically download via FetchContent:
> - Dear ImGui (docking branch)
> - ImGuizmo
> - ImPlot
> - GLM (if not found on the system)
>
> An internet connection is required. Sources are cached in `build/_deps/`.

---

## Running

```bash
./build/BioNeuronStudio
```

---

## Running tests

```bash
cd build && ctest --output-on-failure
```

Or for more detailed output:

```bash
cd build && ctest --output-on-failure -V
```

The test suite includes:
- **DataModel** (14 tests) — correctness of data structures
- **ColorMaps** (25 tests) — color maps for visual modes
- **Serialization** (22 tests) — save/load `.bion`, BioNeuronCore compatibility, NeuroML import
- **ExperimentData** (12 tests) — `.bexp` data structures
- **Settings** (14 tests) — settings save/load
- **HistoryBuffer** (8 tests) — ring buffer
- **SWCParser** (10 tests) — SWC parser
- Total: **101 tests**

---

## Possible issues

### "No package 'glfw3' found"
Install `libglfw3-dev` (Debian/Ubuntu) or `glfw-devel` (Fedora).

### "OpenGL not found"
Install `libgl1-mesa-dev` (Debian/Ubuntu) or `mesa-libGL-devel` (Fedora).

### "CMake version too old"
Install CMake 3.20+ via the official installer:
```bash
wget https://github.com/Kitware/CMake/releases/download/v3.28.0/cmake-3.28.0-linux-x86_64.sh
sudo bash cmake-3.28.0-linux-x86_64.sh --prefix=/usr/local --skip-license
```

### "FetchContent cannot download dependencies"
Check the internet connection and GitHub availability. Use a proxy if necessary:
```bash
export https_proxy=http://proxy:port
cmake -B build -S .
```

### "GL_GLEXT_PROTOTYPES"
The project defines `GL_GLEXT_PROTOTYPES` for compatibility with libglvnd on modern Linux distributions. No problems arise with the dependencies installed.

---

## Project structure after build

```
BioNeuronStudio/
├── build/
│   ├── BioNeuronStudio          # Executable file
│   ├── libbion_core.a           # Shared-source library
│   ├── i18n/                    # Language packs (ru/en/zh)
│   │   ├── ru.json
│   │   ├── en.json
│   │   └── zh.json
│   ├── tests/
│   │   └── test_runner          # Test executable
│   └── _deps/                   # FetchContent cache
├── src/                         # Source code
├── tests/                       # Tests
├── read_me.md                   # Engine documentation
├── install.md                   # This file
└── relnotes.md                  # Release Notes
```

### Language support

The interface supports Russian, English and Chinese. Language selection — in the **Window → Settings...** menu → "Язык / Language / 语言". Language packs (`ru.json`, `en.json`, `zh.json`) are located in `build/i18n/` next to the binary.

The Chinese language requires a CJK font (see [CJK fonts](#cjk-fonts-recommended)).

### GPU acceleration

Studio uses BioNeuronCore for simulation. GPU backend selection — see [Core install.md](../BioNeuronCore/install.md#выбор-gpu-бекенда).

| Backend | GPU | Status |
|--------|-----|--------|
| Intel oneAPI | Intel UHD/Iris/Xe | By default |
| Native CUDA (nvcc) | NVIDIA | `../installs/linux/install_cuda_toolkit.sh` |
| Codeplay Community | NVIDIA | developer.codeplay.com |


## Rights and intellectual property

© 2024–2026 **Vitaly Alexandrovich Feshin** / Vitaly Alexandrovich Feshin. All rights reserved.
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · Tel.: +7(918)345-75-18. Krasnodar, Russia.

Certificate of state registration of the computer program (Rospatent) **No. 727894_683451**.
Commercial use, distribution and sublicensing without the written permission of the author are prohibited.
Full text — see `LICENSE` and `DISCLAIMER.md` in the platform root.
