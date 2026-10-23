# BioNeuronStudio 的安装与构建

## 系统要求

| 组件 | 最低版本 |
|-----------|-------------------|
| 操作系统 | Linux（Ubuntu 20.04+、Debian 11+、Fedora 36+） |
| 编译器 | GCC 9+ 或 Clang 12+（支持 C++17） |
| CMake | 3.20+ |
| OpenGL | 3.3 Core Profile |
| GLFW | 3.3+ |
| GLM | 0.9.9+（缺失时自动拉取） |
| libcurl | 7.60+（更新、许可） |
| OpenSSL | 1.1+（API 加密、ECDSA 验证） |
| 内存 | 4 GB |
| 显卡 | 支持 OpenGL 3.3 |

---

## 安装依赖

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

#### CJK 字体（推荐）

为正确显示中文和特殊字符，建议安装 CJK 字体。Studio 在启动时会自动加载可用的 CJK 字体（MergeMode 合并到 ImGui 图集）。如果找不到字体，中文字符会显示为“???”。

```bash
# 推荐软件包（Noto Sans CJK）
sudo apt install -y fonts-noto-cjk

# 备选方案（任意一个即可）：
sudo apt install -y fonts-droid-fallback     # DroidSansFallbackFull.ttf
sudo apt install -y fonts-wqy-zenhei         # WenQuanYi Zen Hei
sudo apt install -y fonts-wqy-microhei       # WenQuanYi Micro Hei
```

字体搜索顺序：`DroidSansFallbackFull.ttf` → `NotoSansCJK-Regular.ttc` → `wqy-zenhei.ttc` → `wqy-microhei.ttc`。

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

## 构建

### 克隆仓库

```bash
git clone <repo-url> BioNeuronStudio
cd BioNeuronStudio
```

### 配置与构建

```bash
# 基础构建（默认启用测试）
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)

# 不带测试的构建
cmake -B build -S . -DBION_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)

# Debug 构建
cmake -B build -S . -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j$(nproc)
```

> **注意：** 首次运行时，CMake 会通过 FetchContent 自动下载：
> - Dear ImGui（docking 分支）
> - ImGuizmo
> - ImPlot
> - GLM（如果系统中未找到）
>
> 需要互联网连接。源码缓存于 `build/_deps/`。

---

## 运行

```bash
./build/BioNeuronStudio
```

---

## 运行测试

```bash
cd build && ctest --output-on-failure
```

或获取更详细的输出：

```bash
cd build && ctest --output-on-failure -V
```

测试套件包括：
- **DataModel**（14 个测试）——数据结构的正确性
- **ColorMaps**（25 个测试）——视觉模式的颜色映射
- **Serialization**（22 个测试）——保存/加载 `.bion`、BioNeuronCore 兼容性、NeuroML 导入
- **ExperimentData**（12 个测试）——`.bexp` 数据结构
- **Settings**（14 个测试）——设置保存/加载
- **HistoryBuffer**（8 个测试）——环形缓冲区
- **SWCParser**（10 个测试）——SWC 解析器
- 总计：**101 个测试**

---

## 可能遇到的问题

### "No package 'glfw3' found"
安装 `libglfw3-dev`（Debian/Ubuntu）或 `glfw-devel`（Fedora）。

### "OpenGL not found"
安装 `libgl1-mesa-dev`（Debian/Ubuntu）或 `mesa-libGL-devel`（Fedora）。

### "CMake version too old"
通过官方安装程序安装 CMake 3.20+：
```bash
wget https://github.com/Kitware/CMake/releases/download/v3.28.0/cmake-3.28.0-linux-x86_64.sh
sudo bash cmake-3.28.0-linux-x86_64.sh --prefix=/usr/local --skip-license
```

### "FetchContent cannot download dependencies"
检查互联网连接和 GitHub 的可访问性。必要时使用代理：
```bash
export https_proxy=http://proxy:port
cmake -B build -S .
```

### "GL_GLEXT_PROTOTYPES"
项目定义 `GL_GLEXT_PROTOTYPES` 以在现代 Linux 发行版上兼容 libglvnd。安装了依赖后不会出现问题。

---

## 构建后的项目结构

```
BioNeuronStudio/
├── build/
│   ├── BioNeuronStudio          # 可执行文件
│   ├── libbion_core.a           # 公共源码库
│   ├── i18n/                    # 语言包（ru/en/zh）
│   │   ├── ru.json
│   │   ├── en.json
│   │   └── zh.json
│   ├── tests/
│   │   └── test_runner          # 测试可执行文件
│   └── _deps/                   # FetchContent 缓存
├── src/                         # 源代码
├── tests/                       # 测试
├── read_me.md                   # 引擎文档
├── install.md                   # 本文件
└── relnotes.md                  # Release Notes
```

### 语言支持

界面支持俄语、英语和中文。语言选择——在 **窗口 → 设置...** 菜单中 → “Язык / Language / 语言”。语言包（`ru.json`、`en.json`、`zh.json`）位于二进制文件旁边的 `build/i18n/` 中。

中文需要 CJK 字体（参见 [中文字体](#cjk-字体推荐)）。

### GPU 加速

Studio 使用 BioNeuronCore 进行仿真。GPU 后端选择——参见 [Core install.md](../BioNeuronCore/install.md#выбор-gpu-бекенда)。

| 后端 | GPU | 状态 |
|--------|-----|--------|
| Intel oneAPI | Intel UHD/Iris/Xe | 默认 |
| Native CUDA (nvcc) | NVIDIA | `../installs/linux/install_cuda_toolkit.sh` |
| Codeplay Community | NVIDIA | developer.codeplay.com |


## 权利与知识产权

© 2024–2026 **维塔利·亚历山德罗维奇·费申** / Vitaly Alexandrovich Feshin. 保留所有权利。
电子邮件：feshin2004@mail.ru · vfeshin@mindcopy.ru · 电话：+7(918)345-75-18. 克拉斯诺达尔，俄罗斯 / Krasnodar, Russia.

计算机程序国家注册证书（Rospatent）**编号 727894_683451**。
未经作者书面许可，禁止商业使用、分发和再许可。
全文——请参见平台根目录下的 `LICENSE` 和 `DISCLAIMER.md`。
