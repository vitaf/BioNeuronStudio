#!/usr/bin/env bash
# Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
# E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
# Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
#
# install.sh — установка и сборка BioNeuronStudio
# Автоматически устанавливает системные зависимости (OpenGL, GLFW, GLM),
# собирает проект и запускает тесты.

set -euo pipefail

RED='\033[0;31m'; GREEN='\033[0;32m'; YELLOW='\033[1;33m'; CYAN='\033[0;36m'
BOLD='\033[1m'; NC='\033[0m'

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/build"

echo -e "${CYAN}${BOLD}================================================${NC}"
echo -e "${CYAN}${BOLD}  Установка BioNeuronStudio${NC}"
echo -e "${CYAN}${BOLD}  GUI для нейронных сетей (OpenGL + ImGui)${NC}"
echo -e "${CYAN}${BOLD}================================================${NC}"
echo ""

# ── Определение дистрибутива ────────────────────────────────────────────────

DISTRO=""
if [ -f /etc/os-release ]; then
    . /etc/os-release
    DISTRO="${ID}"
fi

SUDO=""
if command -v sudo &>/dev/null; then
    SUDO="sudo"
fi

# ── Шаг 1: Системные зависимости ────────────────────────────────────────────

echo -e "${BOLD}[1/5] Установка системных зависимостей...${NC}"

if [ "${DISTRO}" = "ubuntu" ] || [ "${DISTRO}" = "debian" ]; then
    PKGS="build-essential cmake g++ git pkg-config \
          libglfw3-dev libglm-dev libgl1-mesa-dev \
          libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev \
          libxxf86vm-dev libglu1-mesa-dev"

    MISSING=""
    for pkg in ${PKGS}; do
        if ! dpkg -s "${pkg}" &>/dev/null 2>&1; then
            MISSING="${MISSING} ${pkg}"
        fi
    done

    if [ -n "${MISSING}" ]; then
        echo "  Устанавливаю:${MISSING}"
        ${SUDO} apt-get update -qq
        ${SUDO} apt-get install -y -qq ${MISSING}
    else
        echo "  ✓ Все пакеты уже установлены."
    fi
elif [ "${DISTRO}" = "fedora" ]; then
    echo "  Обнаружен Fedora. Устанавливаю через dnf..."
    ${SUDO} dnf install -y gcc-c++ cmake git pkgconfig \
        glfw-devel glm-devel mesa-libGL-devel \
        libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel \
        libXxf86vm-devel libglvnd-devel
elif [ "${DISTRO}" = "arch" ]; then
    echo "  Обнаружен Arch Linux. Устанавливаю через pacman..."
    ${SUDO} pacman -S --needed --noconfirm base-devel cmake git \
        glfw glm mesa libxrandr libxinerama libxcursor libxi
else
    echo -e "  ${YELLOW}⚠  Дистрибутив не распознан (${DISTRO}).${NC}"
    echo "  Пожалуйста, установите зависимости вручную:"
    echo "    - GCC 9+ или Clang 12+"
    echo "    - CMake 3.20+"
    echo "    - GLFW 3.3+, GLM, OpenGL 3.3+"
    echo "    - libXrandr, libXinerama, libXcursor, libXi"
    echo ""
    read -r -p "  Продолжить без установки? (y/N) " yn
    if [ "${yn}" != "y" ] && [ "${yn}" != "Y" ]; then
        exit 1
    fi
fi

# ── Шаг 2: Проверка версии CMake ─────────────────────────────────────────────

echo ""
echo -e "${BOLD}[2/5] Проверка версии CMake...${NC}"

CMAKE_VER=$(cmake --version 2>/dev/null | head -1 | grep -oP '\d+\.\d+' || echo "0.0")
CMAKE_MAJ=$(echo "${CMAKE_VER}" | cut -d. -f1)
CMAKE_MIN=$(echo "${CMAKE_VER}" | cut -d. -f2)

