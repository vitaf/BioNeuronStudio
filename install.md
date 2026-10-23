# Установка и сборка BioNeuronStudio

## Системные требования

| Компонент | Минимальная версия |
|-----------|-------------------|
| ОС | Linux (Ubuntu 20.04+, Debian 11+, Fedora 36+) |
| Компилятор | GCC 9+ или Clang 12+ (с поддержкой C++17) |
| CMake | 3.20+ |
| OpenGL | 3.3 Core Profile |
| GLFW | 3.3+ |
| GLM | 0.9.9+ (подтягивается автоматически при отсутствии) |
| libcurl | 7.60+ (обновления, лицензирование) |
| OpenSSL | 1.1+ (шифрование API, ECDSA-верификация) |
| Оперативная память | 4 ГБ |
| Видеокарта | С поддержкой OpenGL 3.3 |

---

## Установка зависимостей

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

#### CJK-шрифты (рекомендуется)

Для корректного отображения китайского языка и специальных символов рекомендуется установить CJK-шрифт. Студия автоматически загружает доступный CJK-шрифт при старте (MergeMode в атлас ImGui). Если шрифт не найден — китайские иероглифы отображаются как «???».

```bash
# Рекомендуемый пакет (Noto Sans CJK)
sudo apt install -y fonts-noto-cjk

# Альтернативы (любой из них):
sudo apt install -y fonts-droid-fallback     # DroidSansFallbackFull.ttf
sudo apt install -y fonts-wqy-zenhei         # WenQuanYi Zen Hei
sudo apt install -y fonts-wqy-microhei       # WenQuanYi Micro Hei
```

Порядок поиска шрифта: `DroidSansFallbackFull.ttf` → `NotoSansCJK-Regular.ttc` → `wqy-zenhei.ttc` → `wqy-microhei.ttc`.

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

## Сборка

### Клонирование репозитория

```bash
git clone <repo-url> BioNeuronStudio
cd BioNeuronStudio
```

### Конфигурация и сборка

```bash
# Базовая сборка (тесты включены по умолчанию)
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)

# Сборка без тестов
cmake -B build -S . -DBION_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)

# Debug-сборка
cmake -B build -S . -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j$(nproc)
```

> **Примечание:** При первом запуске CMake автоматически загрузит через FetchContent:
> - Dear ImGui (ветка docking)
> - ImGuizmo
> - ImPlot
> - GLM (если не найден в системе)
>
> Требуется подключение к интернету. Исходники кэшируются в `build/_deps/`.

---

## Запуск

```bash
./build/BioNeuronStudio
```

---

## Запуск тестов

```bash
cd build && ctest --output-on-failure
```

Или для более детального вывода:

```bash
cd build && ctest --output-on-failure -V
```

Набор тестов включает:
- **DataModel** (14 тестов) — корректность структур данных
- **ColorMaps** (25 тестов) — цветовые карты для визуальных режимов
- **Serialization** (22 теста) — сохранение/загрузка `.bion`, совместимость с BioNeuronCore, NeuroML импорт
- **ExperimentData** (12 тестов) — структуры данных `.bexp`
- **Settings** (14 тестов) — сохранение/загрузка настроек
- **HistoryBuffer** (8 тестов) — кольцевой буфер
- **SWCParser** (10 тестов) — парсер SWC
- Всего: **101 тест**

---

## Возможные проблемы

### «No package 'glfw3' found»
Установите `libglfw3-dev` (Debian/Ubuntu) или `glfw-devel` (Fedora).

### «OpenGL not found»
Установите `libgl1-mesa-dev` (Debian/Ubuntu) или `mesa-libGL-devel` (Fedora).

### «CMake version too old»
Установите CMake 3.20+ через официальный инсталлятор:
```bash
wget https://github.com/Kitware/CMake/releases/download/v3.28.0/cmake-3.28.0-linux-x86_64.sh
sudo bash cmake-3.28.0-linux-x86_64.sh --prefix=/usr/local --skip-license
```

### «FetchContent не может загрузить зависимости»
Проверьте подключение к интернету и доступность GitHub. При необходимости используйте прокси:
```bash
export https_proxy=http://proxy:port
cmake -B build -S .
```

### «GL_GLEXT_PROTOTYPES»
Проект определяет `GL_GLEXT_PROTOTYPES` для совместимости с libglvnd на современных Linux-дистрибутивах. Проблем не возникает при установленных зависимостях.

---

## Структура проекта после сборки

```
BioNeuronStudio/
├── build/
│   ├── BioNeuronStudio          # Исполняемый файл
│   ├── libbion_core.a           # Библиотека общих исходников
│   ├── i18n/                    # Языковые пакеты (ru/en/zh)
│   │   ├── ru.json
│   │   ├── en.json
│   │   └── zh.json
│   ├── tests/
│   │   └── test_runner          # Тестовый исполняемый файл
│   └── _deps/                   # Кэш FetchContent
├── src/                         # Исходный код
├── tests/                       # Тесты
├── read_me.md                   # Документация движка
├── install.md                   # Этот файл
└── relnotes.md                  # Release Notes
```

### Поддержка языков

Интерфейс поддерживает русский, английский и китайский языки. Выбор языка — в меню **Окно → Настройки...** → «Язык / Language / 语言». Языковые пакеты (`ru.json`, `en.json`, `zh.json`) находятся в `build/i18n/` рядом с бинарником.

Для китайского языка требуется CJK-шрифт (см. [Шрифты для китайского языка](#шрифты-для-китайского-языка)).

### GPU-ускорение

Studio использует BioNeuronCore для симуляции. Выбор GPU-бекенда — см. [Core install.md](../BioNeuronCore/install.md#выбор-gpu-бекенда).

| Бекенд | GPU | Статус |
|--------|-----|--------|
| Intel oneAPI | Intel UHD/Iris/Xe | По умолчанию |
| Native CUDA (nvcc) | NVIDIA | `../installs/linux/install_cuda_toolkit.sh` |
| Codeplay Community | NVIDIA | developer.codeplay.com |


## Права и интеллектуальная собственность

© 2024–2026 **Фешин Виталий Александрович** / Vitaly Alexandrovich Feshin. All rights reserved.
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · Тел.: +7(918)345-75-18. Краснодар, Россия / Krasnodar, Russia.

Свидетельство о государственной регистрации программы для ЭВМ (Роспатент) **№ 727894_683451**.
Коммерческое использование, распространение и сублицензирование без письменного разрешения автора запрещены.
Полный текст — см. `LICENSE` и `DISCLAIMER.md` в корне платформы.
