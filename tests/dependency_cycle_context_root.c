extern int grifo_cycle_branch_a(void);
extern int grifo_cycle_branch_c(void);
int main(void) { return grifo_cycle_branch_a() + grifo_cycle_branch_c() == 0; }
