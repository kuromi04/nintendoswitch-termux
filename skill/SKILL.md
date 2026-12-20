---
name: compound-switch-virgl
description: >
  Compilación nativa y ejecución acelerada por GPU en Termux:X11 del emulador de Nintendo Switch
  Compound (ovsky/compound) usando virgl_test_server_android (EGL/GLES nativo) + Mesa virpipe +
  SDL3 X11 + OpenGL 4.3 + PulseAudio + MangoHud, siguiendo el mismo patrón que obs-virgl y AssaultCube.
---

# Compound Nintendo Switch Emulator (Termux:X11 + VirGL + MangoHud)

Guía verificada para compilar y ejecutar **Compound** (`https://github.com/ovsky/compound`) de forma nativa en **Termux ARM64 (`aarch64`)** sobre **Termux:X11** con aceleración GPU real vía **VirGL (`virpipe`)** y telemetría **MangoHud**.

## 1. Arquitectura de compilación en Termux (Linux X11 vs Android JNI)

Por defecto, CMake en Termux detecta `CMAKE_SYSTEM_NAME=Android`, lo que activa el backend JNI/APK de SDL3 y desactiva X11, OpenGL de escritorio y PulseAudio. Para ejecutarlo como app gráfica nativa en Termux:X11 (igual que OBS Studio y AssaultCube), se compila como target **Linux `aarch64`**.

### Parches mínimos requeridos en dependencias vendored
Clang en Termux define `__ANDROID__` aunque `CMAKE_SYSTEM_NAME=Linux`, lo que provoca conflictos en dos headers:
1. **`extern/sdl/sdl/include/SDL3/SDL_platform_defines.h`** (línea ~104): desactivar `SDL_PLATFORM_ANDROID` (`#if 0`) para que SDL3 use el backend Linux X11 puro sin pedir símbolos `Android_PumpEvents` ni `PLATFORM_hid_*`.
2. **`extern/cimgui/imgui/backends/imgui_impl_opengl3.h`** (línea ~65): quitar `|| (defined(__ANDROID__))` para que Dear ImGui use OpenGL de escritorio (`imgl3w`) en lugar de GLES3.

### Comando de configuración y compilación verificado
```bash
cd ~/proyects/compound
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

cmake --build build-x11 -j$(nproc)
```

> **Notas técnicas clave**:
> - `-DPOUND_ENABLE_BALLISTIC=OFF`: el binario precompilado `extern/ballistic/linux/lib/libBallistic.a` es `x86_64`; desactivarlo usa el intérprete A64 integrado.
> - `-landroid-shmem`: provee `libandroid_shmget/shmat/shmdt/shmctl` que usa `SDL_x11framebuffer.c` en Termux.
> - `-Wl,--undefined-version`: evita que `ld.lld` falle por los símbolos JNI listados en el version script de SDL3.
> - `-lGL`: enlaza OpenGL de Mesa (`virpipe`) para `imgui_impl_opengl3`.

Binario resultante:
`~/proyects/compound/build-x11/bin/linux/Compound`

## 2. Ejecución acelerada por GPU (`compound-virgl`)

El lanzador `~/.local/bin/compound-virgl` (copia en `~/proyects/compound/compound-virgl`) aplica el mismo pipeline que `obs-virgl` y `mangohud assaultcube`:

- Inicia `termux-x11` en `COMPOUND_DISPLAY` (por defecto `:0`).
- Desactiva compositing por software en `xfwm4` (`use_compositing=false`, `vblank_mode=off`).
- Lanza `virgl_test_server_android` en modo **EGL/GLES nativo** (nunca `--angle-gl` en GPUs Mali).
- Exporta `GALLIUM_DRIVER=virpipe`, `MESA_GL_VERSION_OVERRIDE=4.3`, `MESA_GLES_VERSION_OVERRIDE=3.1`, `MESA_NO_ERROR=1`, `vblank_mode=0`.
- Fuerza `SDL_VIDEODRIVER=x11`, `SDL_AUDIODRIVER=pulseaudio` y levanta PulseAudio TCP (`127.0.0.1`).
- Activa **MangoHud** por defecto para ver FPS y uso de GPU en vivo.

### Uso rápido
```bash
# Ejecutar con MangoHud + VirGL en DISPLAY=:0
compound-virgl

# Ejecutar en otro display (ej. :1 como obs-virgl)
COMPOUND_DISPLAY=:1 compound-virgl

# Ejecutar sin MangoHud
compound-virgl --no-mangohud
```

## 3. Alcance actual de `ovsky/compound`
- Soporta GUI de depuración ImGui, intérprete A64 base, objetos de kernel Horizon OS, servicios de plataforma, audio SDL, gamepad/teclado y carga de binarios homebrew **NRO/NSO** sin cifrar.
- Los paquetes comerciales cifrados (`NCA/NSP/XCI`) requieren llaves proporcionadas por el usuario y pila de descifrado/FS aún en desarrollo upstream.
