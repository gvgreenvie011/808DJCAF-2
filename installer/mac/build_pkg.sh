#!/usr/bin/env bash
# Gera o instalador .pkg do macOS a partir dos binarios compilados.
set -euo pipefail
VERSION="${1:-1.0.0}"
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
ART="$ROOT/build/M08_artefacts/Release"
WORK="$ROOT/build/pkg"
OUT="$ROOT/dist"
rm -rf "$WORK" && mkdir -p "$WORK/root/au" "$WORK/root/vst3" "$WORK/root/app" "$WORK/pkgs" "$OUT"

cp -R "$ART/AU/M08.component" "$WORK/root/au/"
cp -R "$ART/VST3/M08.vst3" "$WORK/root/vst3/"
cp -R "$ART/Standalone/M08.app" "$WORK/root/app/"

# assinatura ad-hoc (necessaria no Apple Silicon)
for b in "$WORK/root/au/M08.component" "$WORK/root/vst3/M08.vst3" "$WORK/root/app/M08.app"; do
  codesign --force --deep --sign - "$b"
done

pkgbuild --root "$WORK/root/au"   --identifier com.greenview.m08.au   --version "$VERSION" --install-location "/Library/Audio/Plug-Ins/Components" "$WORK/pkgs/au.pkg"
pkgbuild --root "$WORK/root/vst3" --identifier com.greenview.m08.vst3 --version "$VERSION" --install-location "/Library/Audio/Plug-Ins/VST3"       "$WORK/pkgs/vst3.pkg"
pkgbuild --root "$WORK/root/app"  --identifier com.greenview.m08.app  --version "$VERSION" --install-location "/Applications"                       "$WORK/pkgs/app.pkg"

sed "s/__VERSION__/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
productbuild --distribution "$WORK/distribution.xml" --resources "$HERE/resources" --package-path "$WORK/pkgs" \
  "$OUT/M08-$VERSION-macOS-Instalador.pkg"
echo "Pronto: $OUT/M08-$VERSION-macOS-Instalador.pkg"
