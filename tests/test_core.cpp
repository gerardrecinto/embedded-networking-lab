// SPDX-License-Identifier: MIT
#include "enl/bounded_queue.hpp"
#include "enl/conn_fsm.hpp"
#include "enl/net.hpp"
#include "enl/netlink.hpp"

#include <atomic>
#include <cstring>
#include <fcntl.h>
#include <gtest/gtest.h>
#include <linux/rtnetlink.h>
#include <net/if.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <thread>

using namespace enl;
using namespace std::chrono_literals;

TEST(UniqueFd, ClosesOnScopeExitAndMoveTransfersOwnership)
{
    int raw[2];
    ASSERT_EQ(pipe(raw), 0);
    {
        UniqueFd a(raw[0]), b(raw[1]);
        UniqueFd c = std::move(a);
        EXPECT_FALSE(a);
        EXPECT_EQ(c.get(), raw[0]);
    }
    EXPECT_EQ(fcntl(raw[0], F_GETFD), -1);
    EXPECT_EQ(fcntl(raw[1], F_GETFD), -1);
}

TEST(Queue, ZeroCapacityThrows) { EXPECT_THROW(BoundedQueue<int>(0), std::invalid_argument); }

TEST(Queue, DropsWhenFullAndCounts)
{
    BoundedQueue<int> q(2);
    EXPECT_TRUE(q.try_push(1));
    EXPECT_TRUE(q.try_push(2));
    EXPECT_FALSE(q.try_push(3));
    EXPECT_EQ(q.dropped(), 1u);
    EXPECT_EQ(q.pop(), 1);
    EXPECT_EQ(q.pop(), 2);
}

TEST(Queue, CloseDrainsThenEndsAndWakesBlockedProducer)
{
    BoundedQueue<int> q(1);
    ASSERT_TRUE(q.push(1));
    std::thread t([&] { EXPECT_FALSE(q.push(2)); });
    std::this_thread::sleep_for(20ms);
    q.close();
    t.join();
    EXPECT_EQ(q.pop(), 1);
    EXPECT_EQ(q.pop(), std::nullopt);
}

// Under TSan this is the proof the queue is race free. Each item arrives once.
TEST(Queue, ManyProducersManyConsumers)
{
    constexpr int kThreads = 4, kEach = 5000;
    BoundedQueue<int> q(8);
    std::atomic<long long> sum{0};
    std::atomic<int> n{0};
    std::vector<std::thread> prod, cons;
    for (int i = 0; i < kThreads; ++i)
        cons.emplace_back([&] {
            while (auto v = q.pop()) {
                sum += *v;
                ++n;
            }
        });
    for (int i = 0; i < kThreads; ++i)
        prod.emplace_back([&] {
            for (int v = 1; v <= kEach; ++v)
                q.push(v);
        });
    for (auto &t : prod)
        t.join();
    q.close();
    for (auto &t : cons)
        t.join();
    EXPECT_EQ(n.load(), kThreads * kEach);
    EXPECT_EQ(sum.load(), static_cast<long long>(kThreads) * kEach * (kEach + 1) / 2);
}

TEST(Fsm, TimeoutBacksOffAndDoublesToCap)
{
    ConnFsm f({1000ms, 100ms, 300ms, 0});
    EXPECT_EQ(f.on(ConnEvent::Start), ConnState::Connecting);
    EXPECT_EQ(f.on(ConnEvent::Timeout), ConnState::Backoff);
    EXPECT_EQ(f.take_backoff(), 100ms);
    EXPECT_EQ(f.take_backoff(), 200ms);
    EXPECT_EQ(f.take_backoff(), 300ms);
    EXPECT_EQ(f.take_backoff(), 300ms);
}

TEST(Fsm, GivesUpAfterMaxAttemptsAndCanRestart)
{
    ConnFsm f({1000ms, 1ms, 1ms, 2});
    f.on(ConnEvent::Start);
    f.on(ConnEvent::ConnectError);
    f.on(ConnEvent::BackoffExpired);
    EXPECT_EQ(f.on(ConnEvent::ConnectError), ConnState::Failed);
    EXPECT_EQ(f.on(ConnEvent::BackoffExpired), ConnState::Failed);
    EXPECT_EQ(f.on(ConnEvent::Start), ConnState::Connecting);
    EXPECT_EQ(f.attempts(), 1);
}

TEST(Fsm, SuccessResetsBackoffAndLinkUpSkipsIt)
{
    ConnFsm f({1000ms, 100ms, 5000ms, 0});
    f.on(ConnEvent::Start);
    f.on(ConnEvent::ConnectOk);
    EXPECT_EQ(f.on(ConnEvent::LinkDown), ConnState::Backoff);
    f.take_backoff();
    f.take_backoff();
    EXPECT_EQ(f.on(ConnEvent::LinkUp), ConnState::Connecting);
    f.on(ConnEvent::Timeout);
    EXPECT_EQ(f.take_backoff(), 100ms);
}

TEST(Fsm, IgnoresEventsThatDoNotApply)
{
    ConnFsm f;
    EXPECT_EQ(f.on(ConnEvent::ConnectOk), ConnState::Idle);
    EXPECT_EQ(f.on(ConnEvent::LinkDown), ConnState::Idle);
}

struct Server {
    UniqueFd tcp = listen_tcp(0), udp = bind_udp(0), stop{eventfd(0, EFD_CLOEXEC)};
    std::thread t{[this] { serve_echo(tcp.get(), udp.get(), stop.get()); }};
    ~Server()
    {
        const std::uint64_t one = 1;
        EXPECT_EQ(write(stop.get(), &one, sizeof(one)), 8);
        t.join();
    }
};

