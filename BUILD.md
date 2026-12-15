# Extreme Tux Racer 0.8.4 → PortMaster — BUILD

Porter: **Smok**. Objetivo: RG40XX H (H700, Mali-G31, 1 GB, Knulli,
640x480). Paquete vigente: `extremetuxracer-portmaster-v2.zip`
(483 entradas, 44,0 MB, MD5 `7b35588e3dec16fb508b9ec6f83026af`,
SHA-256 `4e123468e8d75de79c5f38e12fbf407b55608f8831e671e077dd5d90c0a88ad8`).
La v1 (MD5 `f5a77008dba01aef3b3214ca3f91fae4`) quedó superada el mismo
día tras la primera prueba en hardware; ver sección v2 al final.

## 1. ¿Ya existía en PortMaster?

No: búsqueda en portmaster.games y web el 2026-12-14 sin resultados para
«Extreme Tux Racer» (solo ports PSP/FreeBSD y el juego upstream). Hueco
real, como se valoró en el taller el 2026-12-12.

## 2. El problema: SFML 2 = X11

Upstream 0.8.4 (GPL-2+, datos ~44 MB) depende de SFML 2 legacy + GLU +
FreeType. SFML 2 en Linux solo crea ventana X11; en Knulli/KMSDRM no hay
X11, así que enlazar SFML2 de distro no abre ventana en consola. SFML 3
sí tiene backend DRM, pero el juego usa API SFML2.

Inventario de uso de SFML en el código (~19.900 líneas): no es solo
ventana. También GUI 2D completa (`sf::Sprite/Text/Texture/
RectangleShape/VertexArray/RenderTexture` en créditos), fuentes,
imágenes (elevación de circuitos), audio (`sf::Music/Sound`), eventos,
teclado/ratón/joystick, `sf::String` UTF-32 y `sf::Clock`.

Vías valoradas:

1. **Parchear SFML2 con backend EGL/KMSDRM**: invasivo (WindowImpl,
   GlContext, eventos evdev…) y habría que mantener un fork de SFML.
2. **Migrar el juego a SFML3 DRM**: diff de API grande en todo el GUI.
3. **Capa de compatibilidad `sf::` propia sobre SDL2** ← elegida.
   SDL2 ya está probado en KMSDRM en AssaultCube/Bitfighter; el juego
   no se toca salvo 4 parches pequeños. La capa implementa exactamente
   la superficie SFML que el juego usa:
   - Ventana/eventos/mando: SDL2 (`SDL_GameController`, mapeo de
     PortMaster vía `SDL_GAMECONTROLLERCONFIG`).
   - GUI 2D: quads OpenGL inmediatos con ortho origen arriba-izquierda
     (semántica SFML), `pushGLStates/popGLStates` incluidos.
   - Texto: FreeType con caché de glifos por fuente+tamaño.
   - Imágenes/texturas: stb_image (PNG/JPG), screenshot stb_image_write.
     Ojo: SFML sube la imagen **sin voltear** (v=0 arriba); el código GL
     crudo del juego (HUD numérico, skybox, objetos) cuenta con eso.
     La textura FBO de créditos es la excepción (v=1 arriba) y va marcada.
   - Audio: mezclador propio sobre SDL2 — música OGG en streaming con
     stb_vorbis y efectos WAV en memoria. Sin SDL_mixer y su cadena
     (fluidsynth, modplug, mpg123, opus…).
   - GLU: solo 9 símbolos (gluPerspective, gluLookAt, quadrics del
     cielo, gluErrorString); se empaqueta `libGLU.so.1` del taller,
     que pide `libGL.so.1` (gl4es), nunca `libOpenGL.so.0`.

## 3. Parches al juego (`patches/0001-portmaster.patch`)

1. `bh.h`: fuera `<GL/glx.h>` (no hay GLX en KMSDRM); solo quedan los
   typedefs de `glLockArraysEXT`.
2. `game_config.cpp`: `ETR_DATA_DIR`/`ETR_CONFIG_DIR` por entorno para
   que datos y guardados vivan dentro de la carpeta del port.
3. `winsys.cpp`: con `ETR_FORCE_640=1` la resolución es 640x480 aunque
   el menú de configuración pida otra; escala GUI 0.68 a 480p (con la
   0.78 upstream se solapaban botones e información).
4. Layout 480p: menú principal (Salir se salía por abajo), botones de
   evento y selección de circuito, nota de configuración.
