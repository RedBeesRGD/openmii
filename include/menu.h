#ifndef _MENU_H_
#define _MENU_H_

void do_main_menu( void );
void text_newline();

struct Menu {
	const char **menu_str;
	int enum_last;
	int baserow;
	u8 (*handler)(u8);
};

#define CURSOR "-> "

#endif
