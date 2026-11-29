#!/usr/bin/env zsh
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")" && pwd)"
VERSION_HPP="$ROOT_DIR/MCommander/Core/Version.hpp"
XCPROJ="$ROOT_DIR/MCommander.xcodeproj"
PBXPROJ="$XCPROJ/project.xcproj"

CURRENT_BUILD=$(grep -E '#define MCX_BUILD' "$VERSION_HPP" | sed -E 's/.*"([0-9]+)".*/\1/')
NEXT_BUILD=$((CURRENT_BUILD + 1))
BASE_VER=$(grep -E '#define MCX_VERSION' "$VERSION_HPP" | sed -E 's/.*"([^"]+)".*/\1/')
FULL_VER="${BASE_VER}.${NEXT_BUILD}"

echo "Building mcx v${FULL_VER} (Release)..."

sed -i '' -E "s/#define MCX_BUILD[[:space:]]+\"[0-9]+\"/#define MCX_BUILD        \"${NEXT_BUILD}\"/" "$VERSION_HPP"
sed -i '' -E "s/\"CURRENT_PROJECT_VERSION\": \"[0-9]+\"/\"CURRENT_PROJECT_VERSION\": \"${NEXT_BUILD}\"/" "$PBXPROJ"
sed -i '' -E "s/\"MARKETING_VERSION\": \"[^\"]+\"/\"MARKETING_VERSION\": \"${FULL_VER}\"/" "$PBXPROJ"

xcodebuild -project "$XCPROJ" -scheme MCommander -configuration Release build | tail -n 20

APP_SRC="$HOME/Library/Developer/Xcode/DerivedData/MCommander-ermfzgvzkzccwuhfgnbdvmscrwon/Build/Products/Release/mcx.app"
if [[ -d "$APP_SRC" ]]; then
    pkill -x mcx || true
    sleep 0.3
    rm -rf /Applications/mcx.app
    ditto "$APP_SRC" /Applications/mcx.app
    xattr -cr /Applications/mcx.app
    codesign --force --deep --sign - /Applications/mcx.app

    mkdir -p "$ROOT_DIR/build"
    DMG_PATH="$ROOT_DIR/build/mcx-${FULL_VER}-macOS.dmg"
    DMG_STAGE="$(mktemp -d /tmp/mcx_dmg.XXXXXX)"
    trap 'rm -rf "$DMG_STAGE"' EXIT
    ditto /Applications/mcx.app "$DMG_STAGE/mcx.app"
    ln -s /Applications "$DMG_STAGE/Applications"
    rm -f "$DMG_PATH"
    hdiutil create -volname "mcx ${FULL_VER}" -srcfolder "$DMG_STAGE" -ov -format UDZO "$DMG_PATH"
    echo "==> Built DMG: $DMG_PATH"

    if [[ "${MCX_NO_LAUNCH:-0}" != "1" ]]; then
        open /Applications/mcx.app
        echo "Installed and launched /Applications/mcx.app (v${FULL_VER})"
    else
        echo "Installed /Applications/mcx.app (v${FULL_VER})"
    fi
fi
