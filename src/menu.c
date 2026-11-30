#include <gccore.h>
#include <stdlib.h>
#include <wiiuse/wpad.h>

#include "menu.h"
#include "globals.h"
#include "utils.h"
#include "hbc.h"
#include "3rdparty/gecko.h"
#include "tests.h"

#define MENU_BASE_ROW 2
#define TEXT_BASE_COL 3

#define OPT_MAX (MenuOpt_Count + (MENU_BASE_ROW-1))

u8 gRow = MENU_BASE_ROW;
u8 gColumn = 0;

typedef enum {
	MenuOpt_InstallHbc = 0,
	MenuOpt_InstallBootMii,
	MenuOpt_Exit,
	MenuOpt_Count
} MenuOpt;

static const char *menu_opt_str_list[MenuOpt_Count] = {
	"Install the Homebrew Channel",
	"Install BootMii (as ",
	"Exit"
};

void cursor_set(u8 row, u8 column) {
	printf("\033[%i;%iH", row, column);
}

void text_newline() {
	printf("\n\033[%iC", TEXT_BASE_COL);
}

void subscreen( void ) {
	cursor_set(MENU_BASE_ROW, 0);
	printf("\033[J");

	cursor_set(MENU_BASE_ROW, TEXT_BASE_COL);
}

void handle_opt(u8 opt) {
	switch(opt) {
		case MenuOpt_InstallHbc:
			subscreen();
			printf("Installing the Homebrew Channel...");
			s32 result = install_hbc();
			text_newline();
			if (result == 0) {
				print_color(GREEN, "SUCCESS.");
			} else {
				print_color(RED, "Failure");
				printf(": %d", result);
			}
			wait_for_pad();
			break;
		case MenuOpt_Exit:
			my_exit();
			break;
		default:
			gecko_printf("opt %i\n", opt);
			break;
		}
}

u8 row_to_opt(u8 row) {
	return row - MENU_BASE_ROW;
}

void do_main_menu( void ) {
	extern u8 can_hbc;
	extern u8 bootmii_status;

	cursor_set(MENU_BASE_ROW - 1, 0);
	printf("\033[2K");

	if (!can_hbc) {
		gRow--;
	}

	const char* bootmii_ios_string = "Install BootMii (as IOS, sdboot, or nandboot)";
	const char* bootmii_all_string = "Install BootMii (as boot2, IOS, sdboot or nandboot)";

	const char* bootmii_string;

	if (bootmii_status == BOOTMII_NO) {
		bootmii_string = bootmii_ios_string;
	} else {
		bootmii_string = bootmii_all_string;
	}

	while(1) {
		subscreen();
		cursor_set(MENU_BASE_ROW, 0);
		for (int i = 0; i < MenuOpt_Count; i++) {
			if (i == row_to_opt(gRow)) {
				printf("   ");
				if (i == MenuOpt_InstallBootMii) {
					print_color(INVERTED, "%s\n", bootmii_string);
					continue;
				}
				print_color(INVERTED, "%s\n", menu_opt_str_list[i]);
			} else {
				if ((i == MenuOpt_InstallHbc) && !can_hbc) {
					print_color(GREY, "   %s\n", menu_opt_str_list[i]);
					continue;
				}

				if (i == MenuOpt_InstallBootMii) {
					printf("   %s\n", bootmii_string);
					continue;
				}
				printf("   %s\n", menu_opt_str_list[i]);
			}
		}

		cursor_set(gRow, gColumn);
		printf("->");
		switch (wait_for_pad()) {
			case BUTTON_DOWN:
				if ((gRow + 1) > OPT_MAX) break;
				gRow++;
				continue;
				break;
			case BUTTON_UP:
				if ((row_to_opt(gRow - 1) == MenuOpt_InstallHbc) && !can_hbc) break;
				if ((gRow - 1) < MENU_BASE_ROW) break;
				gRow--;
				continue;
				break;
			case BUTTON_A:
				handle_opt(row_to_opt(gRow));
				break;
			default:
				break;
			}
	}

}
