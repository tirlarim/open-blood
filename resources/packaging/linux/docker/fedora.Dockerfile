# Builds the app and the .rpm on Fedora 44, the oldest Fedora release supported after
# 2026. The engine comes from the Ubuntu image; scripts/package-linux-docker.sh builds
# this image for each architecture.
FROM fedora:44

RUN dnf install -y --setopt=install_weak_deps=False \
      cmake ninja-build gcc-c++ git rpm-build file \
      qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtsvg-devel mesa-libGL-devel \
    && dnf clean all

# The repository is mounted from the host with another owner.
RUN git config --system --add safe.directory '*'
