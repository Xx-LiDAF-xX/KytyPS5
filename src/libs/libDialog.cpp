#include "common/abi.h"
#include "libs/dialog.h"
#include "libs/errno.h"
#include "libs/imeDialog.h"
#include "libs/libs.h"
#include "loader/symbolDatabase.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace Libs {

namespace LibCommonDialog {

LIB_NAME("CommonDialog", "CommonDialog");

namespace CommonDialog = Dialog::CommonDialog;

LIB_DEFINE(InitDialog_1_CommonDialog) {
	LIB_FUNC("uoUpLGNkygk", CommonDialog::CommonDialogInitialize);
	LIB_FUNC("BQ3tey0JmQM", CommonDialog::CommonDialogIsUsed);
}

} // namespace LibCommonDialog

namespace LibImeDialog {

LIB_NAME("ImeDialog", "ImeDialog");

namespace ImeDialog = Dialog::ImeDialog;

LIB_DEFINE(InitDialog_1_ImeDialog) {
	LIB_FUNC("CRD+jSErEJQ", ImeDialog::ImeDialogGetPanelSizeExtended);
	LIB_FUNC("IADmD4tScBY", ImeDialog::ImeDialogGetStatus);
	LIB_FUNC("gyTyVn+bXMw", ImeDialog::ImeDialogTerm);
	LIB_FUNC("x01jxu+vxlc", ImeDialog::ImeDialogGetResult);
	LIB_FUNC("wqsJvRXwl58", ImeDialog::ImeDialogGetPanelSize);
	LIB_FUNC("NUeBrN7hzf0", ImeDialog::ImeDialogInit);
	LIB_FUNC("oBmw4xrmfKs", ImeDialog::ImeDialogAbort);
	LIB_FUNC("8jqzzPioYl8", ImeDialog::ImeDialogGetPanelPositionAndForm);
}

} // namespace LibImeDialog

namespace LibLoginDialog {

LIB_NAME("LoginDialog", "LoginDialog");

namespace LoginDialog = Dialog::LoginDialog;

LIB_DEFINE(InitDialog_1_LoginDialog) {
	LIB_FUNC("qP-EvQRl2Hc", LoginDialog::LoginDialogInitialize);
	LIB_FUNC("vMQJRUKsf3U", LoginDialog::LoginDialogTerminate);
	LIB_FUNC("S56ra1+Tymg", LoginDialog::LoginDialogOpen);
	LIB_FUNC("F0XIzrG5yvw", LoginDialog::LoginDialogClose);
	LIB_FUNC("2rc+egSfb5A", LoginDialog::LoginDialogUpdateStatus);
	LIB_FUNC("HAiWUEwEfGo", LoginDialog::LoginDialogGetStatus);
	LIB_FUNC("Btkx21f1M8k", LoginDialog::LoginDialogGetResult);
	LIB_FUNC("3NPobi5lNmk", LoginDialog::LoginDialogParamInitialize);
}

} // namespace LibLoginDialog

namespace LibSigninDialog {

LIB_NAME("SigninDialog", "SigninDialog");

namespace SigninDialog = Dialog::SigninDialog;

LIB_DEFINE(InitDialog_1_SigninDialog) {
	LIB_FUNC("mlYGfmqE3fQ", SigninDialog::SigninDialogInitialize);
	LIB_FUNC("LXlmS6PvJdU", SigninDialog::SigninDialogTerminate);
	LIB_FUNC("JlpJVoRWv7U", SigninDialog::SigninDialogOpen);
	LIB_FUNC("M3OkENHcyiU", SigninDialog::SigninDialogClose);
	LIB_FUNC("Bw31liTFT3A", SigninDialog::SigninDialogUpdateStatus);
	LIB_FUNC("2m077aeC+PA", SigninDialog::SigninDialogGetStatus);
	LIB_FUNC("nqG7rqnYw1U", SigninDialog::SigninDialogGetResult);
}

} // namespace LibSigninDialog

namespace LibSaveDataDialog {

LIB_NAME("SaveDataDialog", "SaveDataDialog");

namespace SaveDataDialog = Dialog::SaveDataDialog;

LIB_DEFINE(InitDialog_1_SaveDataDialog) {
	LIB_FUNC("ERKzksauAJA", SaveDataDialog::SaveDataDialogGetStatus);
	LIB_FUNC("KK3Bdg1RWK0", SaveDataDialog::SaveDataDialogUpdateStatus);
	LIB_FUNC("YuH2FA7azqQ", SaveDataDialog::SaveDataDialogTerminate);
	LIB_FUNC("V-uEeFKARJU", SaveDataDialog::SaveDataDialogProgressBarInc);
	LIB_FUNC("hay1CfTmLyA", SaveDataDialog::SaveDataDialogProgressBarSetValue);
}

} // namespace LibSaveDataDialog

