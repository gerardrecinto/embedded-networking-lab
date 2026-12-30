# embedded-networking-lab

**https://gerardrecinto.github.io/embedded-networking-lab/**

[![ci](https://github.com/gerardrecinto/embedded-networking-lab/actions/workflows/ci.yml/badge.svg)](https://github.com/gerardrecinto/embedded-networking-lab/actions/workflows/ci.yml)
![license](https://img.shields.io/badge/license-MIT%20%2F%20GPL--2.0%20module-blue)
![platforms](https://img.shields.io/badge/platforms-Linux%20x86__64%20%7C%20arm64-lightgrey)

Linux networking in C and C++: a bounds-checked packet parser, epoll TCP/UDP services, a small virtual network driver, and twelve field faults you can break, debug and fix on one machine. It uses the Linux stack. It does not reimplement TCP/IP.

## Quick start

Needs Docker. Everything runs inside the container, on local virtual interfaces.

```bash
make docker-image
make docker-test        # unit tests
make docker-scenarios   # 12 break/debug/fix runs, plus ASan and TSan builds
make docker-qemu        # build the driver, boot an arm64 guest, run 18 checks
make docker-gdb         # breakpoint inside the driver through QEMU's gdbstub
make docker-fuzz docker-lint docker-bench
```

## What is in it

| Area | Where |
|---|---|
| Ethernet, VLAN, IPv4, IPv6, TCP, UDP, ICMP parser with checksums | `src/parser.c` |
| Dual-stack epoll echo server with backpressure, deadline connect | `src/net.cpp` |
| rtnetlink link monitor | `src/netlink.cpp`, `apps/linkmon.cpp` |
| Bounded queue, fd RAII, retry state machine | `include/enl/` |
| Virtual net driver: NAPI, sk_buff, ethtool counters | `kernel/enlnet/` |
| Field faults with recorded output | `scenarios/*/README.md` |

## Where it runs

Keep these three apart. They prove different things.

| Lane | What runs | What it does not show |
|---|---|---|
| Native | Parser, apps, namespaces on the host kernel | Anything about other hardware |
| Emulated | arm64 kernel and driver in QEMU (software emulation) | Real timing or performance |
| Physical | Nothing. No board, NIC, modem or radio was used | |

The Wi-Fi script uses `mac80211_hwsim`, which is two simulated radios. It tests association logic, not RF ([recorded run](docs/evidence/wifi-session.txt)).

## Measured

Loopback in a shared VM, median of 5 runs ([raw JSON](docs/evidence/bench.json)): TCP echo p50 16.4 us and p99 30.7 us over 20,000 samples, parser 82.6 M packets/s at 64 bytes and 1.9 at 1400, where the full-payload checksum dominates. Useful for spotting regressions, not for sizing anything.

## Design choices

| Chose | Over | Why | Cost | Switch when |
|---|---|---|---|---|
| Network namespaces | VMs per node | Seconds to build, real kernel stack | One shared kernel | You need different kernels per node |
| epoll | io_uring | Small, well understood, fits these loads | One syscall per operation | Syscall overhead shows in a profile |
| Mutex queue | Lock-free ring | Easy to prove correct under TSan | Contention at high rates | Lock shows hot in perf |
| Own virtual driver | Patching veth | Small enough to read in one sitting | No offloads, no multiqueue | Never for production: use veth |
| `slub_debug` | KASAN | Works on the stock distro kernel | Finds bad writes late, at free | You can build your own kernel |

## Limits

- The driver targets Debian's 6.12 arm64 kernel and the CI runner kernel. Other versions may need changes.
- The IPv6 parser stops at extension headers it does not know.
- No TLS, no TCP option parsing.
- This is an independent learning project built from public standards and documentation.

[Kernel debugging walkthrough](docs/KERNEL_DEBUGGING.md)
