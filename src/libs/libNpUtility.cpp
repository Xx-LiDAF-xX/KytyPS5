#include "common/abi.h"
#include "common/common.h"
#include "common/emulatorConfig.h"
#include "common/logging/log.h"
#include "libs/errno.h"
#include "libs/libs.h"
#include "loader/symbolDatabase.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <mutex>

namespace Libs {

namespace LibNpUtility {

LIB_NAME("NpUtility", "NpUtility");

constexpr int NP_UTILITY_ERROR_INVALID_ARGUMENT      = -2141910526; /* 0x80550a02 */
constexpr int NP_UTILITY_ERROR_INVALID_ID            = -2141910523; /* 0x80550a05 */
constexpr int NP_UTILITY_ERROR_NETWORK_NOT_AVAILABLE = -2141872086; /* 0x8055a02a */

constexpr int32_t                NP_BANDWIDTH_TEST_STATUS_NONE     = 0;
[[maybe_unused]] constexpr int32_t NP_BANDWIDTH_TEST_STATUS_RUNNING  = 1;
constexpr int32_t                NP_BANDWIDTH_TEST_STATUS_FINISHED = 2;

constexpr double NP_SIMULATED_BANDWIDTH_BPS = 100'000'000.0; // 100 Mbps

struct NpBandwidthTestInitParam {
	size_t   size;
	int32_t  thread_priority;
	int32_t  padding;
	uint64_t cpu_affinity_mask;
	uint8_t  reserved[32];
};

static_assert(sizeof(NpBandwidthTestInitParam) == 56);
static_assert(offsetof(NpBandwidthTestInitParam, thread_priority) == 8);
static_assert(offsetof(NpBandwidthTestInitParam, cpu_affinity_mask) == 16);

struct NpBandwidthTestResult {
	double  upload_bps;
	double  download_bps;
	int32_t result;
	char    padding[36];
};

static_assert(sizeof(NpBandwidthTestResult) == 56);
static_assert(offsetof(NpBandwidthTestResult, upload_bps) == 0);
static_assert(offsetof(NpBandwidthTestResult, download_bps) == 8);
static_assert(offsetof(NpBandwidthTestResult, result) == 16);

enum class BandwidthDirection : uint8_t {
	Download,
	Upload,
	Both,
};

struct BandwidthContext {
	BandwidthDirection direction = BandwidthDirection::Both;
	int32_t            status    = NP_BANDWIDTH_TEST_STATUS_NONE;
	bool               aborted   = false;
};

static std::mutex                       g_np_utility_mutex;
static int                              g_next_bandwidth_ctx_id = 0;
static std::map<int, BandwidthContext>  g_bandwidth_contexts;

static int StartBandwidthTest(const NpBandwidthTestInitParam* param, BandwidthDirection direction) {
	if (param == nullptr || param->size != sizeof(NpBandwidthTestInitParam)) {
		return NP_UTILITY_ERROR_INVALID_ARGUMENT;
	}
	if (!Config::IsNetworkConnected()) {
		return NP_UTILITY_ERROR_NETWORK_NOT_AVAILABLE;
	}

	std::lock_guard lock(g_np_utility_mutex);
	const int       ctx_id = ++g_next_bandwidth_ctx_id;
	g_bandwidth_contexts[ctx_id] = BandwidthContext {
	    .direction = direction,
	    .status    = NP_BANDWIDTH_TEST_STATUS_FINISHED,
	    .aborted   = false,
	};
	return ctx_id;
}

int KYTY_SYSV_ABI NpBandwidthTestInitStart(const NpBandwidthTestInitParam* param) {
	PRINT_NAME();

	return StartBandwidthTest(param, BandwidthDirection::Both);
}

int KYTY_SYSV_ABI NpBandwidthTestInitStartDownload(const NpBandwidthTestInitParam* param,
                                                   uint32_t                        duration_usec) {
	PRINT_NAME();

	LOGF("\t size          = %" PRIu64 "\n"
	     "\t duration_usec = %" PRIu32 "\n",
	     param != nullptr ? param->size : 0, duration_usec);

	return StartBandwidthTest(param, BandwidthDirection::Download);
}

int KYTY_SYSV_ABI NpBandwidthTestInitStartUpload(const NpBandwidthTestInitParam* param,
                                                 uint32_t                        duration_usec) {
	PRINT_NAME();

	LOGF("\t size          = %" PRIu64 "\n"
	     "\t duration_usec = %" PRIu32 "\n",
	     param != nullptr ? param->size : 0, duration_usec);

	return StartBandwidthTest(param, BandwidthDirection::Upload);
}

int KYTY_SYSV_ABI NpBandwidthTestGetStatus(int ctx_id, int32_t* status) {
	PRINT_NAME();

	if (status == nullptr) {
		return NP_UTILITY_ERROR_INVALID_ARGUMENT;
	}

	std::lock_guard lock(g_np_utility_mutex);
	const auto      it = g_bandwidth_contexts.find(ctx_id);
	if (it == g_bandwidth_contexts.end()) {
		return NP_UTILITY_ERROR_INVALID_ID;
	}

	*status = it->second.status;
	return OK;
}

int KYTY_SYSV_ABI NpBandwidthTestAbort(int ctx_id) {
	PRINT_NAME();

	std::lock_guard lock(g_np_utility_mutex);
	const auto      it = g_bandwidth_contexts.find(ctx_id);
	if (it == g_bandwidth_contexts.end()) {
		return NP_UTILITY_ERROR_INVALID_ID;
	}

	it->second.aborted = true;
	it->second.status  = NP_BANDWIDTH_TEST_STATUS_FINISHED;
	return OK;
}

int KYTY_SYSV_ABI NpBandwidthTestShutdown(int ctx_id, NpBandwidthTestResult* result) {
	PRINT_NAME();

	std::lock_guard lock(g_np_utility_mutex);
	const auto      it = g_bandwidth_contexts.find(ctx_id);
	if (it == g_bandwidth_contexts.end()) {
		return NP_UTILITY_ERROR_INVALID_ID;
	}

	const BandwidthContext ctx = it->second;
	g_bandwidth_contexts.erase(it);

	if (result != nullptr) {
		std::memset(result, 0, sizeof(*result));
		if (!ctx.aborted && Config::IsNetworkConnected()) {
			if (ctx.direction == BandwidthDirection::Download ||
			    ctx.direction == BandwidthDirection::Both) {
				result->download_bps = NP_SIMULATED_BANDWIDTH_BPS;
			}
			if (ctx.direction == BandwidthDirection::Upload ||
			    ctx.direction == BandwidthDirection::Both) {
				result->upload_bps = NP_SIMULATED_BANDWIDTH_BPS;
			}
			result->result = OK;
		} else {
			result->result = NP_UTILITY_ERROR_INVALID_ID;
		}
	}

	return OK;
}

LIB_DEFINE(InitNet_1_NpUtility) {
	LIB_FUNC("jktww3yJXnc", LibNpUtility::NpBandwidthTestInitStart);
	LIB_FUNC("hqzi1IHdQQQ", LibNpUtility::NpBandwidthTestInitStartDownload);
	LIB_FUNC("mA0zsbqm+kA", LibNpUtility::NpBandwidthTestInitStartUpload);
	LIB_FUNC("BYIZGKm6bO4", LibNpUtility::NpBandwidthTestGetStatus);
	LIB_FUNC("kvdMF48mB3Y", LibNpUtility::NpBandwidthTestAbort);
	LIB_FUNC("pLr1fEQS1z8", LibNpUtility::NpBandwidthTestShutdown);
}

} // namespace LibNpUtility

} // namespace Libs