5. Logo del menú principal centrado teniendo en cuenta la escala.
6. Traducción es_ES: prefijos «U -» y «P -» que faltaban en la ayuda.
   El resto del español es el upstream (menús completos en es_ES).

## 4. Controles (mando nativo en la capa, sin gptokeyb)

Los menús del juego ya son navegables por teclado (flechas + Return +
Escape), así que el mando se traduce a esas teclas y a los ejes que la
carrera ya entiende:

| Botón | Traducción | Efecto |
|---|---|---|
| Cruceta | Flechas | Foco/valores en menús; dirección, remo, freno |
| Stick izquierdo | Eje X/Y + flechas al pasar 0.55 | Dirección analógica, remo/freno; navegar menús |
| A | Espacio+Return+Enter | Confirmar en menús; salto en carrera; salir de «carrera abortada» |
| B | Escape | Atrás; abortar carrera |
| X | T | Pirueta |
| Y | 1/2/3 en ciclo | Cámara |
| L1/R1 | Flecha izq/der | Girar / foco |
| L2/R2 | Flecha abajo/arriba | Freno / remo |
| Start | P | Pausa (cualquier botón reanuda) |
| Select+Start | Closed | Salir limpio |

Nota: en selectores (evento/copa/circuito/configuración) arriba/abajo
cambia el valor e izquierda/derecha mueve el foco. Es el comportamiento
upstream con teclado.

## 5. Compilación

```bash
./build.sh x86     # pruebas en VM (Xvfb + Mesa)
./build.sh arm64   # consola: aarch64-linux-gnu-g++ -std=c++14
python3 assemble.py v2
# validador autoinstall del taller (port.json version 4, estructura):
python3 autoinstall-check.py extremetuxracer-portmaster-v2.zip
```

- C++14 obligatorio: el macro `clamp` del juego choca con `std::clamp`
  de C++17.
- Cabeceras GL de gl4es (`~/workspace/assaultcube/gl4es-src/include`),
  SDL2/FreeType del sysroot arm64 del taller, enlace contra el
  `libGL.so.1` de gl4es y `libGLU.so.1` ya probados en Speed Dreams.
- `assemble.py`: zip determinista (orden y fecha fijos), symlinks
  dereferenciados, auditoría de libs diminutas, binario strip.

Dependencias del binario (DT_NEEDED): `libSDL2-2.0.so.0` (firmware,
como Bitfighter), `libGL.so.1` (gl4es empaquetado + helper libgl de
PortMaster), y empaquetadas en `libs.aarch64/`: `libGLU.so.1`,
`libfreetype.so.6`, `libpng16.so.16`, `libbz2.so.1.0`,
`libbrotlidec.so.1`, `libbrotlicommon.so.1`, `libz.so.1` (cierre
transitivo auditado). Auditoría de símbolos: 64 símbolos GL resueltos
en gl4es, 9 en GLU, 36 SDL2, 5 FreeType, ninguno sin resolver.
Requiere glibc 2.38 / GLIBCXX 3.4.32 (toolchain Ubuntu 24.04, igual
que los demás ports del taller que ya corren en la consola).

## 6. Lanzador (`ExtremeTuxRacer.sh`)

Patrón del taller: `control.txt` + `get_controls`, detección defensiva
de GAMEDIR, log directo a `extremetuxracer/log.txt` (sin tee),
`HOME` dentro del port, semilla de `config/options.txt` solo si no
existe (es_ES, detalle 3, 60 fps; tus cambios no se pisan), helper
libgl de PortMaster con fallback al gl4es empaquetado,
`SDL_VIDEO_GL/EGL_DRIVER` al gl4es del port, `LIBGL_ES=1 BATCH=1
NOERROR=1 FASTMATH=1 VSYNC=1`, `LIBGL_FPS=1` por defecto para medir en
la primera prueba (`ETR_LIBGL_FPS=0` lo apaga), audio SDL: en v2 `auto` = ALSA con plugin
PipeWire del firmware si está (el SDL de Knulli no trae driver PulseAudio;
ver sección v2), con reintento alsa → dummy en el shim
(`ETR_AUDIO=auto|pulse|pipewire|alsa|dummy|off`), gobernador
performance. Sin gptokeyb: el mando es nativo.

Ajustes editables: `extremetuxracer/config/options.txt`
(`detail_level` 1-4 si va justo de fps, volúmenes, idioma) y el menú
de Configuración del juego, que escribe en ese mismo fichero.

