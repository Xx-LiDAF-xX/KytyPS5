#include "common/abi.h"
#include "common/logging/log.h"
#include "libs/errno.h"
#include "libs/libs.h"
#include "loader/symbolDatabase.h"

#include <atomic>
#include <cinttypes>
#include <cstdint>

namespace Libs {

LIB_NAME("Rudp", "Rudp");

namespace Rudp {

using RudpEventHandler = void (*)(int ctx_id, int event_id, int error_code, void* arg);

static RudpEventHandler     g_event_handler = nullptr;
static void*                g_event_arg     = nullptr;
static bool                 g_initialized   = false;
static std::atomic<int32_t> g_next_ctx_id {1};

static KYTY_SYSV_ABI int RudpInit(void* mem_pool, int mem_pool_size) {
	PRINT_NAME();

	LOGF("\t mem_pool      = 0x%016" PRIx64 "\n"
	     "\t mem_pool_size = %d\n",
	     reinterpret_cast<uint64_t>(mem_pool), mem_pool_size);

	g_initialized = true;

	return OK;
}

static KYTY_SYSV_ABI int RudpEnd() {
	PRINT_NAME();
	g_initialized = false;
	return OK;
}

static KYTY_SYSV_ABI int RudpEnableInternalIOThread(uint32_t stack_size, uint32_t priority) {
	PRINT_NAME();

	LOGF("\t stack_size = %" PRIu32 "\n"
	     "\t priority   = %" PRIu32 "\n",
	     stack_size, priority);

	return OK;
}

static KYTY_SYSV_ABI int RudpSetEventHandler(RudpEventHandler handler, void* arg) {
	PRINT_NAME();

	LOGF("\t handler = 0x%016" PRIx64 "\n"
	     "\t arg     = 0x%016" PRIx64 "\n",
	     reinterpret_cast<uint64_t>(handler), reinterpret_cast<uint64_t>(arg));

	g_event_handler = handler;
	g_event_arg     = arg;

	return OK;
}

static KYTY_SYSV_ABI int RudpCreateContext(void* /*handler*/, void* /*arg*/, int* ctx_id) {
	PRINT_NAME();
	if (ctx_id != nullptr) {
		*ctx_id = g_next_ctx_id.fetch_add(1, std::memory_order_relaxed);
	}
	return OK;
}

static KYTY_SYSV_ABI int RudpGetContextStatus(int /*ctx_id*/, int* status, int* error) {
	PRINT_NAME();
	if (status != nullptr) {
		*status = 0;
	}
	if (error != nullptr) {
		*error = 0;
	}
	return OK;
}

static KYTY_SYSV_ABI int RudpRead(int /*ctx_id*/, void* /*data*/, size_t /*size*/,
                                  uint8_t /*flags*/, void* /*info*/) {
	PRINT_NAME();
	return 0;
}

static KYTY_SYSV_ABI int RudpWrite(int /*ctx_id*/, const void* /*data*/, size_t size,
                                   uint8_t /*flags*/) {
	PRINT_NAME();
	return static_cast<int>(size);
}

static KYTY_SYSV_ABI int RudpStubOk() {
	PRINT_NAME();
	return OK;
}

} // namespace Rudp

LIB_DEFINE(InitRudp_1) {
	LIB_FUNC("amuBfI-AQc4", Rudp::RudpInit);
	LIB_FUNC("3hBvwqEwqj8", Rudp::RudpEnd);
	LIB_FUNC("6PBNpsgyaxw", Rudp::RudpEnableInternalIOThread);
	LIB_FUNC("SUEVes8gvmw", Rudp::RudpSetEventHandler);
	LIB_FUNC("CAbbX6BuQZ0", Rudp::RudpCreateContext);
	LIB_FUNC("OMYRTU0uc4w", Rudp::RudpStubOk);
	LIB_FUNC("l4SLBpKUDK4", Rudp::RudpStubOk);
	LIB_FUNC("szEVu+edXV4", Rudp::RudpStubOk);
	LIB_FUNC("0yzYdZf0IwE", Rudp::RudpStubOk);
	LIB_FUNC("wIJsiqY+BMk", Rudp::RudpGetContextStatus);
	LIB_FUNC("rZqWV3eXgOA", Rudp::RudpRead);
	LIB_FUNC("KaPL3fbTLCA", Rudp::RudpWrite);
}

} // namespace Libs
