# External code

These directories are copies of libraries by the same author that are
developed in separate repositories:

- `tirlarim-libs/` holds the TLR libraries that the `tlr` module combines.
  `tirlarim-libs/ports/` are vcpkg overlay ports that build them from this
  directory.
- `cmake-helpers/` holds the toolchains, vcpkg triplets, presets, and CMake
  modules that the build uses.

`scripts/sync-external.sh` replaces both copies with the latest upstream
versions and records the upstream commit in each `REVISION` file. Change the
code upstream, not here. When a library gains a dependency, update the
`vcpkg.json` of its port.

The code is under the same license as OpenBlood, except `cmake-helpers/`,
which is in the public domain (see its `LICENSE`).