static std::string roundtrip(int fd, const std::string &msg)
{
    EXPECT_EQ(send(fd, msg.data(), msg.size(), 0), static_cast<ssize_t>(msg.size()));
    std::string out;
    char buf[4096];
    pollfd p{fd, POLLIN, 0};
    while (out.size() < msg.size() && poll(&p, 1, 2000) > 0) {
        ssize_t n = recv(fd, buf, sizeof(buf), 0);
        if (n <= 0)
            break;
        out.append(buf, static_cast<std::size_t>(n));
    }
    return out;
}

TEST(Echo, TcpOverIpv4AndIpv6OnOneSocket)
{
    Server s;
    for (const char *host : {"127.0.0.1", "::1"}) {
        int err = 0;
        UniqueFd c = connect_tcp(host, local_port(s.tcp.get()), 1000ms, err);
        ASSERT_TRUE(c) << host << ": " << std::strerror(err);
        EXPECT_EQ(roundtrip(c.get(), "hello"), "hello");
    }
}

TEST(Echo, UdpDatagram)
{
    Server s;
    UniqueFd c(socket(AF_INET6, SOCK_DGRAM, 0));
    sockaddr_in6 a{};
    a.sin6_family = AF_INET6;
    a.sin6_addr = in6addr_loopback;
    a.sin6_port = htons(local_port(s.udp.get()));
    ASSERT_EQ(connect(c.get(), reinterpret_cast<sockaddr *>(&a), sizeof(a)), 0);
    EXPECT_EQ(roundtrip(c.get(), "dgram"), "dgram");
}

TEST(Connect, RefusedReportsErrno)
{
    std::uint16_t port;
    {
        UniqueFd l = listen_tcp(0);
        port = local_port(l.get());
    }
    int err = 0;
    EXPECT_FALSE(connect_tcp("127.0.0.1", port, 500ms, err));
    EXPECT_EQ(err, ECONNREFUSED);
}

static std::vector<char> link_msg(unsigned flags, const char *name)
{
    std::vector<char> b(NLMSG_SPACE(sizeof(ifinfomsg)) + RTA_SPACE(std::strlen(name) + 1), 0);
    nlmsghdr h{};
    h.nlmsg_len = static_cast<unsigned>(b.size());
    h.nlmsg_type = RTM_NEWLINK;
    std::memcpy(b.data(), &h, sizeof(h));
    ifinfomsg i{};
    i.ifi_index = 7;
    i.ifi_flags = flags;
    std::memcpy(b.data() + NLMSG_HDRLEN, &i, sizeof(i));
    rtattr a{static_cast<unsigned short>(RTA_LENGTH(std::strlen(name) + 1)), IFLA_IFNAME};
    char *at = b.data() + NLMSG_SPACE(sizeof(ifinfomsg));
    std::memcpy(at, &a, sizeof(a));
    std::memcpy(at + RTA_LENGTH(0), name, std::strlen(name) + 1);
    return b;
}

TEST(Netlink, DecodesNameAndCarrier)
{
    const auto b = link_msg(IFF_UP | 0x10000, "veth0");
    const auto ev = parse_link_events(b.data(), b.size());
    ASSERT_EQ(ev.size(), 1u);
    EXPECT_EQ(ev[0].name, "veth0");
    EXPECT_TRUE(ev[0].up);
    EXPECT_TRUE(ev[0].carrier);
}

TEST(Netlink, TruncatedOrLyingLengthsYieldNothing)
{
    auto b = link_msg(IFF_UP, "veth0");
    for (std::size_t n = 0; n < b.size(); ++n)
        EXPECT_TRUE(parse_link_events(b.data(), n).empty()) << n;
    const unsigned huge = 100000;
    std::memcpy(b.data(), &huge, sizeof(huge));
    EXPECT_TRUE(parse_link_events(b.data(), b.size()).empty());
}

TEST(Netlink, WalksSeveralMessagesAndSkipsOtherTypes)
{
    auto other = link_msg(IFF_UP, "skip0");
    nlmsghdr h{};
    std::memcpy(&h, other.data(), sizeof(h));
    h.nlmsg_type = RTM_NEWADDR;
    std::memcpy(other.data(), &h, sizeof(h));
    auto gone = link_msg(0, "veth9");
    std::memcpy(&h, gone.data(), sizeof(h));
    h.nlmsg_type = RTM_DELLINK;
    std::memcpy(gone.data(), &h, sizeof(h));
    auto buf = link_msg(IFF_UP, "veth0");
    buf.insert(buf.end(), other.begin(), other.end());
    buf.insert(buf.end(), gone.begin(), gone.end());

    const auto ev = parse_link_events(buf.data(), buf.size());
    ASSERT_EQ(ev.size(), 2u);
    EXPECT_FALSE(ev[0].removed);
    EXPECT_FALSE(ev[0].carrier);
    EXPECT_EQ(ev[1].name, "veth9");
    EXPECT_TRUE(ev[1].removed);
    EXPECT_FALSE(ev[1].up);
}

TEST(Netlink, LyingAttributeLengthLeavesNameEmpty)
{
    auto b = link_msg(IFF_UP, "veth0");
    const unsigned short huge = 4000;
    std::memcpy(b.data() + NLMSG_SPACE(sizeof(ifinfomsg)), &huge, sizeof(huge));
    const auto ev = parse_link_events(b.data(), b.size());
    ASSERT_EQ(ev.size(), 1u);
    EXPECT_TRUE(ev[0].name.empty());
}

TEST(Netlink, MonitorSocketOpensUnprivileged)
{
    EXPECT_GE(open_link_monitor().get(), 0);
}
