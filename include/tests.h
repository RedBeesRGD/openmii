#ifndef _TESTS_H_
#define _TESTS_H_

#define CONSOLE_RETAIL 1
#define CONSOLE_DEVEL 2
#define CONSOLE_UNK 3
#define CONSOLE_DOLPHIN 4
#define CONSOLE_WIIU 5

#define IS_CAFE (*(vu16*)0xcd8005a0 == 0xCAFE)

u8 get_console_type();

#endif
