#ifndef _TESTS_H_
#define _TESTS_H_

#define CONSOLE_RETAIL 1
#define CONSOLE_DEVEL 2
#define CONSOLE_UNK 3
#define CONSOLE_DOLPHIN 4
#define CONSOLE_WIIU 5
#define CONSOLE_KOREAN 6

#define BOOTMII_YES 1
#define BOOTMII_PARTIAL 2
#define BOOTMII_NO 0

#define IS_CAFE (*(vu16*)0xcd8005a0 == 0xCAFE)

u8 get_console_type();
void run_tests();
void print_test_results();

#endif
