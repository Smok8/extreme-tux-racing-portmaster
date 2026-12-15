# 🐧 Cómo se hizo: Extreme Tux Racer 0.8.4 en PortMaster

Porter: **Smok**. Objetivo: RG40XX H (Allwinner H700, Mali-G31, 1 GB,
Knulli, 640×480) y, en general, consolas aarch64 con PortMaster.
Paquete vigente: `extremetuxracer-portmaster-v2.zip` (483 entradas,
44,0 MB, MD5 `7b35588e3dec16fb508b9ec6f83026af`,
SHA-256 `4e123468e8d75de79c5f38e12fbf407b55608f8831e671e077dd5d90c0a88ad8`).
Juego original: https://sourceforge.net/projects/extremetuxracer/
(GPL-2.0 o posterior, Extreme Tux Racer Team).

Este documento cuenta las decisiones y el diagnóstico; los comandos y
dependencias exactas están en [BUILD.md](BUILD.md).

## 1. ¿Ya existía en PortMaster?

No. Búsqueda en portmaster.games y en la web (2026-12-14) sin
resultados para «Extreme Tux Racer»: solo existían ports PSP/FreeBSD y
el juego upstream. Hueco real.

## 2. El problema: SFML 2 = X11

Upstream 0.8.4 depende de SFML 2 + GLU + FreeType. SFML 2 en Linux
solo crea ventana X11, y en Knulli/KMSDRM no hay X11: enlazar el SFML2
de una distro no abre ventana en consola. SFML 3 sí tiene backend DRM,
pero el juego usa la API de SFML 2.

Inventario de uso de SFML en el código (~19.900 líneas): no es solo la
ventana. También GUI 2D completa (`sf::Sprite/Text/Texture/
RectangleShape/VertexArray/RenderTexture` en créditos), fuentes,
imágenes (elevación de circuitos), audio (`sf::Music/Sound`), eventos,
teclado/ratón/joystick, `sf::String` UTF-32 y `sf::Clock`.

Vías valoradas:

1. **Parchear SFML2 con backend EGL/KMSDRM**: invasivo (WindowImpl,
   GlContext, eventos evdev…) y habría que mantener un fork de SFML.
2. **Migrar el juego a SFML 3 DRM**: diff de API grande en todo el GUI.
3. **Capa de compatibilidad `sf::` propia sobre SDL2** ← elegida.
   SDL2 ya estaba probado en KMSDRM en otros ports del taller; el juego
   solo recibe un parche pequeño y la capa implementa exactamente la
   superficie SFML que el juego usa.

## 3. La capa `sf::` sobre SDL2 (`shim/`)

- Ventana/eventos/mando: SDL2 (`SDL_GameController`, mapeo de
  PortMaster vía `SDL_GAMECONTROLLERCONFIG`). Mando nativo, sin
  gptokeyb: los menús ya son navegables por teclado (flechas + Return +
  Escape), así que el mando se traduce a esas teclas y a los ejes que
  la carrera ya entiende (tabla en el README y en BUILD.md).
- GUI 2D: quads OpenGL inmediatos con ortho origen arriba-izquierda
  (semántica SFML), `pushGLStates/popGLStates` incluidos. OpenGL
  clásico vía gl4es sobre GLES (Mali-G31).
- Texto: FreeType con caché de glifos por fuente+tamaño.
- Imágenes/texturas: stb_image (PNG/JPG), capturas con
  stb_image_write. Ojo: SFML sube la imagen **sin voltear** (v=0
  arriba); el código GL crudo del juego (HUD numérico, skybox,
  objetos) cuenta con eso. La textura FBO de créditos es la excepción
  (v=1 arriba) y va marcada.
- Audio: mezclador propio sobre SDL2 — música OGG en streaming con
  stb_vorbis y efectos WAV en memoria. Sin SDL_mixer y su cadena
  (fluidsynth, modplug, mpg123, opus…).
- GLU: solo 9 símbolos (gluPerspective, gluLookAt, quadrics del cielo,
  gluErrorString); se empaqueta `libGLU.so.1`, que pide `libGL.so.1`
  (gl4es), nunca `libOpenGL.so.0`.
- Los `stb_*` son de dominio público (nothings.org) y van en `shim/`
  tal cual, para que el repo compile sin descargas extra.

