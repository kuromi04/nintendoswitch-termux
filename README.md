<p align="center">
  <img src="assets/banner.jpg" alt="Nintendo Switch en Termux Banner" width="100%" />
</p>

<div align="center">
  <img src="assets/logo.jpg" alt="nintendoswitch-termux logo" width="110" />

  <h1>🎮 Nintendo Switch en Termux</h1>
  <p><strong>Lichii Switch Emulator (glibc nativo sin proot) + Termux:X11 + VirGL GPU (OpenGL 4.6) + Gamepad Táctil XL Auto-Rotativo</strong></p>

  <p>
    <img src="https://img.shields.io/badge/Platform-Termux%20ARM64-00D26A?style=for-the-badge&logo=android&logoColor=white" alt="Termux ARM64" />
    <img src="https://img.shields.io/badge/GPU-VirGL%20OpenGL%204.6-00B4D8?style=for-the-badge&logo=opengl&logoColor=white" alt="VirGL OpenGL 4.6" />
    <img src="https://img.shields.io/badge/Display-Termux%3AX11-FF4B5C?style=for-the-badge&logo=xorg&logoColor=white" alt="Termux:X11" />
    <img src="https://img.shields.io/badge/Runtime-Native%20glibc-8B5CF6?style=for-the-badge" alt="Native glibc" />
    <img src="https://img.shields.io/badge/Gamepad-XL%20Split%20Joy--Con-F59E0B?style=for-the-badge" alt="XL Split Joy-Con" />
  </p>
</div>

---

