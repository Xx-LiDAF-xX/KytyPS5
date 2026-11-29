#include "common/abi.h"
#include "common/emulatorConfig.h"
#include "common/threads.h"
#include "kernel/fileSystem.h"
#include "libs/errno.h"
#include "libs/libs.h"
#include "libs/network.h"
#include "loader/symbolDatabase.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <thread>

namespace Libs::LibNet {
void InitNet_1_Net(Loader::SymbolDatabase *symbols);
}

namespace Libs::LibSsl {
void InitNet_1_Ssl(Loader::SymbolDatabase *symbols);
}

namespace Libs::LibNpTrophy2 {
void InitNet_1_NpTrophy2(Loader::SymbolDatabase *symbols);
}

namespace Libs::LibNpUtility {
void InitNet_1_NpUtility(Loader::SymbolDatabase *symbols);
}

namespace Libs::LibNpWebApi2 {
void InitNet_1_NpWebApi2(Loader::SymbolDatabase *symbols);
}

namespace Libs::LibNpManager {
void InitNet_1_NpManager(Loader::SymbolDatabase *symbols);
}

namespace Libs::LibNpCommerce {
void InitNet_1_NpCommerce(Loader::SymbolDatabase *symbols);
}

namespace Libs::LibJson2 {
void InitNet_1_Json2(Loader::SymbolDatabase *symbols);
}

namespace Libs {
void InitDialog_1(Loader::SymbolDatabase *symbols);
void InitAgcDriver_1(Loader::SymbolDatabase *symbols);
void InitLibKernel_1(Loader::SymbolDatabase *symbols);
}

namespace {

namespace Network = Libs::Network;
using Network::Net::NetResolverInfo;

using StartNtoa = int(KYTY_SYSV_ABI *)(int, const char *, uint32_t *, int, int,
                                       int);
using StartNtoaMultipleRecords = int(KYTY_SYSV_ABI *)(int, const char *,
                                                      NetResolverInfo *, int,
                                                      int, int);
using SslGetMemoryPoolStats =
    int(KYTY_SYSV_ABI *)(int, Network::Net::NetMemoryPoolStats *);

class NetResolverTest : public testing::Test {
protected:
  void SetUp() override {
    Libs::LibNet::InitNet_1_Net(&symbols);
    ntoa = Function<StartNtoa>("Nd91WaWmG2w");
    multiple = Function<StartNtoaMultipleRecords>("RCCY01Xd+58");
    ASSERT_NE(ntoa, nullptr);
    ASSERT_NE(multiple, nullptr);
    Network::Initialize();
    rid = Network::Net::NetResolverCreate(
        "resolver", Network::Net::NetPoolCreate("net", 0x10000, 0), 0);
    ASSERT_GE(rid, 0);
  }

  void TearDown() override { Network::Shutdown(); }

  template <typename T> T Function(const char *nid) const {
    const auto *record = symbols.FindByNid(nid, Loader::SymbolType::Func);
    return record != nullptr ? reinterpret_cast<T>(record->vaddr) : nullptr;
  }

