#include <stdio.h>
extern int grifo_precedence_middle(void);
int main(void) {
    int value = grifo_precedence_middle();
    if (value == 41) puts("GLIBC_RPATH_PRECEDENCE=LOCAL");
    else if (value == 42) puts("GLIBC_RPATH_PRECEDENCE=INHERITED");
    else { printf("GLIBC_RPATH_PRECEDENCE=UNEXPECTED:%d\n", value); return 1; }
    return value == 41 ? 0 : 1;
}
