#include <stdio.h>
extern int grifo_ancestral_middle(void);
int main(void) { int value=grifo_ancestral_middle(); printf("GLIBC_INHERITED_RPATH=%d\n", value); return value == 52 ? 0 : 1; }
