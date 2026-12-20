#!/data/data/com.termux/files/usr/bin/bash
# Instalador automatizado de Lichii Switch Emulator (glibc nativo) + Sonic Robo Blast 2 ARM64 + Gamepad X11
# Aceleración GPU real en Termux:X11 vía virgl_test_server_android (--multi-clients) + Mesa virpipe
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(dirname "${SCRIPT_DIR}")"
LICHII_ROOT="${HOME}/proyects/lichii"
SRB2_SRC="${HOME}/proyects/srb2-native"

echo "[1/5] Instalando dependencias base de Termux:X11, VirGL, glibc y SDL2..."
pkg update -y
pkg install -y glibc-repo x11-repo tur-repo
pkg install -y \
  termux-x11-nightly virglrenderer-android mesa mesa-demos pulseaudio \
  glibc mesa-glibc libpulse-glibc libxkbcommon-glibc fontconfig-glibc \
  harfbuzz-glibc glib-glibc dbus-glibc \
  git cmake ninja clang pkg-config sdl2 sdl2-mixer libopenmpt libpng zlib libcurl miniupnpc \
  python python-tkinter xdotool xorg-xrandr

echo "[2/5] Descargando y extrayendo Lichii Switch Emulator ARM64 (sin proot-distro)..."
mkdir -p "${LICHII_ROOT}"
if [[ ! -x "${LICHII_ROOT}/lichii/usr/bin/lichii" ]]; then
  APPIMG="${TMPDIR:-/data/data/com.termux/files/usr/tmp}/Lichii-aarch64.AppImage"
  curl -fL "https://github.com/zortos293/Lichii/releases/download/build-715/Lichii-build-715-linux-aarch64.AppImage" -o "${APPIMG}"
  chmod +x "${APPIMG}"
  cd "${LICHII_ROOT}"
  "${APPIMG}" --appimage-extract >/dev/null
  rm -rf "${LICHII_ROOT}/lichii"
  mv "${LICHII_ROOT}/squashfs-root" "${LICHII_ROOT}/lichii"
  rm -f "${APPIMG}"
fi

echo "[3/5] Compilando Sonic Robo Blast 2 v2.2.15 nativo ARM64 (SDL2 + OpenGL VirGL)..."
if [[ ! -d "${SRB2_SRC}/.git" ]]; then
  git clone --depth 1 --branch SRB2_release_2.2.15 https://github.com/STJr/SRB2.git "${SRB2_SRC}"
fi
sed -i 's/#if defined (STDC_HEADERS) || defined (_LIBC)/#if defined (STDC_HEADERS) || defined (_LIBC) || defined (__STDC__)/' "${SRB2_SRC}/src/md5.c"
sed -i 's/#elif defined (HAVE_SHM)/#elif defined (HAVE_SHM) \&\& !defined (__ANDROID__)/g' "${SRB2_SRC}/src/sdl/i_system.c"
sed -i 's/if (!cv_rollingdemos.value || !numDemos)/return; if (!cv_rollingdemos.value || !numDemos)/' "${SRB2_SRC}/src/f_finale.c"

cmake -S "${SRB2_SRC}" -B "${SRB2_SRC}/build" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_SYSTEM_NAME=Linux \
  -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
  -DSRB2_CONFIG_HWRENDER=ON \
  -DSRB2_CONFIG_STATIC_STDLIB=OFF \
  -DSRB2_CONFIG_EXECINFO=OFF \
  -DSRB2_CONFIG_ERRORMODE=OFF
cmake --build "${SRB2_SRC}/build" -j"$(nproc)"

echo "[4/5] Instalando lanzadores lichii-virgl, srb2 y lichii-gamepad en ~/.local/bin..."
mkdir -p "${HOME}/.local/bin"
cp "${SCRIPT_DIR}/lichii-virgl" "${HOME}/.local/bin/lichii-virgl"
cp "${SCRIPT_DIR}/lichii-gamepad" "${HOME}/.local/bin/lichii-gamepad"
cp "${SCRIPT_DIR}/srb2" "${HOME}/.local/bin/srb2"
chmod +x "${HOME}/.local/bin/lichii-virgl" "${HOME}/.local/bin/lichii-gamepad" "${HOME}/.local/bin/srb2"
ln -sfn "${HOME}/.local/bin/srb2" "${HOME}/.local/bin/sonic"

echo "[5/5] Instalando aliases para Fish..."
mkdir -p "${HOME}/.config/fish/conf.d"
cp "${ROOT_DIR}/config/virgl-aliases.fish" "${HOME}/.config/fish/conf.d/virgl-aliases.fish"

echo ""
echo "¡Listo! Ejecuta 'lichii' para abrir el emulador de Switch o 'sonic' para Sonic Robo Blast 2 3D."
