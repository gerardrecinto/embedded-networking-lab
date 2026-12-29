# SPDX-License-Identifier: MIT
FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential clang clang-tidy cppcheck cmake ninja-build libgtest-dev libclang-rt-dev \
    iproute2 iputils-ping tcpdump nftables ethtool dnsmasq-base busybox udhcpc bind9-dnsutils linux-perf \
    python3 gdb gdb-multiarch procps kmod ca-certificates file \
    qemu-system-arm cpio gzip
# the guest kernel for the QEMU lane only exists for the arm64 image
RUN if [ "$(dpkg --print-architecture)" = arm64 ]; then apt-get update && apt-get install -y --no-install-recommends linux-image-arm64 linux-headers-arm64 && rm -rf /var/lib/apt/lists/*; fi
