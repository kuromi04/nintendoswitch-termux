<p align="center">
  <img src="assets/banner.jpg" alt="Nintendo Switch en Termux Banner" width="100%" />
</p>

<div align="center">
  <img src="assets/logo.jpg" alt="nintendoswitch-termux logo" width="110" />

  <h1>🎮 Nintendo Switch & Native 3D Gaming en Termux</h1>
  <p><strong>Lichii Switch Emulator (glibc nativo sin proot) + Sonic Robo Blast 2 ARM64 + Termux:X11 + VirGL GPU + Touch Gamepad</strong></p>

  <p>
    <img src="https://img.shields.io/badge/Platform-Termux%20ARM64-00D26A?style=for-the-badge&logo=android&logoColor=white" alt="Termux ARM64" />
    <img src="https://img.shields.io/badge/GPU-VirGL%20OpenGL%204.6-00B4D8?style=for-the-badge&logo=opengl&logoColor=white" alt="VirGL OpenGL 4.6" />
    <img src="https://img.shields.io/badge/Display-Termux%3AX11-FF4B5C?style=for-the-badge&logo=xorg&logoColor=white" alt="Termux:X11" />
    <img src="https://img.shields.io/badge/Runtime-Native%20glibc%20%2B%20Bionic-8B5CF6?style=for-the-badge" alt="Native glibc + Bionic" />
    <img src="https://img.shields.io/badge/Input-XTest%20Touch%20Gamepad-F59E0B?style=for-the-badge" alt="XTest Touch Gamepad" />
  </p>
</div>

---

Suite completa, instalador automatizado y lanzadores acelerados por hardware GPU (**Mali / Adreno**) para ejecutar:
1. **[Lichii Switch Emulator](https://github.com/zortos293/Lichii)** de forma **100% nativa con `ld-linux-aarch64.so.1` (glibc)** en **Termux ARM64** — **sin `proot-distro`** ni máquinas virtuales.
2. **Sonic Robo Blast 2 (`v2.2.15`)** compilado nativamente en ARM64 (`SDL2` + `OpenGL` + `PulseAudio`) a pantalla completa superior (`720×1000` borderless) sin pérdida de foco (`FOCUS LOST` parcheado).
3. **Gamepad Táctil Flotante X11 (`lichii-gamepad`)** basado en `libX11` + `libXtst` (`XTestFakeKeyEvent` + `XSetInputFocus`) con latencia `< 0.2 ms` que nunca roba el foco del juego.

---

## ⚡ Arquitectura del Pipeline GPU (Mali / Adreno)

Evita por completo el renderizado por software (`llvmpipe`) aislando `virgl_test_server_android` de `LD_LIBRARY_PATH` de Termux para enlazar directamente con `/system/lib64/libEGL.so` del dispositivo Android:

```text
Lichii (glibc ld-linux-aarch64.so.1) / Sonic Robo Blast 2 (Bionic ARM64)
  ├─ Audio: PulseAudio TCP (libpulse-glibc / SDL2_mixer)
  ├─ Input: lichii-gamepad (ctypes libX11 + libXtst sin pérdida de foco)
  └─ Video: Mesa Gallium (GALLIUM_DRIVER=virpipe, OpenGL 4.6)
       └─ virgl_test_server_android --multi-clients (env -u LD_LIBRARY_PATH -u LD_PRELOAD)
            └─ Driver EGL/GLES nativo de Android (ej. Mali-G52 MC2)
                 └─ Termux:X11 (:0)
```

### Soluciones técnicas clave incluidas
- **Cero caída a `virgl (LLVMPIPE)`**: `lichii-virgl` y `srb2` limpian cualquier servidor VirGL contaminado con `libEGL_mesa.so` y lo levantan con `setsid env -u LD_LIBRARY_PATH -u LD_PRELOAD virgl_test_server_android --multi-clients`.
- **Soporte multi-juego estable (`--multi-clients`)**: permite cambiar entre múltiples juegos en Lichii o abrir varias apps OpenGL simultáneamente sin errores `lost connection to rendering server`.
- **Ventana sin bordes `720×1000` + Cero `FOCUS LOST` en SRB2**: parche en `src/sdl/i_video.c` que ancla el viewport OpenGL en `(0,0)` ocupando todo el ancho de Termux:X11 justo encima del mando táctil e ignora `SDL_WINDOWEVENT_FOCUS_LOST` al tocar botones flotantes.
- **Audio glibc transparente**: integra `libpulse-glibc` (`/data/data/com.termux/files/usr/glibc/lib/pulseaudio`) conectado al demonio PulseAudio Bionic por loopback TCP `127.0.0.1`.

---

## 🚀 Instalación rápida

```bash
git clone https://github.com/kuromi04/nintendoswitch-termux.git
cd nintendoswitch-termux
chmod +x scripts/install.sh
./scripts/install.sh
```

---

## 🎮 Uso y Comandos

Con los aliases instalados en `~/.config/fish/conf.d/virgl-aliases.fish` (o ejecutando los scripts desde `~/.local/bin`):

```fish
# Abrir Lichii Switch Emulator + VirGL OpenGL 4.6 + Gamepad táctil
lichii

# Abrir Sonic Robo Blast 2 3D Nativo (720x1000 borderless) + VirGL + Gamepad táctil
sonic      # o: srb2
```

### Controles del Gamepad Táctil (`lichii-gamepad`)
| Botón en pantalla | Función en Lichii (Switch) | Función en Sonic Robo Blast 2 |
| :--- | :--- | :--- |
| **`▲ ▼ ◀ ▶`** | Stick izquierdo / D-Pad | Moverse / Navegar menús |
| **`A`** | Botón `A` Switch | Saltar / Confirmar en menú |
| **`B`** | Botón `B` Switch | Spin Dash |
| **`X` / `Y`** | Botones `X` / `Y` Switch | Acción / Cambiar cámara 1ra-3ra persona |
| **`L` / `R`** | Botones `L` / `R` Switch | Girar cámara izquierda / derecha |
| **`+` / `−`** | Start (`+`) / Select (`−`) | Confirmar (`Enter`) / Menú y Atrás (`Esc`) |

---

## 📂 Estructura del Repositorio

- `scripts/lichii-virgl` — Lanzador nativo glibc para Lichii Switch Emulator sobre VirGL OpenGL 4.6.
- `scripts/srb2` — Lanzador nativo ARM64 para Sonic Robo Blast 2 (`720×1000` sin bordes + OpenGL VirGL).
- `scripts/lichii-gamepad` — Overlay táctil flotante universal (`libX11` + `libXtst`) sin pérdida de foco.
- `scripts/install.sh` — Instalador y compilador automatizado para Termux ARM64.
- `config/virgl-aliases.fish` — Aliases listos para Fish shell (`lichii`, `sonic`).
- `skill/SKILL.md` — Documentación técnica reproducible para agentes IA en Termux.
