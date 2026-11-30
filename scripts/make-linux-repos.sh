#!/bin/sh
# Writes the signed apt and dnf repository metadata for one release. The packages add
# these repositories (resources/packaging/linux/open-blood.sources and open-blood.repo),
# so apt and dnf update OpenBlood with the rest of the system.
#
# Usage: scripts/make-linux-repos.sh <tag> <package-directory> [output-directory]
#
# The package directory holds the .deb and .rpm files under their published names.
# Output:
#   apt/       InRelease, Release, Release.gpg, Packages, Packages.gz: a flat repository
#              for the assets of the release <tag>; apt reads it from the latest release
#   repodata/  repomd.xml, its signature, and the metadata files: upload them to the
#              release tagged repodata, replacing the old ones; they name the packages
#              of <tag>
# Requires Docker and the images of scripts/package-linux-docker.sh.
# Environment:
#   OPEN_BLOOD_SIGNING_KEY  armored private key file; its public half is
#                           resources/packaging/linux/open-blood.asc
set -eu

if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
  printf 'Usage: %s <tag> <package-directory> [output-directory]\n' "$0" >&2
  exit 2
fi
tag=$1
packages=$(cd "$2" && pwd)
output_dir=${3:-$packages/repositories}
key=${OPEN_BLOOD_SIGNING_KEY:-}
if [ -z "$key" ] || [ ! -f "$key" ]; then
  printf 'Set OPEN_BLOOD_SIGNING_KEY to the armored private key file.\n' >&2
  exit 1
fi
key=$(cd "$(dirname "$key")" && pwd)/$(basename "$key")
mkdir -p "$output_dir"
output_dir=$(cd "$output_dir" && pwd)
rm -rf "$output_dir/apt" "$output_dir/repodata"

# Both images run natively on the host's architecture; the metadata does not depend on it.
case $(uname -m) in
  arm64 | aarch64) arch=arm64 ;;
  *) arch=amd64 ;;
esac

run() {
  image=$1
  shift
  docker run --rm --platform "linux/$arch" \
    -v "$packages:/packages:ro" -v "$output_dir:/out" -v "$key:/signing-key.asc:ro" \
    -e TAG="$tag" "open-blood-package-$image:$arch" sh -euc "
      export GNUPGHOME=\$(mktemp -d)
      gpg --batch --quiet --import /signing-key.asc 2>/dev/null
      signer=\$(gpg --batch --list-secret-keys --with-colons | awk -F: '/^fpr/ { print \$10; exit }')
      $*"
}

# apt: the repository is the suite download/ of the latest release's address, and the
# package file names are relative to that address.
run ubuntu '
  mkdir /out/apt && cd /out/apt
  cp /packages/*.deb .
  apt-ftparchive packages . | sed "s|^Filename: \./|Filename: download/|" >Packages
  gzip -9nk Packages
  rm -f ./*.deb
  apt-ftparchive -o APT::FTPArchive::Release::Origin=OpenBlood \
    -o APT::FTPArchive::Release::Label=OpenBlood \
    -o APT::FTPArchive::Release::Suite=download/ \
    -o APT::FTPArchive::Release::Description="OpenBlood $TAG" release . >/tmp/Release
  mv /tmp/Release Release
  gpg --batch --yes --local-user "$signer" --clearsign -o InRelease Release
  gpg --batch --yes --local-user "$signer" --armor --detach-sign -o Release.gpg Release
'

# dnf: the package locations are relative to the releases download address, so they
# name the release <tag>; stable metadata file names let each release replace them.
run fedora '
  stage=$(mktemp -d)
  mkdir "$stage/$TAG"
  cp /packages/*.rpm "$stage/$TAG/"
  createrepo_c --quiet --simple-md-filenames --no-database "$stage"
  gpg --batch --yes --local-user "$signer" --armor --detach-sign \
    -o "$stage/repodata/repomd.xml.asc" "$stage/repodata/repomd.xml"
  cp -R "$stage/repodata" /out/repodata
'

find "$output_dir/apt" "$output_dir/repodata" -type f | sort
