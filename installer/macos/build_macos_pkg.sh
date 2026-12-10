#!/usr/bin/env bash
# Build Kaigen Phantom on macOS and package a .pkg installer.
#
# MUST run on macOS: JUCE cannot cross-compile to macOS from Windows.
#
# Optional signing (both are Developer ID certificates in the login keychain):
#   KAIGEN_MACOS_APP_SIGN_ID="Developer ID Application: Kaigen (TEAMID)"
#   KAIGEN_MACOS_PKG_SIGN_ID="Developer ID Installer: Kaigen (TEAMID)"
#
# Usage:  ./installer/macos/build_macos_pkg.sh
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VERSION="0.9.0"
BUILD="$ROOT/build-macos"
STAGE="$BUILD/pkg-root"
OUT="$ROOT/dist"

APP_SIGN_ID="${KAIGEN_MACOS_APP_SIGN_ID:-}"
PKG_SIGN_ID="${KAIGEN_MACOS_PKG_SIGN_ID:-}"

cmake -S "$ROOT" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" --config Release --target KaigenPhantom_VST3 KaigenPhantom_Standalone

VST3="$BUILD/KaigenPhantom_artefacts/Release/VST3/Kaigen Phantom.vst3"
APP="$BUILD/KaigenPhantom_artefacts/Release/Standalone/Kaigen Phantom.app"

rm -rf "$STAGE"
mkdir -p "$STAGE/Library/Audio/Plug-Ins/VST3" "$STAGE/Applications"
cp -R "$VST3" "$STAGE/Library/Audio/Plug-Ins/VST3/"
cp -R "$APP"  "$STAGE/Applications/"

if [[ -n "$APP_SIGN_ID" ]]; then
    codesign --force --deep --options runtime --sign "$APP_SIGN_ID" \
        "$STAGE/Library/Audio/Plug-Ins/VST3/Kaigen Phantom.vst3"
    codesign --force --deep --options runtime --sign "$APP_SIGN_ID" \
        "$STAGE/Applications/Kaigen Phantom.app"
fi

mkdir -p "$OUT"
COMPONENT="$BUILD/KaigenPhantom-component.pkg"
PKGBUILD_ARGS=(--root "$STAGE" --identifier com.kaigen.phantom \
               --version "$VERSION" --install-location "/")

if [[ -n "$PKG_SIGN_ID" ]]; then
    pkgbuild "${PKGBUILD_ARGS[@]}" --sign "$PKG_SIGN_ID" "$COMPONENT"
else
    pkgbuild "${PKGBUILD_ARGS[@]}" "$COMPONENT"
fi

PKG="$OUT/KaigenPhantom-${VERSION}-macOS.pkg"
productbuild --package "$COMPONENT" "$PKG"
echo "wrote $PKG"
