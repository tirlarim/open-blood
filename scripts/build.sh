#!/bin/sh
set -eu

if [ "$#" -lt 1 ] || [ "$#" -gt 2 ]; then
  printf 'Usage: %s <build-directory> [target]\n' "$0" >&2
  exit 2
fi

build_dir=$1
build_target=${2-}
build_log=$(mktemp "/tmp/open-blood-${build_dir##*/}-build.XXXXXX")

set -- cmake --build "$build_dir"
if [ -n "$build_target" ]; then
  set -- "$@" --target "$build_target"
fi
if [ -f "$build_dir/build.ninja" ]; then
  set -- "$@" -- --quiet
fi

if "$@" >"$build_log" 2>&1; then
  printf 'BUILD OK\n'
else
  build_status=$?
  printf 'BUILD FAILED (exit %s). Full log: %s\n' "$build_status" "$build_log"
  tail -n 30 "$build_log"
  exit "$build_status"
fi
