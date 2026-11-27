#!/bin/sh
# Builds the Linux packages in Docker: the .deb on Ubuntu 26.04 and the .rpm on Fedora
# 44, for ARM64 and x86-64. Each architecture builds the engine once on Ubuntu, and
# both packages use it; the app is built against the Qt of each distribution.
#
# Usage: scripts/package-linux-docker.sh [output-directory]
#
# Requires Docker with an SSH agent that can read the private tirlarim repositories,
# which vcpkg fetches. On Apple silicon, x86-64 runs emulated; turn on Rosetta in
# Docker Desktop to make it faster.
# Optional environment:
#   OPEN_BLOOD_DOCKER_ARCHS  architectures, "arm64 amd64" when unset
#   OPEN_BLOOD_MAINTAINER    "Name <email>"; the Git user when unset
set -eu

if [ "$#" -gt 1 ]; then
  printf 'Usage: %s [output-directory]\n' "$0" >&2
  exit 2
fi

repo=$(cd "$(dirname "$0")/.." && pwd)
output_dir=${1:-"$repo/cmake-build-package-linux"}
mkdir -p "$output_dir"
output_dir=$(cd "$output_dir" && pwd)
archs=${OPEN_BLOOD_DOCKER_ARCHS:-arm64 amd64}
images="$repo/resources/packaging/linux/docker"

maintainer=${OPEN_BLOOD_MAINTAINER:-}
if [ -z "$maintainer" ]; then
  maintainer="$(git -C "$repo" config user.name) <$(git -C "$repo" config user.email)>"
fi

# Docker Desktop shares the host's SSH agent at this path; elsewhere use SSH_AUTH_SOCK.
agent=/run/host-services/ssh-auth.sock
if [ "$(uname -s)" != Darwin ]; then
  agent=${SSH_AUTH_SOCK:?Start an SSH agent with access to the tirlarim repositories.}
fi

for arch in $archs; do
  printf '%s: building the images\n' "$arch"
  for distro in ubuntu fedora; do
    docker build --quiet --platform "linux/$arch" -t "open-blood-package-$distro:$arch" \
      -f "$images/$distro.Dockerfile" "$images" >/dev/null
  done

  # The volume keeps the build trees and the vcpkg caches between runs.
  run() {
    distro=$1
    shift
    docker run --rm --platform "linux/$arch" \
      -v "$repo:/src:ro" -v "$output_dir:/out" -v "open-blood-package-$arch:/work" \
      -v "$agent:/run/ssh-agent.sock" -e SSH_AUTH_SOCK=/run/ssh-agent.sock \
      -e GIT_SSH_COMMAND="ssh -o StrictHostKeyChecking=accept-new" \
      -e XDG_CACHE_HOME=/work/cache -e OPEN_BLOOD_MAINTAINER="$maintainer" "$@" \
      "open-blood-package-$distro:$arch" sh /src/scripts/package-linux.sh /out
  }
  printf '%s: building the engine and the .deb on Ubuntu\n' "$arch"
  packages=$(run ubuntu -e OPEN_BLOOD_BUILD_DIR=/work/ubuntu)
  printf '%s: building the .rpm on Fedora\n' "$arch"
  packages="$packages
$(run fedora -e OPEN_BLOOD_BUILD_DIR=/work/fedora -e OPEN_BLOOD_ENGINE_STAGE=/work/ubuntu/engine-stage)"
  # The script prints the paths in the container.
  printf '%s\n' "$packages" | grep '^/out/' | sed "s|^/out|$output_dir|"
done
