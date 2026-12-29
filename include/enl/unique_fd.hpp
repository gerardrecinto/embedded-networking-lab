// SPDX-License-Identifier: MIT
#pragma once
#include <cerrno>
#include <system_error>
#include <unistd.h>
#include <utility>

namespace enl {

// Sole owner of a file descriptor. Move-only, closes on destruction.
class UniqueFd {
public:
    UniqueFd() = default;
    explicit UniqueFd(int fd) noexcept : fd_(fd) {}
    UniqueFd(UniqueFd &&o) noexcept : fd_(o.release()) {}
    UniqueFd &operator=(UniqueFd &&o) noexcept
    {
        if (this != &o)
            reset(o.release());
        return *this;
    }
    UniqueFd(const UniqueFd &) = delete;
    UniqueFd &operator=(const UniqueFd &) = delete;
    ~UniqueFd() { reset(); }

    int get() const noexcept { return fd_; }
    explicit operator bool() const noexcept { return fd_ >= 0; }
    int release() noexcept { return std::exchange(fd_, -1); }
    void reset(int fd = -1) noexcept
    {
        if (fd_ >= 0)
            ::close(fd_); // no retry on EINTR: Linux has already freed the fd
        fd_ = fd;
    }

private:
    int fd_ = -1;
};

// Wrap a syscall that returns an fd: throws with errno text on failure.
inline UniqueFd check_fd(int fd, const char *what)
{
    if (fd < 0)
        throw std::system_error(errno, std::generic_category(), what);
    return UniqueFd(fd);
}

} // namespace enl
