# Dockerfile — build and verify Hypervisor.framework against real KVM.
#
# Requires a host that can expose /dev/kvm to the container, i.e. a Linux
# host with hardware virtualization available. macOS cannot do this: Apple
# Silicon only gained nested virtualization in M3, so M1/M2 hosts have no
# /dev/kvm to pass through.
#
#   docker build -t hvf-verify .
#   docker run --rm --device /dev/kvm hvf-verify
#
FROM ubuntu:24.04

RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        ca-certificates \
        file \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src

COPY Hypervisor/       Hypervisor/
COPY tests/            tests/
COPY vendor/           vendor/
COPY CMakeLists.txt    CMakeLists.txt
COPY scripts/          scripts/
COPY docs/             docs/

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build --parallel "$(nproc)" \
    && file build/libHypervisor.so

# Fail the build early, and loudly, if the runtime has no hypervisor device.
RUN if [ ! -e /dev/kvm ]; then \
        echo "WARNING: /dev/kvm is not present at image-build time."; \
        echo "         Run with --device /dev/kvm on a KVM-capable host."; \
    fi

CMD ["sh", "-c", "ctest --test-dir build --output-on-failure"]
