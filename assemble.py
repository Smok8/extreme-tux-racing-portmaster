#!/usr/bin/env python3
"""Ensambla el paquete PortMaster de Extreme Tux Racer (zip determinista).

Uso: python3 assemble.py [vN]   (def. v1)
Arbol: port/ExtremeTuxRacer.sh + port/extremetuxracer/ (binario, datos,
libs, gl4es, portada). Symlinks dereferenciados al copiar las libs.
"""
import hashlib
import os
import shutil
import subprocess
import sys
import zipfile

ROOT = os.path.dirname(os.path.abspath(__file__))
VERSION = sys.argv[1] if len(sys.argv) > 1 else "v1"
SYSROOT = os.path.expanduser("~/workspace/hedgewars/sysroot-arm64/usr/lib/aarch64-linux-gnu")
GL4ES = os.path.expanduser("~/workspace/speed-dreams/port/speeddreams/gl4es.aarch64")
GLU = os.path.expanduser("~/workspace/speed-dreams/port/speeddreams/libs.aarch64/libGLU.so.1.3.1")
GAME = os.path.join(ROOT, "port", "extremetuxracer")

# binario
shutil.copy(os.path.join(ROOT, "build-arm64", "etr"),
            os.path.join(GAME, "etr.aarch64"))
# strip: cross si esta; si no, el binario ya viene del Oracle y se deja tal cual
import shutil as _sh
_strip = _sh.which("aarch64-linux-gnu-strip")
if _strip:
    subprocess.run([_strip, os.path.join(GAME, "etr.aarch64")], check=True)
os.chmod(os.path.join(GAME, "etr.aarch64"), 0o755)
os.chmod(os.path.join(ROOT, "port", "ExtremeTuxRacer.sh"), 0o755)

# datos (sin ficheros de autotools)
data_dst = os.path.join(GAME, "data")
if os.path.exists(data_dst):
    shutil.rmtree(data_dst)
shutil.copytree(os.path.join(ROOT, "src", "data"), data_dst,
                ignore=shutil.ignore_patterns("Makefile.am", "Makefile.in"))

# licencia
shutil.copy(os.path.join(ROOT, "src", "COPYING"), os.path.join(GAME, "COPYING.txt"))

# librerias empaquetadas (dereferenciadas, un solo soname por libreria)
libs = os.path.join(GAME, "libs.aarch64")
os.makedirs(libs, exist_ok=True)
for f in os.listdir(libs):
    os.remove(os.path.join(libs, f))
bundled = {
    "libfreetype.so.6": os.path.join(SYSROOT, "libfreetype.so.6.20.1"),
    "libpng16.so.16": os.path.join(SYSROOT, "libpng16.so.16.43.0"),
    "libbz2.so.1.0": os.path.join(SYSROOT, "libbz2.so.1.0.4"),
    "libbrotlidec.so.1": os.path.join(SYSROOT, "libbrotlidec.so.1.1.0"),
    "libbrotlicommon.so.1": os.path.join(SYSROOT, "libbrotlicommon.so.1.1.0"),
    "libz.so.1": os.path.join(SYSROOT, "libz.so.1.3"),
    "libGLU.so.1": GLU,
}
for name, src in bundled.items():
    shutil.copyfile(src, os.path.join(libs, name))   # copyfile dereferencia
    os.chmod(os.path.join(libs, name), 0o755)

# gl4es (unico soname libGL.so.1 + libEGL.so.1, como AssaultCube/Speed Dreams)
gl4es_dst = os.path.join(GAME, "gl4es.aarch64")
os.makedirs(gl4es_dst, exist_ok=True)
for name in ("libGL.so.1", "libEGL.so.1"):
    shutil.copyfile(os.path.join(GL4ES, name), os.path.join(gl4es_dst, name))
    os.chmod(os.path.join(gl4es_dst, name), 0o755)

# zip determinista: orden fijo, fecha fija, permisos fijos
zip_name = f"extremetuxracer-portmaster-{VERSION}.zip"
zip_path = os.path.join(ROOT, zip_name)
entries = []
for base, dirs, files in os.walk(os.path.join(ROOT, "port")):
    dirs.sort()
    for f in sorted(files):
        full = os.path.join(base, f)
        arc = os.path.relpath(full, os.path.join(ROOT, "port"))
        entries.append((arc, full))
entries.sort()
with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for arc, full in entries:
        info = zipfile.ZipInfo(arc, date_time=(2026, 12, 14, 0, 0, 0))
        info.compress_type = zipfile.ZIP_DEFLATED
        mode = 0o755 if (arc.endswith(".sh") or arc.endswith(".aarch64")
                         or ".so" in os.path.basename(arc)) else 0o644
        info.external_attr = mode << 16
        with open(full, "rb") as fh:
            z.writestr(info, fh.read())

md5 = hashlib.md5(open(zip_path, "rb").read()).hexdigest()
size = os.path.getsize(zip_path)
print(f"{zip_name}: {len(entries)} entradas, {size/1e6:.1f} MB, MD5 {md5}")
# auditoria rapida: ningun .so diminuto (symlink sin dereferenciar)
with zipfile.ZipFile(zip_path) as z:
    bad = [i.filename for i in z.infolist()
           if ".so" in i.filename and i.file_size < 10000]
    print("libs diminutas (mal):", bad if bad else "ninguna")
