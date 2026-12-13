#include "common/abi.h"
#include "common/logging/log.h"
#include "libs/errno.h"
#include "libs/libs.h"
#include "loader/symbolDatabase.h"

namespace Libs {

LIB_NAME("BluetoothHid", "BluetoothHid");

namespace BluetoothHid {

static int KYTY_SYSV_ABI BluetoothHidInit() {
	PRINT_NAME();

	return OK;
}

static int KYTY_SYSV_ABI BluetoothHidRegisterDevice() {
	PRINT_NAME();

	return OK;
}

// Callback signature is unverified; the stub never invokes it.
static int KYTY_SYSV_ABI BluetoothHidRegisterCallback(uint64_t callback_func) {
	PRINT_NAME();

	LOGF("\t callback_func = 0x%016" PRIx64 "\n", callback_func);

	return OK;
}

constexpr int BLUETOOTH_HID_ERROR_NOT_FOUND = static_cast<int>(0x80650002u);

static int KYTY_SYSV_ABI BluetoothHidUnregisterCallback() {
	PRINT_NAME();
	return OK;
}

static int KYTY_SYSV_ABI BluetoothHidUnregisterDevice() {
	PRINT_NAME();
	return OK;
}

static int KYTY_SYSV_ABI BluetoothHidGetDeviceName(int32_t /*device_id*/, char* name,
                                                   size_t size) {
	PRINT_NAME();
	if (name != nullptr && size > 0) {
		name[0] = '\0';
	}
	return BLUETOOTH_HID_ERROR_NOT_FOUND;
}

static int KYTY_SYSV_ABI BluetoothHidStubOk() {
	PRINT_NAME();
	return OK;
}

} // namespace BluetoothHid

LIB_DEFINE(InitBluetoothHid_1) {
	LIB_FUNC("tul3-GzejQc", BluetoothHid::BluetoothHidInit);
	LIB_FUNC("4FUZ+c52d2k", BluetoothHid::BluetoothHidRegisterDevice);
	LIB_FUNC("4Ypfo9RIwfM", BluetoothHid::BluetoothHidRegisterCallback);
	LIB_FUNC("upEB3XUvH8o", BluetoothHid::BluetoothHidUnregisterCallback);
	LIB_FUNC("u+lIalCYOho", BluetoothHid::BluetoothHidUnregisterDevice);
	LIB_FUNC("eGVPAJ+M5A8", BluetoothHid::BluetoothHidGetDeviceName);
	LIB_FUNC("Ih3xsOhFi8A", BluetoothHid::BluetoothHidStubOk);
	LIB_FUNC("hAgb6kz3UcU", BluetoothHid::BluetoothHidStubOk);
}

} // namespace Libs
