#!/data/data/com.termux/files/usr/bin/bash
# Instalador automatizado de Lichii Nintendo Switch Emulator (glibc nativo) + Gamepad XL X11
# Aceleración GPU real en Termux:X11 vía virgl_test_server_android (--multi-clients) + Mesa virpipe
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(dirname "${SCRIPT_DIR}")"
LICHII_ROOT="${HOME}/proyects/lichii"

echo "[1/4] Instalando dependencias de Termux:X11, VirGL, glibc, PulseAudio y Gamepad XL..."
pkg update -y
pkg install -y glibc-repo x11-repo tur-repo
pkg install -y \
  termux-x11-nightly virglrenderer-android mesa mesa-demos pulseaudio \
  glibc mesa-glibc libpulse-glibc libxkbcommon-glibc fontconfig-glibc \
  harfbuzz-glibc glib-glibc dbus-glibc \
  clang xcompmgr libcairo libxi libxfixes libxtst libx11 libxext xorg-xrandr curl

echo "[2/4] Descargando y extrayendo Lichii Nintendo Switch Emulator ARM64 (sin proot-distro)..."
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

echo "[3/4] Compilando mando táctil multitouch lichii-gamepad (C/Cairo/XI2) e instalando lichii-virgl..."
mkdir -p "${HOME}/.local/bin"
cp "${SCRIPT_DIR}/lichii-virgl" "${HOME}/.local/bin/lichii-virgl"
clang -O2 "${SCRIPT_DIR}/lichii-gamepad.c" -o "${HOME}/.local/bin/lichii-gamepad" \
  -lX11 -lXtst -lXi -lXfixes -lXext -lcairo -lm
chmod +x "${HOME}/.local/bin/lichii-virgl" "${HOME}/.local/bin/lichii-gamepad"
if command -v termux-x11-preference >/dev/null 2>&1; then
  termux-x11-preference "touchMode:Direct touch" "additionalKbdVisible:false" >/dev/null 2>&1 || true
fi

echo "[4/4] Configurando carpetas de juegos, claves y aliases para Fish..."
mkdir -p "${HOME}/.config/fish/conf.d" \
  "${HOME}/.local/share/lichii/sdmc/switch" \
  "${HOME}/.local/share/lichii/keys"
mkdir -p /sdcard/SwitchGames 2>/dev/null || true
cp "${ROOT_DIR}/config/virgl-aliases.fish" "${HOME}/.config/fish/conf.d/virgl-aliases.fish"

echo ""
echo "¡Listo! Guarda tus juegos (.nro / .nsp / .xci) en /sdcard/SwitchGames"
echo "y ejecuta 'lichii' para abrir el emulador con GPU VirGL + Gamepad XL."
