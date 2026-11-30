#!/bin/sh
# Packages OpenBlood.app into a styled drag-to-install disk image.
#
# Usage: scripts/package-dmg.sh <OpenBlood.app> [output-directory]
#
# Requires create-dmg and rsvg-convert (brew install create-dmg librsvg).
# Optional environment:
#   OPEN_BLOOD_SIGN_IDENTITY   codesign identity, signed with the hardened runtime and a
#                              timestamp; when unset, the first Apple Development identity,
#                              as the CMake build uses, or ad hoc without one
#   OPEN_BLOOD_NOTARY_PROFILE  notarytool keychain profile; notarizes and staples the image
#   OPEN_BLOOD_DMG_NO_FINDER=1 skip the Finder layout step on headless machines
set -eu

if [ "$#" -lt 1 ] || [ "$#" -gt 2 ]; then
  printf 'Usage: %s <OpenBlood.app> [output-directory]\n' "$0" >&2
  exit 2
fi

app=${1%/}
output_dir=${2:-$(dirname "$app")}
repo=$(cd "$(dirname "$0")/.." && pwd)
design="$repo/resources/packaging/macos"
# The Apple Development identity keeps the Input Monitoring permission across updates; an
# ad hoc signature changes with every build. Its hash keeps the name and email out of logs.
identity=${OPEN_BLOOD_SIGN_IDENTITY:-}
distribution=${identity:+1}
if [ -z "$identity" ]; then
  identity=$(security find-identity -v -p codesigning |
    sed -n 's/^ *[0-9]*) \([0-9A-F]*\) "Apple Development: .*/\1/p' | head -n 1)
fi
if [ -z "$identity" ]; then
  identity=-
  printf 'No Apple Development identity: the app is signed ad hoc and asks for Input Monitoring again after each update.\n' >&2
fi

for tool in create-dmg rsvg-convert; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    printf '%s is required. Install it with: brew install create-dmg librsvg\n' "$tool" >&2
    exit 1
  fi
done
if [ ! -d "$app/Contents" ]; then
  printf 'No app bundle at %s. Build the open_blood_app target first.\n' "$app" >&2
  exit 1
fi

plist="$app/Contents/Info.plist"
version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$plist")
build=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleVersion' "$plist")
arch=$(lipo -archs "$app/Contents/MacOS/OpenBlood" | tr ' ' '-')
image="$output_dir/OpenBlood-$version-$build-macos-$arch.dmg"

work=$(mktemp -d "${TMPDIR:-/tmp}/open-blood-dmg.XXXXXX")
trap 'rm -rf "$work"' EXIT INT TERM
mkdir -p "$work/stage" "$output_dir"

# Ship the bundle with the dSYMs next to its binaries, where libbacktrace reads them to
# give stack traces source files and lines, then sign it again from the inside out.
ditto --norsrc --noextattr "$app" "$work/stage/OpenBlood.app"
staged="$work/stage/OpenBlood.app"
sign() {
  if [ -n "$distribution" ]; then
    codesign --force --sign "$identity" --options runtime --timestamp "$1"
  else
    codesign --force --timestamp=none --sign "$identity" "$1"
  fi
}
sparkle="$staged/Contents/Frameworks/Sparkle.framework"
sign "$sparkle/Versions/B/Autoupdate"
sign "$sparkle/Versions/B/Updater.app"
sign "$sparkle"
sign "$staged/Contents/XPCServices/OpenBloodCore.xpc"
sign "$staged"
codesign --verify --deep --strict "$staged"

# A two-resolution TIFF keeps the background sharp on Retina displays.
rsvg-convert -w 640 -h 400 "$design/dmg-background.svg" -o "$work/background.png"
rsvg-convert -w 1280 -h 800 "$design/dmg-background.svg" -o "$work/background@2x.png"
tiffutil -cathidpicheck "$work/background.png" "$work/background@2x.png" -out "$work/background.tiff" 2>/dev/null

set -- --volname "OpenBlood" \
  --volicon "$staged/Contents/Resources/AppIcon.icns" \
  --background "$work/background.tiff" \
  --window-pos 200 160 --window-size 640 428 \
  --icon-size 112 --text-size 13 \
  --icon "OpenBlood.app" 170 206 --hide-extension "OpenBlood.app" \
  --app-drop-link 470 206 \
  --format ULFO --filesystem APFS --no-internet-enable
if [ "${OPEN_BLOOD_DMG_NO_FINDER:-0}" = 1 ]; then
  set -- "$@" --skip-jenkins
fi
if [ -n "$distribution" ]; then
  set -- "$@" --codesign "$identity"
fi
if [ -n "${OPEN_BLOOD_NOTARY_PROFILE:-}" ]; then
  set -- "$@" --notarize "$OPEN_BLOOD_NOTARY_PROFILE"
fi

rm -f "$image"
create-dmg "$@" "$image" "$work/stage" >"$work/create-dmg.log" 2>&1 || {
  status=$?
  tail -n 30 "$work/create-dmg.log" >&2
  exit "$status"
}
hdiutil verify -quiet "$image"
printf '%s\n' "$image"
