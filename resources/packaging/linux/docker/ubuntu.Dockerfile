# Builds the engine and the .deb on Ubuntu 24.04, the oldest Ubuntu with Qt 6.4 or
# later; the package also installs on later releases. scripts/package-linux-docker.sh
# builds this image for each architecture.
FROM ubuntu:24.04

ARG TARGETARCH
ARG LLVM_VERSION=23
ARG CMAKE_VERSION=4.5.1
ARG CMAKE_SHA256_ARM64=3bec208f11ed96c173032eeaf97937c54dd246acefee22acd7794a6b4e70d536
ARG CMAKE_SHA256_AMD64=83b71181fb62b4fe8f26067a9321448572e7a43bd04ff6c7f54a24c33698f16d
ARG VCPKG_COMMIT=e6d62cc9ce8f8d9687df14521118f2ec3c10ee6a

ENV DEBIAN_FRONTEND=noninteractive
# vcpkg builds libusb for hidapi with autotools. The app builds with GCC and the system
# Qt; the engine uses LLVM below.
RUN apt-get update && apt-get install -y --no-install-recommends \
      ca-certificates curl gnupg git file zip unzip tar xz-utils libarchive-tools \
      pkg-config ninja-build mold make autoconf autoconf-archive automake libtool \
      python3 perl patch dpkg-dev libudev-dev libsystemd-dev \
      g++ qt6-base-dev qt6-declarative-dev qt6-svg-dev libgl-dev \
    && rm -rf /var/lib/apt/lists/*

# LLVM with libc++ from apt.llvm.org, as in the README.
RUN install -d /etc/apt/keyrings \
    && curl -fsSL https://apt.llvm.org/llvm-snapshot.gpg.key | gpg --dearmor -o /etc/apt/keyrings/apt.llvm.org.gpg \
    && echo "deb [signed-by=/etc/apt/keyrings/apt.llvm.org.gpg] https://apt.llvm.org/noble/ llvm-toolchain-noble-${LLVM_VERSION} main" \
      >/etc/apt/sources.list.d/llvm.list \
    && apt-get update && apt-get install -y --no-install-recommends \
      clang-${LLVM_VERSION} clang-tools-${LLVM_VERSION} lld-${LLVM_VERSION} llvm-${LLVM_VERSION} \
      libc++-${LLVM_VERSION}-dev libc++abi-${LLVM_VERSION}-dev \
    && rm -rf /var/lib/apt/lists/*

# The engine presets need CMake 4.4 or later. GNU tar fails to create nested
# directories under Rosetta on Apple silicon, so bsdtar unpacks it.
RUN case "$TARGETARCH" in \
      arm64) arch=aarch64; sum=$CMAKE_SHA256_ARM64 ;; \
      amd64) arch=x86_64; sum=$CMAKE_SHA256_AMD64 ;; \
      *) echo "Unsupported architecture $TARGETARCH" >&2; exit 1 ;; \
    esac \
    && curl -fsSL -o /tmp/cmake.tar.gz \
      "https://github.com/Kitware/CMake/releases/download/v${CMAKE_VERSION}/cmake-${CMAKE_VERSION}-linux-${arch}.tar.gz" \
    && echo "$sum  /tmp/cmake.tar.gz" | sha256sum -c - \
    && bsdtar -xzf /tmp/cmake.tar.gz -C /usr/local --strip-components=1 \
    && rm /tmp/cmake.tar.gz

ENV VCPKG_ROOT=/opt/vcpkg VCPKG_FORCE_SYSTEM_BINARIES=1
RUN git init -q "$VCPKG_ROOT" \
    && git -C "$VCPKG_ROOT" fetch -q --depth 1 https://github.com/microsoft/vcpkg "$VCPKG_COMMIT" \
    && git -C "$VCPKG_ROOT" checkout -q FETCH_HEAD \
    && "$VCPKG_ROOT/bootstrap-vcpkg.sh" -disableMetrics

# The repository is mounted from the host with another owner.
RUN git config --system --add safe.directory '*'

# apt-ftparchive writes the apt repository metadata (scripts/make-linux-repos.sh).
RUN apt-get update && apt-get install -y --no-install-recommends apt-utils \
    && rm -rf /var/lib/apt/lists/*
