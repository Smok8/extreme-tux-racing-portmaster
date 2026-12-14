# 🐧 Extreme Tux Racer para PortMaster

Port de **Extreme Tux Racer 0.8.4** a PortMaster, probado en RG40XX H
(H700, Mali-G31, Knulli, 640×480). Juego completo, con su progresión
original: evento Tux Racer Classics, Canadian Cup y Swiss Cup que se
desbloquean ganando, y modo práctica con pistas sueltas.

![Extreme Tux Racer](https://a.fsdn.com/con/app/proj/extremetuxracer/screenshots/ETR4.png)
![Extreme Tux Racer, carrera](https://a.fsdn.com/con/app/proj/extremetuxracer/screenshots/ETR3.png)
![Extreme Tux Racer, pista](https://a.fsdn.com/con/app/proj/extremetuxracer/screenshots/ETR2.png)

*Capturas oficiales del proyecto Extreme Tux Racer en SourceForge.*

Juego original: https://sourceforge.net/projects/extremetuxracer/

## 📥 Instalación

Copia `extremetuxracer-portmaster-v2.zip` en la carpeta `autoinstall`
de PortMaster y abre PortMaster para que lo instale. Sin ficheros
extra: datos, librerías y gl4es van en el paquete.

## 🎮 Controles

| Control | Acción |
|---|---|
| Cruceta / stick izquierdo | Dirección, remo y freno; navegar menús |
| A | Confirmar; salto en carrera |
| B | Atrás; abortar carrera |
| X | Pirueta |
| Y | Cámara |
| L1/R1 | Girar / foco en menús |
| L2/R2 | Freno / remo |
| Start | Pausa |
| Select+Start | Salir |

## ✨ Qué lleva el port

- Menús en español (traducción upstream es_ES, completada en la ayuda).
- Mando nativo, sin gptokeyb.
- Música y efectos por ALSA con plugin PipeWire del firmware.
- Guardados y configuración dentro de la carpeta del port
  (`extremetuxracer/config/options.txt`, editable: detalle, volúmenes,
  idioma).

## 🔧 Cómo se hizo

Upstream depende de SFML 2, que en Linux solo crea ventana X11, y en
Knulli/KMSDRM no hay X11. En vez de parchear SFML o migrar el juego a
SFML 3, el port lleva una **capa de compatibilidad `sf::` propia sobre
SDL2** (`shim/`) que implementa la superficie SFML que el juego usa:
ventana, eventos, mando, GUI 2D, fuentes FreeType, imágenes y audio
OGG/WAV. El juego solo recibe un parche pequeño
(`patches/0001-portmaster.patch`): fuera GLX, rutas por entorno,
640×480 forzado y layout 480p.

Detalle completo, compilación y pruebas en [BUILD.md](BUILD.md).

## ⚠️ Limitaciones conocidas

- Probado en RG40XX H con Knulli; otras consolas PortMaster deberían
  funcionar pero no están verificadas.
- Si algo falla, el registro queda en `extremetuxracer/log.txt`.

## 📜 Licencia y créditos

Extreme Tux Racer es GPL-2.0 o posterior, del Extreme Tux Racer Team.
Este repo contiene la capa de compatibilidad, el parche y la
documentación del port; el paquete de release incluye el juego y sus
datos bajo su licencia, con `COPYING.txt`.

Port por **Smok**.
