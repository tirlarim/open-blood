#!/bin/sh
# Writes the Sparkle appcast.xml for one macOS release. The macOS app reads it from the
# Update feeds release, tagged repodata (SUFeedURL in src/interface/gui/macos/Info.plist):
# upload it there, replacing the old one. It names the disk image in the release <tag>.
#
# Usage: scripts/make-appcast.sh <OpenBlood-macOS-app.dmg> <tag> [output-directory]
#
# The disk image goes under its own file name, so pass the file as it is published. The
# Ed25519 key comes from the keychain account open-blood (generate_keys --account
# open-blood); its public half is src/interface/gui/macos/SparklePublicKey.txt.
# Optional environment:
#   OPEN_BLOOD_SPARKLE_BIN    folder with generate_appcast; the Sparkle archive that the
#                             macOS build downloaded when unset
#   OPEN_BLOOD_DOWNLOAD_URL   release download URL without the tag,
#                             https://github.com/tirlarim/open-blood/releases/download
#                             when unset; a local server tests updates
set -eu

if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
  printf 'Usage: %s <OpenBlood-macOS-app.dmg> <tag> [output-directory]\n' "$0" >&2
  exit 2
fi

image=$1
tag=$2
output_dir=${3:-$(dirname "$image")}
repo=$(cd "$(dirname "$0")/.." && pwd)
download_url=${OPEN_BLOOD_DOWNLOAD_URL:-https://github.com/tirlarim/open-blood/releases/download}

tools=${OPEN_BLOOD_SPARKLE_BIN:-}
if [ -z "$tools" ]; then
  for candidate in "$repo"/cmake-build-*/_deps/sparkle-src/bin; do
    if [ -x "$candidate/generate_appcast" ]; then
      tools=$candidate
      break
    fi
  done
fi
if [ -z "$tools" ] || [ ! -x "$tools/generate_appcast" ]; then
  printf 'generate_appcast not found. Build the macOS app first or set OPEN_BLOOD_SPARKLE_BIN.\n' >&2
  exit 1
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/open-blood-appcast.XXXXXX")
trap 'rm -rf "$work"' EXIT INT TERM
cp "$image" "$work/"
"$tools/generate_appcast" --account open-blood \
  --download-url-prefix "$download_url/$tag/" \
  --link "https://github.com/tirlarim/open-blood/releases/tag/$tag" \
  "$work" >/dev/null
mkdir -p "$output_dir"
cp "$work/appcast.xml" "$output_dir/appcast.xml"
printf '%s\n' "$output_dir/appcast.xml"
