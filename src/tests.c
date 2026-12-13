// The test results are in:
// You ARE the father

#include <gccore.h>
#include <stdlib.h>
#include <string.h>
#include <wiiuse/wpad.h>

#include "utils.h"
#include "globals.h"
#include "3rdparty/otp.h"
#include "boot2.h"
#include "tests.h"
#include "menu.h"

u8 console_type = CONSOLE_UNK;
u8 bootmii_status = BOOTMII_NO;
u8 can_hbc = 0;
u8 tests_passed = 0;
u8 is_ohbc_installed = 0;

u8 get_console_type() {
	if (IS_CAFE) return CONSOLE_WIIU;

        int fd = IOS_Open("/dev/dolphin", 1);
        if(fd >= 0) {
                IOS_Close(fd);
                return CONSOLE_DOLPHIN;
        }
        IOS_Close(fd);

	u8 otp_data[128];

	otp_read(&otp_data, 0x14, 0x10);

	switch (otp_data[0]) {
		case 0xEB:
			return CONSOLE_RETAIL;
		case 0xA1:
			return CONSOLE_DEVEL;
		case 0x63:
			return CONSOLE_KOREAN;
		default:
			return CONSOLE_UNK;
	}
}

u8 is_title_installed(u64 title_id) {
	s32 ret;
	u32 x;

	ret = ES_GetTitleContentsCount(title_id, &x);

	if (ret < 0)
		return 0;

	if (x <= 0)
		return 0;
	
	return 1;
}

static const u8 boot1a_retail[20] = {
	0xb3, 0x0c, 0x32, 0xb9, 0x62, 0xc7, 0xcd, 0x08, 0xab, 0xe3,
	0x3d, 0x01, 0x5b, 0x9b, 0x8b, 0x1d, 0xb1, 0x09, 0x75, 0x44
};

static const u8 boot1b_retail[20] = {
	0xef, 0x3e, 0xf7, 0x81, 0x09, 0x60, 0x8d, 0x56, 0xdf, 0x56,
	0x79, 0xa6, 0xf9, 0x2e, 0x13, 0xf7, 0x8b, 0xbd, 0xdf, 0xdf
};

static const u8 boot1a_dev[20] = {
	0x28, 0x8e, 0xed, 0xc2, 0x40, 0x13, 0xe8, 0x59, 0x5d, 0xd0,
	0xb1, 0x6d, 0x7d, 0x06, 0x23, 0x57, 0xed, 0x55, 0xdb, 0xb2
};

static const u8 boot1b_dev[20] = {
	0x4c, 0x36, 0x42, 0xde, 0x89, 0x0c, 0xea, 0x8a, 0x07, 0x12,
	0xd1, 0x45, 0x54, 0xc2, 0x17, 0xf0, 0x60, 0xa4, 0xfc, 0x2c
};

u8 get_bootmii_status() {
	static const u8 zero_hash[20] = { 0 };
	u8 otp_data[20];
	u8 boot1_hash[20];

	if ((console_type != CONSOLE_RETAIL) && (console_type != CONSOLE_DEVEL)) {
		return BOOTMII_NO;
	}

	otp_read(otp_data, 0x00, 0x14);

	if (console_type == CONSOLE_RETAIL) {
		if (memcmp(otp_data, boot1a_retail, 20) == 0 ||
		    memcmp(otp_data, boot1b_retail, 20) == 0) {
			return BOOTMII_YES;
		}
		return BOOTMII_PARTIAL;
	}

	if (memcmp(otp_data, zero_hash, 20) == 0) {
		if (get_boot1_hash(boot1_hash) < 0)
			return BOOTMII_PARTIAL;
	} else {
		memcpy(boot1_hash, otp_data, 20);
	}

	if (memcmp(boot1_hash, boot1a_dev, 20) == 0 ||
	    memcmp(boot1_hash, boot1b_dev, 20) == 0) {
		return BOOTMII_YES;
	}

	return BOOTMII_PARTIAL;
}

void run_tests() {
	console_type = get_console_type();
	if ((console_type == CONSOLE_RETAIL) || (console_type == CONSOLE_DEVEL)) can_hbc = 1;
	bootmii_status = get_bootmii_status();
	is_ohbc_installed = is_title_installed(HBC_TID);

	tests_passed += can_hbc;
	tests_passed += bootmii_status;
}

void print_test_results() {
	printf("   The test results are in:");
	
	text_newline();
	text_newline();

	printf("The Homebrew Channel: ");
	if (can_hbc) {
		print_color(GREEN, "Can be installed");
	} else {
		print_color(RED, "Can NOT be installed");
		text_newline();
		printf("   Installation of the Homebrew Channel is currently");
	    text_newline();
		switch (console_type) {
			case CONSOLE_DOLPHIN:
				printf("   not supported on Dolphin.");
				break;
			case CONSOLE_WIIU:
				printf("   not supported on the Wii U.");
				break;
			case CONSOLE_DEVEL:
				printf("   not supported on development consoles.");
				break;
			default:
				printf("   not supported for your console.");
				break;
		}
	}

	text_newline();
	text_newline();

	printf("BootMii: ");
	if (bootmii_status == BOOTMII_YES) {
		print_color(GREEN, "Can be installed as boot2");
	} else if (bootmii_status == BOOTMII_PARTIAL) {
		print_color(YELLOW, "Can only be installed as IOS, sdboot or nandboot");
		text_newline();
		printf("   Your Wii is too new to support BootMii as boot2,");
		text_newline();
		printf("   but alternative options are available.");
	} else {
		print_color(RED, "Can NOT be installed");
		text_newline();
		printf("   BootMii is not supported on this type of console.");
	}

	text_newline();
	text_newline();

	
	printf("-> ");
	if (tests_passed) {
		print_color(INVERTED, "Continue");
	} else {
		print_color(INVERTED, "Exit");
	}

	while (wait_for_pad() != BUTTON_A) {
		;;
	}
	if (!tests_passed) {
		my_exit();
	}

	return;
}
