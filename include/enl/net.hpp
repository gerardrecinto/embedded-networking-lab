// SPDX-License-Identifier: MIT
#pragma once
#include "enl/unique_fd.hpp"

#include <chrono>
#include <cstdint>
#include <string>

namespace enl {

// Dual-stack (IPv6 socket with V6ONLY off) nonblocking listeners.
UniqueFd listen_tcp(std::uint16_t port);
UniqueFd bind_udp(std::uint16_t port);
std::uint16_t local_port(int fd);

// Nonblocking connect with a deadline. Resolves host (IPv4 or IPv6) and tries
// each address. Returns an invalid fd and sets err (an errno value) on failure.
UniqueFd connect_tcp(const std::string &host, std::uint16_t port,
                     std::chrono::milliseconds timeout, int &err);

// Echo TCP and UDP on the same port with one epoll loop until stop_fd is readable.
void serve_echo(int tcp_fd, int udp_fd, int stop_fd);

} // namespace enl