echo "  Установлена версия CMake: ${CMAKE_VER}"

if [ "${CMAKE_MAJ}" -lt 3 ] || ([ "${CMAKE_MAJ}" -eq 3 ] && [ "${CMAKE_MIN}" -lt 20 ]); then
    echo -e "  ${YELLOW}⚠  Требуется CMake 3.20+. Устанавливаю...${NC}"
    CMAKE_URL="https://github.com/Kitware/CMake/releases/download/v3.28.0/cmake-3.28.0-linux-x86_64.sh"
    TMP_SH="/tmp/cmake_install.sh"
    wget -q "${CMAKE_URL}" -O "${TMP_SH}"
    chmod +x "${TMP_SH}"
    ${SUDO} "${TMP_SH}" --prefix=/usr/local --skip-license
    rm -f "${TMP_SH}"
    echo "  ✓ CMake обновлён до 3.28."
fi

# ── Шаг 3: Проверка OpenGL / GPU ─────────────────────────────────────────────

echo ""
echo -e "${BOLD}[3/5] Проверка OpenGL...${NC}"

if command -v glxinfo &>/dev/null; then
    GL_VER=$(glxinfo | grep "OpenGL version" | head -1 | grep -oP '\d+\.\d+' || echo "?")
    echo "  OpenGL версия: ${GL_VER}"
elif [ -f /usr/lib/x86_64-linux-gnu/libGL.so ] || [ -f /usr/lib64/libGL.so ]; then
    echo "  ✓ libGL найдена."
else
    echo -e "  ${YELLOW}⚠  Не удалось проверить OpenGL. Убедитесь, что установлены драйверы GPU.${NC}"
fi

# ── Шаг 4: Проверка BioNeuronCore ────────────────────────────────────────────

echo ""
echo -e "${BOLD}[4/5] Проверка BioNeuronCore...${NC}"

CORE_DIR="${SCRIPT_DIR}/../BioNeuronCore"
if [ -d "${CORE_DIR}" ]; then
    CORE_LIB="${CORE_DIR}/build/libbiocore_gcc.a"
    if [ -f "${CORE_LIB}" ]; then
        echo "  ✓ BioNeuronCore найден и собран: ${CORE_LIB}"
    else
        echo -e "  ${YELLOW}⚠  BioNeuronCore найден, но не собран.${NC}"
        echo "  Симуляция не будет работать без Core."
        echo "  Выполните: cd ${CORE_DIR} && bash install.sh"
    fi
else
    echo -e "  ${YELLOW}⚠  BioNeuronCore не найден (ожидался: ${CORE_DIR}).${NC}"
    echo "  Симуляция не будет работать без Core."
fi

# ── Шаг 5: Сборка и тесты ────────────────────────────────────────────────────

echo ""
echo -e "${BOLD}[5/5] Сборка BioNeuronStudio...${NC}"

mkdir -p "${BUILD_DIR}"
cd "${BUILD_DIR}"

echo "  Запускаю cmake..."
cmake .. -DCMAKE_BUILD_TYPE=Release 2>&1 | tail -3

echo "  Сборка (make -j$(nproc))..."
make -j"$(nproc)" 2>&1 | tail -5

echo -e "  ${GREEN}✓ Сборка завершена.${NC}"

echo ""
echo "  Запуск тестов..."

if ctest --output-on-failure 2>&1; then
    echo ""
    echo -e "${GREEN}${BOLD}================================================${NC}"
    echo -e "${GREEN}${BOLD}  Установка BioNeuronStudio завершена успешно!${NC}"
    echo -e "${GREEN}${BOLD}================================================${NC}"
else
    echo ""
    echo -e "${RED}${BOLD}⚠  Некоторые тесты не прошли. Проверьте вывод выше.${NC}"
    exit 1
fi

echo ""
echo "  Запуск приложения:"
echo "    ${BUILD_DIR}/BioNeuronStudio"
echo ""
