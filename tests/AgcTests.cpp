#include "graphics/guest_gpu/command_processor/pm4Dispatch.h"
#include "graphics/shader/shader.h"
#include "libs/agc.h"
#include "loader/symbolDatabase.h"

#include <gtest/gtest.h>

#include <array>
#include <tuple>

namespace Libs {
void InitAgcDriver_1(Loader::SymbolDatabase*);
}

namespace {

using namespace Libs::Graphics;

// A command buffer over a fixed packet array, laid out as titles pass it.
template <size_t N>
struct Packet {
	struct Layout {
		uint32_t* bottom;
		uint32_t* top;
		uint32_t* cursor_up;
		uint32_t* cursor_down;
		void*     callback;
		void*     user_data;
		uint32_t  reserved_dw;
	};

	Agc::CommandBuffer* Buf() { return reinterpret_cast<Agc::CommandBuffer*>(&layout); }

	std::array<uint32_t, N> dw {};
	Layout layout {dw.data(), dw.data() + N, dw.data(), dw.data() + N};
};

TEST(Agc, AcquireMemWritesBackInvalidatedGl2) {
	for (const auto [gcr, expected]: {std::pair {0x4123u, 0xc123u}, std::pair {0x0123u, 0x0123u}}) {
		Packet<8> dcb;
		Agc::AgcDcbAcquireMem(dcb.Buf(), 0, 0, gcr, nullptr, 0, 0);
		EXPECT_EQ(dcb.dw[7], expected);
	}
}

TEST(Agc, AcquireMemSetEnginePatchesOnlyEngineBit) {
	Loader::SymbolDatabase symbols;
	Libs::InitAgcDriver_1(&symbols);
	const auto* symbol = symbols.Find({"W0WEyog0f74", "Agc", "Agc", Loader::SymbolType::Func});
	ASSERT_NE(symbol, nullptr);
	using SetEngine = int(KYTY_SYSV_ABI*)(uint32_t*, uint8_t);
	const auto set_engine = reinterpret_cast<SetEngine>(symbol->vaddr);

	Packet<8> dcb;
	auto* cmd = Agc::AgcDcbAcquireMem(dcb.Buf(), 1, 0x40u, 0x100u, nullptr, 0, 400);
	auto expected = dcb.dw;
	for (uint8_t engine: {0, 1}) {
		expected[1] = 0x40u | (uint32_t{engine} << 31u);
		EXPECT_EQ(set_engine(cmd, engine), 0);
		EXPECT_EQ(dcb.dw, expected);
	}
	expected[0] = cmd[0] = 0xc0005900u; // REWIND
	EXPECT_EQ(set_engine(cmd, 0), static_cast<int>(0x8a6c000cu));
	EXPECT_EQ(dcb.dw, expected);
}

TEST(Agc, FixedPacketSizeExportsReturnBytes) {
	Loader::SymbolDatabase symbols;
	Libs::InitAgcDriver_1(&symbols);
	using GetSize = uint64_t(KYTY_SYSV_ABI*)();
	for (const auto [nid, bytes]: {std::pair {"da1Sm8-QDoU", 36u}, std::pair {"oz6zQq1JwCE", 36u},
	                               std::pair {"Y-5vneiBtzk", 8u}, std::pair {"0ZOG0jc9nRg", 8u},
	                               std::pair {"QIXCsbipds0", 8u}, std::pair {"+u6dKSLWM2o", 8u},
	                               std::pair {"hcIxS8pmXF4", 44u}, std::pair {"1tB0xkLNjcw", 44u},
	                               std::pair {"M0ttm8h7SKA", 28u}, std::pair {"PxKWV2fVAps", 16u},
	                               std::pair {"QhPDD513V0w", 12u}, std::pair {"aP1Ki9G3++4", 12u},
	                               std::pair {"ca4KPvp0qLQ", 12u}, std::pair {"j4emHHndCPY", 12u},
	                               std::pair {"mljzuGDZRQ4", 8u}, std::pair {"mStuvI0zOtc", 20u},
	                               std::pair {"pYoKs3lPy88", 64u}, std::pair {"r98I08t+LOg", 64u},
	                               std::pair {"rUuVjyR+Rd4", 20u}, std::pair {"KjPeVduz6jU", 20u},
	                               std::pair {"eCjKaqeeQ5s", 20u}}) {
		const auto* symbol = symbols.Find({nid, "Agc", "Agc", Loader::SymbolType::Func});
		ASSERT_NE(symbol, nullptr) << nid;
		EXPECT_EQ(reinterpret_cast<GetSize>(symbol->vaddr)(), bytes) << nid;
	}
}

TEST(Agc, PrimeUtcl2WritesPacketTheCpSkips) {
	Loader::SymbolDatabase symbols;
	Libs::InitAgcDriver_1(&symbols);
	using PrimeUtcl2    = uint32_t*(KYTY_SYSV_ABI*)(Agc::CommandBuffer*, uint8_t, uint8_t,
	                                                const volatile void*, uint32_t);
	const auto* address = reinterpret_cast<const volatile void*>(0x123456789abcull);
	for (const auto [nid, mode, word1]:
	     {std::tuple {"jt3pl7EN17o", 0xffu, 0x4000000au}, std::tuple {"szG7hz2yEhA", 0x2u, 0x2u}}) {
		const auto* symbol = symbols.Find({nid, "Agc", "Agc", Loader::SymbolType::Func});
		ASSERT_NE(symbol, nullptr) << nid;
		Packet<5> cb;
		EXPECT_EQ(
		    reinterpret_cast<PrimeUtcl2>(symbol->vaddr)(cb.Buf(), 0xfa, mode, address, 0xffffffffu),
		    cb.dw.data())
		    << nid;
		EXPECT_EQ(cb.dw, (std::array {0xc0035d00u, word1, 0x56788000u, 0x1234u, 0x3fffu})) << nid;
	}
	EXPECT_EQ(g_cp_op_func[Pm4::IT_PRIME_UTCL2], &CpOpNop);
	EXPECT_TRUE(g_cp_op_keeps_draw_window[Pm4::IT_PRIME_UTCL2]);
}

TEST(Agc, AcquireMemDbFlushIsGlobal) {
	const auto* base = reinterpret_cast<const volatile void*>(0x12345600);
	for (const auto [gcr, expected]: {std::pair {0x910au, 0x8101u}, std::pair {0x500bu, 0xc001u},
	                                  std::pair {0x1108u, 0x0100u}}) {
		Packet<8> dcb;
		Agc::AgcDcbAcquireMem(dcb.Buf(), 1, 0x04000040u, gcr, base, 0x100, 400);
		EXPECT_EQ(dcb.dw, (std::array<uint32_t, 8> {0xc0065800u, 0x84004040u, 0xfffffffeu, 0xffu, 1u,
		                                            0u, 0x19u, expected}));
	}
}

TEST(Agc, SetIndexCountWritesZeroAsOne) {
	for (const auto [count, expected]: {std::pair {0u, 1u}, std::pair {5u, 5u}}) {
		Packet<2> dcb;
		Agc::AgcDcbSetIndexCount(dcb.Buf(), count);
		EXPECT_EQ(dcb.dw, (std::array<uint32_t, 2> {0xc0001300u, expected}));
	}
}

TEST(Agc, CondExecWritesAnyArguments) {
	Packet<5> null_large;
	EXPECT_EQ(Agc::AgcDcbCondExec(null_large.Buf(), nullptr, 0x4005u), null_large.dw.data());
	EXPECT_EQ(null_large.dw, (std::array<uint32_t, 5> {0xc0032200u, 0u, 0u, 0u, 5u}));
	Packet<5> unaligned;
	Agc::AgcDcbCondExec(unaligned.Buf(), reinterpret_cast<const volatile uint32_t*>(0x1234561002ull), 7u);
	EXPECT_EQ(unaligned.dw, (std::array<uint32_t, 5> {0xc0032200u, 0x34561000u, 0x12u, 0u, 7u}));
}

TEST(Agc, CondExecPatchesWrapWithoutArgumentChecks) {
	std::array<uint32_t, 5> cmd {0xc0032200u, ~0u, ~0u, 0u, 0xffffc000u};
	const auto at = [&cmd](uintptr_t dwords) {
		return reinterpret_cast<const volatile uint32_t*>(reinterpret_cast<uintptr_t>(cmd.data()) + dwords * 4u);
	};
	const auto*    unaligned = reinterpret_cast<const volatile uint32_t*>(0x1234561002ull);
	constexpr auto invalid   = static_cast<int>(0x8a6c000cu);
	EXPECT_EQ(Agc::AgcCondExecPatchSetEnd(cmd.data(), at(3)), 0);
	EXPECT_EQ(cmd[4], 0xffffc000u | 0x3ffeu);
	EXPECT_EQ(Agc::AgcCondExecPatchSetEnd(cmd.data(), at(5 + 0x4001)), 0);
	EXPECT_EQ(cmd[4], 0xffffc000u | 1u);
	EXPECT_EQ(Agc::AgcCondExecPatchSetCommandAddress(cmd.data(), nullptr), 0);
	EXPECT_EQ((std::array {cmd[1], cmd[2]}), (std::array {3u, 0u}));
	EXPECT_EQ(Agc::AgcCondExecPatchSetCommandAddress(cmd.data(), unaligned), 0);
	EXPECT_EQ((std::array {cmd[1], cmd[2]}), (std::array {0x34561003u, 0x12u}));

	cmd[0] = 0xc0031000u;
	EXPECT_EQ(Agc::AgcCondExecPatchSetEnd(cmd.data(), at(9)), invalid);
	EXPECT_EQ(Agc::AgcCondExecPatchSetCommandAddress(cmd.data(), at(9)), invalid);
	EXPECT_EQ(cmd, (std::array<uint32_t, 5> {0xc0031000u, 0x34561003u, 0x12u, 0u, 0xffffc001u}));
}

TEST(Agc, EqAccessorsDecodeEventData) {
	const Libs::LibKernel::EventQueue::KernelEvent ev {
	    .filter = Libs::LibKernel::EventQueue::KERNEL_EVFILT_GRAPHICS, .data = 0x7654321ll << 16 | 0x21};
	EXPECT_EQ(AgcDriver::AgcDriverGetEqEventType(&ev), 0x43210021);
	EXPECT_EQ(AgcDriver::AgcDriverGetEqContextId(&ev), 0x7654321u);
}

TEST(Agc, BranchLeavesNullTargetSlotsZero) {
	const auto* then_target = reinterpret_cast<const volatile uint32_t*>(0x1234567898ull);
	Packet<14> dcb;
	Agc::AgcCbBranch(dcb.Buf(), 1, 3, nullptr, 0, 0, 1, then_target, 0x10u, 2, nullptr, 0x20u);
	EXPECT_EQ(dcb.dw, (std::array<uint32_t, 14> {0xc00c3f00u, 0x301u, 0u, 0u, 0u, 0u, 0u, 0u,
	                                             0x34567898u, 0x12u, 0x10000010u, 0u, 0u, 0u}));
}

TEST(Agc, SetShRegistersDirectSizeIsTwelveBytesPerRegister) {
	Loader::SymbolDatabase symbols;
	Libs::InitAgcDriver_1(&symbols);
	using GetSize      = uint32_t(KYTY_SYSV_ABI*)(uint32_t);
	const auto* symbol = symbols.Find({"yUBESvCCJ4I", "Agc", "Agc", Loader::SymbolType::Func});
	ASSERT_NE(symbol, nullptr);
	const auto get_size = reinterpret_cast<GetSize>(symbol->vaddr);
	for (const auto [count, bytes]: {std::pair {0u, 0u}, std::pair {1u, 12u},
	                                 std::pair {0x15555556u, 8u},
	                                 std::pair {0xffffffffu, 0xfffffff4u}}) {
		EXPECT_EQ(get_size(count), bytes) << count;
	}
}

TEST(Agc, SetShRegistersDirectSizeCoversTheWriter) {
	// No offset is its predecessor + 1, so every register takes its own three-dword packet.
	const std::array<ShaderRegister, 4> scattered {
	    {{0x12u, 1u}, {0x11u, 2u}, {0x20u, 3u}, {0xffffu, 4u}}};
	Packet<12> packet;
	Agc::AgcCbSetShRegistersDirect(packet.Buf(), scattered.data(), scattered.size());
	const auto bytes = static_cast<uint32_t>(packet.layout.cursor_up - packet.dw.data()) * 4u;
	EXPECT_EQ(bytes, Agc::AgcCbSetShRegistersDirectGetSize(scattered.size()));
}

TEST(Agc, DebugRaiseExceptionFails) {
	EXPECT_EQ(Agc::AgcDebugRaiseException(0), static_cast<int>(0x8a6d0003u));
}

TEST(Agc, AgrSubmitFailsWithoutSubmitting) {
	EXPECT_EQ(AgcDriver::AgcDriverAgrSubmit(), static_cast<int>(0x8a6d0003u));
	Loader::SymbolDatabase symbols;
	Libs::InitAgcDriver_1(&symbols);
	for (const char* nid: {"AhGvpITrf4M", "+T8Xo6LtFJI"}) {
		const auto* func = symbols.FindByNid(nid, Loader::SymbolType::Func);
		ASSERT_NE(func, nullptr);
		EXPECT_EQ(func->vaddr, reinterpret_cast<uint64_t>(&AgcDriver::AgcDriverAgrSubmit));
	}
}

TEST(Agc, EmptyMultiSubmitsFail) {
	constexpr auto empty = static_cast<int>(0x8a6d0109u);
	EXPECT_EQ(AgcDriver::AgcDriverSubmitMultiDcbs(nullptr, nullptr, 0), empty);
	EXPECT_EQ(AgcDriver::AgcDriverSubmitMultiCommandBuffers(nullptr, nullptr, nullptr, 0), empty);
	EXPECT_EQ(AgcDriver::AgcDriverSubmitMultiAcbs(0, nullptr, nullptr, 0), empty);
}

TEST(Agc, RegisterWorkloadStreamChecksRegistrationFirst) {
	EXPECT_EQ(Agc::AgcDriverRegisterWorkloadStream(5, "x"), 0);
	EXPECT_EQ(Agc::AgcDriverRegisterWorkloadStream(5, nullptr), static_cast<int>(0x8a6c0033u));
	EXPECT_EQ(Agc::AgcDriverRegisterWorkloadStream(6, nullptr), static_cast<int>(0x8a6c0035u));
}

TEST(Agc, WorkloadBlocksMatchDriver) {
	Loader::SymbolDatabase symbols;
	Libs::InitAgcDriver_1(&symbols);
	using Active =
	    uint32_t*(KYTY_SYSV_ABI*)(Agc::CommandBuffer*, uint32_t, const uint32_t*, uint32_t);
	using Complete  = uint32_t*(KYTY_SYSV_ABI*)(Agc::CommandBuffer*, uint32_t, uint32_t);
	const auto find = [&](const char* nid) {
		const auto* symbol = symbols.Find({nid, "Agc", "Agc", Loader::SymbolType::Func});
		return symbol == nullptr ? 0 : symbol->vaddr;
	};
	ASSERT_EQ(Agc::AgcDriverRegisterWorkloadStream(3, "x"), 0);
	const std::array<uint32_t, 2> ids {0, 33};
	for (const auto [active_nid, complete_nid, r, pfp]:
	     {std::tuple {"LFSPFmGc9Hg", "hEK26Wdny6s", 4u, 0x40000000u},
	      std::tuple {"rVOmPz2RBlg", "opR1JeJZCBU", 0u, 0u}}) {
		ASSERT_NE(find(active_nid), 0u) << active_nid;
		ASSERT_NE(find(complete_nid), 0u) << complete_nid;
		Packet<18> active;
		EXPECT_EQ(reinterpret_cast<Active>(find(active_nid))(active.Buf(), 3, ids.data(), 2),
		          active.dw.data());
		const auto lo = active.dw[11];
		const auto hi = active.dw[12];
		EXPECT_NE(lo | hi, 0u) << active_nid;
		EXPECT_EQ(active.dw, (std::array<uint32_t, 18> {0xc0027900u | r, 0x342u, 0xcc000003u, 1u,
		                                                0xc0033700u | r, 0x06010000u, 0xc343u, 0u,
		                                                2u, 0xc0071e00u, pfp | 0x267u, lo, hi, 1u,
		                                                2u, 0u, 0u, 0u}))
		    << active_nid;
		Packet<12> complete;
		EXPECT_EQ(reinterpret_cast<Complete>(find(complete_nid))(complete.Buf(), 3, 33),
		          complete.dw.data());
		EXPECT_EQ(complete.dw, (std::array<uint32_t, 12> {0xc0017900u | r, 0x342u, 0xcd000423u,
		                                                  0xc0071e00u, pfp | 0x275u, lo, hi,
		                                                  0xffffffffu, 0xfffffffdu, 0u, 0u, 0u}))
		    << complete_nid;
	}
}

TEST(Agc, IndexedMultiDrawsAreTagged) {
	Packet<15> instanced;
	EXPECT_EQ(Agc::AgcDcbDrawIndexMultiInstanced(instanced.Buf(), 2, reinterpret_cast<const volatile void*>(0x1000),
	                                              reinterpret_cast<const volatile void*>(0x2000), 0, 0),
	          instanced.dw.data());
	EXPECT_EQ(instanced.dw, (std::array<uint32_t, 15> {0xc0017904u, 0x342u, 0xc6000006u, 0xc0073a00u, 2u, 0x1000u, 0u,
	                                                   1u, 0x2000u, 0u, 0u, 0x80u, 0xc0017904u, 0x342u, 0xc6000000u}));
	EXPECT_EQ(Agc::AgcDcbDrawIndexMultiInstancedGetSize(), 60u);
	EXPECT_TRUE(Agc::AgcIsInternalDataPacket(instanced.dw[0], &instanced.dw[1]));

	Packet<16> indirect;
	EXPECT_EQ(Agc::AgcDcbDrawIndexIndirectMulti(indirect.Buf(), 0x10u, 1, 2, nullptr, 0x20u, 0), indirect.dw.data());
	const auto& dw = indirect.dw;
	EXPECT_EQ((std::array {dw[0], dw[1], dw[2], dw[3], dw[13], dw[14], dw[15]}),
	          (std::array<uint32_t, 7> {0xc0017904u, 0x342u, 0xc6000005u, 0xc0083800u, 0xc0017904u, 0x342u, 0xc6000000u}));
	EXPECT_TRUE(Agc::AgcIsInternalDataPacket(dw[0], &dw[1]));
}

TEST(Agc, JumpPatchSetTargetKeepsLowBitsAndWritesHighDword) {
	std::array<uint32_t, 4> jump {0xc0023f00u, 3u, 0xffff0000u, 0x12300000u};
	EXPECT_EQ(Agc::AgcJumpPatchSetTarget(jump.data(), reinterpret_cast<const volatile uint32_t*>(0x123456789abcull),
	                                      0x10u),
	          0);
	EXPECT_EQ(jump, (std::array<uint32_t, 4> {0xc0023f00u, 0x56789abfu, 0x1234u, 0x12300010u}));
}

TEST(Agc, AcbUserDataHasNoR) {
	uint64_t   label = 0;
	Packet<16> dcb;
	Packet<16> acb;
	Agc::AgcDcbWaitRegMem(dcb.Buf(), 1, 3, 0, 0, &label, 1, ~0ull, 400);
	Agc::AgcAcbWaitRegMem(acb.Buf(), 1, 3, 0, &label, 1, ~0ull, 400);
	EXPECT_EQ((std::array {dcb.dw[0], dcb.dw[13], acb.dw[0], acb.dw[13]}),
	          (std::array {0xc0027904u, 0xc0017904u, 0xc0027900u, 0xc0017900u}));
	dcb.dw[0] = acb.dw[0];
	dcb.dw[13] = acb.dw[13];
	EXPECT_EQ(acb.dw, dcb.dw);
	EXPECT_EQ(Agc::AgcWaitRegMemPatchReference(acb.dw.data(), 2), 0);

	Packet<11> acb_sem;
	Packet<11> dcb_sem;
	Agc::AgcAcbMemSemaphore(acb_sem.Buf(), &label, 0, 0, 7);
	Agc::AgcDcbMemSemaphore(dcb_sem.Buf(), &label, 0, 0, 7);
	EXPECT_EQ((std::array {acb_sem.dw[0], acb_sem.dw[8]}), (std::array {0xc0027900u, 0xc0017900u}));
	EXPECT_EQ((std::array {dcb_sem.dw[0], dcb_sem.dw[8]}), (std::array {0xc0027900u, 0xc0017904u}));
	dcb_sem.dw[8] = acb_sem.dw[8];
	EXPECT_EQ(dcb_sem.dw, acb_sem.dw);
}

TEST(Agc, RegisterRangeAndPacketGetSizes) {
	const std::array<uint32_t, 3> values {0x11u, 0x22u, 0x33u};
	Packet<5> uc_range;
	EXPECT_EQ(Agc::AgcCbSetUcRegisterRangeDirect(uc_range.Buf(), 0x123u, values.data(),
	                                             static_cast<uint32_t>(values.size())),
	          uc_range.dw.data());
	EXPECT_EQ(uc_range.dw, (std::array<uint32_t, 5> {0xc0037900u, 0x123u, 0x11u, 0x22u, 0x33u}));
	EXPECT_EQ(Agc::AgcCbSetUcRegisterRangeDirectGetSize(3u), 20u);

	const std::array<ShaderRegister, 4> regs {{
	    {0x10u, 1u}, {0x11u, 2u}, {0x20u, 3u}, {0x21u, 4u},
	}};
	EXPECT_EQ(Agc::AgcCbSetShRegistersDirectGetSize(4u), 48u);
	EXPECT_EQ(Agc::AgcCbSetUcRegistersDirectGetSize(regs.data(), 4u), 32u);
	EXPECT_EQ(Agc::AgcCbSetShRegistersDirectGetSize(0u), 0u);
	EXPECT_EQ(Agc::AgcDcbSetShRegisterDirectGetSize(), 12u);
	EXPECT_EQ(Agc::AgcDcbSetUcRegisterDirectGetSize(), 12u);
	EXPECT_EQ(Agc::AgcDcbSetUcRegistersIndirectGetSize(), 20u);
	EXPECT_EQ(Agc::AgcDcbSetIndexSizeGetSize(), 12u);
	EXPECT_EQ(Agc::AgcDcbSetIndexBufferGetSize(), 12u);
	EXPECT_EQ(Agc::AgcDcbSetIndexCountGetSize(), 8u);
	EXPECT_EQ(Agc::AgcDcbDrawIndirectMultiGetSize(), 64u);
	EXPECT_EQ(Agc::AgcDcbDrawIndexIndirectGetSize(), 20u);
	EXPECT_EQ(Agc::AgcDcbDrawIndexIndirectMultiGetSize(), 64u);
	EXPECT_EQ(Agc::AgcAcbEventWriteGetSize(), 8u);
	EXPECT_EQ(Agc::AgcAcbRewindGetSize(), 8u);
	EXPECT_EQ(Agc::AgcAcbDmaDataGetSize(), 28u);
	EXPECT_EQ(Agc::AgcDcbDmaDataGetSize(), 28u);
	EXPECT_EQ(Agc::AgcAcbDispatchIndirectGetSize(), 16u);
	EXPECT_EQ(Agc::AgcDcbStallCommandBufferParserGetSize(), 8u);
	EXPECT_EQ(Agc::AgcDcbGetLodStatsGetSize(), 20u);
}

TEST(Agc, UnregisterWorkloadStreamAndNewExports) {
	constexpr auto invalid_value = static_cast<int>(0x8a6c0033u);
	EXPECT_EQ(Agc::AgcDriverUnregisterWorkloadStream(0), invalid_value);
	EXPECT_EQ(Agc::AgcDriverRegisterWorkloadStream(7, "stream"), 0);
	EXPECT_EQ(Agc::AgcDriverUnregisterWorkloadStream(7), 0);
	EXPECT_EQ(Agc::AgcDriverUnregisterWorkloadStream(7), invalid_value);
	EXPECT_EQ(Agc::AgcDriverRegisterWorkloadStream(7, "stream2"), 0);
	EXPECT_EQ(Agc::AgcDriverUnregisterWorkloadStream(7), 0);
	EXPECT_EQ(AgcDriver::AgcDriverTriggerCapture(1), 0);

	Loader::SymbolDatabase symbols;
	Libs::InitAgcDriver_1(&symbols);
	for (const char* nid: {
	         "MDLD5Ly94Xk", "JOWmDrl+j20", "yUBESvCCJ4I", "TGEZzUWLbrc", "Y-5vneiBtzk",
	         "0ZOG0jc9nRg", "M0ttm8h7SKA", "PxKWV2fVAps", "GPbUp9jXQa8", "rVOmPz2RBlg",
	         "opR1JeJZCBU", "QhPDD513V0w", "aP1Ki9G3++4", "UQGTw4xRlcM", "ca4KPvp0qLQ",
	         "j4emHHndCPY", "mljzuGDZRQ4", "pYoKs3lPy88", "mStuvI0zOtc", "r98I08t+LOg",
	         "2ccJz9LQI+w", "rUuVjyR+Rd4", "+u6dKSLWM2o", "G0jrLdvEqDw", "Xq5WmbwPTnQ",
	         "LepGrgk77sM", "M9yBzRKkjPc", "n5ElQVYsU1A", "7Wa3aeJgeVU", "xb8VgcXQhvI",
	     }) {
		EXPECT_NE(symbols.FindByNid(nid, Loader::SymbolType::Func), nullptr) << nid;
	}
	const auto* branch_patch_modern = symbols.FindByNid("7Wa3aeJgeVU", Loader::SymbolType::Func);
	const auto* branch_patch_sdk100 = symbols.FindByNid("xb8VgcXQhvI", Loader::SymbolType::Func);
	ASSERT_NE(branch_patch_modern, nullptr);
	ASSERT_NE(branch_patch_sdk100, nullptr);
	EXPECT_EQ(branch_patch_sdk100->vaddr, branch_patch_modern->vaddr);
}

TEST(Agc, AtomicMemCondWriteAndNewExports) {
	EXPECT_EQ(Agc::AgcDcbAtomicMemGetSize(), 36u);
	EXPECT_EQ(Agc::AgcAcbAtomicMemGetSize(), 36u);
	EXPECT_EQ(Agc::AgcDcbCondWriteGetSize(), 36u);

	uint64_t target = 10;
	{
		Packet<9> dcb;
		auto* cmd = Agc::AgcDcbAtomicMem(dcb.Buf(), 0, 5, 0, 0, &target, 7, 0, 0);
		EXPECT_EQ(cmd, dcb.dw.data());
		EXPECT_EQ((dcb.dw[0] >> 8u) & 0xffu, static_cast<uint32_t>(Pm4::IT_ATOMIC_MEM));
	}
	{
		Packet<9> acb;
		auto* cmd = Agc::AgcAcbAtomicMem(acb.Buf(), 5, 0, &target, 0, 7, 0, 0);
		EXPECT_EQ(cmd, acb.dw.data());
		EXPECT_EQ((acb.dw[0] >> 8u) & 0xffu, static_cast<uint32_t>(Pm4::IT_ATOMIC_MEM));
	}
	{
		Packet<9> dcb;
		uint32_t  poll_val = 42;
		uint32_t  out_val  = 0;
		auto* cmd = Agc::AgcDcbCondWrite(dcb.Buf(), 3, 1, &out_val, 99, &poll_val, 42, 0xffffffffu);
		EXPECT_EQ(cmd, dcb.dw.data());
		EXPECT_EQ((dcb.dw[0] >> 8u) & 0xffu, static_cast<uint32_t>(Pm4::IT_COND_WRITE));
	}
	{
		Packet<4> cb;
		auto* cmd = Agc::AgcCbMemPrefetch(cb.Buf(), &target, 64);
		EXPECT_EQ(cmd, cb.dw.data());
		EXPECT_EQ((cb.dw[0] >> 8u) & 0xffu, static_cast<uint32_t>(Pm4::IT_MEM_PREFETCH));
	}

	EXPECT_NE(g_cp_op_func[Pm4::IT_ATOMIC_MEM], nullptr);
	EXPECT_NE(g_cp_op_func[Pm4::IT_ATOMIC_GDS], nullptr);
	EXPECT_NE(g_cp_op_func[Pm4::IT_COND_WRITE], nullptr);
	EXPECT_NE(g_cp_op_func[Pm4::IT_MEM_PREFETCH], nullptr);
	EXPECT_NE(g_cp_op_custom_func[Pm4::R_FILL_BUFFER_16], nullptr);

	Loader::SymbolDatabase symbols;
	Libs::InitAgcDriver_1(&symbols);
	EXPECT_NE(symbols.Find({"AAeX-U5-P3M", "Agc", "Agc", Loader::SymbolType::Func}), nullptr);
	EXPECT_NE(symbols.Find({"7toV+elXqNM", "Agc", "Agc", Loader::SymbolType::Func}), nullptr);
}

TEST(AgcDeathTest, DrawIndirectMultiNeedsABuffer) {
	EXPECT_DEATH(Agc::AgcDcbDrawIndirectMulti(nullptr, 0, 0, 0, nullptr, 0, 0), "");
}

} // namespace

int main(int argc, char** argv) {
	testing::InitGoogleTest(&argc, argv);
	return RUN_ALL_TESTS();
}
