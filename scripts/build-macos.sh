#!/usr/bin/env bash
# EfectotronFX by DarthPoti - compila el plugin para macOS (Apple Silicon e Intel)
# Copyright (C) 2026 DarthPoti
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Ejecutar en macOS con Xcode Command Line Tools.
# Uso: OBS_SRC=/ruta/obs-studio [VERSION=1.2.1] scripts/build-macos.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
: "${OBS_SRC:?Indica OBS_SRC (codigo de OBS Studio)}"
VERSION=${VERSION:-0.1.0}
OUT="$ROOT/build/macos"
NAME="EfectotronFX-$VERSION-macos"
BUNDLE="$OUT/$NAME/efectotronfx.plugin"
rm -rf "$OUT"; mkdir -p "$OUT/shim" "$BUNDLE/Contents/MacOS" "$BUNDLE/Contents/Resources"

cat > "$OUT/shim/obsconfig.h" <<'H'
#pragma once
#define OBS_RELEASE_CANDIDATE 0
#define OBS_BETA 0
H

ARCH="-arch arm64 -arch x86_64 -mmacosx-version-min=11.0"
mkdir -p "$OUT/obj"
QTDEF=""
if [ -n "${QT_DIR:-}" ] && [ -d "$QT_DIR/lib/QtWidgets.framework" ]; then
  # ventana de la guia: cabeceras del Qt de obs-deps; los simbolos de Qt los
  # pone OBS al cargar el plugin (dynamic_lookup)
  QF="$QT_DIR/lib"
  clang++ $ARCH -O2 -std=c++17 -fPIC -Wall -DQT_NO_DEBUG \
    -F"$QF" -I"$QF/QtCore.framework/Headers" -I"$QF/QtGui.framework/Headers" -I"$QF/QtWidgets.framework/Headers" \
    -c "$ROOT/src/guide-qt.cpp" -o "$OUT/obj/guide-qt.o"
else
  echo "AVISO: sin QT_DIR; la guia usara las ventanas del sistema"
  QTDEF="-DMV_NO_QT"
fi
for f in "$ROOT"/src/*.c; do
  clang $ARCH -O2 -std=gnu11 -Wall -Wno-unused-parameter -Wno-missing-braces $QTDEF \
    -DEFECTOTRONFX_VERSION="\"$VERSION\"" -DEFECTOTRONFX_UPDATER_POSIX \
    -I"$OUT/shim" -I"$OBS_SRC/libobs" -I"$OBS_SRC/UI/obs-frontend-api" \
    -c "$f" -o "$OUT/obj/$(basename "${f%.c}").o"
done
clang++ $ARCH "$OUT"/obj/*.o -bundle -undefined dynamic_lookup -lcurl \
  -o "$BUNDLE/Contents/MacOS/efectotronfx"

cp -r "$ROOT/data/." "$BUNDLE/Contents/Resources/"
cat > "$BUNDLE/Contents/Info.plist" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>CFBundleName</key><string>efectotronfx</string>
  <key>CFBundleIdentifier</key><string>com.darthpoti.efectotronfx</string>
  <key>CFBundleExecutable</key><string>efectotronfx</string>
  <key>CFBundlePackageType</key><string>BNDL</string>
  <key>CFBundleShortVersionString</key><string>$VERSION</string>
  <key>CFBundleVersion</key><string>$VERSION</string>
  <key>NSHumanReadableCopyright</key><string>Copyright (C) 2026 DarthPoti - GPL-3.0-or-later</string>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
</dict></plist>
PL
# firma local (sin cuenta de Apple Developer): necesaria para cargar en Apple Silicon
codesign --force --deep --sign - "$BUNDLE"

cp "$ROOT/LICENSE" "$ROOT/README.md" "$ROOT/GUIA-INSTALACION.md" "$OUT/$NAME/"
cat > "$OUT/$NAME/instalar.command" <<'SH'
#!/bin/bash
# EfectotronFX by DarthPoti - instala el plugin para tu usuario (doble clic)
set -e
cd "$(dirname "$0")"
DEST="$HOME/Library/Application Support/obs-studio/plugins"
mkdir -p "$DEST"
rm -rf "$DEST/efectotronfx.plugin"
cp -R efectotronfx.plugin "$DEST/"
xattr -r -d com.apple.quarantine "$DEST/efectotronfx.plugin" 2>/dev/null || true
echo "EfectotronFX instalado. Abre OBS y añade el filtro a una escena."
SH
chmod +x "$OUT/$NAME/instalar.command"
cat > "$OUT/$NAME/LEEME-PRIMERO.txt" <<'TXT'
EfectotronFX by DarthPoti - instalación en Mac

1. Doble clic en "instalar.command".

¿macOS dice que no puede abrirlo o te ofrece "Trasladar a la papelera"?
Es normal: el plugin no está firmado con una cuenta de pago de Apple.
NO lo mandes a la papelera. Pulsa "Hecho" y haz UNA de estas dos cosas:

  A) Ajustes del Sistema > Privacidad y seguridad > baja hasta "Seguridad"
     > pulsa "Abrir igualmente" junto al aviso de instalar.command
     > confirma con tu contraseña y vuelve a hacer doble clic en instalar.command.
     (macOS 14 o anterior: clic derecho en instalar.command > Abrir > Abrir.)

  B) Abre Terminal, escribe:  xattr -dr com.apple.quarantine
     (con un espacio al final), arrastra esta carpeta a la ventana de
     Terminal, pulsa Intro y vuelve a hacer doble clic en instalar.command.

Guía completa: https://github.com/DarthPoti/Obs-EfectotronFX-DarthPoti/blob/main/GUIA-INSTALACION.md

---

EfectotronFX by DarthPoti - installing on Mac

1. Double-click "instalar.command".

If macOS says it can't open it or offers "Move to Trash": don't trash it.
Click "Done" and either:
  A) System Settings > Privacy & Security > Security > "Open Anyway", then
     double-click instalar.command again (macOS 14 or older: right-click > Open).
  B) In Terminal type:  xattr -dr com.apple.quarantine   (plus a space), drag
     this folder into the window, press Enter, then double-click instalar.command.
TXT
(cd "$OUT" && ditto -c -k --keepParent "$NAME" "$NAME.zip")
echo "Listo: $OUT/$NAME.zip"
