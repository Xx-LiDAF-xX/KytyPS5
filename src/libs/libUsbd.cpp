#include "common/abi.h"
#include "common/threads.h"
#include "libs/errno.h"
#include "libs/libs.h"
#include "loader/symbolDatabase.h"

#include <cstdint>
#include <cstdlib>

namespace Libs {

LIB_NAME("Usbd", "Usbd");

namespace Usbd {

constexpr uint32_t POLL_INTERVAL_MS          = 16;
constexpr int32_t  USBD_ERROR_NO_DEVICE      = static_cast<int32_t>(0x80240004u);

static int KYTY_SYSV_ABI UsbdInit() {
	PRINT_NAME();

	return OK;
}

static int KYTY_SYSV_ABI UsbdExit() {
	PRINT_NAME();

	return OK;
}

static int KYTY_SYSV_ABI UsbdHandleEventsTimeout() {
	PRINT_NAME();

	// Avoid a busy loop while USB events are unimplemented.
	Common::Thread::SleepMicro(POLL_INTERVAL_MS * 1000);

	return OK;
}

static int64_t KYTY_SYSV_ABI UsbdGetDeviceList(void*** list) {
	PRINT_NAME();

	if (list != nullptr) {
		*list = nullptr;
	}
	return 0;
}

static void KYTY_SYSV_ABI UsbdFreeDeviceList(void** /*list*/, int /*unref_devices*/) {
	PRINT_NAME();
}

static void* KYTY_SYSV_ABI UsbdAllocTransfer(int /*iso_packets*/) {
	PRINT_NAME();
	return std::calloc(1, 128);
}

static void KYTY_SYSV_ABI UsbdFreeTransfer(void* transfer) {
	PRINT_NAME();
	std::free(transfer);
}

static void KYTY_SYSV_ABI UsbdFillInterruptTransfer(void* /*transfer*/, void* /*dev_handle*/,
                                                    uint8_t /*endpoint*/, uint8_t* /*buffer*/,
                                                    int /*length*/, void* /*callback*/,
                                                    void* /*user_data*/, uint32_t /*timeout*/) {
	PRINT_NAME();
}

static int KYTY_SYSV_ABI UsbdNoDevice() {
	PRINT_NAME();
	return USBD_ERROR_NO_DEVICE;
}

static void KYTY_SYSV_ABI UsbdVoidNoOp() {
	PRINT_NAME();
}

static void* KYTY_SYSV_ABI UsbdRefDevice(void* dev) {
	PRINT_NAME();
	return dev;
}

static uint8_t KYTY_SYSV_ABI UsbdReturnZeroU8() {
	PRINT_NAME();
	return 0;
}

static int KYTY_SYSV_ABI UsbdReturnZero() {
	PRINT_NAME();
	return 0;
}

static int KYTY_SYSV_ABI UsbdEventHandlingOk() {
	PRINT_NAME();
	return 1;
}

} // namespace Usbd

LIB_DEFINE(InitUsbd_1) {
	LIB_FUNC("TOhg7P6kTH4", Usbd::UsbdInit);
	LIB_FUNC("Fq6+0Fm55xU", Usbd::UsbdExit);
	LIB_FUNC("+wU6CGuZcWk", Usbd::UsbdHandleEventsTimeout);
	LIB_FUNC("8qB9Ar4P5nc", Usbd::UsbdGetDeviceList);
	LIB_FUNC("EQ6SCLMqzkM", Usbd::UsbdFreeDeviceList);
	LIB_FUNC("0ktE1PhzGFU", Usbd::UsbdAllocTransfer);
	LIB_FUNC("-sgi7EeLSO8", Usbd::UsbdFreeTransfer);
	LIB_FUNC("t3J5pXxhJlI", Usbd::UsbdFillInterruptTransfer);
	LIB_FUNC("L0EHgZZNVas", Usbd::UsbdNoDevice);
	LIB_FUNC("-KNh1VFIzlM", Usbd::UsbdNoDevice);
	LIB_FUNC("RRKFcKQ1Ka4", Usbd::UsbdNoDevice);
	LIB_FUNC("VJ6oMq-Di2U", Usbd::UsbdNoDevice);
	LIB_FUNC("AE+mHBHneyk", Usbd::UsbdNoDevice);
	LIB_FUNC("REfUTmTchMw", Usbd::UsbdNoDevice);
	LIB_FUNC("FhU9oYrbXoA", Usbd::UsbdNoDevice);
	LIB_FUNC("hvMn0QJXj5g", Usbd::UsbdNoDevice);
	LIB_FUNC("BKMEGvfCPyU", Usbd::UsbdNoDevice);
	LIB_FUNC("bhomgbiQgeo", Usbd::UsbdNoDevice);
	LIB_FUNC("S1o1C6yOt5g", Usbd::UsbdNoDevice);
	LIB_FUNC("Dkm5qe8j3XE", Usbd::UsbdNoDevice);
	LIB_FUNC("g2oYm1DitDg", Usbd::UsbdNoDevice);
	LIB_FUNC("RLf56F-WjKQ", Usbd::UsbdReturnZero);
	LIB_FUNC("MlW6deWfPp0", Usbd::UsbdReturnZero);
	LIB_FUNC("t7WE9mb1TB8", Usbd::UsbdReturnZeroU8);
	LIB_FUNC("GjlCrU4GcIY", Usbd::UsbdReturnZeroU8);
	LIB_FUNC("e7gp1xhu6RI", Usbd::UsbdEventHandlingOk);
	LIB_FUNC("HarYYlaFGJY", Usbd::UsbdVoidNoOp);
	LIB_FUNC("Hvd3S--n25w", Usbd::UsbdVoidNoOp);
	LIB_FUNC("OULgIo1zAsA", Usbd::UsbdVoidNoOp);
	LIB_FUNC("U1t1SoJvV-A", Usbd::UsbdRefDevice);
}

} // namespace Libs