## 7. Pruebas realizadas

La capa lleva un autotest por entorno (`ETR_AUTOTEST` teclas,
`ETR_AUTOTEST_PAD` botones de mando emulados por el mismo camino que
SDL, `ETR_SHOT` capturas por frame) para recorrer pantallas sin manos.

- **x86 + Xvfb (Mesa) 640x480**: splash → registro → menú principal →
  evento/copa → práctica/selección de circuito → carrera (remo
  mantenido, HUD, arenques, velocidad) → pausa → abortar → «Carrera
  abortada» → volver; configuración, ayuda, créditos (FBO), mejores
  puntuaciones. Capturas en `oracle-test/shots/`. Menús en español,
  sin solapes a 480p tras los ajustes de layout.
- **Solo mando emulado**: A confirma, cruceta navega, A corre, B aborta,
  A sale de fin de carrera, Select+Start cierra el proceso. ✔
- **Oracle ARM (aarch64, paquete final, SDL offscreen + llvmpipe)**:
  mismo recorrido completo con capturas, exit 0. 600 frames sin límite
  en ~16 s (~37 fps con rasterización por software; no predice la
  Mali). Con freno tipo Anbernic (0.4 + 900 MB) también completa.
  RSS medido en x86: ~162 MB, cómodo para 1 GB.
- **Paquete**: validador autoinstall OK (`port.json` version 4 fijo),
  MD5 verificado tras subirlo al Oracle, sin libs diminutas.

## 8. Estado tras la prueba en hardware (v2, 2026-12-14)

Confirmado en RG40XX H (Knulli) con la v2: hay música y A acepta /
B va atrás según los rótulos Nintendo de la consola. La progresión
original de copas desbloqueables se mantiene tal cual, sin versión
con todo desbloqueado.

Sin veredicto todavía:

- FPS reales en Mali-G31 y sensación del stick en carrera larga.
- Otras consolas/firmwares PortMaster (ROCKNIX, ArkOS…): no probadas.
- Guardado de jugadores/puntuaciones entre sesiones a largo plazo.

Si algo falla, el log queda en `extremetuxracer/log.txt` con la ruta
de audio elegida, el `ldd` completo, los checkpoints `[etr]` y los
fps de gl4es.

## v2 (2026-12-14, log de hardware RG40XX H)

- Síntoma: menú/selección de personaje OK; al dar a entrar salía limpio
  code 0 al frontend. gl4es/Mali OK. Audio: `pulse not available`.
- Causa raíz: A/B rotulados Nintendo frente a SDL por posición Xbox.
  El A rotulado (este) llegaba como SDL B, que el shim traducía a Escape;
  en Regist Escape = RequestQuit. No era crash de carrera ni de audio.
  Arreglo: intercambio A/B y X/Y en el shim (A rotulado confirma/salta,
  B rotulado atrás, X rotulado pirueta, Y rotulado cámara). El autotest
  de mando usa nombres rotulados.
- Audio: auto ya no elige pulse (SDL del firmware no trae ese driver);
  auto = ALSA con plugin pipewire del firmware si está. El shim además
  reintenta alsa -> dummy al inicializar y al abrir device, sin caerse.
- Checkpoints `[etr]` en log: botón A/B, personaje confirmado, carrera
  elegida, Loading/LoadCourse/entorno, Closed y su fuente.
- Compilación v2 nativa aarch64 en el Oracle (VM sin toolchain cruzado),
  enlazada contra SDL2/syslibs y libs del paquete; DT_NEEDED igual que v1.
- Prueba Oracle offscreen+llvmpipe solo mando emulado: Regist A ->
  GameType -> Práctica -> RaceSelect A -> Loading bunny_hill -> carrera
  (captura oracle-test/shots-v2/04-race.png) -> B aborta -> A fin ->
  Select+Start sale, exit 0. Audio pulse forzado cayó a alsa y dummy
  sin abortar. No prueba Mali/KMSDRM/mando físico/audio real.
- Paquete v2: 483 entradas, 44,0 MB, MD5
  `7b35588e3dec16fb508b9ec6f83026af`, SHA-256
  `4e123468e8d75de79c5f38e12fbf407b55608f8831e671e077dd5d90c0a88ad8`,
  determinista, validador autoinstall OK, sin libs diminutas. Diff vs v1:
  solo `ExtremeTuxRacer.sh` y `etr.aarch64`.
