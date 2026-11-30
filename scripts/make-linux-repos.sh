#!/bin/sh
# Writes the signed apt and dnf repository metadata for one release. The packages add
# these repositories (resources/packaging/linux/open-blood.sources and open-blood.repo),
# so apt and dnf update OpenBlood with the rest of the system.
#
# Usage: scripts/make-linux-repos.sh <tag> <package-directory> [output-directory]
#
# The package directory holds the .deb and .rpm files under their published names.
# Output: repodata/ with the metadata of both repositories, which name the packages of
# the release <tag>. Upload its files to the Update feeds release, tagged repodata,
# replacing the old ones, so the release of each version holds only the files people
# download:
#   InRelease, Packages          the apt repository, a flat one
#   repomd.xml, repomd.xml.asc,  the dnf repository
#   primary, filelists, other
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
rm -rf "$output_dir/repodata"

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

# Both repositories live at the releases download address: dnf reads repodata/repomd.xml
# there, and apt the suite repodata/. Package locations are relative to that address, so
# they name the release <tag>. Stable file names let each release replace the files.
run fedora '
  stage=$(mktemp -d)
  mkdir "$stage/$TAG"
  cp /packages/*.rpm "$stage/$TAG/"
  createrepo_c --quiet --simple-md-filenames --no-database "$stage"
  gpg --batch --yes --local-user "$signer" --armor --detach-sign \
    -o "$stage/repodata/repomd.xml.asc" "$stage/repodata/repomd.xml"
  cp -R "$stage/repodata" /out/repodata
'

# InRelease carries the signed checksums of Packages; apt 1.1 and later need no other
# index files. Packages stays uncompressed: apt looks for that name, and it is small.
run ubuntu '
  stage=$(mktemp -d) && cd "$stage"
  cp /packages/*.deb .
  apt-ftparchive packages . | sed "s|^Filename: \./|Filename: $TAG/|" >/tmp/Packages
  rm -f ./*.deb
  mv /tmp/Packages .
  apt-ftparchive -o APT::FTPArchive::Release::Origin=OpenBlood \
    -o APT::FTPArchive::Release::Label=OpenBlood \
    -o APT::FTPArchive::Release::Suite=repodata/ \
    -o APT::FTPArchive::Release::Description="OpenBlood $TAG" release . >/tmp/Release
  gpg --batch --yes --local-user "$signer" --clearsign -o /out/repodata/InRelease /tmp/Release
  cp Packages /out/repodata/
'

find "$output_dir/repodata" -type f | sort
