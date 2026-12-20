---
name: lichii-switch-virgl
description: >
  Ejecución nativa glibc (sin proot-distro) del emulador de Nintendo Switch Lichii + compilación
  ARM64 de Sonic Robo Blast 2 en Termux:X11 con aceleración GPU real (virgl_test_server_android
  --multi-clients + Mesa virpipe), audio libpulse-glibc y mando táctil XTest sin pérdida de foco.
---

# Lichii Switch Emulator & Native SRB2 3D (Termux:X11 + VirGL GPU)

Patrón verificado en **Termux ARM64 (`aarch64`)** con GPU **Mali-G52 MC2** para ejecutar el emulador de Switch **Lichii** nativamente mediante `ld-linux-aarch64.so.1` (sin `proot-distro`) junto con juegos 3D SDL2/OpenGL nativos (como **Sonic Robo Blast 2**) y un mando táctil X11 sin pérdida de foco.

## 1. Reglas críticas de VirGL en Android / Mali

1. **Aislar `LD_LIBRARY_PATH` y `LD_PRELOAD` al iniciar `virgl_test_server_android`**:
   - Si hereda `LD_LIBRARY_PATH=/data/data/com.termux/files/usr/lib`, carga `libEGL_mesa.so` y cae en renderizado por CPU: `GL Renderer: virgl (LLVMPIPE)`.
   - Lanzar siempre con:
     ```bash
     setsid env -u LD_LIBRARY_PATH -u LD_PRELOAD virgl_test_server_android --multi-clients >/dev/null 2>&1 < /dev/null &
     ```
   - Verificar en `/proc/<pid>/maps` que no exista `libEGL_mesa`; resultado esperado en `glxinfo -B`: `Accelerated: yes`, `OpenGL renderer string: virgl (Mali-G52 MC2)`.
2. **Usar siempre `--multi-clients`**:
   - Sin `--multi-clients`, al cerrar un juego y abrir otro en Lichii (o abrir el overlay junto con otro cliente GL), el socket corta con `lost connection to rendering server on 8 read 0 0`.
3. **No forzar `+GL_ARB_buffer_storage` sobre VirGL GLES**:
   - Provoca `GL_INVALID_VALUE in glMapNamedBufferRange` o `No headers available / failed to get fd`.

## 2. Ejecución de Lichii con glibc nativo (`lichii-virgl`)

- Extraer el AppImage `aarch64` (`--appimage-extract`) en `~/proyects/lichii/lichii`.
- Instalar `glibc`, `mesa-glibc`, `libpulse-glibc`, `harfbuzz-glibc`, `glib-glibc`, `dbus-glibc`.
- Incluir `/data/data/com.termux/files/usr/glibc/lib/pulseaudio` en `--library-path` para `libpulsecommon-*.so`.
- En `~/.config/lichii/qt-config.ini`: usar `backend=0` (`OpenGL_GLSL`), `scaling_filter=1` (`Bilinear`), `anti_aliasing=0`, `post_shader_enabled=false`.

## 3. Sonic Robo Blast 2 Nativo ARM64 (`720x1000` sin `FOCUS LOST`)

- Parches para Termux Bionic Clang 21 + Termux:X11:
  - `src/md5.c`: añadir `|| defined (__STDC__)` en `#if defined (STDC_HEADERS)`.
  - `src/sdl/i_system.c`: usar `#elif defined (HAVE_SHM) && !defined (__ANDROID__)`.
  - `src/sdl/i_video.c`: añadir modos portrait `720x1000` / `720x1080`, posicionar ventana en `(0, 0)` y mantener `kbfocus = SDL_TRUE; mousefocus = SDL_TRUE;` en `SDL_WINDOWEVENT_FOCUS_LOST` para que el mando táctil flotante nunca pause el juego.
- Lanzar con `-win -borderless -width 720 -height 1000 -opengl -maxdemo 0`.

## 4. Gamepad táctil X11 sin robo de foco (`lichii-gamepad`)

- Usa `ctypes` contra `libX11.so` (`XSetInputFocus`) y `libXtst.so` (`XTestFakeKeyEvent`) directamente en proceso (sin invocar `xdotool` en cada pulsación), restaurando el foco de entrada X11 a la ventana del juego inmediatamente en cada toque.
