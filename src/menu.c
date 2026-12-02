#include <gccore.h>
#include <stdlib.h>
#include <wiiuse/wpad.h>

#include "menu.h"
#include "globals.h"
#include "utils.h"
#include "wad.h"
#include "3rdparty/gecko.h"
#include "tests.h"
#include "boot2.h"

#define MENU_BASE_ROW 2
#define TEXT_BASE_COL 3

u8 gRow = MENU_BASE_ROW;
u8 gColumn = 0;

extern u8 can_hbc;
extern u8 bootmii_status;
extern u8 console_type;

u8 do_yesno_menu();
void do_bootmii_menu();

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

typedef enum {
	BootMiiOpt_InstallIOS = 0,
	BootMiiOpt_InstallBoot2,
	BootMiiOpt_InstallSDBoot,
	BootMiiOpt_InstallNANDBoot,
	BootMiiOpt_PrepareSDCard,
	BootMiiOpt_GoBack,
	BootMiiOpt_Count
} BootMiiOpt;

static const char *bootmii_opt_str_list[BootMiiOpt_Count] = {
	"Install BootMii (as IOS)",
	"Install BootMii (as boot2)",
	"Install BootMii (as sdboot)",
	"Install BootMii (as nandboot)",
	"Prepare an SD card",
	"Go back"
};

u8 get_max_opt(u8 count, u8 baserow) {
	return (count + (baserow-1));
}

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

void handle_opt_bootmii(u8 opt) {
	u8 answer = 0;
	s32 result = 0;
	subscreen();
	switch(opt) {
		case BootMiiOpt_InstallIOS:
				printf("Install BootMii (as IOS) now?");
				answer = do_yesno_menu();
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
				break;
		case BootMiiOpt_InstallBoot2:
				printf("Install BootMii (as boot2) now?");
				answer = do_yesno_menu();
				if (answer) {
					subscreen();
					printf("Installing BootMii as boot2...");
					if (console_type == CONSOLE_DEVEL) {
						result = install_bootmii_boot2_d();
					} else {
						result = install_bootmii_boot2_r();
					}
					text_newline();
					text_newline();
					if (result == 0) {
						print_color(GREEN, "SUCCESS.");
					} else {
						print_color(RED, "Failure"); // RIP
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
				break;
		case BootMiiOpt_GoBack:
				do_main_menu();
				break;
		default:
				break;
	}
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
			if (bootmii_status == BOOTMII_NO) {
				subscreen();
				printf("Installing BootMii is not supported on this console.");
				printf("-> ");
				print_color(INVERTED, "Go back");
				while (wait_for_pad() != BUTTON_A) {
					;;
				}
				do_main_menu();
			} else {
				do_bootmii_menu();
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

u8 row_to_opt(u8 row, u8 baserow) {
	return row - baserow;
}

void do_bootmii_menu() {
	gRow = MENU_BASE_ROW;
	cursor_set(MENU_BASE_ROW - 1, 0);
	printf("\033[2K");

	u8 max_opt = get_max_opt(BootMiiOpt_Count, MENU_BASE_ROW);

	while(1) {
		subscreen();
		cursor_set(MENU_BASE_ROW, 0);
		for (int i = 0; i < BootMiiOpt_Count; i++) {
			if (i == row_to_opt(gRow, MENU_BASE_ROW)) {
				printf("   ");
				print_color(INVERTED, "%s\n", bootmii_opt_str_list[i]);
			} else {
				if (bootmii_status == BOOTMII_PARTIAL) {
					if (i == BootMiiOpt_InstallBoot2) {
						continue;
					}
				}
				printf("   %s\n", bootmii_opt_str_list[i]);
			}
		}

		cursor_set(gRow, gColumn);
		printf("->");
		switch (wait_for_pad()) {
			case BUTTON_DOWN:
				if (bootmii_status == BOOTMII_PARTIAL) {
					if(row_to_opt(gRow+1, MENU_BASE_ROW) == BootMiiOpt_InstallBoot2) {
						gRow += 2;
						continue;
					}
				}
				if ((gRow + 1) > max_opt) break;
				gRow++;
				continue;
				break;
			case BUTTON_UP:
				if (bootmii_status == BOOTMII_PARTIAL) {
					if (row_to_opt(gRow-1, MENU_BASE_ROW) == BootMiiOpt_InstallBoot2) {
						gRow -= 2;
						continue;
					}
				}
				if ((gRow - 1) < MENU_BASE_ROW) break;
				gRow--;
				continue;
				break;
			case BUTTON_A:
				handle_opt_bootmii(row_to_opt(gRow, MENU_BASE_ROW));
				break;
			default:
				break;
			}
	}

}

u8 do_yesno_menu() {
	u8 baserow = 4;
	gRow = baserow;
	u8 yesno_opt_max = get_max_opt(YesNo_Count, baserow);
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

	u8 max_opt = get_max_opt(MenuOpt_Count, MENU_BASE_ROW);

	while(1) {
		subscreen();
		cursor_set(MENU_BASE_ROW, 0);
		for (int i = 0; i < MenuOpt_Count; i++) {
			if (i == row_to_opt(gRow, MENU_BASE_ROW)) {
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
				if ((gRow + 1) > max_opt) break;
				gRow++;
				continue;
				break;
			case BUTTON_UP:
				if ((gRow - 1) < MENU_BASE_ROW) break;
				gRow--;
				continue;
				break;
			case BUTTON_A:
				handle_opt(row_to_opt(gRow, MENU_BASE_ROW));
				break;
			default:
				break;
			}
	}

}
