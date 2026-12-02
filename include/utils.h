#ifndef _UTILS_H_
#define _UTILS_H_

#define RED     "\x1b[31;1m"
#define GREEN   "\x1b[32;1m"
#define YELLOW  "\x1b[33;1m"
#define BLUE    "\x1b[34;1m"
#define GREY    "\x1b[30;1m"

#define INVERTED "\x1b[47m\x1b[30m"

#define COLOR_RESET "\x1b[39m\x1b[40m"

int print_color(const char *color, const char *fmt, ...);

int exit_on_error(int check_value, int check_amount, char *string, int error_code);

void die(const char* msg);
u32 wait_for_pad( void );
void my_exit();

#define ALIGNED(x)   __attribute__((aligned(x)))

#define MISSING_FILE        -1
#define ERASE_ERROR         -2
#define SEEK_ERROR          -3

#endif
