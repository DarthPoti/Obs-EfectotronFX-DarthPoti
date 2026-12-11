#!/usr/bin/env bash
# EfectotronFX by DarthPoti - compila el plugin para Windows x64 con MinGW-w64
# Copyright (C) 2026 DarthPoti
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Uso: OBS_LIBOBS=/ruta/obs-studio/libobs [VERSION=1.2.1] scripts/build-windows.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
: "${OBS_LIBOBS:?Indica OBS_LIBOBS (carpeta libobs del codigo de OBS)}"
: "${OBS_FRONTEND:=$OBS_LIBOBS/../UI/obs-frontend-api}"
CC=${CC:-x86_64-w64-mingw32-gcc}
DLLTOOL=${DLLTOOL:-x86_64-w64-mingw32-dlltool}
VERSION=${VERSION:-1.0.0}
OUT="$ROOT/build/windows"
OBJ="$OUT/obj"
rm -rf "$OUT"; mkdir -p "$OBJ" "$OUT/shim"

# obsconfig.h minimo (en OBS lo genera CMake)
cat > "$OUT/shim/obsconfig.h" <<'H'
#pragma once
#define OBS_RELEASE_CANDIDATE 0
#define OBS_BETA 0
H

CFLAGS="-O2 -std=gnu11 -Wall -Wno-unused-parameter -Wno-missing-braces -DUNICODE -D_UNICODE \
 -DEFECTOTRONFX_VERSION=\"$VERSION\" -I$OUT/shim -I$OBS_LIBOBS -I$OBS_FRONTEND"
for f in "$ROOT"/src/*.c; do
  $CC $CFLAGS -c "$f" -o "$OBJ/$(basename "${f%.c}").o"
done

LDFLAGS="-shared -static-libgcc -Wl,--enable-stdcall-fixup"
LIBS="-Wl,-Bstatic -lwinpthread -Wl,-Bdynamic -lwinhttp -lbcrypt -lshell32 -luser32 -lm"

# 1) enlazar sin libobs para saber que funciones vienen de obs.dll
set +e
$CC $LDFLAGS -o "$OUT/tmp.dll" "$OBJ"/*.o $LIBS 2> "$OUT/undef.log"
set -e
grep -o "undefined reference to \`[^']*'" "$OUT/undef.log" | sed "s/undefined reference to \`//; s/'$//" | sort -u > "$OUT/undef.txt"
{ echo "LIBRARY obs.dll"; echo "EXPORTS"; grep -v '^obs_frontend_' "$OUT/undef.txt"; } > "$OUT/obs.def"
{ echo "LIBRARY obs-frontend-api.dll"; echo "EXPORTS"; grep '^obs_frontend_' "$OUT/undef.txt" || true; } > "$OUT/obs-frontend-api.def"
# Funciones que la obs.dll de OBS 33 para Windows NO exporta (el plugin no
# cargaria: error 127): intrinsecos de MSVC (usar src/atomico.h), funciones del
# sistema sin su -l, os_fopen/os_stat (CRT cruzado) y gs_image_file* antiguas.
if grep -E "^(__imp_|__WSA|WSA|__iso_volatile|_Interlocked|os_fopen$|os_stat$|os_fstat$|gs_image_file_|gs_image_file2_|gs_image_file3_|gs_image_file4_)" "$OUT/obs.def"; then
  echo "ERROR: funciones que obs.dll de OBS 33 no exporta (ver arriba)" >&2
  exit 1
fi
echo "Funciones de libobs usadas: $(($(wc -l < "$OUT/obs.def") - 2)); de la interfaz: $(($(wc -l < "$OUT/obs-frontend-api.def") - 2))"
$DLLTOOL -d "$OUT/obs.def" -l "$OUT/libobs.dll.a" -D obs.dll
$DLLTOOL -d "$OUT/obs-frontend-api.def" -l "$OUT/libobs-frontend-api.dll.a" -D obs-frontend-api.dll

# 2) enlace final
$CC $LDFLAGS -o "$OUT/efectotronfx.dll" "$OBJ"/*.o "$OUT/libobs.dll.a" "$OUT/libobs-frontend-api.dll.a" $LIBS
rm -f "$OUT/tmp.dll"

# 3) paquete con la estructura de la carpeta de OBS
PKG="$OUT/EfectotronFX-$VERSION-windows-x64"
mkdir -p "$PKG/obs-plugins/64bit" "$PKG/data/obs-plugins/efectotronfx"
cp "$OUT/efectotronfx.dll" "$PKG/obs-plugins/64bit/"
cp -r "$ROOT/data/." "$PKG/data/obs-plugins/efectotronfx/"
# ventana de la guia (compilada aparte con MSVC: build-guia-windows.cmd)
if [ -n "${GUIA_DLL:-}" ] && [ -f "$GUIA_DLL" ]; then
  cp "$GUIA_DLL" "$PKG/data/obs-plugins/efectotronfx/efectotronfx-guia.dll"
else
  echo "AVISO: sin efectotronfx-guia.dll; la guia usara las ventanas del sistema"
fi
cp "$ROOT/LICENSE" "$ROOT/README.md" "$ROOT/GUIA-INSTALACION.md" "$PKG/"
(cd "$OUT" && rm -f "$(basename "$PKG").zip" && zip -qr "$(basename "$PKG").zip" "$(basename "$PKG")")
echo "Listo: $PKG.zip"

# 4) instalador (si hay NSIS)
if command -v makensis >/dev/null; then
  VIVER="$(echo "$VERSION" | sed "s/[^0-9.].*//")"
  makensis -V2 -DVERSION="$VERSION" -DVIVERSION="${VIVER:-0.0.0}" -DPKG="$PKG" \
    -DOUTFILE="$OUT/EfectotronFX-$VERSION-windows-x64-instalador.exe" \
    "$ROOT/installer/efectotronfx.nsi"
  echo "Instalador: $OUT/EfectotronFX-$VERSION-windows-x64-instalador.exe"
fi
