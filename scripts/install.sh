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
  python python-tkinter xdotool xorg-xrandr curl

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

echo "[3/4] Instalando lanzador lichii-virgl y mando táctil lichii-gamepad en ~/.local/bin..."
mkdir -p "${HOME}/.local/bin"
cp "${SCRIPT_DIR}/lichii-virgl" "${HOME}/.local/bin/lichii-virgl"
cp "${SCRIPT_DIR}/lichii-gamepad" "${HOME}/.local/bin/lichii-gamepad"
chmod +x "${HOME}/.local/bin/lichii-virgl" "${HOME}/.local/bin/lichii-gamepad"

echo "[4/4] Instalando aliases para Fish..."
mkdir -p "${HOME}/.config/fish/conf.d"
cp "${ROOT_DIR}/config/virgl-aliases.fish" "${HOME}/.config/fish/conf.d/virgl-aliases.fish"

echo ""
echo "¡Listo! Ejecuta 'lichii' para abrir el emulador de Nintendo Switch con GPU VirGL + Gamepad XL."
