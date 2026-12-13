#include <stdio.h>
#include <stdlib.h>
#include <gccore.h>
#include <string.h>
#include <wiiuse/wpad.h>

#include "utils.h"
#include "3rdparty/haxx.h"
#include "wad.h"
#include "3rdparty/runtimeiospatch.h"
#include "globals.h"
#include "3rdparty/pngu.h"
#include "bg.h"
#include "menu.h"
#include "tests.h"
#include "3rdparty/gecko.h"
#include "boot2.h"

static void *xfb = NULL;
static GXRModeObj *rmode = NULL;

static int dev_flash_access_count = 0;
static int fat_init_count = 0;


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
	int ret = 0;
	gecko_init();

	printf("\033[0;0H   Patching IOS..");

	IOS_ReloadIOS(IOS_GetVersion()); // clean up from loader

	if (!Haxx_GetBusAccess()) {
		die("Failed to get bus access!");
	}
	extern u8 console_type;

	console_type = get_console_type();

	if (console_type == CONSOLE_DOLPHIN) {
		die("The OpenMii Installer currently does not support Dolphin.");
	}

	if (console_type == CONSOLE_UNK) {
		die("The OpenMii Installer currently does not support this type of console.");
	}

	if (console_type != CONSOLE_WIIU) {
		Fix_ES_ImportBoot();
		Enable_DevFlash();
		while (NANDFlashInit() < 0) {
		dev_flash_access_count++;

		ret = exit_on_error(dev_flash_access_count, 2000, "NANDFlashInit()", -2);

			if (ret != 0) {
				die("Failed to apply /dev/flash patches!");
			}
		}
		gecko_printf("Took %d iterations until filesystem was available\n", fat_init_count);
		gecko_printf("Took %d iterations until /dev/flash was available\n", dev_flash_access_count);
	
		/* [root1024]: After getting a working FD for /dev/flash, revert the patch so we get access
	 	* to /dev/boot2 once again. */
	
		Enable_DevBoot2();
	}

	run_tests();

	if (!Restore_Trucha()) {
		die("Failed to apply Trucha patches!");
	}
	CLEAR_SCREEN();

	printf("   OpenMii Installer\n\n");

	WPAD_Init(); // WPAD should be initialized after patching, apparently
	
	print_test_results();
	do_main_menu();

	exit(0); // not reached
}
