#include "common/abi.h"
#include "common/common.h"
#include "common/logging/log.h"
#include "libs/errno.h"
#include "libs/libs.h"
#include "loader/symbolDatabase.h"

#include <cstddef>
#include <cstring>
#include <limits>
#include <map>
#include <mutex>
#include <string>

namespace Libs {

namespace LibNpWebApi2 {

LIB_NAME("NpWebApi2", "NpWebApi2");

constexpr int NP_WEBAPI2_ERROR_INVALID_ARGUMENT       = -2141899774; /* 0x80553402 */
constexpr int NP_WEBAPI2_ERROR_INVALID_LIB_CONTEXT_ID = -2141899773; /* 0x80553403 */
constexpr int NP_WEBAPI2_ERROR_LIB_CONTEXT_NOT_FOUND  = -2141899772; /* 0x80553404 */
constexpr int NP_WEBAPI2_ERROR_REQUEST_NOT_FOUND      = -2141899770; /* 0x80553406 */
constexpr int NP_WEBAPI2_ERROR_NOT_SIGNED_IN          = -2141899769; /* 0x80553407 */

struct NpWebApi2MemoryPoolStats {
	size_t  pool_size;
	size_t  max_inuse_size;
	size_t  current_inuse_size;
	int32_t reserved;
};

static std::mutex            g_np_webapi2_context_mutex;
static std::map<int, size_t> g_np_webapi2_contexts;

struct NpWebApi2ResponseInformationOption {
	int32_t http_status;
	char*   error_object;
	size_t  error_object_size;
	size_t  response_data_size;
};

struct NpWebApi2Request {
	std::string api_group;
	std::string path;
	std::string method;
	std::string response;
	size_t      read_offset = 0;
};

static std::map<int64_t, NpWebApi2Request>& NpWebApi2Requests() {
	static std::map<int64_t, NpWebApi2Request> requests;
	return requests;
}

static int KYTY_SYSV_ABI NpWebApi2Initialize(int lib_http_ctx_id, size_t pool_size) {
	PRINT_NAME();

	LOGF("\t lib_http_ctx_id = %d\n"
	     "\t pool_size       = %" PRIu64 "\n",
	     lib_http_ctx_id, pool_size);

	static int id = 0;

	if (pool_size > std::numeric_limits<size_t>::max() - 0x3fff) {
		return NP_WEBAPI2_ERROR_INVALID_ARGUMENT;
	}
	std::lock_guard lock(g_np_webapi2_context_mutex);
	g_np_webapi2_contexts[++id] = (pool_size + 0x3fff) & ~size_t {0x3fff};
	return id;
}

static int KYTY_SYSV_ABI NpWebApi2GetMemoryPoolStats(int lib_ctx_id,
                                                   NpWebApi2MemoryPoolStats* stats) {
	if (stats == nullptr) {
		return NP_WEBAPI2_ERROR_INVALID_ARGUMENT;
	}
	if (lib_ctx_id <= 0) {
		return NP_WEBAPI2_ERROR_INVALID_LIB_CONTEXT_ID;
	}
	std::lock_guard lock(g_np_webapi2_context_mutex);
	const auto context = g_np_webapi2_contexts.find(lib_ctx_id);
	if (context == g_np_webapi2_contexts.end()) {
		return NP_WEBAPI2_ERROR_LIB_CONTEXT_NOT_FOUND;
	}
	// Requests currently use host storage, not allocations from the library pool.
	*stats = {context->second, 0, 0, 0};
	return OK;
}

static int KYTY_SYSV_ABI NpWebApi2PushEventCreateHandle(int lib_ctx_id) {
	PRINT_NAME();

	LOGF("\t lib_ctx_id = %d\n", lib_ctx_id);

	static int handle = 0;

	return ++handle;
}

static int KYTY_SYSV_ABI NpWebApi2CreateUserContext(int lib_ctx_id, int user_id) {
	PRINT_NAME();

	LOGF("\t lib_ctx_id = %d\n"
	     "\t user_id    = %d\n",
	     lib_ctx_id, user_id);

	static int user_context = 1000;

	return ++user_context;
}

static int KYTY_SYSV_ABI NpWebApi2DeleteUserContext(int user_context_id) {
	PRINT_NAME();

	LOGF("\t user_context_id = %d\n", user_context_id);

	return 0;
}

static int KYTY_SYSV_ABI NpWebApi2CreateRequest(int user_context_id, const char* api_group,
                                                const char* path, const char* method,
                                                const void* content_parameter,
                                                int64_t*    request_id) {
	PRINT_NAME();

	LOGF("\t user_context_id   = %d\n", user_context_id);
	LOGF("\t api_group         = %s\n", api_group != nullptr ? api_group : "(null)");
	LOGF("\t path              = %s\n", path != nullptr ? path : "(null)");
	LOGF("\t method            = %s\n", method != nullptr ? method : "(null)");
	LOGF("\t content_parameter = 0x%016" PRIx64 "\n",
	     reinterpret_cast<uint64_t>(content_parameter));
	LOGF("\t request_id        = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(request_id));

	static int64_t next_request_id = 1000;

	if (request_id != nullptr) {
		*request_id = next_request_id++;
		NpWebApi2Request request {};
		request.api_group                = (api_group != nullptr ? api_group : "");
		request.path                     = (path != nullptr ? path : "");
		request.method                   = (method != nullptr ? method : "");
		NpWebApi2Requests()[*request_id] = request;
	}

	return 0;
}

static int KYTY_SYSV_ABI NpWebApi2AbortRequest(int64_t request_id) {
	PRINT_NAME();

	LOGF("\t request_id = %" PRIi64 "\n", request_id);

	return (NpWebApi2Requests().find(request_id) == NpWebApi2Requests().end()
	            ? NP_WEBAPI2_ERROR_REQUEST_NOT_FOUND
	            : 0);
}

static int KYTY_SYSV_ABI
NpWebApi2SendRequest(int64_t request_id, const void* data, size_t data_size,
                     NpWebApi2ResponseInformationOption* response_info_option) {
	PRINT_NAME();

	LOGF("\t request_id           = %" PRIi64 "\n", request_id);
	LOGF("\t data                 = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(data));
	LOGF("\t data_size            = %" PRIu64 "\n", data_size);
	LOGF("\t response_info_option = 0x%016" PRIx64 "\n",
	     reinterpret_cast<uint64_t>(response_info_option));

	auto request = NpWebApi2Requests().find(request_id);
	if (request == NpWebApi2Requests().end()) {
		return NP_WEBAPI2_ERROR_REQUEST_NOT_FOUND;
	}

	request->second.response.clear();
	request->second.read_offset = 0;

	if (response_info_option != nullptr) {
		response_info_option->http_status        = 0;
		response_info_option->response_data_size = request->second.response.size();
		if (response_info_option->error_object != nullptr &&
		    response_info_option->error_object_size > 0) {
			response_info_option->error_object[0] = '\0';
		}
	}

	return NP_WEBAPI2_ERROR_NOT_SIGNED_IN;
}

static int KYTY_SYSV_ABI NpWebApi2ReadData(int64_t request_id, void* data, size_t size) {
	PRINT_NAME();

	LOGF("\t request_id = %" PRIi64 "\n", request_id);
	LOGF("\t data       = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(data));
	LOGF("\t size       = %" PRIu64 "\n", size);

	if (data == nullptr || size == 0) {
		return NP_WEBAPI2_ERROR_INVALID_ARGUMENT;
	}

	auto request = NpWebApi2Requests().find(request_id);
	if (request == NpWebApi2Requests().end()) {
		return NP_WEBAPI2_ERROR_REQUEST_NOT_FOUND;
	}

	const auto remaining = request->second.response.size() - request->second.read_offset;
	const auto to_copy   = (remaining < size ? remaining : size);
	if (to_copy > 0) {
		std::memcpy(data, request->second.response.data() + request->second.read_offset, to_copy);
		request->second.read_offset += to_copy;
	}

	return static_cast<int>(to_copy);
}

static int KYTY_SYSV_ABI NpWebApi2DeleteRequest(int64_t request_id) {
	PRINT_NAME();

	LOGF("\t request_id = %" PRIi64 "\n", request_id);

	NpWebApi2Requests().erase(request_id);

	return 0;
}

static int KYTY_SYSV_ABI NpWebApi2AddHttpRequestHeader(int64_t request_id, const char* field_name,
                                                       const char* value) {
	PRINT_NAME();

	LOGF("\t request_id = %" PRIi64 "\n", request_id);
	LOGF("\t field_name = %s\n", field_name != nullptr ? field_name : "(null)");
	LOGF("\t value      = %s\n", value != nullptr ? value : "(null)");

	return 0;
}

static int KYTY_SYSV_ABI NpWebApi2GetHttpResponseHeaderValueLength(int64_t     request_id,
                                                                   const char* field_name,
                                                                   size_t*     value_length) {
	PRINT_NAME();

	LOGF("\t request_id   = %" PRIi64 "\n", request_id);
	LOGF("\t field_name   = %s\n", field_name != nullptr ? field_name : "(null)");
	LOGF("\t value_length = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(value_length));

	if (field_name == nullptr || value_length == nullptr) {
		return NP_WEBAPI2_ERROR_INVALID_ARGUMENT;
	}
	if (NpWebApi2Requests().find(request_id) == NpWebApi2Requests().end()) {
		return NP_WEBAPI2_ERROR_REQUEST_NOT_FOUND;
	}

	*value_length = (std::strcmp(field_name, "Content-Type") == 0 ||
	                         std::strcmp(field_name, "content-type") == 0
	                     ? std::strlen("application/json; charset=utf-8") + 1
	                     : 0);

	return 0;
}

static int KYTY_SYSV_ABI NpWebApi2GetHttpResponseHeaderValue(int64_t     request_id,
                                                             const char* field_name, char* value,
                                                             size_t value_size) {
	PRINT_NAME();

	LOGF("\t request_id = %" PRIi64 "\n", request_id);
	LOGF("\t field_name = %s\n", field_name != nullptr ? field_name : "(null)");
	LOGF("\t value      = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(value));
	LOGF("\t value_size = %" PRIu64 "\n", value_size);

	if (field_name == nullptr || value == nullptr || value_size == 0) {
		return NP_WEBAPI2_ERROR_INVALID_ARGUMENT;
	}
	if (NpWebApi2Requests().find(request_id) == NpWebApi2Requests().end()) {
		return NP_WEBAPI2_ERROR_REQUEST_NOT_FOUND;
	}

	const char* header = "";
	if (std::strcmp(field_name, "Content-Type") == 0 ||
	    std::strcmp(field_name, "content-type") == 0) {
		header = "application/json; charset=utf-8";
	}

	const auto copy_size =
	    std::strlen(header) < value_size - 1 ? std::strlen(header) : value_size - 1;
	std::memcpy(value, header, copy_size);
	value[copy_size] = '\0';

	return 0;
}

static int KYTY_SYSV_ABI NpWebApi2PushEventDeleteHandle(int lib_ctx_id, int handle_id) {
	PRINT_NAME();

	LOGF("\t lib_ctx_id = %d\n", lib_ctx_id);
	LOGF("\t handle_id  = %d\n", handle_id);

	return 0;
}

struct NpWebApi2PushEventPushContextId {
	char uuid[37];
};

static_assert(sizeof(NpWebApi2PushEventPushContextId) == 37);

static int KYTY_SYSV_ABI
NpWebApi2PushEventCreatePushContext(int                              user_context_id,
                                    NpWebApi2PushEventPushContextId* push_context_id) {
	PRINT_NAME();

	LOGF("\t user_context_id = %d\n", user_context_id);
	LOGF("\t push_context_id = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(push_context_id));

	if (user_context_id <= 0 || push_context_id == nullptr) {
		return NP_WEBAPI2_ERROR_INVALID_ARGUMENT;
	}

	static uint64_t   next_push_context_seq = 0;
	std::lock_guard   lock(g_np_webapi2_context_mutex);
	const uint64_t    seq = ++next_push_context_seq;
	std::snprintf(push_context_id->uuid, sizeof(push_context_id->uuid),
	              "00000000-0000-4000-8000-%012" PRIx64, seq & 0xffffffffffffull);
	return OK;
}

static int KYTY_SYSV_ABI NpWebApi2PushEventStartPushContextCallback(
    int user_context_id, const NpWebApi2PushEventPushContextId* push_context_id) {
	PRINT_NAME();

	LOGF("\t user_context_id = %d\n", user_context_id);
	LOGF("\t push_context_id = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(push_context_id));

	if (user_context_id <= 0 || push_context_id == nullptr) {
		return NP_WEBAPI2_ERROR_INVALID_ARGUMENT;
	}

	return OK;
}

static int KYTY_SYSV_ABI NpWebApi2PushEventDeletePushContext(int         user_context_id,
                                                             const void* push_context_id) {
	PRINT_NAME();

	LOGF("\t user_context_id = %d\n", user_context_id);
	LOGF("\t push_context_id = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(push_context_id));

	if (user_context_id <= 0 || push_context_id == nullptr) {
		return NP_WEBAPI2_ERROR_INVALID_ARGUMENT;
	}

	return OK;
}

static int KYTY_SYSV_ABI NpWebApi2PushEventCreateFilter(int lib_ctx_id, int handle_id,
                                                        const char* np_service_name,
                                                        uint32_t    np_service_label,
                                                        const void* filter_param,
                                                        size_t      filter_param_num) {
	PRINT_NAME();

	LOGF("\t lib_ctx_id       = %d\n", lib_ctx_id);
	LOGF("\t handle_id        = %d\n", handle_id);
	LOGF("\t np_service_name  = %s\n", np_service_name != nullptr ? np_service_name : "(null)");
	LOGF("\t np_service_label = %" PRIu32 "\n", np_service_label);
	LOGF("\t filter_param     = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(filter_param));
	LOGF("\t filter_param_num = %" PRIu64 "\n", filter_param_num);

	static int filter_id = 1;

	return filter_id++;
}

static int KYTY_SYSV_ABI NpWebApi2PushEventRegisterCallback(int user_context_id, int filter_id,
                                                            void* callback, void* user_arg) {
	PRINT_NAME();

	LOGF("\t user_context_id = %d\n", user_context_id);
	LOGF("\t filter_id       = %d\n", filter_id);
	LOGF("\t callback        = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(callback));
	LOGF("\t user_arg        = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(user_arg));

	static int callback_id = 1;

	return callback_id++;
}

static int KYTY_SYSV_ABI NpWebApi2PushEventDeleteFilter(int lib_ctx_id, int filter_id) {
	PRINT_NAME();

	LOGF("\t lib_ctx_id = %d\n", lib_ctx_id);
	LOGF("\t filter_id  = %d\n", filter_id);

	return 0;
}

static int KYTY_SYSV_ABI NpWebApi2PushEventUnregisterCallback(int user_context_id,
                                                              int callback_id) {
	PRINT_NAME();

	LOGF("\t user_context_id = %d\n", user_context_id);
	LOGF("\t callback_id     = %d\n", callback_id);

	return 0;
}

static int KYTY_SYSV_ABI NpWebApi2PushEventRegisterPushContextCallback(int   user_context_id,
                                                                       int   filter_id,
                                                                       void* callback,
                                                                       void* user_arg) {
	PRINT_NAME();

	LOGF("\t user_context_id = %d\n", user_context_id);
	LOGF("\t filter_id       = %d\n", filter_id);
	LOGF("\t callback        = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(callback));
	LOGF("\t user_arg        = 0x%016" PRIx64 "\n", reinterpret_cast<uint64_t>(user_arg));

	if (user_context_id <= 0 || filter_id <= 0 || callback == nullptr) {
		return NP_WEBAPI2_ERROR_INVALID_ARGUMENT;
	}

	static int      push_context_callback_id = 0;
	std::lock_guard lock(g_np_webapi2_context_mutex);
	return ++push_context_callback_id;
}

static int KYTY_SYSV_ABI NpWebApi2PushEventUnregisterPushContextCallback(int user_context_id,
                                                                         int callback_id) {
	PRINT_NAME();

	LOGF("\t user_context_id = %d\n", user_context_id);
	LOGF("\t callback_id     = %d\n", callback_id);

	if (user_context_id <= 0 || callback_id <= 0) {
		return NP_WEBAPI2_ERROR_INVALID_ARGUMENT;
	}

	return OK;
}

static void KYTY_SYSV_ABI NpWebApi2CheckTimeout() {
	// Timeout processing is an internal maintenance tick in Prospero. Requests
	// complete synchronously in this implementation, so there is no pending
	// timeout state to advance.
}

static int KYTY_SYSV_ABI NpWebApi2Terminate(int lib_ctx_id) {
	PRINT_NAME();

	LOGF("\t lib_ctx_id = %d\n", lib_ctx_id);

	if (lib_ctx_id <= 0) {
		return NP_WEBAPI2_ERROR_INVALID_LIB_CONTEXT_ID;
	}
	std::lock_guard lock(g_np_webapi2_context_mutex);
	return g_np_webapi2_contexts.erase(lib_ctx_id) != 0 ? OK : NP_WEBAPI2_ERROR_LIB_CONTEXT_NOT_FOUND;
}

static int KYTY_SYSV_ABI NpWebApi2SetRequestTimeout(int64_t /*req_id*/, uint32_t /*timeout_us*/) {
	PRINT_NAME();
	return OK;
}

static int KYTY_SYSV_ABI NpWebApi2PushEventSetHandleTimeout(int /*lib_ctx_id*/, int /*handle_id*/,
                                                            uint32_t /*timeout_us*/) {
	PRINT_NAME();
	return OK;
}

namespace LibNpCppWebApi {

LIB_NAME("NpCppWebApi", "NpCppWebApi");

constexpr int32_t NP_CPP_WEB_API_ERROR_NOT_SIGNED_IN = static_cast<int32_t>(0x80553508u);

static void KYTY_SYSV_ABI CppWebApiVoidNoOp() {}

static void KYTY_SYSV_ABI CppWebApiZero8(void* self) {
	if (self != nullptr) {
		std::memset(self, 0, 8);
	}
}

static void KYTY_SYSV_ABI CppWebApiZero16(void* self) {
	if (self != nullptr) {
		std::memset(self, 0, 16);
	}
}

static void KYTY_SYSV_ABI CppWebApiZero24(void* self) {
	if (self != nullptr) {
		std::memset(self, 0, 24);
	}
}

static void KYTY_SYSV_ABI CppWebApiInitLibParam(uint8_t* self) {
	if (self == nullptr) {
		return;
	}
	std::memset(self, 0, 16);
	constexpr uint32_t kDefaultVal10 = 0x2bcu;
	constexpr uint64_t kDefaultVal18 = 0x8000ull;
	constexpr uint32_t kDefaultVal20 = 0x80000u;
	std::memcpy(self + 0x10, &kDefaultVal10, sizeof(kDefaultVal10));
	std::memcpy(self + 0x18, &kDefaultVal18, sizeof(kDefaultVal18));
	std::memcpy(self + 0x20, &kDefaultVal20, sizeof(kDefaultVal20));
}

static uint64_t KYTY_SYSV_ABI CppWebApiLoadPtr0(const uint64_t* self) {
	return self != nullptr ? self[0] : 0;
}

static uint64_t KYTY_SYSV_ABI CppWebApiLoadPtr8(const uint64_t* self) {
	return self != nullptr ? self[1] : 0;
}

static void* KYTY_SYSV_ABI CppWebApiLeaOff10(uint8_t* self) {
	return self != nullptr ? self + 0x10 : nullptr;
}

static void* KYTY_SYSV_ABI CppWebApiLeaOff78(uint8_t* self) {
	return self != nullptr ? self + 0x78 : nullptr;
}

template <size_t Offset>
static uint8_t KYTY_SYSV_ABI CppWebApiLoadBoolOff(const uint8_t* self) {
	return self != nullptr ? self[Offset] : 0;
}

template <size_t ValOffset, size_t FlagOffset>
static void KYTY_SYSV_ABI CppWebApiSetOptU32(uint8_t* self, const uint32_t* val) {
	if (self != nullptr && val != nullptr) {
		std::memcpy(self + ValOffset, val, sizeof(uint32_t));
		self[FlagOffset] = 1;
	}
}

template <size_t Offset>
static void KYTY_SYSV_ABI CppWebApiStorePtrOff(uint8_t* self, uint64_t val) {
	if (self != nullptr) {
		std::memcpy(self + Offset, &val, sizeof(val));
	}
}

static const char* KYTY_SYSV_ABI CppWebApiStringCStr(const uint8_t* self) {
	if (self != nullptr) {
		const char* ptr = nullptr;
		std::memcpy(&ptr, self + 8, sizeof(ptr));
		if (ptr != nullptr) {
			return ptr;
		}
	}
	return "";
}

static uint8_t* KYTY_SYSV_ABI CppWebApiIndexStride24(const uint8_t* self, uint64_t index) {
	if (self == nullptr) {
		return nullptr;
	}
	uint8_t* base = nullptr;
	std::memcpy(&base, self + 0x18, sizeof(base));
	return base != nullptr ? base + index * 24u : nullptr;
}

static void* KYTY_SYSV_ABI CppWebApiIterInc24(uint8_t* self) {
	if (self != nullptr) {
		uint64_t cur = 0;
		std::memcpy(&cur, self + 8, sizeof(cur));
		cur += 24u;
		std::memcpy(self + 8, &cur, sizeof(cur));
	}
	return self;
}

static uint8_t KYTY_SYSV_ABI CppWebApiIterNeq8(const uint8_t* lhs, const uint8_t* rhs) {
	if (lhs == nullptr || rhs == nullptr) {
		return 0;
	}
	uint64_t a = 0;
	uint64_t b = 0;
	std::memcpy(&a, lhs + 8, sizeof(a));
	std::memcpy(&b, rhs + 8, sizeof(b));
	return a != b ? 1 : 0;
}

static void KYTY_SYSV_ABI CppWebApiInit3Ptrs(uint64_t* self, uint64_t a, uint64_t b, uint64_t c) {
	if (self != nullptr) {
		self[0] = a;
		self[1] = b;
		self[2] = c;
	}
}

static void* KYTY_SYSV_ABI CppWebApiSretCopy24(void* dst, const void* src) {
	if (dst != nullptr) {
		if (src != nullptr) {
			std::memcpy(dst, src, 24);
		} else {
			std::memset(dst, 0, 24);
		}
	}
	return dst;
}

static void* KYTY_SYSV_ABI CppWebApiSretCopy20FromOff18(void* dst, const uint8_t* src) {
	if (dst != nullptr) {
		if (src != nullptr) {
			std::memcpy(dst, src + 0x18, 20);
		} else {
			std::memset(dst, 0, 20);
		}
	}
	return dst;
}

static void* KYTY_SYSV_ABI CppWebApiSretZero24(void* dst, const void* /*src*/) {
	if (dst != nullptr) {
		std::memset(dst, 0, 24);
	}
	return dst;
}

static int32_t KYTY_SYSV_ABI CppWebApiReturnOk() {
	return OK;
}

static int32_t KYTY_SYSV_ABI CppWebApiNotSignedIn() {
	return NP_CPP_WEB_API_ERROR_NOT_SIGNED_IN;
}

LIB_DEFINE(InitNet_1_NpCppWebApi) {
	// Exact void no-ops and dtors
	LIB_FUNC("52AlYvq+dmk", CppWebApiVoidNoOp);
	LIB_FUNC("DrekXkm+oxg", CppWebApiVoidNoOp);
	LIB_FUNC("IAkGC4cv3zs", CppWebApiVoidNoOp);
	LIB_FUNC("cTLUQmCfWNQ", CppWebApiVoidNoOp);
	LIB_FUNC("qMYMahQKgPQ", CppWebApiVoidNoOp);
	LIB_FUNC("s4G45M9w8tc", CppWebApiVoidNoOp);
	LIB_FUNC("t8-zRyLWOXE", CppWebApiVoidNoOp);
	LIB_FUNC("zrEp8lu3vAI", CppWebApiVoidNoOp);
	LIB_FUNC("DNmJw98YzUU", CppWebApiVoidNoOp);
	LIB_FUNC("5QJRueHuTBo", CppWebApiVoidNoOp);
	LIB_FUNC("83kEPQNWy8A", CppWebApiVoidNoOp);
	LIB_FUNC("vFMRb8-gA7I", CppWebApiVoidNoOp);
	LIB_FUNC("m7ykSknwnRg", CppWebApiVoidNoOp);
	LIB_FUNC("qtagaBorsKQ", CppWebApiVoidNoOp);
	LIB_FUNC("gVfZ1j2bhPM", CppWebApiVoidNoOp);
	LIB_FUNC("Zkxpy0zdodA", CppWebApiVoidNoOp);
	LIB_FUNC("EviQs3RBmoM", CppWebApiVoidNoOp);
	LIB_FUNC("53DH+ZDnTP4", CppWebApiVoidNoOp);
	LIB_FUNC("FQowxL1xbgc", CppWebApiVoidNoOp);
	LIB_FUNC("lCcoeldiMhM", CppWebApiVoidNoOp);
	LIB_FUNC("OmJ5HIMLuNg", CppWebApiVoidNoOp);
	LIB_FUNC("gw7fieR8fC4", CppWebApiVoidNoOp);
	LIB_FUNC("4Wq-RRWM+q0", CppWebApiVoidNoOp);
	LIB_FUNC("0oIoKcDA0Fw", CppWebApiVoidNoOp);
	LIB_FUNC("LUvjGNEPg2Y", CppWebApiVoidNoOp);
	LIB_FUNC("-QRPOVJU4aU", CppWebApiVoidNoOp);
	LIB_FUNC("40BxQHhkVGI", CppWebApiVoidNoOp);
	LIB_FUNC("STSh215IhuM", CppWebApiVoidNoOp);
	LIB_FUNC("0UNp2Ey5bw4", CppWebApiVoidNoOp);
	LIB_FUNC("7Bc6AIhycYA", CppWebApiVoidNoOp);
	LIB_FUNC("7jbnFXytxmQ", CppWebApiVoidNoOp);
	LIB_FUNC("8cmupXHZgAw", CppWebApiVoidNoOp);
	LIB_FUNC("AawHDpsapd4", CppWebApiVoidNoOp);
	LIB_FUNC("GwWn958m6g4", CppWebApiVoidNoOp);
	LIB_FUNC("K8zhm2vYK+o", CppWebApiVoidNoOp);
	LIB_FUNC("NCe1Kgd6Jlo", CppWebApiVoidNoOp);
	LIB_FUNC("V1jgl1b2Qog", CppWebApiVoidNoOp);
	LIB_FUNC("XUeWyaje50Q", CppWebApiVoidNoOp);
	LIB_FUNC("ynvhoQekbwg", CppWebApiVoidNoOp);
	LIB_FUNC("26SufKG5x4M", CppWebApiVoidNoOp);
	LIB_FUNC("26wN8Yjf9Fk", CppWebApiVoidNoOp);
	LIB_FUNC("SR76Quk0L9Y", CppWebApiVoidNoOp);
	LIB_FUNC("V2NelZNoJwI", CppWebApiVoidNoOp);
	LIB_FUNC("fJuX5gEyZwU", CppWebApiVoidNoOp);
	LIB_FUNC("pleuuED1nRY", CppWebApiVoidNoOp);
	LIB_FUNC("rpmRha1Eq9s", CppWebApiVoidNoOp);
	LIB_FUNC("E+lI7Bs1zlw", CppWebApiVoidNoOp);
	LIB_FUNC("bTaEyd6uzzE", CppWebApiVoidNoOp);

	// Zero-init ctors and clear helpers
	LIB_FUNC("Y295ygEccqk", CppWebApiZero8);
	LIB_FUNC("A3vS8-6YhBM", CppWebApiZero16);
	LIB_FUNC("BQ-8I4FcCQs", CppWebApiZero16);
	LIB_FUNC("F-KitvVOrpQ", CppWebApiZero16);
	LIB_FUNC("SK2UF3FYqM4", CppWebApiZero16);
	LIB_FUNC("kpbW7Dr44Gc", CppWebApiZero16);
	LIB_FUNC("E8BmtbByVKs", CppWebApiZero16);
	LIB_FUNC("GIBhqoeiiho", CppWebApiZero16);
	LIB_FUNC("Q1WNakfGV08", CppWebApiZero16);
	LIB_FUNC("XkdGinZ2HtA", CppWebApiZero16);
	LIB_FUNC("exkGQSIrF+U", CppWebApiZero16);
	LIB_FUNC("203JffNGrbg", CppWebApiZero24);
	LIB_FUNC("3L1hfNaKKJE", CppWebApiZero24);
	LIB_FUNC("8VWyc8ke-uw", CppWebApiZero24);
	LIB_FUNC("BLeUlxPwr5w", CppWebApiZero24);
	LIB_FUNC("HfnTwwuLjAI", CppWebApiZero24);
	LIB_FUNC("N+uuxyqdvFo", CppWebApiZero24);
	LIB_FUNC("NvV--345al4", CppWebApiZero24);
	LIB_FUNC("OVsvmF7lYPQ", CppWebApiZero24);
	LIB_FUNC("iMcKgGtukyA", CppWebApiZero24);
	LIB_FUNC("oAuFlME7yNI", CppWebApiZero24);
	LIB_FUNC("vRpYko5WTm4", CppWebApiZero24);
	LIB_FUNC("8x++mBOUeso", CppWebApiInitLibParam);

	// Field / pointer getters and setters
	LIB_FUNC("+htBBgi85YA", CppWebApiLoadPtr0);
	LIB_FUNC("2V-RL56o5cU", CppWebApiLoadPtr0);
	LIB_FUNC("5RSKjWE2avA", CppWebApiLoadPtr0);
	LIB_FUNC("9p16KzQjIf4", CppWebApiLoadPtr0);
	LIB_FUNC("EBjE6sitQCI", CppWebApiLoadPtr0);
	LIB_FUNC("NTELx+nQzhw", CppWebApiLoadPtr0);
	LIB_FUNC("PzLUwQXc7VM", CppWebApiLoadPtr0);
	LIB_FUNC("kI0wgtzMZC0", CppWebApiLoadPtr0);
	LIB_FUNC("vJrnbutABoE", CppWebApiLoadPtr0);
	LIB_FUNC("awTPhlC4368", CppWebApiLoadPtr8);
	LIB_FUNC("vjw99oC+SaU", CppWebApiLeaOff10);
	LIB_FUNC("HoXiuWuma4I", CppWebApiLeaOff78);
	LIB_FUNC("WuQAWT8kYek", CppWebApiLoadBoolOff<0x30>);
	LIB_FUNC("YZlVMCFs-Dw", CppWebApiLoadBoolOff<0x48>);
	LIB_FUNC("fDex2lyDL+I", CppWebApiLoadBoolOff<0x50>);
	LIB_FUNC("VkqilTtSq7U", CppWebApiLoadBoolOff<0x98>);
	LIB_FUNC("q9Ac0wYBOgQ", CppWebApiLoadBoolOff<0xe0>);
	LIB_FUNC("+oqyRiwxW18", (CppWebApiSetOptU32<0x14, 0x18>));
	LIB_FUNC("SQMjAiGtsiI", (CppWebApiSetOptU32<0x70, 0x74>));
	LIB_FUNC("63mPNKdUOZY", (CppWebApiSetOptU32<0x78, 0x7c>));
	LIB_FUNC("9y9YsMBbUq0", CppWebApiStorePtrOff<0x18>);
	LIB_FUNC("6K1g7+ztzAs", CppWebApiStorePtrOff<0x38>);
	LIB_FUNC("dqGIvYiZAso", CppWebApiStorePtrOff<0x38>);
	LIB_FUNC("fwYdaeuRgrM", CppWebApiStorePtrOff<0x38>);
	LIB_FUNC("tFe8YsdlKyc", CppWebApiStorePtrOff<0x38>);
	LIB_FUNC("7VnK1K-gAEU", CppWebApiStorePtrOff<0x40>);
	LIB_FUNC("dVCh5JiPsSY", CppWebApiStringCStr);
	LIB_FUNC("ZL5Znq6YsMY", CppWebApiIndexStride24);
	LIB_FUNC("SJBKLQrHqFw", CppWebApiIterInc24);
	LIB_FUNC("jYAXNHlcQAc", CppWebApiIterNeq8);
	LIB_FUNC("d2JuGu+UcU8", CppWebApiInit3Ptrs);

	// sret copy / iterator helpers
	LIB_FUNC("+DSNphhYdd4", CppWebApiSretCopy24);
	LIB_FUNC("BWDILfRcisI", CppWebApiSretCopy24);
	LIB_FUNC("INgczqD0H+w", CppWebApiSretCopy24);
	LIB_FUNC("VVi2+kwIbCc", CppWebApiSretCopy24);
	LIB_FUNC("anOM+-Ryi+o", CppWebApiSretCopy24);
	LIB_FUNC("0pwb8fOBwpQ", CppWebApiSretCopy20FromOff18);
	LIB_FUNC("-4qn5SHAuoQ", CppWebApiSretZero24);
	LIB_FUNC("88Rk5FV9QAs", CppWebApiSretZero24);
	LIB_FUNC("IBNzGcdOddw", CppWebApiSretZero24);
	LIB_FUNC("JFkvxXYRVS0", CppWebApiSretZero24);
	LIB_FUNC("mqM7+dpduR0", CppWebApiSretZero24);

	// Init / Term / String assign
	LIB_FUNC("UYPxv8MIzGo", CppWebApiReturnOk);
	LIB_FUNC("oTirsxQpqj0", CppWebApiReturnOk);
	LIB_FUNC("BgDtc93upnM", CppWebApiReturnOk);

	// Request / Context methods -> NOT_SIGNED_IN
	LIB_FUNC("-0Vv7HKZaBM", CppWebApiNotSignedIn);
	LIB_FUNC("1hVd+ogdk94", CppWebApiNotSignedIn);
	LIB_FUNC("4V0H+brwuCU", CppWebApiNotSignedIn);
	LIB_FUNC("7X3wSywr7+0", CppWebApiNotSignedIn);
	LIB_FUNC("9YWXkd3AZAk", CppWebApiNotSignedIn);
	LIB_FUNC("BY1jyWLZrcA", CppWebApiNotSignedIn);
	LIB_FUNC("BoakAg6TFe4", CppWebApiNotSignedIn);
	LIB_FUNC("E8pPjlz943E", CppWebApiNotSignedIn);
	LIB_FUNC("JiY4sfHkV34", CppWebApiNotSignedIn);
	LIB_FUNC("Jxct84SbIMg", CppWebApiNotSignedIn);
	LIB_FUNC("LbhH9NeB93I", CppWebApiNotSignedIn);
	LIB_FUNC("RzJr+LF13gI", CppWebApiNotSignedIn);
	LIB_FUNC("VXm5RXt+uJ0", CppWebApiNotSignedIn);
	LIB_FUNC("XuVY56j7GM0", CppWebApiNotSignedIn);
	LIB_FUNC("ZZpDSZob2Bs", CppWebApiNotSignedIn);
	LIB_FUNC("e0n+XvGVWjY", CppWebApiNotSignedIn);
	LIB_FUNC("eVU3cXIJz0w", CppWebApiNotSignedIn);
	LIB_FUNC("fI-bJo6WlXU", CppWebApiNotSignedIn);
	LIB_FUNC("fIzsqjyD5oY", CppWebApiNotSignedIn);
	LIB_FUNC("gglj0cQ9K1E", CppWebApiNotSignedIn);
	LIB_FUNC("hH7KHku1lqs", CppWebApiNotSignedIn);
	LIB_FUNC("iTIgJfwD0MY", CppWebApiNotSignedIn);
	LIB_FUNC("k1-l3-S82-Y", CppWebApiNotSignedIn);
	LIB_FUNC("kVGz48sqNJM", CppWebApiNotSignedIn);
	LIB_FUNC("ogc2cNOobW8", CppWebApiNotSignedIn);
	LIB_FUNC("q+50oeoRpnY", CppWebApiNotSignedIn);
	LIB_FUNC("rPxhVLFJBm4", CppWebApiNotSignedIn);
	LIB_FUNC("sRn6qePT54Q", CppWebApiNotSignedIn);
	LIB_FUNC("xjVhrq2KPJA", CppWebApiNotSignedIn);
	LIB_FUNC("yl3T9brJay4", CppWebApiNotSignedIn);
	LIB_FUNC("z+aXXhCwtKU", CppWebApiNotSignedIn);
}

} // namespace LibNpCppWebApi

LIB_DEFINE(InitNet_1_NpWebApi2) {
	LIB_FUNC("+o9816YQhqQ", LibNpWebApi2::NpWebApi2Initialize);
	LIB_FUNC("Xweb+naPZ8Y", LibNpWebApi2::NpWebApi2GetMemoryPoolStats);
	LIB_FUNC("WV1GwM32NgY", LibNpWebApi2::NpWebApi2PushEventCreateHandle);
	LIB_FUNC("sk54bi6FtYM", LibNpWebApi2::NpWebApi2CreateUserContext);
	LIB_FUNC("9X9+cneTGUU", LibNpWebApi2::NpWebApi2DeleteUserContext);
	LIB_FUNC("3EI-OSJ65Xc", LibNpWebApi2::NpWebApi2CreateRequest);
	LIB_FUNC("lQOCF84lvzw", LibNpWebApi2::NpWebApi2SendRequest);
	LIB_FUNC("OOY9+ObfKec", LibNpWebApi2::NpWebApi2ReadData);
	LIB_FUNC("zpiPsH7dbFQ", LibNpWebApi2::NpWebApi2AbortRequest);
	LIB_FUNC("vvzWO-DvG1s", LibNpWebApi2::NpWebApi2DeleteRequest);
	LIB_FUNC("egOOvrnF6mI", LibNpWebApi2::NpWebApi2AddHttpRequestHeader);
	LIB_FUNC("HwP3aM+c85c", LibNpWebApi2::NpWebApi2GetHttpResponseHeaderValueLength);
	LIB_FUNC("hksbskNToEA", LibNpWebApi2::NpWebApi2GetHttpResponseHeaderValue);
	LIB_FUNC("fIATVMo4Y1w", LibNpWebApi2::NpWebApi2PushEventDeleteHandle);
	LIB_FUNC("NNVf18SlbT8", LibNpWebApi2::NpWebApi2PushEventCreatePushContext);
	LIB_FUNC("AAj9X+4aGYA", LibNpWebApi2::NpWebApi2PushEventStartPushContextCallback);
	LIB_FUNC("QafxeZM3WK4", LibNpWebApi2::NpWebApi2PushEventDeletePushContext);
	LIB_FUNC("MsaFhR+lPE4", LibNpWebApi2::NpWebApi2PushEventCreateFilter);
	LIB_FUNC("fY3QqeNkF8k", LibNpWebApi2::NpWebApi2PushEventRegisterCallback);
	LIB_FUNC("KJdPcOGmK58", LibNpWebApi2::NpWebApi2PushEventDeleteFilter);
	LIB_FUNC("hOnIlcGrO6g", LibNpWebApi2::NpWebApi2PushEventUnregisterCallback);
	LIB_FUNC("lxtHJMwBsaU", LibNpWebApi2::NpWebApi2PushEventRegisterPushContextCallback);
	LIB_FUNC("PmyrbbJSFz0", LibNpWebApi2::NpWebApi2PushEventUnregisterPushContextCallback);
	LIB_FUNC("3Tt9zL3tkoc", LibNpWebApi2::NpWebApi2CheckTimeout);
	LIB_FUNC("bEvXpcEk200", LibNpWebApi2::NpWebApi2Terminate);
	LIB_FUNC("TjAutbrkr60", LibNpWebApi2::NpWebApi2SetRequestTimeout);
	LIB_FUNC("KWkc6Q3tjXc", LibNpWebApi2::NpWebApi2PushEventSetHandleTimeout);
	LibNpCppWebApi::InitNet_1_NpCppWebApi(s);
}

} // namespace LibNpWebApi2

} // namespace Libs