namespace LibSaveDataDialogNative {

LIB_NAME("SaveDataDialog.native", "SaveDataDialog");

namespace SaveDataDialog = Dialog::SaveDataDialog;

LIB_DEFINE(InitDialog_1_SaveDataDialogNative) {
	LIB_FUNC("fH46Lag88XY", SaveDataDialog::SaveDataDialogClose);
	LIB_FUNC("yEiJ-qqr6Cg", SaveDataDialog::SaveDataDialogGetResult);
	LIB_FUNC("ERKzksauAJA", SaveDataDialog::SaveDataDialogGetStatus);
	LIB_FUNC("s9e3+YpRnzw", SaveDataDialog::SaveDataDialogInitialize);
	LIB_FUNC("en7gNVnh878", SaveDataDialog::SaveDataDialogIsReadyToDisplay);
	LIB_FUNC("4tPhsP6FpDI", SaveDataDialog::SaveDataDialogOpen);
	LIB_FUNC("V-uEeFKARJU", SaveDataDialog::SaveDataDialogProgressBarInc);
	LIB_FUNC("hay1CfTmLyA", SaveDataDialog::SaveDataDialogProgressBarSetValue);
	LIB_FUNC("YuH2FA7azqQ", SaveDataDialog::SaveDataDialogTerminate);
	LIB_FUNC("KK3Bdg1RWK0", SaveDataDialog::SaveDataDialogUpdateStatus);
}

} // namespace LibSaveDataDialogNative

namespace LibMsgDialog {

LIB_NAME("MsgDialog.native", "MsgDialog");

namespace MsgDialog = Dialog::MsgDialog;

LIB_DEFINE(InitDialog_1_MsgDialog) {
	LIB_FUNC("HTrcDKlFKuM", MsgDialog::MsgDialogClose);
	LIB_FUNC("Lr8ovHH9l6A", MsgDialog::MsgDialogGetResult);
	LIB_FUNC("CWVW78Qc3fI", MsgDialog::MsgDialogGetStatus);
	LIB_FUNC("lDqxaY1UbEo", MsgDialog::MsgDialogInitialize);
	LIB_FUNC("b06Hh0DPEaE", MsgDialog::MsgDialogOpen);
	LIB_FUNC("Gc5k1qcK4fs", MsgDialog::MsgDialogProgressBarInc);
	LIB_FUNC("6H-71OdrpXM", MsgDialog::MsgDialogProgressBarSetMsg);
	LIB_FUNC("wTpfglkmv34", MsgDialog::MsgDialogProgressBarSetValue);
	LIB_FUNC("ePw-kqZmelo", MsgDialog::MsgDialogTerminate);
	LIB_FUNC("6fIC3XKt2k0", MsgDialog::MsgDialogUpdateStatus);
}

} // namespace LibMsgDialog

namespace LibErrorDialog {

LIB_NAME("ErrorDialog", "ErrorDialog");

namespace ErrorDialog = Dialog::ErrorDialog;

LIB_DEFINE(InitDialog_1_ErrorDialog) {
	LIB_FUNC("ekXHb1kDBl0", ErrorDialog::ErrorDialogClose);
	LIB_FUNC("t2FvHRXzgqk", ErrorDialog::ErrorDialogGetStatus);
	LIB_FUNC("I88KChlynSs", ErrorDialog::ErrorDialogInitialize);
	LIB_FUNC("M2ZF-ClLhgY", ErrorDialog::ErrorDialogOpen);
	LIB_FUNC("9XAxK2PMwk8", ErrorDialog::ErrorDialogTerminate);
	LIB_FUNC("WWiGuh9XfgQ", ErrorDialog::ErrorDialogUpdateStatus);
}

} // namespace LibErrorDialog