  Loader::SymbolDatabase symbols;
  StartNtoa ntoa = nullptr;
  StartNtoaMultipleRecords multiple = nullptr;
  int rid = -1;
};

TEST_F(NetResolverTest, MultipleRecordsStoresAddressLiteral) {
  NetResolverInfo info;
  std::memset(&info, 0xff, sizeof(info));
  ASSERT_EQ(multiple(rid, "10.1.2.3", &info, 0, 0, 0), 0);

  NetResolverInfo expected{};
  expected.addrs[0].addr = 0x0302010au;
  expected.addrs[0].af = 2;
  expected.records = 1;
  expected.dns4records = 1;
  EXPECT_EQ(std::memcmp(&info, &expected, sizeof(info)), 0);
}

TEST_F(NetResolverTest, MultipleRecordsResolvesHostName) {
  NetResolverInfo info{};
  ASSERT_EQ(multiple(rid, "localhost", &info, 0, 0, 0), 0);
  ASSERT_GE(info.records, 1);
  EXPECT_LE(info.records, 10);
  EXPECT_GE(info.dns4records, info.records);
  EXPECT_EQ(info.addrs[0].addr, 0x0100007fu);
  for (int i = 0; i < info.records; i++) {
    EXPECT_EQ(info.addrs[i].af, 2);
  }
}

TEST_F(NetResolverTest, MultipleRecordsRejectsBadArguments) {
  NetResolverInfo info{};
  EXPECT_EQ(multiple(rid, "10.1.2.3", nullptr, 0, 0, 0),
            Network::NET_ERROR_EINVAL);
  EXPECT_EQ(multiple(rid, nullptr, &info, 0, 0, 0), Network::NET_ERROR_EINVAL);
  EXPECT_EQ(multiple(rid + 1, "10.1.2.3", &info, 0, 0, 0),
            Network::NET_ERROR_EBADF);
}

TEST_F(NetResolverTest, NtoaStoresFirstAddress) {
  uint32_t addr = 0;
  ASSERT_EQ(ntoa(rid, "10.1.2.3", &addr, 0, 0, 0), 0);
  EXPECT_EQ(addr, 0x0302010au);
  ASSERT_EQ(ntoa(rid, "localhost", &addr, 0, 0, 0), 0);
  EXPECT_EQ(addr, 0x0100007fu);
}

TEST_F(NetResolverTest, BooleanSocketOptions) {
  const auto check = [](int family, int level, int option) {
    const int s = Network::Net::Socket(family, 1, 6);
    ASSERT_GE(s, 0);
    for (const int enabled : {1, 0}) {
      EXPECT_EQ(Network::Net::Setsockopt(s, level, option, &enabled, sizeof(enabled)), 0);
      int value = -1;
      uint32_t length = sizeof(value);
      EXPECT_EQ(Network::Net::Getsockopt(s, level, option, &value, &length), 0);
      EXPECT_EQ(value != 0, enabled != 0);
    }
    EXPECT_EQ(Network::Net::SocketClose(s), 0);
  };
  check(2, 0xffff, 0x4); // SO_REUSEADDR
  check(28, 41, 27);     // IPV6_V6ONLY
}

TEST_F(NetResolverTest, SslMemoryPoolStatsReportInitPoolSize) {
  Libs::LibSsl::InitNet_1_Ssl(&symbols);
  const auto get_stats = Function<SslGetMemoryPoolStats>("-PoIzr3PEk0");
  ASSERT_NE(get_stats, nullptr);
  const int ssl = Network::Ssl::SslInit(0x24000);
  Network::Net::NetMemoryPoolStats stats;
  std::memset(&stats, 0xff, sizeof(stats));
  ASSERT_EQ(get_stats(ssl, &stats), 0);
  EXPECT_EQ(stats.pool_size, 0x24000u);
  EXPECT_EQ(stats.max_inuse_size, 0u);
  EXPECT_EQ(stats.current_inuse_size, 0u);
  EXPECT_EQ(stats.reserved, 0);
  ASSERT_EQ(Network::Ssl::SslTerm(ssl), 0);
  EXPECT_EQ(get_stats(ssl, nullptr), Network::SSL_ERROR_INVALID_VALUE);
  EXPECT_EQ(get_stats(ssl, &stats), Network::SSL_ERROR_INVALID_ID);
  EXPECT_EQ(stats.pool_size, 0u);
}

TEST_F(NetResolverTest, AtonValidatesArgumentsAndResolvesLoopback) {
  using StartAton = int(KYTY_SYSV_ABI *)(int, const void *, char *, int, int,
                                         int, int);
  const auto aton = Function<StartAton>("Apb4YDxKsRI");
  ASSERT_NE(aton, nullptr);

  const uint32_t loopback = 0x0100007fu; // 127.0.0.1 in network byte order.
  char hostname[256]{};
  EXPECT_EQ(aton(rid, nullptr, hostname, sizeof(hostname), 0, 0, 0),
            Network::NET_ERROR_EINVAL);
  EXPECT_EQ(aton(rid, &loopback, nullptr, sizeof(hostname), 0, 0, 0),
            Network::NET_ERROR_EINVAL);
  EXPECT_EQ(aton(rid, &loopback, hostname, 0, 0, 0, 0),
            Network::NET_ERROR_EINVAL);
  EXPECT_EQ(aton(rid + 1, &loopback, hostname, sizeof(hostname), 0, 0, 0),
            Network::NET_ERROR_EBADF);

  const int result = aton(rid, &loopback, hostname, sizeof(hostname), 0, 0, 0);
  if (result == 0) {
    EXPECT_NE(hostname[0], '\0');
    EXPECT_EQ(aton(rid, &loopback, hostname, 1, 0, 0, 0),
              Network::NET_ERROR_RESOLVER_ENOSPACE);
  } else {
    EXPECT_EQ(result, Network::NET_ERROR_RESOLVER_ENOHOST);
  }
}

TEST_F(NetResolverTest, GetpeernameReportsConnectedPeer) {
  using GetpeernameFn = int(KYTY_SYSV_ABI *)(int, void *, uint32_t *);
  const auto getpeername = Function<GetpeernameFn>("TCkRD0DWNLg");
  ASSERT_NE(getpeername, nullptr);

  const int server = Network::Net::Socket(2, 1, 6);
  const int client = Network::Net::Socket(2, 1, 6);
  ASSERT_GE(server, 0);
  ASSERT_GE(client, 0);

  uint8_t addr[16]{};
  uint32_t addrlen = sizeof(addr);
  EXPECT_EQ(getpeername(client, addr, &addrlen), Network::NET_ERROR_ENOTCONN);

  addr[0] = 16;
  addr[1] = 2;
  addr[4] = 127;
  addr[7] = 1;
  ASSERT_EQ(Network::Net::Bind(server, addr, sizeof(addr)), 0);
  ASSERT_EQ(Network::Net::Listen(server, 1), 0);

  uint8_t bound[16]{};
  uint32_t bound_len = sizeof(bound);
  ASSERT_EQ(Network::Net::Getsockname(server, bound, &bound_len), 0);
  ASSERT_EQ(Network::Net::Connect(client, bound, bound_len), 0);

  uint8_t peer[16]{};
  uint32_t peer_len = sizeof(peer);
  ASSERT_EQ(getpeername(client, peer, &peer_len), 0);
  EXPECT_EQ(peer_len, 16u);
  EXPECT_EQ(peer[1], 2);
  EXPECT_EQ(std::memcmp(peer + 2, bound + 2, 6), 0);

  EXPECT_EQ(Network::Net::SocketClose(client), 0);
  EXPECT_EQ(Network::Net::SocketClose(server), 0);

  Libs::LibNpTrophy2::InitNet_1_NpTrophy2(&symbols);
  using UnregisterCallbackFn = int(KYTY_SYSV_ABI *)();
  const auto unregister_cb = Function<UnregisterCallbackFn>("wVqxM58sIKs");
  ASSERT_NE(unregister_cb, nullptr);
  EXPECT_EQ(unregister_cb(), 0);
}

TEST_F(NetResolverTest, EpollAbortAndSocketAbortInterruptAndValidate) {
  using EpollAbortFn = int(KYTY_SYSV_ABI *)(int, int);
  using EpollWaitFn =
      int(KYTY_SYSV_ABI *)(int, Network::Net::NetEpollEvent *, int, int);
  using SocketAbortFn = int(KYTY_SYSV_ABI *)(int, int);
  const auto epoll_abort = Function<EpollAbortFn>("w21YgGGNtBk");
  const auto epoll_wait = Function<EpollWaitFn>("drjIbDbA7UQ");
  const auto socket_abort = Function<SocketAbortFn>("zJGf8xjFnQE");
  ASSERT_NE(epoll_abort, nullptr);
  ASSERT_NE(epoll_wait, nullptr);
  ASSERT_NE(socket_abort, nullptr);

  EXPECT_EQ(epoll_abort(-1, 0), Network::NET_ERROR_EBADF);
  const int eid = Network::Net::EpollCreate("poll", 0);
  ASSERT_GE(eid, 0);
  EXPECT_EQ(epoll_abort(eid, 0x2), Network::NET_ERROR_EINVAL);

  // Preserved abort wakes the next EpollWait with EINTR once.
  ASSERT_EQ(epoll_abort(eid, 0x1), 0);
  Network::Net::NetEpollEvent ev{};
  EXPECT_EQ(epoll_wait(eid, &ev, 1, 0), Network::NET_ERROR_EINTR);
  EXPECT_EQ(epoll_wait(eid, &ev, 1, 0), 0);

  // Concurrent abort wakes a blocked EpollWait on a registered UDP socket.
  const int udp = Network::Net::Socket(2, 2, 17);
  ASSERT_GE(udp, 0);
  Network::Net::NetEpollEvent reg{};
  reg.events = 0x1;
  ASSERT_EQ(Network::Net::EpollControl(eid, 1, udp, &reg), 0);

  int wait_result = 0;
  std::thread waiter([&] { wait_result = epoll_wait(eid, &ev, 1, 5'000'000); });
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  EXPECT_EQ(epoll_abort(eid, 0), 0);
  waiter.join();
  EXPECT_EQ(wait_result, Network::NET_ERROR_EINTR);

  EXPECT_EQ(socket_abort(-1, 0), Network::NET_ERROR_EBADF);
  EXPECT_EQ(socket_abort(udp, 0x8), Network::NET_ERROR_EINVAL);
  EXPECT_EQ(socket_abort(udp, 0), 0);

  EXPECT_EQ(Network::Net::SocketClose(udp), 0);
  EXPECT_EQ(Network::Net::EpollDestroy(eid), 0);
}

TEST_F(NetResolverTest, NpUtilityBandwidthTestLifecycle) {
  Config::Initialize();
  Libs::LibNpUtility::InitNet_1_NpUtility(&symbols);

  struct InitParam {
    size_t size;
    int32_t thread_priority;
    int32_t padding;
    uint64_t cpu_affinity_mask;
    uint8_t reserved[32];
  };
  struct BandwidthResult {
    double upload_bps;
    double download_bps;
    int32_t result;
    char padding[36];
  };

  using StartDirFn = int(KYTY_SYSV_ABI *)(const InitParam *, uint32_t);
  using StartBothFn = int(KYTY_SYSV_ABI *)(const InitParam *);
  using GetStatusFn = int(KYTY_SYSV_ABI *)(int, int32_t *);
  using AbortFn = int(KYTY_SYSV_ABI *)(int);
  using ShutdownFn = int(KYTY_SYSV_ABI *)(int, BandwidthResult *);

  const auto start_dl = Function<StartDirFn>("hqzi1IHdQQQ");
  const auto start_ul = Function<StartDirFn>("mA0zsbqm+kA");
  const auto start_both = Function<StartBothFn>("jktww3yJXnc");
  const auto get_status = Function<GetStatusFn>("BYIZGKm6bO4");
  const auto abort_fn = Function<AbortFn>("kvdMF48mB3Y");
  const auto shutdown_fn = Function<ShutdownFn>("pLr1fEQS1z8");
  ASSERT_NE(start_dl, nullptr);
  ASSERT_NE(start_ul, nullptr);
  ASSERT_NE(start_both, nullptr);
  ASSERT_NE(get_status, nullptr);
  ASSERT_NE(abort_fn, nullptr);
  ASSERT_NE(shutdown_fn, nullptr);

  InitParam param{};
  param.size = sizeof(param);
  param.thread_priority = 700;
  param.cpu_affinity_mask = 0x1fff;

  // Offline mode returns network-not-available immediately.
  Config::ConfigOptions opts{};
  opts.network_connected = false;
  Config::Load(opts);
  EXPECT_LT(start_dl(&param, 10'000'000), 0);

  // Online mode completes download and upload bandwidth measurements cleanly.
  opts.network_connected = true;
  opts.psn_emulation_enabled = true;
  Config::Load(opts);

  EXPECT_LT(start_dl(nullptr, 10'000'000), 0);
  const int dl_ctx = start_dl(&param, 10'000'000);
  ASSERT_GT(dl_ctx, 0);
  int32_t status = -1;
  ASSERT_EQ(get_status(dl_ctx, &status), 0);
  EXPECT_EQ(status, 2);
  BandwidthResult res{};
  ASSERT_EQ(shutdown_fn(dl_ctx, &res), 0);
  EXPECT_GT(res.download_bps, 0.0);
  EXPECT_EQ(res.upload_bps, 0.0);
  EXPECT_EQ(res.result, 0);
  EXPECT_LT(get_status(dl_ctx, &status), 0);

  const int ul_ctx = start_ul(&param, 10'000'000);
  ASSERT_GT(ul_ctx, 0);
  ASSERT_EQ(shutdown_fn(ul_ctx, &res), 0);
  EXPECT_GT(res.upload_bps, 0.0);
  EXPECT_EQ(res.download_bps, 0.0);

  const int both_ctx = start_both(&param);
  ASSERT_GT(both_ctx, 0);
  ASSERT_EQ(abort_fn(both_ctx), 0);
  ASSERT_EQ(shutdown_fn(both_ctx, &res), 0);
  EXPECT_LT(res.result, 0);

  Config::Shutdown();
}

TEST_F(NetResolverTest, NpWebApi2PushContextJson2UIntegerAndSslClose) {
  Libs::LibNpWebApi2::InitNet_1_NpWebApi2(&symbols);
  Libs::LibJson2::InitNet_1_Json2(&symbols);
  Libs::LibSsl::InitNet_1_Ssl(&symbols);
  Libs::LibNpCommerce::InitNet_1_NpCommerce(&symbols);
  Libs::LibNpManager::InitNet_1_NpManager(&symbols);
  Libs::InitAgcDriver_1(&symbols);

  struct PushContextId {
    char uuid[37];
  };
  using CreatePushCtxFn = int(KYTY_SYSV_ABI *)(int, PushContextId *);
  using StartPushCtxFn = int(KYTY_SYSV_ABI *)(int, const PushContextId *);
  using RegPushCtxCbFn = int(KYTY_SYSV_ABI *)(int, int, void *, void *);
  using UnregPushCtxCbFn = int(KYTY_SYSV_ABI *)(int, int);
  using DelPushCtxFn = int(KYTY_SYSV_ABI *)(int, const void *);

  const auto create_ctx = Function<CreatePushCtxFn>("NNVf18SlbT8");
  const auto start_ctx = Function<StartPushCtxFn>("AAj9X+4aGYA");
  const auto reg_cb = Function<RegPushCtxCbFn>("lxtHJMwBsaU");
  const auto unreg_cb = Function<UnregPushCtxCbFn>("PmyrbbJSFz0");
  const auto del_ctx = Function<DelPushCtxFn>("QafxeZM3WK4");
  ASSERT_NE(create_ctx, nullptr);
  ASSERT_NE(start_ctx, nullptr);
  ASSERT_NE(reg_cb, nullptr);
  ASSERT_NE(unreg_cb, nullptr);
  ASSERT_NE(del_ctx, nullptr);

  int dummy_cb = 0;
  const int cb_id = reg_cb(1001, 1, &dummy_cb, nullptr);
  EXPECT_GE(cb_id, 1);
  PushContextId ctx_id{};
  ASSERT_EQ(create_ctx(1001, &ctx_id), 0);
  EXPECT_EQ(std::strlen(ctx_id.uuid), 36u);
  EXPECT_EQ(start_ctx(1001, &ctx_id), 0);
  EXPECT_EQ(unreg_cb(1001, cb_id), 0);
  EXPECT_EQ(del_ctx(1001, &ctx_id), 0);

  // Json2::Value::getUInteger
  alignas(8) uint8_t json_val[32]{};
  using CtorFn = void *(KYTY_SYSV_ABI *)(void *);
  using SetUIntFn = int(KYTY_SYSV_ABI *)(void *, uint64_t);
  using GetUIntFn = const uint64_t *(KYTY_SYSV_ABI *)(const void *);
  const auto val_ctor = Function<CtorFn>("qBMjqyBn3OM");
  const auto set_uint = Function<SetUIntFn>("SIe1ZmW7e7s");
  const auto get_uint = Function<GetUIntFn>("sn4HNCtNRzY");
  ASSERT_NE(val_ctor, nullptr);
  ASSERT_NE(set_uint, nullptr);
  ASSERT_NE(get_uint, nullptr);

  val_ctor(json_val);
  EXPECT_EQ(*get_uint(nullptr), 0u);
  EXPECT_EQ(*get_uint(json_val), 0u);
  ASSERT_EQ(set_uint(json_val, 0x123456789abcdef0ull), 0);
  EXPECT_EQ(*get_uint(json_val), 0x123456789abcdef0ull);

  // SslClose, NpCommerce PS Store icon, NpNotifyPremiumFeature, and SDK 1.00 Agc alias
  using SslCloseFn = int(KYTY_SYSV_ABI *)(int);
  using ShowIconFn = int(KYTY_SYSV_ABI *)(int);
  using HideIconFn = int(KYTY_SYSV_ABI *)();
  const auto ssl_close = Function<SslCloseFn>("viRXSHZYd0c");
  const auto show_icon = Function<ShowIconFn>("DHmwsa6S8Tc");
  const auto hide_icon = Function<HideIconFn>("dsqCVsNM0Zg");
  ASSERT_NE(ssl_close, nullptr);
  ASSERT_NE(show_icon, nullptr);
  ASSERT_NE(hide_icon, nullptr);
  EXPECT_LT(ssl_close(0), 0);
  EXPECT_EQ(ssl_close(1), 0);
  EXPECT_LT(show_icon(3), 0);
  EXPECT_EQ(show_icon(0), 0);
  EXPECT_EQ(hide_icon(), 0);
  EXPECT_NE(symbols.FindByNid("xb8VgcXQhvI", Loader::SymbolType::Func), nullptr);
}

TEST_F(NetResolverTest, DialogStateMachinesAndKernelUtimes) {
  Libs::InitDialog_1(&symbols);
  Libs::InitLibKernel_1(&symbols);

  using InitPtrFn = int(KYTY_SYSV_ABI *)(const void *);
  using InitVoidFn = int(KYTY_SYSV_ABI *)();
  using OpenFn = int(KYTY_SYSV_ABI *)(const void *);
  using StatusFn = int(KYTY_SYSV_ABI *)();
  using TermFn = int(KYTY_SYSV_ABI *)();

  struct InvResult {
    uint32_t version;
    int32_t result;
    uint8_t reserved[32];
  };
  struct SizedResult {
    uint64_t size;
    int32_t result;
    uint8_t reserved[60];
  };
  using InvResultFn = int(KYTY_SYSV_ABI *)(InvResult *);
  using SizedResultFn = int(KYTY_SYSV_ABI *)(SizedResult *);

  uint64_t dummy_param = 1;
  InvResult inv_res{};
  ASSERT_EQ(Function<InitPtrFn>("JDwx3Bl4bB4")(&dummy_param), 0);
  ASSERT_EQ(Function<OpenFn>("rKPTlHwGa4k")(&dummy_param), 0);
  EXPECT_EQ(Function<StatusFn>("kFhuwHrIUqs")(), 3);
  ASSERT_EQ(Function<InvResultFn>("AhqlQ8cngrk")(&inv_res), 0);
  EXPECT_EQ(inv_res.result, 1);
  EXPECT_EQ(Function<TermFn>("gDm5a6GSE94")(), 0);

  SizedResult g2p_res{};
  ASSERT_EQ(Function<InitVoidFn>("SWRH9B4oil8")(), 0);
  ASSERT_EQ(Function<OpenFn>("biwS5HG-DBY")(&dummy_param), 0);
  EXPECT_EQ(Function<StatusFn>("tkRwnzG4Tus")(), 3);
  ASSERT_EQ(Function<SizedResultFn>("vpA-xXvhfeY")(&g2p_res), 0);
  EXPECT_EQ(g2p_res.result, 1);
  EXPECT_EQ(Function<TermFn>("jdhjw0pRmyQ")(), 0);

  SizedResult rev_res{};
  ASSERT_EQ(Function<InitVoidFn>("UtXl-tmi7iw")(), 0);
  ASSERT_EQ(Function<OpenFn>("CtygVRCL+bA")(&dummy_param), 0);
  EXPECT_EQ(Function<StatusFn>("4J5F23VgTjY")(), 3);
  ASSERT_EQ(Function<SizedResultFn>("VuKbx6zlEG4")(&rev_res), 0);
  EXPECT_EQ(rev_res.result, 1);
  EXPECT_EQ(Function<TermFn>("RmJKkzZFNFA")(), 0);

  // KernelUtimes
  Common::InitializeThreads();
  namespace FS = Libs::LibKernel::FileSystem;
  FS::Initialize();
  const auto temp_dir =
      std::filesystem::temp_directory_path() / "kyty_utimes_test";
  std::filesystem::create_directories(temp_dir);
  const auto host_file = temp_dir / "sample.bin";
  {
    std::ofstream out(host_file, std::ios::binary);
    out << "test";
  }
  FS::Mount(temp_dir, "/utimes_rw", false);
  FS::Mount(temp_dir, "/utimes_ro", true);

  using UtimesFn =
      int(KYTY_SYSV_ABI *)(const char *, const Libs::LibKernel::KernelTimeval *);
  const auto utimes_fn = Function<UtimesFn>("0Cq8ipKr9n0");
  ASSERT_NE(utimes_fn, nullptr);
  EXPECT_EQ(utimes_fn(nullptr, nullptr), Libs::LibKernel::KERNEL_ERROR_EFAULT);
  EXPECT_EQ(utimes_fn("/utimes_rw/missing.bin", nullptr),
            Libs::LibKernel::KERNEL_ERROR_ENOENT);
  EXPECT_EQ(utimes_fn("/utimes_ro/sample.bin", nullptr),
            Libs::LibKernel::KERNEL_ERROR_EROFS);

  Libs::LibKernel::KernelTimeval bad_times[2]{{1700000000, 0},
                                              {1700000000, 1'000'000}};
  EXPECT_EQ(utimes_fn("/utimes_rw/sample.bin", bad_times),
            Libs::LibKernel::KERNEL_ERROR_EINVAL);

  Libs::LibKernel::KernelTimeval good_times[2]{{1700000000, 0},
                                               {1700000123, 450000}};
  EXPECT_EQ(utimes_fn("/utimes_rw/sample.bin", good_times), 0);

  FS::Shutdown();
  std::error_code ec;
  std::filesystem::remove_all(temp_dir, ec);
}

} // namespace

int main(int argc, char **argv) {
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
