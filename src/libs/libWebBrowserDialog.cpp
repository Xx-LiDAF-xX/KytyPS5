#include "common/abi.h"
#include "libs/errno.h"
#include "libs/libs.h"
#include "loader/symbolDatabase.h"

#include <cstdint>
#include <cstring>

namespace Libs {

LIB_NAME("WebBrowserDialog", "WebBrowserDialog");

namespace WebBrowserDialog {

constexpr int WEB_BROWSER_DIALOG_STATUS_NONE        = 0;
constexpr int WEB_BROWSER_DIALOG_STATUS_INITIALIZED = 1;
constexpr int WEB_BROWSER_DIALOG_STATUS_FINISHED    = 3;

constexpr int WEB_BROWSER_DIALOG_RESULT_USER_CANCELED = 1;

constexpr int WEB_BROWSER_DIALOG_ERROR_NOT_INITIALIZED     = static_cast<int>(0x80B80003u);
constexpr int WEB_BROWSER_DIALOG_ERROR_ALREADY_INITIALIZED = static_cast<int>(0x80B80004u);
constexpr int WEB_BROWSER_DIALOG_ERROR_NOT_FINISHED        = static_cast<int>(0x80B80005u);
constexpr int WEB_BROWSER_DIALOG_ERROR_ARG_NULL            = static_cast<int>(0x80B8000Du);

struct WebBrowserDialogResult {
	int32_t result;
	int32_t reserved[3];
};

static_assert(sizeof(WebBrowserDialogResult) == 16);

static int g_web_browser_dialog_status = WEB_BROWSER_DIALOG_STATUS_NONE;

int KYTY_SYSV_ABI WebBrowserDialogInitialize() {
	PRINT_NAME();
	if (g_web_browser_dialog_status != WEB_BROWSER_DIALOG_STATUS_NONE) {
		return WEB_BROWSER_DIALOG_ERROR_ALREADY_INITIALIZED;
	}
	g_web_browser_dialog_status = WEB_BROWSER_DIALOG_STATUS_INITIALIZED;
	return OK;
}

int KYTY_SYSV_ABI WebBrowserDialogTerminate() {
	PRINT_NAME();
	if (g_web_browser_dialog_status == WEB_BROWSER_DIALOG_STATUS_NONE) {
		return WEB_BROWSER_DIALOG_ERROR_NOT_INITIALIZED;
	}
	g_web_browser_dialog_status = WEB_BROWSER_DIALOG_STATUS_NONE;
	return OK;
}

static int KYTY_SYSV_ABI WebBrowserDialogOpen(const void* param) {
	PRINT_NAME();
	if (g_web_browser_dialog_status == WEB_BROWSER_DIALOG_STATUS_NONE) {
		return WEB_BROWSER_DIALOG_ERROR_NOT_INITIALIZED;
	}
	if (param == nullptr) {
		return WEB_BROWSER_DIALOG_ERROR_ARG_NULL;
	}
	g_web_browser_dialog_status = WEB_BROWSER_DIALOG_STATUS_FINISHED;
	return OK;
}

static int KYTY_SYSV_ABI WebBrowserDialogOpenForPredeterminedContent(const void* param) {
	PRINT_NAME();
	if (g_web_browser_dialog_status == WEB_BROWSER_DIALOG_STATUS_NONE) {
		return WEB_BROWSER_DIALOG_ERROR_NOT_INITIALIZED;
	}
	if (param == nullptr) {
		return WEB_BROWSER_DIALOG_ERROR_ARG_NULL;
	}
	g_web_browser_dialog_status = WEB_BROWSER_DIALOG_STATUS_FINISHED;
	return OK;
}

static int KYTY_SYSV_ABI WebBrowserDialogClose() {
	PRINT_NAME();
	if (g_web_browser_dialog_status == WEB_BROWSER_DIALOG_STATUS_NONE) {
		return WEB_BROWSER_DIALOG_ERROR_NOT_INITIALIZED;
	}
	g_web_browser_dialog_status = WEB_BROWSER_DIALOG_STATUS_FINISHED;
	return OK;
}

static int KYTY_SYSV_ABI WebBrowserDialogGetStatus() {
	PRINT_NAME();
	return g_web_browser_dialog_status;
}

static int KYTY_SYSV_ABI WebBrowserDialogGetResult(WebBrowserDialogResult* result) {
	PRINT_NAME();
	if (g_web_browser_dialog_status == WEB_BROWSER_DIALOG_STATUS_NONE) {
		return WEB_BROWSER_DIALOG_ERROR_NOT_INITIALIZED;
	}
	if (result == nullptr) {
		return WEB_BROWSER_DIALOG_ERROR_ARG_NULL;
	}
	if (g_web_browser_dialog_status != WEB_BROWSER_DIALOG_STATUS_FINISHED) {
		return WEB_BROWSER_DIALOG_ERROR_NOT_FINISHED;
	}
	std::memset(result, 0, sizeof(*result));
	result->result = WEB_BROWSER_DIALOG_RESULT_USER_CANCELED;
	return OK;
}

static int KYTY_SYSV_ABI WebBrowserDialogResetCookie() {
	PRINT_NAME();
	return OK;
}

} // namespace WebBrowserDialog

LIB_DEFINE(InitWebBrowserDialog_1) {
	LIB_FUNC("CFTG6a8TjOU", WebBrowserDialog::WebBrowserDialogGetStatus);
	LIB_FUNC("h1dR-t5ISgg", WebBrowserDialog::WebBrowserDialogGetStatus);
	LIB_FUNC("FraP7debcdg", WebBrowserDialog::WebBrowserDialogOpen);
	LIB_FUNC("O7dIZQrwVFY", WebBrowserDialog::WebBrowserDialogOpenForPredeterminedContent);
	LIB_FUNC("PSK+Eik919Q", WebBrowserDialog::WebBrowserDialogClose);
	LIB_FUNC("vCaW0fgVQmc", WebBrowserDialog::WebBrowserDialogGetResult);
	LIB_FUNC("Cya+jvTtPqg", WebBrowserDialog::WebBrowserDialogResetCookie);
}

} // namespace Libs
