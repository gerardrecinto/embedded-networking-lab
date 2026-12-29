# SPDX-License-Identifier: MIT
FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential clang clang-tidy cppcheck cmake ninja-build libgtest-dev libclang-rt-dev \
    iproute2 iputils-ping tcpdump nftables ethtool dnsmasq-base busybox udhcpc bind9-dnsutils linux-perf \
    python3 gdb gdb-multiarch procps kmod ca-certificates file \
    qemu-system-arm linux-image-arm64 linux-headers-arm64 cpio gzip
