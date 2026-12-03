# syntax=docker/dockerfile:1
#
# The image the Debian packages of Darling are built in (and the units of the subrepo CI): the
# runner's Ubuntu release with the build dependencies of debian/control installed.
#
#     docker build -f ci/Debian.Dockerfile debian/
#
# The context is the debian directory: only its control file is copied in, and last, so that a
# change to the build dependencies rebuilds one layer. The layers before it are the ones that
# hardly change, in that order: the base, the tools of the build, the compiler.
#
# The base is pinned by digest (ubuntu:26.04 on 2026-12-02), LLVM by its major version.
# Nothing in the image is a secret, and ccache contents are not in it: they are restored by
# the job that builds. Rebuild with --build-arg BASE_IMAGE=... to move the base.
ARG BASE_IMAGE=ubuntu:26.04@sha256:d66b366dac61b575bee2aef07e9c26e8070096fbe84a3d4d3eb0da069b5d76db
FROM ${BASE_IMAGE}
LABEL name=darling-build-image version=0.2.0 org.opencontainers.image.source=https://github.com/darlinghq/darling
ARG DEBIAN_FRONTEND=noninteractive
ARG LLVM_MAJOR=21

# The tools every job of the CI uses (gh, from the Ubuntu archive, is what the publish step calls). Without
# apt cache mounts, and with the lists removed at the end of the layer that made them.
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      ca-certificates curl wget gpg lsb-release sudo git git-lfs jq zstd xz-utils unzip file \
      devscripts equivs debhelper dpkg-dev fakeroot ccache ninja-build python3 gh \
 && gh --version \
 && rm -rf /var/lib/apt/lists/*

# The workspace of a job is owned by the runner's user and the steps run as root: git refuses it as "dubious
# ownership" (and so did the checkout of the job) unless every directory is trusted.
RUN git config --system --add safe.directory '*'

# The compiler and cmake of the runner: clang and LLVM of one major version (the default clang is the
# link in /usr/bin), and the cmake of the release, which must be 4.2 or newer.
RUN apt-get update \
 && apt-get install -y --no-install-recommends cmake clang-${LLVM_MAJOR} llvm-${LLVM_MAJOR}-dev \
 && update-alternatives --install /usr/bin/clang clang /usr/bin/clang-${LLVM_MAJOR} 100 \
 && update-alternatives --install /usr/bin/clang++ clang++ /usr/bin/clang++-${LLVM_MAJOR} 100 \
 && clang --version | grep -q "version ${LLVM_MAJOR}\." \
 && cmake --version | head -n 1 | awk '{split($3,v,"."); exit !(v[1] > 4 || (v[1] == 4 && v[2] >= 2))}' \
 && rm -rf /var/lib/apt/lists/*

# The build dependencies of the packages, last: it is the layer that changes with debian/control.
COPY control /control
RUN apt-get update \
 && mk-build-deps -i -r -t "apt-get --no-install-recommends -y" /control \
 && rm -f /control ./darling-build-deps_*.deb \
 && rm -rf /var/lib/apt/lists/*

# Jobs run as root in the container; the workflows' steps use sudo, which is there.
WORKDIR /src
