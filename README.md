# Nintendo Switch en Termux (Compound + Termux:X11 + VirGL + MangoHud)

Guía, instalador automatizado y lanzador acelerado por GPU para compilar y ejecutar el emulador de Nintendo Switch **[Compound](https://github.com/ovsky/compound)** de forma nativa en **Termux ARM64 (`aarch64`)** sobre **Termux:X11**, usando **VirGL (`virgl_test_server_android` EGL/GLES nativo + Mesa `virpipe`)**, **SDL3 X11**, **OpenGL 4.3**, **PulseAudio** y **MangoHud**.

---

## Arquitectura del Pipeline GPU

En lugar de caer en `llvmpipe` (renderizado por CPU), este proyecto usa el mismo patrón verificado para `obs-virgl` y juegos SDL/OpenGL (como AssaultCube):

```text
Compound (ARM64 nativo)
  └─ SDL3 (X11 + OpenGL 4.3 + PulseAudio)
       └─ Mesa Gallium (GALLIUM_DRIVER=virpipe)
            └─ virgl_test_server_android (EGL/GLES nativo, sin --angle-gl)
                 └─ GPU real del dispositivo Android (Mali / Adreno)
                      └─ Termux:X11 (+ MangoHud FPS/GPU overlay)
```

> **Nota crítica para GPUs Mali (ej. Mali-G52 MC2)**: nunca uses `virgl_test_server_android --angle-gl` porque puede quedar colgado sin responder. El lanzador `compound-virgl` fuerza siempre el modo EGL/GLES nativo.

---

## Requisitos en Termux

```bash
pkg update && pkg upgrade -y
pkg install -y git cmake ninja clang pkg-config \
  libx11 libxext libxcursor libxi libxfixes libxrandr libxrender \
  libandroid-shmem mesa mesa-demos virglrenderer-android \
  pulseaudio mangohud termux-x11-nightly
```

Además necesitas tener instalada la app **Termux:X11** en Android.

---

## Instalación rápida

```bash
git clone https://github.com/kuromi04/nintendoswitch-termux.git
cd nintendoswitch-termux
chmod +x scripts/install.sh
./scripts/install.sh
```

El script `scripts/install.sh` realiza automáticamente:
1. Clona `https://github.com/ovsky/compound` en `~/proyects/compound`.
2. Aplica los 2 parches mínimos de compatibilidad para compilar como **Linux ARM64 X11** en Termux:
   - `extern/sdl/sdl/include/SDL3/SDL_platform_defines.h`: desactiva `SDL_PLATFORM_ANDROID` para usar SDL3 X11 puro sin símbolos JNI.
   - `extern/cimgui/imgui/backends/imgui_impl_opengl3.h`: usa OpenGL de escritorio (`imgl3w`) en lugar de GLES3.
3. Configura y compila con CMake + Ninja (`-DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 -DPOUND_ENABLE_BALLISTIC=OFF -DSDL_KMSDRM=OFF -DSDL_HIDAPI=OFF -DCMAKE_SHARED_LINKER_FLAGS="-Wl,--undefined-version -landroid-shmem" -DCMAKE_EXE_LINKER_FLAGS="-landroid-shmem -lGL"`).
4. Instala el lanzador `compound-virgl` en `~/.local/bin/compound-virgl`.
5. Instala los aliases para **fish** (`~/.config/fish/conf.d/virgl-aliases.fish`) y **bash** (`~/.bashrc`).

---

## Uso y Aliases

```bash
# Abrir Compound con VirGL GPU + MangoHud en DISPLAY=:0
switch
# o:
compound-virgl

# Abrir Compound sin MangoHud
switch-clean
# o:
compound-virgl --no-mangohud

# Cambiar el display de Termux:X11 (ej. :1)
COMPOUND_DISPLAY=:1 compound-virgl
```

---

## Cómo descargar y cargar juegos / Homebrew (`.nro` / `.nso`)

> **Importante (Estado actual de `ovsky/compound` y aviso legal)**:
> - Compound actualmente soporta la carga y ejecución de binarios **Homebrew sin cifrar en formato `.nro` y `.nso`**.
> - Los paquetes comerciales cifrados (`.nsp`, `.xci`, `.nca`) requieren llaves propias de tu consola y una pila de descifrado que aún está en desarrollo upstream.
> - Este repositorio **no distribuye ni enlaza ROMs comerciales ni llaves de Nintendo**.

### Paso a paso para descargar Homebrew legal (`.nro`)

1. Crea una carpeta para tus juegos homebrew en Termux:
   ```bash
   mkdir -p ~/switch-homebrew
   cd ~/switch-homebrew
   ```
2. Descarga binarios `.nro` de código abierto desde sus repositorios oficiales en GitHub o desde el **Switch Homebrew App Store** (`https://apps.fortheusers.org/switch`), por ejemplo:
   - **nx-hbmenu** (Homebrew Menu): `https://github.com/switchbrew/nx-hbmenu/releases`
   - Juegos open-source en `.nro` desde `apps.fortheusers.org/switch` (como 2048, Tetris, DOOM/Chocolate Doom, Celeste Classic, etc.).
   - Ejemplo descargando un `.nro` directo con `curl`:
     ```bash
     curl -L -o hbmenu.nro https://github.com/switchbrew/nx-hbmenu/releases/latest/download/hbmenu.nro
     ```
3. Inicia el emulador con GPU acelerada:
   ```bash
   switch
   ```
4. En la ventana de **Compound** (en Termux:X11), abre el selector de archivos / carga de título y elige el archivo `.nro` guardado en `~/switch-homebrew/`.

---

## Estructura del repositorio

```text
nintendoswitch-termux/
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

## Créditos y Licencia

- Emulador base: **[ovsky/compound](https://github.com/ovsky/compound)** (GPLv3).
- Integración Termux:X11 + VirGL + MangoHud: **kuromi04**.
