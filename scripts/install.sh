#!/data/data/com.termux/files/usr/bin/bash
# Instalador automatizado de Compound (Nintendo Switch Emulator) en Termux ARM64 + VirGL + MangoHud
set -euo pipefail

REPO_DIR="${HOME}/proyects/compound"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(dirname "${SCRIPT_DIR}")"

echo "[1/5] Clonando ovsky/compound en ${REPO_DIR}..."
mkdir -p "${HOME}/proyects"
if [[ ! -d "${REPO_DIR}/.git" ]]; then
  git clone --depth 1 https://github.com/ovsky/compound "${REPO_DIR}"
else
  echo "  -> Repositorio ya existe, omitiendo clone."
fi

echo "[2/5] Aplicando parches mínimos para Termux X11 (Linux aarch64)..."
SDL_PLAT="${REPO_DIR}/extern/sdl/sdl/include/SDL3/SDL_platform_defines.h"
IMGUI_GL="${REPO_DIR}/extern/cimgui/imgui/backends/imgui_impl_opengl3.h"

sed -i 's/^#if defined(ANDROID) || defined(__ANDROID__)/#if 0 \/* Termux X11 Linux build *\//' "${SDL_PLAT}"
sed -i 's/ || (defined(__ANDROID__))//' "${IMGUI_GL}"
sed -i 's/set(MI_OVERRIDE      ON  CACHE BOOL "" FORCE)/set(MI_OVERRIDE      OFF CACHE BOOL "" FORCE)/' "${REPO_DIR}/CMakeLists.txt"

echo "[3/5] Configurando y compilando Compound con CMake + Ninja..."
cd "${REPO_DIR}"
cmake -B build-x11 -G Ninja \
  -DCMAKE_SYSTEM_NAME=Linux \
  -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
  -DCMAKE_BUILD_TYPE=Release \
  -DPOUND_BUILD_TESTS=OFF \
  -DPOUND_LINK_GUI_STATICALLY=ON \
  -DPOUND_ENABLE_BALLISTIC=OFF \
  -DSDL_X11=ON \
  -DSDL_OPENGL=ON \
  -DSDL_PULSEAUDIO=ON \
  -DSDL_WAYLAND=OFF \
  -DSDL_KMSDRM=OFF \
  -DSDL_HIDAPI=OFF \
  -DCMAKE_SHARED_LINKER_FLAGS="-Wl,--undefined-version -landroid-shmem" \
  -DCMAKE_EXE_LINKER_FLAGS="-landroid-shmem -lGL"

cmake --build build-x11 -j"$(nproc)"

echo "[4/5] Instalando lanzador compound-virgl en ~/.local/bin..."
mkdir -p "${HOME}/.local/bin"
cp "${SCRIPT_DIR}/compound-virgl" "${HOME}/.local/bin/compound-virgl"
chmod +x "${HOME}/.local/bin/compound-virgl"

echo "[5/5] Instalando aliases para Fish..."
mkdir -p "${HOME}/.config/fish/conf.d"
cp "${ROOT_DIR}/config/virgl-aliases.fish" "${HOME}/.config/fish/conf.d/virgl-aliases.fish"

echo ""
echo "¡Listo! Ejecuta 'switch' o 'compound-virgl' para abrir Compound con Termux:X11 + VirGL + MangoHud."
