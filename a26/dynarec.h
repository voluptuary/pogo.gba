/* Modified in this repository; see Git history for details. */
#ifndef A26_DYNAREC_H
#define A26_DYNAREC_H

/* Block cache invalidation (bankswitch window copies and restarts). */
void dyn_flush(void);

/* Enter a translated block: r0 = block entry, r1 = guest PC.
 * Block registers: r4 = &a26_cpu_state, r5 = PC, r6 = A, r7 = X,
 * r8 = Y, r9 = SP, r10 = theRom, r11 = clk, r12 = beam budget.
 * Blocks exit via dyn_exit with r5 = next guest PC; state is synced
 * back to memory there. */
void dyn_enter(void *entry, unsigned int pc);

#endif
