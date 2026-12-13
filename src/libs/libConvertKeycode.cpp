#include "common/abi.h"
#include "common/logging/log.h"
#include "libs/errno.h"
#include "libs/libs.h"
#include "loader/symbolDatabase.h"

namespace Libs {

LIB_NAME("ConvertKeycode", "ConvertKeycode");

namespace ConvertKeycode {

constexpr int CONVERT_KEYCODE_ERROR_INVALID_ADDRESS = -2135162831; // 0x80bc0031
constexpr int CONVERT_KEYCODE_ERROR_INVALID_USER_ID = -2135162864; // 0x80bc0010

static int KYTY_SYSV_ABI ConvertKeycodeGetImeKeyboardType(int32_t user_id, uint32_t* type) {
	PRINT_NAME();

	LOGF("\t user_id = %d\n", user_id);

	if (type == nullptr) {
		return CONVERT_KEYCODE_ERROR_INVALID_ADDRESS;
	}
	if (user_id < 0) {
		return CONVERT_KEYCODE_ERROR_INVALID_USER_ID;
	}
	*type = 0;
	return OK;
}

static int KYTY_SYSV_ABI ConvertKeycodeGetCharacter(uint32_t /*keycode*/, uint32_t /*modifiers*/,
                                                    uint32_t* out_char) {
	PRINT_NAME();
	if (out_char == nullptr) {
		return CONVERT_KEYCODE_ERROR_INVALID_ADDRESS;
	}
	*out_char = 0;
	return OK;
}

static int KYTY_SYSV_ABI ConvertKeycodeGetVirtualKeycode(uint32_t /*keycode*/,
                                                         uint32_t* out_vkey) {
	PRINT_NAME();
	if (out_vkey == nullptr) {
		return CONVERT_KEYCODE_ERROR_INVALID_ADDRESS;
	}
	*out_vkey = 0;
	return OK;
}

} // namespace ConvertKeycode

LIB_DEFINE(InitConvertKeycode_1) {
	LIB_FUNC("mUuUOWI-C+0", ConvertKeycode::ConvertKeycodeGetImeKeyboardType);
	LIB_FUNC("QjGCaJbRib4", ConvertKeycode::ConvertKeycodeGetCharacter);
	LIB_FUNC("vIsoJsLvvlM", ConvertKeycode::ConvertKeycodeGetVirtualKeycode);
}

} // namespace Libs