Instalador automatizado, lanzador con aceleración GPU real (**Mali / Adreno**) y mando táctil flotante auto-rotativo para ejecutar **[Lichii Nintendo Switch Emulator](https://github.com/zortos293/Lichii)** de forma **100% nativa en Termux ARM64 (`aarch64`)** mediante `ld-linux-aarch64.so.1` (**sin `proot-distro`** ni máquinas virtuales).

---

## ⚡ Arquitectura del Pipeline GPU (Mali / Adreno)

Evita por completo el renderizado por software (`llvmpipe`) aislando `virgl_test_server_android` de `LD_LIBRARY_PATH` de Termux para enlazar directamente con `/system/lib64/libEGL.so` del dispositivo Android:

```text
Lichii Switch Emulator (ARM64 glibc — ld-linux-aarch64.so.1)
  ├─ Audio: PulseAudio TCP (libpulse-glibc -> demonio PulseAudio Bionic 127.0.0.1)
  ├─ Input: Gamepad Táctil Multitouch C (XInput 2.2 + Cairo ARGB + libXtst, <0.2 ms sin robo de foco)
  └─ Video: Mesa Gallium (GALLIUM_DRIVER=virpipe, OpenGL 4.6)
       └─ virgl_test_server_android --multi-clients (env -u LD_LIBRARY_PATH -u LD_PRELOAD)
            └─ Driver EGL/GLES nativo de Android (Mali / Adreno)
                 └─ Termux:X11 (:0, modo Direct touch + xcompmgr ARGB)
```

### Características principales
- **Ejecución nativa glibc sin `proot`**: rendimiento directo sobre el kernel de Android sin overhead de `ptrace`.
- **Cero caída a `virgl (LLVMPIPE)`**: `lichii-virgl` detecta y limpia instancias previas de VirGL contaminadas con `libEGL_mesa.so` y levanta `virgl_test_server_android --multi-clients` limpio sobre la GPU física.
- **Soporte multi-cliente estable (`--multi-clients`)**: permite cambiar entre distintos juegos y ventanas OpenGL sin desconexiones del servidor de renderizado.
- **Gamepad Táctil Multitouch Translúcido (`lichii-gamepad.c`)**:
  - Escrito en **C nativo** con **XInput 2.2** (multitouch real de hasta 10 dedos simultáneos: correr, saltar y mover cámara a la vez) y modo `Direct touch` en Termux:X11.
  - Interfaz **ARGB 32-bit translúcida** con Cairo + `xcompmgr` y **click-through** (`XFixes`) en las zonas vacías.
  - **Auto-rotación Vertical / Horizontal**: en vertical coloca los controles abajo; en horizontal se divide automáticamente en los bordes izquierdo y derecho dejando el centro despejado.
  - Botón **`PAD`** para ocultar/mostrar el mando rápidamente sin robar el foco de teclado del emulador.
- **Audio PulseAudio para glibc**: puente transparente entre `libpulse-glibc` y el servidor PulseAudio nativo de Termux.

---

## 🚀 Instalación rápida

```bash
git clone https://github.com/kuromi04/nintendoswitch-termux.git
cd nintendoswitch-termux
chmod +x scripts/install.sh
./scripts/install.sh
```

---

## 🎮 Uso

```fish
# Abrir Lichii Switch Emulator + VirGL OpenGL 4.6 + Gamepad XL
lichii
```

Para iniciar sin el mando táctil en pantalla (por ejemplo, si conectas un mando Bluetooth físico):
```fish
LICHII_GAMEPAD=0 lichii
```

### Controles del Gamepad XL (`lichii-gamepad`)
| Botón en pantalla | Control Nintendo Switch |
| :--- | :--- |
| **`▲ ▼ ◀ ▶`** | Stick izquierdo / Cruceta (D-Pad) |
| **`A` / `B` / `X` / `Y`** | Botones de acción `A` / `B` / `X` / `Y` |
| **`L` / `R` / `ZL` / `ZR`** | Botones superiores y gatillos |
| **`+` / `−`** | Botones `+` (Start) y `−` (Select) |
| **`PAD`** | Ocultar o mostrar el mando flotante |

---

## 📥 Cómo descargar, cargar y usar juegos (sin usar Termux)

Una vez instalado, no necesitas usar comandos de Termux para añadir juegos:

### 1. Dónde guardar tus juegos desde Android
1. Descarga tus juegos desde el navegador o cualquier app de Android (formatos **`.nro`**, **`.nsp`** o **`.xci`**).
   - Si el archivo viene en **`.zip`** o **`.7z`**, descomprímelo primero con el gestor de archivos de Android.
2. Mueve o copia la carpeta/archivo a **`Almacenamiento interno/SwitchGames`** (`/sdcard/SwitchGames`).
3. Abre **Lichii**: la carpeta `/sdcard/SwitchGames` (con escaneo recursivo) muestra tus juegos automáticamente. También puedes añadir cualquier otra carpeta desde la propia interfaz con **`+ Añadir nuevo directorio de juegos`** (o `Archivo → Cargar archivo...`).

### 2. Claves y Firmware (solo para juegos comerciales `.nsp` / `.xci`)
- Los **homebrew `.nro`** funcionan directamente **sin claves ni firmware**.
- Para juegos comerciales **`.nsp` / `.xci`**, necesitas tus propias claves (`prod.keys`) y firmware:
  - Desde Lichii: **`Herramientas → Instalar claves de descifrado`** (o copia `prod.keys` a `~/.local/share/lichii/keys/`).
  - Para firmware: **`Herramientas → Instalar firmware`** (desde un `.zip` o carpeta).
  - Para actualizaciones / DLC: **`Archivo → Instalar archivos en NAND...`**.

### 3. Notas de compatibilidad (VirGL GLES en Android)
- **Homebrew 2D (`.nro`)**: funcionan de forma fluida con aceleración GPU VirGL (`Mali` / `Adreno`).
- **Juegos 3D complejos (`nvdrv` / Maxwell)**: debido a la limitación `MaxViewports=1` de `virgl_test_server_android` sobre GLES, algunos títulos 3D o ports que requieren múltiples viewports pueden mostrar pantalla negra o cerrarse al iniciar.

---

## 📂 Estructura del Repositorio

- `scripts/lichii-virgl` — Lanzador nativo glibc para Lichii Switch Emulator sobre VirGL OpenGL 4.6.
- `scripts/lichii-gamepad.c` — Gamepad táctil multitouch translúcido en C (`XInput 2.2` + `Cairo ARGB` + `XFixes` + `libXtst`).
- `scripts/install.sh` — Instalador automatizado para Termux ARM64 (compila `lichii-gamepad.c` e instala dependencias).
- `config/virgl-aliases.fish` — Aliases para Fish shell (`lichii`).
- `skill/SKILL.md` — Guía técnica de referencia para agentes IA en Termux.
