#include <gccore.h>
#include <stdlib.h>
#include <wiiuse/wpad.h>

#include "menu.h"
#include "globals.h"
#include "utils.h"
#include "wad.h"
#include "3rdparty/gecko.h"
#include "tests.h"

#define MENU_BASE_ROW 2
#define TEXT_BASE_COL 3

#define OPT_MAX (MenuOpt_Count + (MENU_BASE_ROW-1))

u8 gRow = MENU_BASE_ROW;
u8 gColumn = 0;

extern u8 can_hbc;
extern u8 bootmii_status;

u8 do_yesno_menu();

typedef enum {
	MenuOpt_InstallHbc = 0,
	MenuOpt_InstallBootMii,
	MenuOpt_Exit,
	MenuOpt_Count
} MenuOpt;

static const char *menu_opt_str_list[MenuOpt_Count] = {
	"Install the Homebrew Channel",
	"Install BootMii",
	"Exit"
};

typedef enum {
	YesNo_Yes = 0,
	YesNo_No,
	YesNo_Count
} YesNo;

static const char *yesno_opt_str_list[YesNo_Count] = {
	"Yes, continue",
	"No, take me back!"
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
			if (!can_hbc) {
				printf("Installing the Homebrew Channel is not supported on this console.");
				printf("-> ");
				print_color(INVERTED, "Go back");
				while (wait_for_pad() != BUTTON_A) {
					;;
				}
				do_main_menu();
			} else {
				printf("Install the Homebrew Channel now?");
				u8 answer = do_yesno_menu();
				if (answer) {
					subscreen();
					printf("Installing the Homebrew Channel...");
					s32 result = install_hbc();
					text_newline();
					text_newline();
					if (result == 0) {
						print_color(GREEN, "SUCCESS.");
					} else {
						print_color(RED, "Failure");
						printf(": %d", result);
					}
					text_newline();
					text_newline();
					printf("Press any button to return to the main menu.");
					wait_for_pad();
					do_main_menu();
				} else {
					do_main_menu();
				}				
			}
			break;
		case MenuOpt_InstallBootMii:
			subscreen();
			if (bootmii_status == BOOTMII_NO) {
				printf("Installing BootMii is not supported on this console.");
				printf("-> ");
				print_color(INVERTED, "Go back");
				while (wait_for_pad() != BUTTON_A) {
					;;
				}
				do_main_menu();
			} else {
				printf("Install BootMii (as IOS) now?");
				u8 answer = do_yesno_menu();
				if (answer) {
					subscreen();
					printf("Installing BootMii as IOS...");
					s32 result = install_bootmii_ios();
					text_newline();
					text_newline();
					if (result == 0) {
						print_color(GREEN, "SUCCESS.");
					} else {
						print_color(RED, "Failure");
						printf(": %d", result);
					}
					text_newline();
					text_newline();
					printf("Press any button to return to the main menu.");
					wait_for_pad();
					do_main_menu();
				} else {
					do_main_menu();
				}
			}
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

u8 do_yesno_menu() {
	u8 baserow = 4;
	gRow = baserow;
	u8 yesno_opt_max = (YesNo_Count + (baserow-1));
	cursor_set(baserow - 1, 0);
	printf("\033[2K");

	while(1) {
	//	subscreen();
		cursor_set(baserow, 0);
		for (int i = 0; i < YesNo_Count; i++) {
			if (i == (gRow - baserow)) {
				printf("   ");
				print_color(INVERTED, "%s\n", yesno_opt_str_list[i]);
			} else {
				printf("   %s\n", yesno_opt_str_list[i]);
			}
		}

		cursor_set(gRow, gColumn);
		printf("->");
		switch (wait_for_pad()) {
			case BUTTON_DOWN:
				if ((gRow + 1) > yesno_opt_max) break;
				gRow++;
				continue;
				break;
			case BUTTON_UP:
				if ((gRow - 1) < baserow) break;
				gRow--;
				continue;
				break;
			case BUTTON_A:
				if ((gRow - baserow) == YesNo_Yes) {
					return 1;
				} else {
					return 0;
				}
				break;
			default:
				break;
			}
		}
	}

void do_main_menu( void ) {
	gRow = MENU_BASE_ROW;
	cursor_set(MENU_BASE_ROW - 1, 0);
	printf("\033[2K");

	while(1) {
		subscreen();
		cursor_set(MENU_BASE_ROW, 0);
		for (int i = 0; i < MenuOpt_Count; i++) {
			if (i == row_to_opt(gRow)) {
				printf("   ");
				print_color(INVERTED, "%s\n", menu_opt_str_list[i]);
			} else {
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
