#ifndef _UTILS_H_
#define _UTILS_H_

#define RED     "\x1b[31m"
#define GREEN   "\x1b[32m"
#define YELLOW  "\x1b[33m"
#define BLUE    "\x1b[34m"

#define BRIGHT_RED     "\x1b[1;31m"
#define BRIGHT_GREEN   "\x1b[1;32m"
#define BRIGHT_YELLOW  "\x1b[1;33m"
#define BRIGHT_BLUE    "\x1b[1;34m"

#define COLOR_RESET "\x1b[0m"

int print_color(const char *color, const char *fmt, ...);

void die(const char* msg);
u32 wait_for_pad( void );

#endif
