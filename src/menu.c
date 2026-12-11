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

#define TEXT_BASE_COL 3

u8 gRow = 2;
u8 gColumn = 0;

extern u8 can_hbc;
extern u8 bootmii_status;
extern u8 console_type;

u8 do_yesno_menu();
void do_bootmii_menu();

typedef enum {
	MainMenu_InstallHbc = 0,
	MainMenu_InstallBootMii,
	MainMenu_Exit,
	MainMenu_Count
} MainMenu;

typedef enum {
	YesNo_Yes = 0,
	YesNo_No,
	YesNo_Count
} YesNo;

typedef enum {
	BootMiiOpt_InstallIOS = 0,
	BootMiiOpt_InstallBoot2,
	BootMiiOpt_InstallSDBoot,
	BootMiiOpt_InstallNANDBoot,
	BootMiiOpt_PrepareSDCard,
	BootMiiOpt_GoBack,
	BootMiiOpt_Count
} BootMiiOpt;

u8 get_max_opt(u8 count, u8 baserow) {
	return (count + (baserow-1));
}

void cursor_set(u8 row, u8 column) {
	printf("\033[%i;%iH", row, column);
}

void text_newline() {
	printf("\n\033[%iC", TEXT_BASE_COL);
}

void subscreen(int baserow) {
	cursor_set(baserow, 0);
	printf("\033[J");

	cursor_set(baserow, TEXT_BASE_COL);
}

u8 row_to_opt(u8 row, u8 baserow) {
	return row - baserow;
}

u8 yesno_handler(u8 opt) {
	switch(opt) {
		case YesNo_Yes:
			return 1;
		case YesNo_No:
			return 0;
		default:
			return -1;
	}
}

u8 bootmii_handler(u8 opt) {
	u8 answer = 0;
	s32 result = 0;
	subscreen(2);
	switch(opt) {
		case BootMiiOpt_InstallIOS:
				if (console_type != CONSOLE_RETAIL) break;
				printf("Install BootMii (as IOS) now?");
				answer = do_yesno_menu();
				if (answer) {
					subscreen(2);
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
				if (bootmii_status != BOOTMII_YES) break;
				printf("Install BootMii (as boot2) now?");
				answer = do_yesno_menu();
				if (answer) {
					subscreen(2);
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
	return 0;
}

u8 main_menu_handler(u8 opt) {
	switch(opt) {
		case MainMenu_InstallHbc:
			subscreen(2);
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
					subscreen(2);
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
		case MainMenu_InstallBootMii:
			if (bootmii_status == BOOTMII_NO) {
				subscreen(2);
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
		case MainMenu_Exit:
			my_exit();
			break;
		default:
			gecko_printf("opt %i\n", opt);
			break;
		}
		return 0;
}

u8 do_menu(struct Menu* menu) {
	gRow = menu->baserow;
	cursor_set(menu->baserow - 1, 0);

	printf("\033[2K");

	u8 max_opt = get_max_opt(menu->enum_last, menu->baserow);
	
	while (1) {
		subscreen(menu->baserow);
		cursor_set(menu->baserow, 0);

		for (int i = 0; i < menu->enum_last; i++) {
			if (i == row_to_opt(gRow, menu->baserow)) {
				printf("   ");
				print_color(INVERTED, "%s\n", menu->menu_str[i]);
			} else {
				printf("   %s\n", menu->menu_str[i]);
			}
		}

		cursor_set(gRow, gColumn);

		printf(CURSOR);

		switch (wait_for_pad()) {
			case BUTTON_DOWN:
				if ((gRow + 1) > max_opt) break;
				gRow++;
				continue;
				break;
			case BUTTON_UP:
				if ((gRow - 1) < menu->baserow) break;
				gRow--;
				continue;
				break;
			case BUTTON_A:
				return menu->handler(row_to_opt(gRow, menu->baserow));
				break;
			default:
				break;
			}
	}
}

u8 do_yesno_menu() {
	const char *items[] = {
		"Yes, continue",
		"No, take me back!"
	};

	struct Menu yesno_menu = {
		.menu_str = items,
		.enum_last = YesNo_Count,
		.baserow = 4,
		.handler = yesno_handler,
	};

	return do_menu(&yesno_menu);
}

void do_bootmii_menu( void ) {
	const char *items[] = {
		"Install BootMii (as IOS)",
		"Install BootMii (as boot2)",
		"Install BootMii (as sdboot)",
		"Install BootMii (as nandboot)",
		"Prepare an SD card",
		"Go back"
	};

	struct Menu bootmii_menu = {
		.menu_str = items,
		.enum_last = BootMiiOpt_Count,
		.baserow = 2,
		.handler = bootmii_handler,
	};

	do_menu(&bootmii_menu);
}


void do_main_menu( void ) {
	const char *items[] = {
		"Install the Homebrew Channel",
		"Install BootMii",
		"Exit"
	};

	struct Menu main_menu = {
		.menu_str = items,
		.enum_last = MainMenu_Count,
		.baserow = 2,
		.handler = main_menu_handler,
	};

	do_menu(&main_menu);
}
