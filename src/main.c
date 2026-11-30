#include <stdio.h>
#include <stdlib.h>
#include <gccore.h>
#include <string.h>
#include <wiiuse/wpad.h>

#include "utils.h"
#include "3rdparty/haxx.h"
#include "hbc.h"
#include "3rdparty/runtimeiospatch.h"
#include "globals.h"
#include "3rdparty/pngu.h"
#include "bg.h"
#include "menu.h"
#include "tests.h"
#include "3rdparty/gecko.h"

static void *xfb = NULL;
static GXRModeObj *rmode = NULL;

s32 bg_init ( void ) {
	IMGCTX ctx = NULL;
	PNGUPROP imgProp;

	s32 ret;

	ctx = PNGU_SelectImageFromBuffer(bg);
	if (!ctx) {
		ret = -1;
		goto out;
	}

	ret = PNGU_GetImageProperties(ctx, &imgProp);
	if (ret != PNGU_OK) {
		ret = -1;
		goto out;
	}

	PNGU_DECODE_TO_COORDS_YCbYCr(ctx, 0, 0, imgProp.imgWidth, imgProp.imgHeight, rmode->fbWidth, rmode->xfbHeight, xfb);

	ret = 0;

out:
	if (ctx) {
		PNGU_ReleaseImageContext(ctx);
	}

	return ret;
}

void libogc_init( void ) {

	VIDEO_Init();
	PAD_Init();

	rmode = VIDEO_GetPreferredMode(NULL);
	xfb = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));
	VIDEO_Configure(rmode);
	VIDEO_SetNextFramebuffer(xfb);
	VIDEO_ClearFrameBuffer(rmode, xfb, COLOR_BLACK);
	VIDEO_SetBlack(false);
	VIDEO_Flush();
	VIDEO_WaitVSync();
	if(rmode->viTVMode&VI_NON_INTERLACE) VIDEO_WaitVSync();

	CON_InitEx(rmode, CONSOLE_XCOORD, CONSOLE_YCOORD, CONSOLE_WIDTH, CONSOLE_HEIGHT);
	bg_init();
	printf("\x1b[2;0H");
}

int main( void ) {
	libogc_init();
	gecko_init(1);

	printf("\033[0;0H   Patching IOS..");

	IOS_ReloadIOS(IOS_GetVersion()); // clean up from loader

	if (!Haxx_GetBusAccess()) {
		die("Failed to get bus access!");
	}
	u8 console_type = get_console_type();

	if (console_type != CONSOLE_DEVEL) {
		if (!Restore_Trucha()) {
			die("Failed to apply Trucha patches!");
		}
	}
	CLEAR_SCREEN();

	printf("   OpenMii Installer\n\n");

	WPAD_Init(); // WPAD should be initialized after patching, apparently
	
	u8 can_hbc = 0;

	if (console_type == CONSOLE_RETAIL) can_hbc = 1;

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

	if (can_hbc) {
		printf("-> ");
		print_color(INVERTED, "Continue");
	} else {
		printf("-> ");
		print_color(INVERTED, "Exit");
	}

	while (wait_for_pad() != BUTTON_A) {
		;;
	}
	
	if(can_hbc) {
		do_main_menu();
	} else {
		exit(0);
	}
}
