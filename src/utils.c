#include <gccore.h>
#include <stdlib.h>
#include <wiiuse/wpad.h>
#include <unistd.h>

#include "utils.h"
#include "globals.h"
#include "tests.h"
#include "3rdparty/gecko.h"

int exit_on_error(int check_value, int check_amount, char *string, int error_code)
{
	/* [nitr8]: check if we reached about "check_amount" iterations on "check_value" */
	if ((check_value % check_amount) == 0)
	{
		/* [nitr8]: if "check_value" reached amount of "check_amount": */

		/* [nitr8]: print error */
		gecko_printf("\n");
		gecko_printf("%s took too long - please retry (restart this app)\n", string);
		gecko_printf("\n");
		gecko_printf("Exiting...\n");

		/* [nitr8]: wait a while for the user to read the message */
		sleep(3);

		/* [nitr8]: return "error_code"  */
		return error_code;
	}

	return 0;
}


void my_exit() {
	CLEAR_SCREEN();
	printf("   Goodbye!");
	extern u8 is_ohbc_installed;
	extern u8 console_type;

	if (is_ohbc_installed) {
		WII_LaunchTitle(HBC_TID);
	} else {
		if (console_type == CONSOLE_DOLPHIN) {
			exit(0);
		} else {
			WII_ReturnToMenu();
		}
	}
		
}

int print_color(const char *color, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    fputs(color, stdout);
    int n = vprintf(fmt, args);
    fputs(COLOR_RESET, stdout);
    va_end(args);
    return n;
}

void die(const char* msg) {
	CLEAR_SCREEN();
	printf("The OpenMii Installer couldn't continue due to a problem:\n\n%s\n\n", msg);
	printf("Press any button to return to the Wii Menu.");
	wait_for_pad();
	my_exit();
}

u32 wait_for_pad( void ) {
	u32 pressed_g = 0;
	u32 pressed_w = 0;

	while (1) {
		WPAD_ScanPads();
		PAD_ScanPads();

		pressed_g = PAD_ButtonsDown(0);
		pressed_w = WPAD_ButtonsDown(0);

		if (pressed_g || pressed_w) break;
	}

	if ((pressed_g == PAD_BUTTON_A) || (pressed_w == WPAD_BUTTON_A)) {
	   return BUTTON_A;
  	}

	if ((pressed_g == PAD_BUTTON_B) || (pressed_w == WPAD_BUTTON_B)) {
		return BUTTON_B;
	}

	if ((pressed_g == PAD_BUTTON_START) || (pressed_w == WPAD_BUTTON_HOME)) {
		return BUTTON_START;
	}

	if ((pressed_g == PAD_BUTTON_UP) || (pressed_w == WPAD_BUTTON_UP)) {
		return BUTTON_UP;
	}

	if ((pressed_g == PAD_BUTTON_DOWN) || (pressed_w == WPAD_BUTTON_DOWN)) {
		return BUTTON_DOWN;
	}

	return BUTTON_UNK;
}
