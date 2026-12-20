<p align="center">
  <img src="assets/banner.jpg" alt="Nintendo Switch en Termux Banner" width="100%" />
</p>

<div align="center">
  <img src="assets/logo.jpg" alt="nintendoswitch-termux logo" width="110" />

  <h1>🎮 Nintendo Switch en Termux</h1>
  <p><strong>Compound Emulator + Termux:X11 + VirGL GPU (OpenGL 4.3) + SDL3 + MangoHud</strong></p>

  <p>
    <img src="https://img.shields.io/badge/Platform-Termux%20ARM64-00D26A?style=for-the-badge&logo=android&logoColor=white" alt="Termux ARM64" />
    <img src="https://img.shields.io/badge/GPU-VirGL%20OpenGL%204.3-00B4D8?style=for-the-badge&logo=opengl&logoColor=white" alt="VirGL OpenGL 4.3" />
    <img src="https://img.shields.io/badge/Display-Termux%3AX11-FF4B5C?style=for-the-badge&logo=xorg&logoColor=white" alt="Termux:X11" />
    <img src="https://img.shields.io/badge/Overlay-MangoHud-F59E0B?style=for-the-badge" alt="MangoHud" />
    <img src="https://img.shields.io/badge/Base-ovsky%2Fcompound-5E6EF2?style=for-the-badge&logo=github&logoColor=white" alt="Compound" />
  </p>
</div>

---

Guía, instalador automatizado y lanzador acelerado por GPU para compilar y ejecutar el emulador de Nintendo Switch **[Compound](https://github.com/ovsky/compound)** de forma nativa en **Termux ARM64 (`aarch64`)** sobre **Termux:X11**, usando **VirGL (`virgl_test_server_android` EGL/GLES nativo + Mesa `virpipe`)**, **SDL3 X11**, **OpenGL 4.3**, **PulseAudio** y **MangoHud**.

---

## ⚡ Arquitectura del Pipeline GPU

En lugar de caer en `llvmpipe` (renderizado por CPU), este proyecto usa el mismo patrón verificado para `obs-virgl` y juegos SDL/OpenGL (como AssaultCube):

```text
Compound (ARM64 nativo)
  └─ SDL3 (X11 + OpenGL 4.3 + PulseAudio)
       └─ Mesa Gallium (GALLIUM_DRIVER=virpipe)
            └─ virgl_test_server_android (EGL/GLES nativo, sin --angle-gl)
                 └─ GPU real del dispositivo Android (Mali / Adreno)
                      └─ Termux:X11 (+ MangoHud FPS/GPU overlay)
```

> **⚠️ Nota crítica para GPUs Mali (ej. Mali-G52 MC2)**: nunca uses `virgl_test_server_android --angle-gl` porque puede quedar colgado sin responder. El lanzador `compound-virgl` fuerza siempre el modo EGL/GLES nativo.

---

## 📦 Requisitos en Termux

```bash
pkg update && pkg upgrade -y
pkg install -y git cmake ninja clang pkg-config \
  libx11 libxext libxcursor libxi libxfixes libxrandr libxrender \
  libandroid-shmem mesa mesa-demos virglrenderer-android \
  pulseaudio mangohud termux-x11-nightly
```

Además necesitas tener instalada la app **Termux:X11** en Android.

---

## 🚀 Instalación rápida

```bash
git clone https://github.com/kuromi04/nintendoswitch-termux.git
cd nintendoswitch-termux
chmod +x scripts/install.sh
./scripts/install.sh
```

El script `scripts/install.sh` realiza automáticamente:
1. Clona `https://github.com/ovsky/compound` en `~/proyects/compound`.
2. Aplica los parches mínimos de compatibilidad para compilar como **Linux ARM64 X11** en Termux:
   - `extern/sdl/sdl/include/SDL3/SDL_platform_defines.h`: desactiva `SDL_PLATFORM_ANDROID` para usar SDL3 X11 puro sin símbolos JNI.
   - `extern/cimgui/imgui/backends/imgui_impl_opengl3.h`: usa OpenGL de escritorio (`imgl3w`) en lugar de GLES3.
   - `CMakeLists.txt`: desactiva `MI_OVERRIDE` en `mimalloc` para evitar `SIGABRT` por Tagged Pointers de Android Bionic.
3. Configura y compila con CMake + Ninja (`-DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 -DPOUND_ENABLE_BALLISTIC=OFF -DSDL_KMSDRM=OFF -DSDL_HIDAPI=OFF -DCMAKE_SHARED_LINKER_FLAGS="-Wl,--undefined-version -landroid-shmem" -DCMAKE_EXE_LINKER_FLAGS="-landroid-shmem -lGL"`).
4. Instala el lanzador `compound-virgl` en `~/.local/bin/compound-virgl`.
5. Instala los aliases para **fish** (`~/.config/fish/conf.d/virgl-aliases.fish`).

---

## 🖥️ Uso y Aliases

```bash
# Abrir Compound con VirGL GPU + MangoHud en DISPLAY=:0
nswitch
# o:
compound-virgl

# Abrir Compound sin MangoHud
nswitch-clean
# o:
compound-virgl --no-mangohud

# Cambiar el display de Termux:X11 (ej. :1)
COMPOUND_DISPLAY=:1 compound-virgl
```

---

## 🕹️ Cómo descargar y cargar juegos / Homebrew (`.nro` / `.nso`)

> **ℹ️ Importante (Estado actual de `ovsky/compound` y aviso legal)**:
> - Compound actualmente soporta la carga y ejecución de binarios **Homebrew sin cifrar en formato `.nro` y `.nso`**.
> - Los paquetes comerciales cifrados (`.nsp`, `.xci`, `.nca`) requieren llaves propias de tu consola y una pila de descifrado que aún está en desarrollo upstream.
> - Este repositorio **no distribuye ni enlaza ROMs comerciales ni llaves de Nintendo**.

### Paso a paso para descargar Homebrew legal (`.nro`)

1. Crea una carpeta para tus juegos homebrew en Termux:
   ```bash
   mkdir -p ~/switch-homebrew
   cd ~/switch-homebrew
   ```
2. Descarga binarios `.nro` de código abierto desde el **Switch Homebrew App Store** (`https://apps.fortheusers.org/switch`) o desde GitHub Releases (ej. `nx-hbmenu`).
3. Configura tu carpeta de biblioteca en `~/.local/share/Compound/Compound/pound.cfg`:
   ```ini
   content_dir = /data/data/com.termux/files/home/switch-homebrew
   ```
4. Inicia el emulador con GPU acelerada:
   ```bash
   nswitch
   ```
5. Tus archivos `.nro` aparecerán directamente en la **Biblioteca (Library)** de Compound en **Termux:X11**.

---

## 📂 Estructura del repositorio

```text
nintendoswitch-termux/
├── assets/
│   ├── banner.jpg             # Banner principal del repositorio
│   └── logo.jpg               # Logo / icono del proyecto
├── README.md                  # Documentación completa
├── scripts/
│   ├── install.sh             # Compilación e instalación automatizada en Termux ARM64
│   └── compound-virgl         # Lanzador Termux:X11 + VirGL + PulseAudio + MangoHud
├── config/
│   └── virgl-aliases.fish     # Aliases para Fish shell
└── skill/
    └── SKILL.md               # Skill reutilizable para agentes (compound-switch-virgl)
```

---

## 📜 Créditos y Licencia

- Emulador base: **[ovsky/compound](https://github.com/ovsky/compound)** (GPLv3).
- Integración Termux:X11 + VirGL + MangoHud: **kuromi04**.
