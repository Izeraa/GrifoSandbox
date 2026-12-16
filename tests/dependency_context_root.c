extern int grifo_context_a(void);
extern int grifo_context_c(void);
int main(void) { return grifo_context_a() + grifo_context_c() == 14 ? 0 : 1; }
