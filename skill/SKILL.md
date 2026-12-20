---
name: lichii-switch-virgl
description: >
  Ejecución nativa glibc (sin proot-distro) del emulador de Nintendo Switch Lichii en Termux:X11
  con aceleración GPU real (virgl_test_server_android --multi-clients + Mesa virpipe), audio
  libpulse-glibc y Gamepad XL táctil auto-rotativo (XTest sin pérdida de foco).
---

# Lichii Nintendo Switch Emulator (Termux:X11 + VirGL GPU + Gamepad XL)

Patrón verificado en **Termux ARM64 (`aarch64`)** con GPUs **Mali / Adreno** para ejecutar el emulador de Nintendo Switch **Lichii** nativamente mediante `ld-linux-aarch64.so.1` (sin `proot-distro`), con aceleración OpenGL 4.6 por hardware y un mando táctil X11 auto-rotativo.

## 1. Reglas críticas de VirGL en Android / Mali

1. **Aislar `LD_LIBRARY_PATH` y `LD_PRELOAD` al iniciar `virgl_test_server_android`**:
   - Si hereda `LD_LIBRARY_PATH=/data/data/com.termux/files/usr/lib`, carga `libEGL_mesa.so` y cae en renderizado por CPU (`virgl (LLVMPIPE)`).
   - Lanzar siempre con:
     ```bash
     setsid env -u LD_LIBRARY_PATH -u LD_PRELOAD virgl_test_server_android --multi-clients >/dev/null 2>&1 < /dev/null &
     ```
   - Verificar en `/proc/<pid>/maps` que no cargue `libEGL_mesa`; `glxinfo -B` debe reportar `Accelerated: yes` con la GPU real del dispositivo.
2. **Usar siempre `--multi-clients`**:
   - Evita desconexiones (`lost connection to rendering server`) al cambiar de juego o abrir múltiples contextos OpenGL.
3. **No forzar `+GL_ARB_buffer_storage` sobre VirGL GLES**:
   - Provoca errores en `glMapNamedBufferRange` o `failed to get fd`.
4. **Modo táctil directo en Termux:X11**:
   - Configurar `termux-x11-preference "touchMode:Simulated touchscreen"` para permitir pulsar los botones del Gamepad directamente con los dedos sin arrastrar un cursor de trackpad.

## 2. Ejecución de Lichii con glibc nativo (`lichii-virgl`)

- Extraer el AppImage `aarch64` (`--appimage-extract`) en `~/proyects/lichii/lichii`.
- Dependencias glibc requeridas: `glibc`, `mesa-glibc`, `libpulse-glibc`, `harfbuzz-glibc`, `glib-glibc`, `dbus-glibc`, `libxkbcommon-glibc`, `fontconfig-glibc`.
- Incluir `/data/data/com.termux/files/usr/glibc/lib/pulseaudio` en `--library-path` para resolver `libpulsecommon-*.so`.
- En `~/.config/lichii/qt-config.ini`: usar `backend=0` (`OpenGL_GLSL`), `scaling_filter=1` (`Bilinear`), `anti_aliasing=0` y `post_shader_enabled=false`.

## 3. Gamepad XL Táctil Auto-Rotativo (`lichii-gamepad`)

- Usa `ctypes` contra `libX11.so` (`XSetInputFocus`) y `libXtst.so` (`XTestFakeKeyEvent`) directamente en memoria (sin subprocesos por pulsación), restaurando el foco X11 a la ventana activa del emulador/juego en cada evento.
- Detecta cambios de resolución X11 (`xrandr --current`) automáticamente:
  - En **Vertical (`sw < sh`)**: muestra una consola XL de ancho completo en la parte inferior.
  - En **Horizontal (`sw > sh`)**: divide los controles en dos paneles laterales (`JOY-L` y `JOY-R`) estilo Joy-Con.