namespace LibPlayerInvitationDialog {

LIB_NAME("PlayerInvitationDialog", "PlayerInvitationDialog");

constexpr int COMMON_DIALOG_STATUS_NONE        = 0;
constexpr int COMMON_DIALOG_STATUS_INITIALIZED = 1;
constexpr int COMMON_DIALOG_STATUS_FINISHED    = 3;
constexpr int COMMON_DIALOG_RESULT_USER_CANCELED = 1;

constexpr int COMMON_DIALOG_ERROR_NOT_INITIALIZED     = static_cast<int>(0x80B80003u);
constexpr int COMMON_DIALOG_ERROR_ALREADY_INITIALIZED = static_cast<int>(0x80B80004u);
constexpr int COMMON_DIALOG_ERROR_NOT_FINISHED        = static_cast<int>(0x80B80005u);
constexpr int COMMON_DIALOG_ERROR_ARG_NULL            = static_cast<int>(0x80B8000Du);

struct PlayerInvitationDialogResult {
	uint32_t version;
	int32_t  result;
	uint8_t  reserved[32];
};

static_assert(sizeof(PlayerInvitationDialogResult) == 40 &&
              offsetof(PlayerInvitationDialogResult, result) == 4);

static int g_player_invitation_status = COMMON_DIALOG_STATUS_NONE;

static int KYTY_SYSV_ABI PlayerInvitationDialogInitialize(const void* /*param*/) {
	PRINT_NAME();
	if (g_player_invitation_status != COMMON_DIALOG_STATUS_NONE) {
		return COMMON_DIALOG_ERROR_ALREADY_INITIALIZED;
	}
	g_player_invitation_status = COMMON_DIALOG_STATUS_INITIALIZED;
	return OK;
}

static int KYTY_SYSV_ABI PlayerInvitationDialogTerminate() {
	PRINT_NAME();
	if (g_player_invitation_status == COMMON_DIALOG_STATUS_NONE) {
		return COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	g_player_invitation_status = COMMON_DIALOG_STATUS_NONE;
	return OK;
}

static int KYTY_SYSV_ABI PlayerInvitationDialogOpen(const void* param) {
	PRINT_NAME();
	if (g_player_invitation_status == COMMON_DIALOG_STATUS_NONE) {
		return COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	if (param == nullptr) {
		return COMMON_DIALOG_ERROR_ARG_NULL;
	}
	g_player_invitation_status = COMMON_DIALOG_STATUS_FINISHED;
	return OK;
}

static int KYTY_SYSV_ABI PlayerInvitationDialogGetStatus() {
	PRINT_NAME();
	return g_player_invitation_status;
}

static int KYTY_SYSV_ABI PlayerInvitationDialogUpdateStatus() {
	PRINT_NAME();
	return g_player_invitation_status;
}

static int KYTY_SYSV_ABI PlayerInvitationDialogGetResult(PlayerInvitationDialogResult* result) {
	PRINT_NAME();
	if (g_player_invitation_status == COMMON_DIALOG_STATUS_NONE) {
		return COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	if (result == nullptr) {
		return COMMON_DIALOG_ERROR_ARG_NULL;
	}
	if (g_player_invitation_status != COMMON_DIALOG_STATUS_FINISHED) {
		return COMMON_DIALOG_ERROR_NOT_FINISHED;
	}
	std::memset(result, 0, sizeof(*result));
	result->version = 1;
	result->result  = COMMON_DIALOG_RESULT_USER_CANCELED;
	return OK;
}

static int KYTY_SYSV_ABI PlayerInvitationDialogClose() {
	PRINT_NAME();
	if (g_player_invitation_status == COMMON_DIALOG_STATUS_NONE) {
		return COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	g_player_invitation_status = COMMON_DIALOG_STATUS_FINISHED;
	return OK;
}

LIB_DEFINE(InitDialog_1_PlayerInvitationDialog) {
	LIB_FUNC("JDwx3Bl4bB4", PlayerInvitationDialogInitialize);
	LIB_FUNC("gDm5a6GSE94", PlayerInvitationDialogTerminate);
	LIB_FUNC("rKPTlHwGa4k", PlayerInvitationDialogOpen);
	LIB_FUNC("Zo52g0A1XDw", PlayerInvitationDialogClose);
	LIB_FUNC("t260bA5N4uA", PlayerInvitationDialogGetStatus);
	LIB_FUNC("kFhuwHrIUqs", PlayerInvitationDialogUpdateStatus);
	LIB_FUNC("AhqlQ8cngrk", PlayerInvitationDialogGetResult);
}

} // namespace LibPlayerInvitationDialog

namespace LibCdlgG2P {

LIB_NAME("CdlgG2P", "CdlgG2P");

struct G2PDialogResult {
	uint64_t size;
	int32_t  result;
	uint8_t  reserved[60];
};

static_assert(sizeof(G2PDialogResult) == 72 && offsetof(G2PDialogResult, result) == 8);

static int g_g2p_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE;

static int KYTY_SYSV_ABI G2PDialogInitialize() {
	PRINT_NAME();
	if (g_g2p_status != LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_ALREADY_INITIALIZED;
	}
	g_g2p_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_INITIALIZED;
	return OK;
}

static int KYTY_SYSV_ABI G2PDialogTerminate() {
	PRINT_NAME();
	if (g_g2p_status == LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	g_g2p_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE;
	return OK;
}

static int KYTY_SYSV_ABI G2PDialogOpen(const void* param) {
	PRINT_NAME();
	if (g_g2p_status == LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	if (param == nullptr) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_ARG_NULL;
	}
	g_g2p_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_FINISHED;
	return OK;
}

static int KYTY_SYSV_ABI G2PDialogGetStatus() {
	PRINT_NAME();
	return g_g2p_status;
}

static int KYTY_SYSV_ABI G2PDialogUpdateStatus() {
	PRINT_NAME();
	return g_g2p_status;
}

static int KYTY_SYSV_ABI G2PDialogGetResult(G2PDialogResult* result) {
	PRINT_NAME();
	if (g_g2p_status == LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	if (result == nullptr) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_ARG_NULL;
	}
	if (g_g2p_status != LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_FINISHED) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_FINISHED;
	}
	std::memset(result, 0, sizeof(*result));
	result->size   = sizeof(*result);
	result->result = LibPlayerInvitationDialog::COMMON_DIALOG_RESULT_USER_CANCELED;
	return OK;
}

LIB_DEFINE(InitDialog_1_CdlgG2P) {
	LIB_FUNC("SWRH9B4oil8", G2PDialogInitialize);
	LIB_FUNC("jdhjw0pRmyQ", G2PDialogTerminate);
	LIB_FUNC("biwS5HG-DBY", G2PDialogOpen);
	LIB_FUNC("Wi6pRLPS8cc", G2PDialogGetStatus);
	LIB_FUNC("tkRwnzG4Tus", G2PDialogUpdateStatus);
	LIB_FUNC("vpA-xXvhfeY", G2PDialogGetResult);
}

} // namespace LibCdlgG2P

namespace LibCdlgPlayerReview {

LIB_NAME("CdlgPlayerReview", "CdlgPlayerReview");

struct PlayerReviewDialogResult {
	uint64_t size;
	int32_t  result;
	uint8_t  reserved[60];
};

static_assert(sizeof(PlayerReviewDialogResult) == 72 &&
              offsetof(PlayerReviewDialogResult, result) == 8);

static int g_player_review_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE;

static int KYTY_SYSV_ABI PlayerReviewDialogInitialize() {
	PRINT_NAME();
	if (g_player_review_status != LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_ALREADY_INITIALIZED;
	}
	g_player_review_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_INITIALIZED;
	return OK;
}

static int KYTY_SYSV_ABI PlayerReviewDialogTerminate() {
	PRINT_NAME();
	if (g_player_review_status == LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	g_player_review_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE;
	return OK;
}

static int KYTY_SYSV_ABI PlayerReviewDialogOpen(const void* param) {
	PRINT_NAME();
	if (g_player_review_status == LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	if (param == nullptr) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_ARG_NULL;
	}
	g_player_review_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_FINISHED;
	return OK;
}

static int KYTY_SYSV_ABI PlayerReviewDialogGetStatus() {
	PRINT_NAME();
	return g_player_review_status;
}

static int KYTY_SYSV_ABI PlayerReviewDialogUpdateStatus() {
	PRINT_NAME();
	return g_player_review_status;
}

static int KYTY_SYSV_ABI PlayerReviewDialogGetResult(PlayerReviewDialogResult* result) {
	PRINT_NAME();
	if (g_player_review_status == LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	if (result == nullptr) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_ARG_NULL;
	}
	if (g_player_review_status != LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_FINISHED) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_FINISHED;
	}
	std::memset(result, 0, sizeof(*result));
	result->size   = sizeof(*result);
	result->result = LibPlayerInvitationDialog::COMMON_DIALOG_RESULT_USER_CANCELED;
	return OK;
}

LIB_DEFINE(InitDialog_1_CdlgPlayerReview) {
	LIB_FUNC("UtXl-tmi7iw", PlayerReviewDialogInitialize);
	LIB_FUNC("RmJKkzZFNFA", PlayerReviewDialogTerminate);
	LIB_FUNC("CtygVRCL+bA", PlayerReviewDialogOpen);
	LIB_FUNC("UYw6RlK7bcQ", PlayerReviewDialogGetStatus);
	LIB_FUNC("4J5F23VgTjY", PlayerReviewDialogUpdateStatus);
	LIB_FUNC("VuKbx6zlEG4", PlayerReviewDialogGetResult);
}

} // namespace LibCdlgPlayerReview

namespace LibPlayGoDialog {

LIB_NAME("PlayGoDialog", "PlayGoDialog");

struct PlayGoDialogResult {
	int32_t mode;
	int32_t result;
	uint8_t reserved[32];
};

static_assert(sizeof(PlayGoDialogResult) == 40 && offsetof(PlayGoDialogResult, result) == 4);

static int g_playgo_dialog_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE;

static int KYTY_SYSV_ABI PlayGoDialogInitialize() {
	PRINT_NAME();
	if (g_playgo_dialog_status != LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_ALREADY_INITIALIZED;
	}
	g_playgo_dialog_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_INITIALIZED;
	return OK;
}

static int KYTY_SYSV_ABI PlayGoDialogTerminate() {
	PRINT_NAME();
	if (g_playgo_dialog_status == LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	g_playgo_dialog_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE;
	return OK;
}

static int KYTY_SYSV_ABI PlayGoDialogOpen(const void* param) {
	PRINT_NAME();
	if (g_playgo_dialog_status == LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	if (param == nullptr) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_ARG_NULL;
	}
	g_playgo_dialog_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_FINISHED;
	return OK;
}

static int KYTY_SYSV_ABI PlayGoDialogClose() {
	PRINT_NAME();
	if (g_playgo_dialog_status == LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	g_playgo_dialog_status = LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_FINISHED;
	return OK;
}

static int KYTY_SYSV_ABI PlayGoDialogUpdateStatus() {
	PRINT_NAME();
	return g_playgo_dialog_status;
}

static int KYTY_SYSV_ABI PlayGoDialogGetResult(PlayGoDialogResult* result) {
	PRINT_NAME();
	if (g_playgo_dialog_status == LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_NONE) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_INITIALIZED;
	}
	if (result == nullptr) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_ARG_NULL;
	}
	if (g_playgo_dialog_status != LibPlayerInvitationDialog::COMMON_DIALOG_STATUS_FINISHED) {
		return LibPlayerInvitationDialog::COMMON_DIALOG_ERROR_NOT_FINISHED;
	}
	std::memset(result, 0, sizeof(*result));
	result->result = OK;
	return OK;
}

LIB_DEFINE(InitDialog_1_PlayGoDialog) {
	LIB_FUNC("fECamTJKpsM", PlayGoDialogInitialize);
	LIB_FUNC("okgIGdr5Iz0", PlayGoDialogTerminate);
	LIB_FUNC("kHd72ukqbxw", PlayGoDialogOpen);
	LIB_FUNC("fbigNQiZpm0", PlayGoDialogClose);
	LIB_FUNC("Yb60K7BST48", PlayGoDialogUpdateStatus);
	LIB_FUNC("wx9TDplJKB4", PlayGoDialogGetResult);
}

} // namespace LibPlayGoDialog

LIB_DEFINE(InitDialog_1) {
	LibCommonDialog::InitDialog_1_CommonDialog(s);
	LibImeDialog::InitDialog_1_ImeDialog(s);
	LibLoginDialog::InitDialog_1_LoginDialog(s);
	LibSigninDialog::InitDialog_1_SigninDialog(s);
	LibSaveDataDialog::InitDialog_1_SaveDataDialog(s);
	LibSaveDataDialogNative::InitDialog_1_SaveDataDialogNative(s);
	LibMsgDialog::InitDialog_1_MsgDialog(s);
	LibErrorDialog::InitDialog_1_ErrorDialog(s);
	LibPlayerInvitationDialog::InitDialog_1_PlayerInvitationDialog(s);
	LibCdlgG2P::InitDialog_1_CdlgG2P(s);
	LibCdlgPlayerReview::InitDialog_1_CdlgPlayerReview(s);
	LibPlayGoDialog::InitDialog_1_PlayGoDialog(s);
}

} // namespace Libs
