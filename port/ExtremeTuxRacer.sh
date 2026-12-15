#!/bin/bash
# Extreme Tux Racer 0.8.4 para PortMaster (porter: Smok)
# SDL2 KMSDRM + gl4es (OpenGL clasico sobre GLES), 640x480, mando nativo
# en la capa sf:: propia (sin gptokeyb). Select+Start = salir.
XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
if [ -d "/opt/system/Tools/PortMaster/" ]; then controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then controlfolder="$XDG_DATA_HOME/PortMaster"
else controlfolder="/roms/ports/PortMaster"; fi
if [ -f "$controlfolder/control.txt" ]; then
  source "$controlfolder/control.txt"
  [ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
  type get_controls >/dev/null 2>&1 && get_controls
fi
DEVICE_ARCH=${DEVICE_ARCH:-aarch64}
BINARY="etr.${DEVICE_ARCH}"
SCRIPTDIR="$(cd "$(dirname "$0")" 2>/dev/null && pwd)"
CANDIDATES=""
[ -n "$directory" ] && CANDIDATES="$CANDIDATES /${directory#/}/ports/extremetuxracer"
[ -n "$SCRIPTDIR" ] && CANDIDATES="$CANDIDATES $SCRIPTDIR/extremetuxracer $SCRIPTDIR"
CANDIDATES="$CANDIDATES /userdata/roms/ports/extremetuxracer /roms/ports/extremetuxracer /storage/roms/ports/extremetuxracer"
GAMEDIR=""
for d in $CANDIDATES; do
  if [ -f "$d/$BINARY" ]; then GAMEDIR="$d"; break; fi
  if [ -f "$d/extremetuxracer/$BINARY" ]; then GAMEDIR="$d/extremetuxracer"; break; fi
done
if [ -n "$GAMEDIR" ]; then LOGFILE="$GAMEDIR/log.txt"; else LOGFILE="/tmp/extremetuxracer-log.txt"; fi
: > "$LOGFILE" 2>/dev/null || LOGFILE="/tmp/extremetuxracer-log.txt"
exec >>"$LOGFILE" 2>&1
echo "=== Extreme Tux Racer PortMaster launcher (Smok) ==="
echo "date: $(date) script: $0"
echo "directory var: ${directory:-<unset>} DEVICE_ARCH: $DEVICE_ARCH CFW: ${CFW_NAME:-<unset>}"
echo "candidates:$CANDIDATES"
echo "GAMEDIR: ${GAMEDIR:-<not found>}"
if [ -z "$GAMEDIR" ]; then echo "ERROR: $BINARY not found"; exit 1; fi
cd "$GAMEDIR" || exit 1
chmod +x "./$BINARY" 2>/dev/null

export HOME="$GAMEDIR/home"
mkdir -p "$HOME" "$GAMEDIR/config"
export ETR_DATA_DIR="$GAMEDIR/data"
export ETR_CONFIG_DIR="$GAMEDIR/config"
export ETR_FORCE_640=1
# Semilla de opciones solo si no existe (tus cambios en el menu se guardan
# en config/options.txt y el lanzador no los pisa).
if [ ! -f "$GAMEDIR/config/options.txt" ]; then
  cat > "$GAMEDIR/config/options.txt" <<'EOF'
  [fullscreen] 1
  [res_type] 0
  [detail_level] 3
  [language] es_ES
  [sound_volume] 90
  [music_volume] 20
  [framerate] 60
EOF
  echo "options.txt sembrado (es_ES, detalle 3)"
fi

export LD_LIBRARY_PATH="$GAMEDIR/libs.$DEVICE_ARCH:$LD_LIBRARY_PATH"
[ -n "$sdl_controllerconfig" ] && export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
# Helper libgl de PortMaster (decide gl4es y entorno EGL/GLES del firmware),
# como AssaultCube/Speed Dreams probados en la RG40XX H.
if [ -f "${controlfolder}/libgl_${CFW_NAME}.txt" ]; then
  source "${controlfolder}/libgl_${CFW_NAME}.txt"
elif [ -f "${controlfolder}/libgl_default.txt" ]; then
  source "${controlfolder}/libgl_default.txt"
else
  export LD_LIBRARY_PATH="$GAMEDIR/gl4es.$DEVICE_ARCH:$LD_LIBRARY_PATH"
fi
echo "libgl helper: LD_LIBRARY_PATH=$LD_LIBRARY_PATH"
export SDL_VIDEO_GL_DRIVER="$GAMEDIR/gl4es.$DEVICE_ARCH/libGL.so.1"
export SDL_VIDEO_EGL_DRIVER="$GAMEDIR/gl4es.$DEVICE_ARCH/libEGL.so.1"
export LIBGL_ES=1 LIBGL_VSYNC=1 LIBGL_BATCH=1 LIBGL_NOERROR=1 LIBGL_FASTMATH=1 LIBGL_NOBANNER=0
export LIBGL_FPS=${ETR_LIBGL_FPS:-1}
unset LIBGL_FB LIBGL_NOVAOCACHE LIBGL_USEVBO LIBGL_GL LIBGL_VERSION
unset SDL_NOMOUSE

# Audio SDL: en Knulli el SDL del firmware no trae driver pulse
# ("Audio target 'pulse' not available", log de hardware v1) aunque exista
# socket pulse. Auto = ALSA (con plugin pipewire del firmware si esta);
# el shim reintenta alsa->dummy si el driver pedido no abre.
# Override: ETR_AUDIO=auto|alsa|pulse|pipewire|dummy|off
ETR_AUDIO=${ETR_AUDIO:-auto}
if [ "$ETR_AUDIO" = "off" ]; then
  export ETR_AUDIO_OFF=1 SDL_AUDIODRIVER=dummy
elif [ "$ETR_AUDIO" != "auto" ]; then
  export SDL_AUDIODRIVER="$ETR_AUDIO"
else
  export SDL_AUDIODRIVER=alsa
  for d in /usr/lib/alsa-lib /usr/lib/aarch64-linux-gnu/alsa-lib /usr/lib64/alsa-lib; do
    if [ -e "$d/libasound_module_pcm_pipewire.so" ]; then export ALSA_PLUGIN_DIR="$d"; break; fi
  done
fi
echo "audio: SDL_AUDIODRIVER=$SDL_AUDIODRIVER ALSA_PLUGIN_DIR=${ALSA_PLUGIN_DIR:-<unset>}"

echo "SDL_VIDEODRIVER: ${SDL_VIDEODRIVER:-<unset>} SDL_AUDIODRIVER: ${SDL_AUDIODRIVER:-<unset>}"
echo "--- ldd $BINARY ---"
ldd "./$BINARY" 2>&1
for gov in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
  [ -w "$gov" ] && echo performance > "$gov" 2>/dev/null
done
echo "--- launching (mando nativo: A confirmar/salto, B atras, Select+Start salir) ---"
"./$BINARY" "$@"
echo "Extreme Tux Racer exited with code $?"
