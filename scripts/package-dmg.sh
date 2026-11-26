#!/bin/sh
# Packages OpenBlood.app into a styled drag-to-install disk image.
#
# Usage: scripts/package-dmg.sh <OpenBlood.app> [output-directory]
#
# Requires create-dmg and rsvg-convert (brew install create-dmg librsvg).
# Optional environment:
#   OPEN_BLOOD_SIGN_IDENTITY   codesign identity; ad-hoc signing when unset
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
identity=${OPEN_BLOOD_SIGN_IDENTITY:--}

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

# Ship the bundle without debug symbols, then sign it again from the inside out.
ditto --norsrc --noextattr "$app" "$work/stage/OpenBlood.app"
staged="$work/stage/OpenBlood.app"
find "$staged" -name '*.dSYM' -prune -exec rm -rf {} +
sign() {
  if [ "$identity" = "-" ]; then
    codesign --force --sign - "$1"
  else
    codesign --force --sign "$identity" --options runtime --timestamp "$1"
  fi
}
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
if [ "$identity" != "-" ]; then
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