## 4. Parche al juego (`patches/0001-portmaster.patch`)

1. `bh.h`: fuera `<GL/glx.h>` (no hay GLX en KMSDRM); solo quedan los
   typedefs de `glLockArraysEXT`.
2. `game_config.cpp`: `ETR_DATA_DIR`/`ETR_CONFIG_DIR` por entorno, para
   que datos y guardados vivan dentro de la carpeta del port.
3. `winsys.cpp`: con `ETR_FORCE_640=1` la resolución es 640×480 aunque
   el menú de configuración pida otra; escala GUI 0.68 a 480p (con la
   0.78 upstream se solapaban botones e información).
4. Layout 480p: menú principal (Salir se salía por abajo), botones de
   evento y selección de circuito, nota de configuración.
5. Logo del menú principal centrado teniendo en cuenta la escala.
6. Traducción es_ES: prefijos «U -» y «P -» que faltaban en la ayuda.
   El resto del español es el upstream (menús completos en es_ES).

## 5. Compilación y empaquetado (resumen reproducible)

```bash
# 1. Fuente upstream 0.8.4 en src/ (extremetuxracer_0.8.4.orig.tar.xz
#    de SourceForge/Debian, descomprimido como src/)
# 2. Parche (rutas src/src/... desde la raíz del repo):
patch -p0 < patches/0001-portmaster.patch
# 3. Compilar (x86 para pruebas, arm64 para la consola):
./build.sh x86
./build.sh arm64
# 4. Empaquetar zip determinista y validar autoinstall:
python3 assemble.py v2
```

- C++14 obligatorio: el macro `clamp` del juego choca con `std::clamp`
  de C++17.
- `build.sh`/`assemble.py` llevan rutas del taller de Smok (sysroot
  arm64 con SDL2/FreeType, cabeceras y binarios de gl4es, `libGLU`):
  hay que adaptar `SYSROOT`, `GL4ES_INC`, `GLDIR` y las rutas de
  `assemble.py` a tu entorno. La v2 se compiló nativa aarch64 en un
  servidor ARM, enlazada contra SDL2/syslibs y las libs del paquete.
- Dependencias del binario (DT_NEEDED): `libSDL2-2.0.so.0` (del
  firmware), `libGL.so.1` (gl4es empaquetado + helper libgl de
  PortMaster) y, empaquetadas en `libs.aarch64/`: `libGLU.so.1`,
  `libfreetype.so.6`, `libpng16.so.16`, `libbz2.so.1.0`,
  `libbrotlidec.so.1`, `libbrotlicommon.so.1`, `libz.so.1` (cierre
  transitivo auditado; symlinks dereferenciados, sin libs diminutas).
  Auditoría de símbolos: 64 GL resueltos en gl4es, 9 en GLU, 36 SDL2,
  5 FreeType, ninguno sin resolver. Requiere glibc 2.38 /
  GLIBCXX 3.4.32 (toolchain Ubuntu 24.04).
- `assemble.py`: zip determinista (orden y fecha fijos), binario strip,
  datos upstream sin ficheros de autotools, `COPYING.txt`, portada y
  captura. El campo `version` de `port/port.json` va fijo a `4`: es la
  versión del esquema de PortMaster, no la del paquete (la del paquete
  va en el nombre del zip); valores mayores hacen que el autoinstall
  falle sin extraer nada.
- Lanzador en `port/ExtremeTuxRacer.sh`: `control.txt` + `get_controls`,
  detección defensiva de GAMEDIR, log a `extremetuxracer/log.txt`,
  `HOME` dentro del port, semilla de `config/options.txt` solo si no
  existe (es_ES, detalle 3, 60 fps; tus cambios no se pisan), helper
  libgl de PortMaster con fallback al gl4es empaquetado,
  `LIBGL_ES=1 BATCH=1 NOERROR=1 FASTMATH=1 VSYNC=1`, gobernador
  performance. Ajustes editables en
  `extremetuxracer/config/options.txt` (`detail_level` 1-4 si va justo
  de fps, volúmenes, idioma) y en el menú Configuración del juego, que
  escribe en ese mismo fichero. Nota: el `gameinfo.xml` del zip v2
  lleva `releasedate` 20241214; en la copia de `port/` de este repo ya
  va corregido a 20261214 para el próximo paquete.

Lo que **no** está en este repo (a propósito): el código y datos
upstream completos (se descargan de SourceForge), los binarios
(gl4es, librerías `.so`, el zip de release) y las imágenes. El repo
contiene el shim, el parche, los scripts y la documentación.

## 6. Pruebas

La capa lleva un autotest por entorno (`ETR_AUTOTEST` teclas,
`ETR_AUTOTEST_PAD` botones de mando emulados por el mismo camino que
SDL, `ETR_SHOT` capturas por frame) para recorrer pantallas sin manos.

| Prueba | Entorno | Resultado |
|---|---|---|
| Recorrido completo splash → registro → menú → evento/copa → práctica/circuito → carrera → pausa → abortar → volver; configuración, ayuda, créditos (FBO), puntuaciones | x86 + Xvfb (Mesa) 640×480 | ✔ Menús en español, sin solapes a 480p tras el layout |
| Solo mando emulado: A confirma, cruceta navega, A corre, B aborta, A sale de fin de carrera, Select+Start cierra | x86 + Xvfb | ✔ |
| Paquete final, mismo recorrido con capturas, exit 0; 600 frames sin límite en ~16 s (~37 fps por software, no predice la Mali); también con freno tipo Anbernic (0.4 CPU + 900 MB). RSS ~162 MB en x86 | ARM aarch64, SDL offscreen + llvmpipe | ✔ |
| Validador autoinstall, MD5 tras copiar el paquete, sin libs diminutas | — | ✔ |
| Primera prueba real v1: menú/personaje OK, al confirmar salía limpio al frontend, sin sonido | RG40XX H (Knulli) | ✘ → diagnóstico v2 |
| v2: música y A acepta / B atrás según rótulos | RG40XX H (Knulli) | ✔ confirmado 2026-12-14 |

La emulación no caza el rótulo físico de los botones si el mapeo
asumido está invertido, ni los drivers que el firmware realmente trae:
eso solo lo prueba el hardware (ver v2).

## 7. v1 → v2: el diagnóstico (2026-12-14)

Síntoma en la RG40XX H: menú y selección de personaje bien; al dar a
entrar salía limpio (code 0) al frontend. gl4es/Mali bien. Audio:
`pulse not available`.

- **Causa raíz A/B**: la consola rotula Nintendo (A al este, B al sur)
  y SDL nombra por posición Xbox (A al sur, B al este). El A rotulado
  llegaba como SDL B, que el shim traducía a Escape; en la pantalla de
  registro Escape = salir. No era un crash de carrera ni de audio.
  Arreglo: intercambio A/B y X/Y en el shim, de modo que el A rotulado
  confirma/salta, B atrás, X pirueta, Y cámara. El autotest de mando
  usa nombres rotulados.
- **Audio**: `auto` ya no elige PulseAudio (el SDL del firmware no trae
  ese driver, aunque exista socket); `auto` = ALSA con plugin PipeWire
  del firmware si está. El shim además reintenta alsa → dummy al
  inicializar y al abrir el dispositivo, sin caerse. Override con
  `ETR_AUDIO=auto|alsa|pulse|pipewire|dummy|off` en el lanzador.
- **Checkpoints `[etr]` en el log**: botón A/B, personaje confirmado,
  carrera elegida, Loading/LoadCourse/entorno, Closed y su fuente.
- **Prueba v2** (ARM, offscreen+llvmpipe, solo mando emulado): registro
  A → tipo de juego → práctica → selección A → Loading bunny_hill →
  carrera → B aborta → A fin → Select+Start sale, exit 0. Audio pulse
  forzado cayó a alsa y dummy sin abortar. No prueba Mali/KMSDRM, mando
  físico ni audio real: eso lo confirmó después la consola.
- **Paquete v2**: diff frente a v1 solo en `ExtremeTuxRacer.sh` y
  `etr.aarch64`. La progresión original de copas se mantiene sin
  desbloqueos por defecto.

## 8. Pendiente / hitos

- Veredicto de FPS en Mali-G31 y ajuste de detalle por defecto si hace
  falta (`detail_level` en `config/options.txt`).
- Probar en ROCKNIX/ArkOS y en pantallas 16:9.
- Guardados entre sesiones a largo plazo.
- Si se publica en el catálogo de PortMaster, rebuscar antes en la app
  por si ya existiera otro port.
