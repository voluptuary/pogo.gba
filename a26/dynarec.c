/* Modified in this repository; see Git history for details. */
/* Dynarec for the 6507: translates hot guest blocks to Thumb code in an
 * IWRAM cache (see dynarec.h for the register contract). Blocks exit to
 * the C dispatcher before any TIA/RIOT/banked access, control transfer
 * out of the block, or beam-budget expiry; the dispatcher slow-steps
 * single instructions through exec_slow_op() (cpu.c) in those cases.
 * Translated code reads guest memory directly (theRom window / theRam)
 * exactly where decRead/decWrite would take their fast paths, and the
 * cache is flushed on bankswitch window copies (memory.c hook). */
#include <string.h>
#include "types.h"
#include "cpu.h"
#include "extern.h"
#include "vmachine.h"
#include "memory.h"
#include "display.h"
#include "resource.h"
#include "ui.h"
#include "macro.h"
#include "dynarec.h"

typedef unsigned long u32;
#include "keypad.h"

extern void exec_slow_op(BYTE b);
extern void dyn_enter(void *entry, unsigned int pc);
extern void dyn_exit(void);

/* ---------------- cache ---------------- */
#define DYN_SLOTS 128
#define DYN_SLOT_SIZE 512
/* Block cache lives in EWRAM (.sbss, 32 KiB): IWRAM is nearly full
 * (stack margin ~116 bytes with the old 6 KiB IWRAM cache). Blocks
 * execute from EWRAM fetch; the larger cache eliminates retranslation. */
static unsigned char dyn_cache[DYN_SLOTS * DYN_SLOT_SIZE]
    __attribute__((section(".sbss"), aligned(4)));
static unsigned int dyn_tags[DYN_SLOTS];
static unsigned int dyn_entry[DYN_SLOTS]; /* block entry addrs (chain probes) */

void dyn_flush(void)
{
    memset(dyn_tags, 0, sizeof(dyn_tags));
}

/* Per-opcode clkcount from exec_slow_op cases (table.c cycles differ
 * for a few opcodes, e.g. TXS). Branches credit 2/3/4 in their exit
 * templates; page-crossing indexed ops exit-before and let the slow
 * path charge the penalty, so entries here are the no-cross base. */
static const unsigned char dyn_clkc[256] = {
    7, 6, 0, 0, 0, 3, 5, 0, 3, 2, 2, 0, 0, 4, 6, 0, 3, 5, 0, 0,
    0, 4, 6, 0, 2, 4, 0, 0, 0, 4, 7, 0, 6, 6, 0, 0, 3, 3, 5, 0,
    4, 2, 2, 0, 4, 4, 6, 0, 3, 5, 0, 0, 0, 4, 6, 0, 2, 4, 0, 0,
    0, 4, 7, 0, 6, 6, 0, 0, 0, 3, 5, 0, 3, 2, 2, 0, 3, 4, 6, 0,
    3, 5, 0, 0, 0, 4, 6, 0, 2, 4, 0, 0, 0, 4, 7, 0, 6, 6, 0, 0,
    0, 3, 5, 0, 4, 2, 2, 0, 5, 4, 6, 0, 3, 5, 0, 0, 0, 4, 6, 0,
    2, 4, 0, 0, 0, 4, 7, 0, 0, 6, 0, 0, 3, 3, 3, 0, 2, 0, 2, 0,
    4, 4, 4, 0, 3, 6, 0, 0, 4, 4, 4, 0, 2, 5, 2, 0, 0, 5, 0, 0,
    2, 6, 2, 0, 3, 3, 3, 0, 2, 2, 2, 0, 4, 4, 4, 0, 3, 5, 0, 0,
    4, 4, 4, 0, 2, 4, 2, 0, 4, 4, 4, 0, 2, 6, 0, 0, 3, 3, 5, 0,
    2, 2, 2, 0, 4, 4, 6, 0, 3, 5, 0, 0, 0, 4, 6, 0, 2, 4, 0, 0,
    0, 4, 7, 0, 2, 6, 0, 0, 3, 3, 5, 0, 2, 2, 2, 0, 4, 4, 6, 0,
    3, 5, 0, 0, 0, 4, 6, 0, 2, 4, 0, 0, 0, 4, 7, 0
};


/* ---------------- emitter ---------------- */
static unsigned short *ebuf;
static int epos, eend, elimit, failed;
static int lab_pos[256];
static int lab_ctr;
static struct { int at; int kind; int id; } fixups[128];
static int nfix;
static unsigned int pool_vals[24];
static int pool_n;
static int pend_clk, pend_beam, last_clkc, instrs_done;

enum { FX_BEXIT = 1, FX_B = 2, FX_BCOND_LAB = 3, FX_POOL = 4 };
enum { CC_EQ=0, CC_NE=1, CC_CS=2, CC_CC=3, CC_MI=4, CC_PL=5, CC_VS=6, CC_VC=7, CC_HI=8, CC_LS=9, CC_GE=10, CC_LT=11, CC_GT=12, CC_LE=13 };
#define R_STATE 4
#define R_PC 5
#define R_A 6
#define R_X 7
#define R_Y 8
#define R_SP 9
#define R_ROM 10
#define R_CLK 11
#define R_BUD 12

static int lab_hi; /* max label id ever used (memset highwater) */
static int newlab(void) { if (++lab_ctr > lab_hi) lab_hi = lab_ctr; return lab_ctr; }
static void e16(unsigned int hw)
{
    if (epos >= elimit) { failed = 1; return; }
    ebuf[epos++] = (unsigned short)hw;
}
static void e_mov_imm(int rd, int imm)
{
    if (rd < 8) e16(0x2000 | (rd << 8) | (imm & 0xFF));
    else { e16(0x2000 | (imm & 0xFF)); e16(0x4600 | ((rd & 8) << 4)); }
}
static void e_mov_reg(int rd, int rm)
{
    e16(0x4600 | ((rd & 8) << 4) | (rm << 3) | (rd & 7));
}
static void e_add_imm(int rd, int imm)
{
    if (rd < 8) { while (imm > 0) { int c = imm > 255 ? 255 : imm; e16(0x3000 | (rd << 8) | c); imm -= c; } }
    else { e_mov_reg(0, rd); while (imm > 0) { int c = imm > 255 ? 255 : imm; e16(0x3000 | c); imm -= c; } e_mov_reg(rd, 0); }
}
static void e_sub_imm(int rd, int imm)
{
    if (rd < 8) { while (imm > 0) { int c = imm > 255 ? 255 : imm; e16(0x3800 | (rd << 8) | c); imm -= c; } }
    else { e_mov_reg(0, rd); while (imm > 0) { int c = imm > 255 ? 255 : imm; e16(0x3800 | c); imm -= c; } e_mov_reg(rd, 0); }
}
static void e_add_reg(int rd, int rn, int rm)
{
    if (rd < 8 && rn < 8 && rm < 8) { e16(0x1800 | (rm << 6) | (rn << 3) | rd); return; }
    e_mov_reg(0, rn);
    if (rm < 8) e16(0x1800 | (rm << 6));
    else { e_mov_reg(1, rm); e16(0x1800 | (1 << 6)); }
    e_mov_reg(rd, 0);
}
static void e_sub_reg(int rd, int rn, int rm)
{
    if (rd < 8 && rn < 8 && rm < 8) { e16(0x1A00 | (rm << 6) | (rn << 3) | rd); return; }
    e_mov_reg(0, rn);
    if (rm < 8) e16(0x1A00 | (rm << 6));
    else { e_mov_reg(1, rm); e16(0x1A00 | (1 << 6)); }
    e_mov_reg(rd, 0);
}
enum { ALU_AND=0, ALU_EOR=1, ALU_LSL=2, ALU_LSR=3, ALU_ASR=4, ALU_ADC=5, ALU_SBC=6, ALU_ROR=7, ALU_TST=8, ALU_RSB=9, ALU_CMP=10, ALU_CMN=11, ALU_ORR=12, ALU_MUL=13, ALU_BIC=14, ALU_MVN=15 };
static void e_alu2(int op, int rd, int rm) /* Rd op= Rm (clobbers r0 if rd>=8) */
{
    if (rd >= 8) { e_mov_reg(0, rd); e_alu2(op, 0, rm); e_mov_reg(rd, 0); return; }
    if (rm < 8) e16(0x4000 | (op << 6) | (rm << 3) | rd);
    else { e_mov_reg(1, rm); e16(0x4000 | (op << 6) | (1 << 3) | rd); }
}
static void e_cmp_imm(int rn, int imm)
{
    if (rn < 8) e16(0x2800 | (rn << 8) | (imm & 0xFF));
    else { e_mov_reg(0, rn); e16(0x2800 | (imm & 0xFF)); }
}
static void e_tst_imm(int rn, int imm) /* clobbers r1 */
{
    e_mov_imm(1, imm);
    if (rn < 8) e16(0x4200 | (8 << 6) | (1 << 3) | rn);
    else { e_mov_reg(0, rn); e16(0x4200 | (8 << 6) | (1 << 3)); }
}
static void e_tst_reg(int rn, int rm)
{
    if (rn < 8 && rm < 8) { e16(0x4200 | (8 << 6) | (rm << 3) | rn); return; }
    e_mov_reg(0, rn);
    if (rm < 8) e16(0x4200 | (8 << 6) | (rm << 3));
    else { e_mov_reg(1, rm); e16(0x4200 | (8 << 6) | (1 << 3)); }
}
static void e_lsl_imm(int rd, int imm)
{
    if (rd < 8) { e16(0x0000 | ((imm & 31) << 6) | (rd << 3) | rd); return; }
    e_mov_reg(0, rd); e16(0x0000 | ((imm & 31) << 6)); e_mov_reg(rd, 0);
}
static void e_lsr_imm(int rd, int imm)
{
    if (rd < 8) { e16(0x0800 | ((imm & 31) << 6) | (rd << 3) | rd); return; }
    e_mov_reg(0, rd); e16(0x0800 | ((imm & 31) << 6)); e_mov_reg(rd, 0);
}
static void e_str_imm(int rd, int rn, int off) /* rn,rd <8; off%4==0 */
{
    e16(0x6000 | ((off >> 2) << 6) | (rn << 3) | rd);
}
static void e_ldr_imm(int rd, int rn, int off)
{
    e16(0x6800 | ((off >> 2) << 6) | (rn << 3) | rd);
}
static void e_ldrb_reg(int rd, int rn, int rm) /* all <8 */
{
    e16(0x5C00 | (rm << 6) | (rn << 3) | rd);
}
static void e_strb_reg(int rd, int rn, int rm) /* all <8 */
{
    e16(0x5400 | (rm << 6) | (rn << 3) | rd);
}
static void e_ldr_pool(int rd, unsigned int val) /* rd<8 */
{
    int i;
    for (i = 0; i < pool_n; i++) if (pool_vals[i] == val) break;
    if (i == pool_n) {
        if (pool_n >= 16 || nfix >= 120) { failed = 1; return; }
        pool_vals[pool_n++] = val;
    }
    fixups[nfix].at = epos; fixups[nfix].kind = FX_POOL; fixups[nfix].id = i; nfix++;
    e16(0x4800 | ((rd & 7) << 8));
}
static void e_mov_imm16(int rd, unsigned int val)
{
    if (val <= 255) { e_mov_imm(rd, (int)val); return; }
    if (rd < 8) {
        e_mov_imm(rd, val & 0xFF);
        e_mov_imm(2, (val >> 8) & 0xFF);
        e_lsl_imm(2, 8);
        e_alu2(ALU_ORR, rd, 2);
    } else {
        e_ldr_pool(rd & 7, val);
        e_mov_reg(rd, rd & 7);
    }
}
static void e_b_exit(void)
{
    fixups[nfix].at = epos; fixups[nfix].kind = FX_BEXIT; fixups[nfix].id = -1; nfix++;
    e16(0xE000);
}
static void e_bcond_exit(int cond)
{
    fixups[nfix].at = epos; fixups[nfix].kind = FX_BEXIT; fixups[nfix].id = cond; nfix++;
    e16(0xD000 | (cond << 8));
}
static void e_b_label(int lab)
{
    fixups[nfix].at = epos; fixups[nfix].kind = FX_B; fixups[nfix].id = lab; nfix++;
    e16(0xE000);
}
static void e_bcond_label(int cond, int lab)
{
    fixups[nfix].at = epos; fixups[nfix].kind = FX_BCOND_LAB; fixups[nfix].id = lab | (cond << 8); nfix++;
    e16(0xD000 | (cond << 8));
}
static void e_label(int lab) { lab_pos[lab] = epos; }

static void e_flush_adds(void)
{
    if (pend_clk) { e_add_imm(R_CLK, pend_clk); pend_clk = 0; }
    if (pend_beam) { e_add_imm(R_BUD, pend_beam); pend_beam = 0; }
}
static void e_store_clkc_last(void)
{
    if (instrs_done > 0) {
        e_mov_imm(1, last_clkc);
        e_str_imm(1, R_STATE, 12);
    }
}
static void e_bcond_exit_far(int cond)
{
    int lexit = newlab(), lcont = newlab();
    e_bcond_label(cond, lexit);
    e_b_label(lcont);
    e_label(lexit);
    e_flush_adds();
    e_store_clkc_last();
    e_b_exit();
    e_label(lcont);
}
static void e_budget_check(void)
{
    e_flush_adds();
    e_store_clkc_last();
    e_mov_reg(0, R_BUD);
    e_cmp_imm(0, 0);
    e_bcond_exit_far(CC_GE);
}
static void e_set_nz(void) /* r0 = value */
{
    e_str_imm(0, R_STATE, 20);
    e_str_imm(0, R_STATE, 16);
}
static void e_load_ram_ptr(void) /* -> r1 */
{
    e_ldr_pool(1, (unsigned int)theRam);
}
/* exit block with r5 preset to pc (not via exit-before semantics);
 * the exiting instruction's cycles are credited to the pending totals
 * before flushing, mirroring the interpreter's clk += clkcount. */
static void e_exit_here_pc(unsigned int pc, int clkc)
{
    pend_clk += clkc; pend_beam += clkc * 3; last_clkc = clkc; instrs_done++;
    e_flush_adds();
    e_mov_imm(1, clkc);
    e_str_imm(1, R_STATE, 12);
    e_ldr_pool(R_PC, pc);
    e_b_exit();
}

/* Mnemonic ids per opcode: the translator's hot decode compares ids
 * instead of strings (table derived from lookup[] mnemonics). */
enum { MN_NONE = 0, MN_ADC=1, MN_AND=2, MN_ASL=3, MN_BCC=4, MN_BCS=5, MN_BIT=6, MN_BMI=7, MN_BNE=8, MN_BPL=9, MN_BVC=10, MN_BVS=11, MN_CLC=12, MN_CLD=13, MN_CLI=14, MN_CLV=15, MN_CMP=16, MN_CPX=17, MN_CPY=18, MN_DEC=19, MN_DEX=20, MN_DEY=21, MN_EOR=22, MN_INC=23, MN_INX=24, MN_INY=25, MN_JMP=26, MN_JSR=27, MN_LDA=28, MN_LDX=29, MN_LDY=30, MN_LSR=31, MN_NOP=32, MN_ORA=33, MN_PHA=34, MN_PHP=35, MN_PLA=36, MN_PLP=37, MN_ROL=38, MN_ROR=39, MN_RTI=40, MN_RTS=41, MN_SBC=42, MN_SEC=43, MN_SED=44, MN_SEI=45, MN_STA=46, MN_STX=47, MN_STY=48, MN_TAX=49, MN_TAY=50, MN_TSX=51, MN_TXA=52, MN_TXS=53, MN_TYA=54 };
static const unsigned char dyn_mn_id[256] = {
    0, 33, 0, 0, 0, 33, 3, 0, 35, 33, 3, 0, 0, 33, 3, 0, 9, 33, 0, 0,
    0, 33, 3, 0, 12, 33, 0, 0, 0, 33, 3, 0, 27, 2, 0, 0, 6, 2, 38, 0,
    37, 2, 38, 0, 6, 2, 38, 0, 7, 2, 0, 0, 0, 2, 38, 0, 43, 2, 0, 0,
    0, 2, 38, 0, 40, 22, 0, 0, 0, 22, 31, 0, 34, 22, 31, 0, 26, 22, 31, 0,
    10, 22, 0, 0, 0, 22, 31, 0, 14, 22, 0, 0, 0, 22, 31, 0, 41, 1, 0, 0,
    0, 1, 39, 0, 36, 1, 39, 0, 26, 1, 39, 0, 11, 1, 0, 0, 0, 1, 39, 0,
    45, 1, 0, 0, 0, 1, 39, 0, 0, 46, 0, 0, 48, 46, 47, 0, 21, 0, 52, 0,
    48, 46, 47, 0, 4, 46, 0, 0, 48, 46, 47, 0, 54, 46, 53, 0, 0, 46, 0, 0,
    30, 28, 29, 0, 30, 28, 29, 0, 50, 28, 49, 0, 30, 28, 29, 0, 5, 28, 0, 0,
    30, 28, 29, 0, 15, 28, 51, 0, 30, 28, 29, 0, 18, 16, 0, 0, 18, 16, 19, 0,
    25, 16, 20, 0, 18, 16, 19, 0, 8, 16, 0, 0, 0, 16, 19, 0, 13, 16, 0, 0,
    0, 16, 19, 0, 17, 42, 0, 0, 17, 42, 23, 0, 24, 42, 32, 0, 17, 42, 23, 0,
    0, 42, 0, 0, 0, 42, 23, 0, 44, 42, 0, 0, 0, 42, 23, 0,
};

#define DYN_NOCHAIN 1 /* chaining measured slower than dispatcher round-trip */
/* Exit via a static target: if the target block is cached, jump
 * straight to it (registers already live); otherwise exit to the
 * dispatcher trampoline. Flushes pend clocks + stores clkcount first,
 * exactly like e_exit_here_pc. */
static void e_exit_chain(unsigned int tgt, int clkc)
{
    int slot = ((tgt >> 2) ^ tgt) & (DYN_SLOTS - 1);
    pend_clk += clkc; pend_beam += clkc * 3; last_clkc = clkc; instrs_done++;
    e_flush_adds();
    e_mov_imm(1, clkc);
    e_str_imm(1, R_STATE, 12);
    e_ldr_pool(R_PC, tgt);
#ifndef DYN_NOCHAIN
    {
        int lhit = newlab();
        e_ldr_pool(0, (unsigned int)&dyn_tags[slot]);
        e_ldr_imm(0, 0, 0);
        e_ldr_pool(1, tgt | 0x10000u);
        e16(0x4200 | (10 << 6) | (1 << 3) | 0); /* cmp r0, r1 */
        e_bcond_label(CC_EQ, lhit);
        e_b_exit();
        e_label(lhit);
        e_ldr_pool(3, (unsigned int)&dyn_entry[slot]);
        e_ldr_imm(3, 3, 0);
        e16(0x469F); /* mov pc, r3 */
    }
#else
    e_b_exit();
#endif
}

/* ---------------- translator ---------------- */
static int tr_bank, tr_sc;

static int tr_is_ram(unsigned int a) { return (a & 0x1000) == 0 && ((a & 0x280) == 0x80); }
static int tr_is_romplain(unsigned int a) { return (a & 0x1000) && tr_bank == 0 && !tr_sc; }

/* load guest byte at static addr into r0; 0 = end-before */
static int tr_load_static_r0(unsigned int addr)
{
    if (tr_is_romplain(addr)) {
        e_mov_imm16(0, addr & 0xFFF);
        e_mov_reg(1, R_ROM);
        e_ldrb_reg(0, 1, 0);
        return 1;
    }
    if (tr_is_ram(addr)) {
        e_mov_imm(0, addr & 0x7F);
        e_load_ram_ptr();
        e_ldrb_reg(0, 1, 0);
        return 1;
    }
    return 0;
}
/* pending-clock accounting only (no PC move) */
static void e_pendonly(int cyc)
{
    pend_clk += cyc; pend_beam += cyc * 3; last_clkc = cyc; instrs_done++;
}
#define ADVANCE(n) do { e_add_imm(R_PC, (n)); e_pendonly(cyc); } while (0)
/* exit block with r5 = pc (preset), clkc of last executed instr stored */
static void e_exit_before(unsigned int pc)
{
    e_flush_adds();
    e_store_clkc_last();
    e_ldr_pool(R_PC, pc);
    e_b_exit();
}
/* Runtime checks on addr in r0: exit-before (r5 still = pc) unless the
 * address decodes to a RAM mirror, or (loads with allow_rom, plain carts
 * only) to the ROM window the interpreter reads directly. Stores pass
 * allow_rom=0 and end-before on ROM. */
static void e_check_dynaddr_load(unsigned int pc, int allow_rom)
{
    int lram = newlab(), lend = newlab();
    e_mov_imm(1, 0x10); e_lsl_imm(1, 8); e_tst_reg(0, 1);
    e_bcond_label(CC_EQ, lram);
    if (allow_rom) e_b_label(lend);
    else { e_flush_adds(); e_store_clkc_last(); e_b_exit(); }
    e_label(lram);
    e_tst_imm(0, 0x80);
    e_bcond_exit_far(CC_EQ);
    e_mov_imm(1, 2); e_lsl_imm(1, 8); e_tst_reg(0, 1);
    e_bcond_exit_far(CC_NE);
    e_label(lend);
    (void)pc;
}
/* load via dynaddr in r0 (checks already passed): ROM if bit12 else RAM */
static void e_load_dynaddr_r0(void)
{
    int lab = newlab(), lend = newlab();
    e_mov_imm(1, 0x10); e_lsl_imm(1, 8); e_tst_reg(0, 1);
    e_bcond_label(CC_EQ, lab);
    /* ROM */
    e_ldr_pool(1, 0xFFF);
    e_alu2(ALU_AND, 0, 1);
    e_mov_reg(1, R_ROM);
    e_ldrb_reg(0, 1, 0);
    e_b_label(lend);
    e_label(lab);
    e_mov_imm(1, 0x7F); e_alu2(ALU_AND, 0, 1);
    e_load_ram_ptr();
    e_ldrb_reg(0, 1, 0);
    e_label(lend);
}
/* store r1 to dynaddr in r0 (checks already passed: RAM mirror only) */
static void e_store_dynaddr_r0_r1(void)
{
    e_mov_imm(2, 0x7F); e_alu2(ALU_AND, 0, 2);
    e_ldr_pool(2, (unsigned int)theRam);
    e_strb_reg(1, 2, 0);
}
/* push r1 (SP runtime-checked by caller, PC not yet advanced on fail) */
static void e_push_store_r1(void)
{
    e_mov_reg(2, R_SP);
    e_mov_imm(3, 0x7F); e_alu2(ALU_AND, 2, 3);
    e_ldr_pool(3, (unsigned int)theRam);
    e_strb_reg(1, 3, 2);
    e_sub_imm(R_SP, 1);
}
static void e_check_sp_push(void)
{
    e_mov_reg(0, R_SP);
    e_tst_imm(0, 0x80);
    e_bcond_exit_far(CC_EQ);
}
/* pull into r0 (SP runtime-checked first; advances PC by 1 after check) */
static void e_pull_r0(unsigned int pc)
{
    e_mov_reg(0, R_SP);
    e_add_imm(0, 1);
    e_mov_imm(1, 0xFF); e_alu2(ALU_AND, 0, 1);
    e_tst_imm(0, 0x80);
    e_bcond_exit_far(CC_EQ);
    /* fallthrough: r5 still = pc here; caller ADVANCEs PC after */
    e_mov_reg(R_SP, 0);
    e_mov_imm(2, 0x7F); e_alu2(ALU_AND, 0, 2);
    e_load_ram_ptr();
    e_ldrb_reg(0, 1, 0);
    (void)pc;
}
/* Exit-before unless lo <= SP <= hi: ranges where every stack access of
 * a multi-access instruction (JSR pushes x2, RTS pulls x2, RTI pulls x3)
 * decodes to theRam ((0x100+SP) & 0x280) == 0x80, so no mid-instruction
 * exit can fire after registers were mutated. */
static void e_check_sp_range(int lo, int hi)
{
    e_mov_reg(0, R_SP);
    e_cmp_imm(0, lo);
    e_bcond_exit_far(CC_LT);
    e_cmp_imm(0, hi);
    e_bcond_exit_far(CC_HI);
}
/* Pull into r0 with the stack range pre-checked by the caller. */
static void e_pull_r0_nc(void)
{
    e_mov_reg(0, R_SP);
    e_add_imm(0, 1);
    e_mov_imm(1, 0xFF); e_alu2(ALU_AND, 0, 1);
    e_mov_reg(R_SP, 0);
    e_mov_imm(2, 0x7F); e_alu2(ALU_AND, 0, 2);
    e_load_ram_ptr();
    e_ldrb_reg(0, 1, 0);
}
static void e_rmw_compute(int mid)
{
    if ((mid == MN_ASL)) {
        e_mov_imm(1,0x80); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,24);
        e_lsl_imm(0,1); e_mov_imm(1,0xFF); e_alu2(ALU_AND,0,1);
    } else if ((mid == MN_LSR)) {
        e_mov_imm(1,1); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,24);
        e_lsr_imm(0,1);
    } else if ((mid == MN_ROL)) {
        int l0=newlab(), l1=newlab(), lb=newlab(), lc=newlab();
        e_ldr_imm(1,R_STATE,24); e_cmp_imm(1,0);
        e_bcond_label(CC_EQ,l0);
        e_mov_imm(2,1); e_b_label(l1);
        e_label(l0); e_mov_imm(2,0);
        e_label(l1);
        e_lsl_imm(0,1); e_add_reg(0,0,2);
        e_cmp_imm(0,255); e_bcond_label(CC_HI,lb);
        e_mov_imm(1,0); e_b_label(lc);
        e_label(lb); e_mov_imm(1,1);
        e_label(lc); e_str_imm(1,R_STATE,24);
        e_mov_imm(1,0xFF); e_alu2(ALU_AND,0,1);
    } else if ((mid == MN_ROR)) {
        int l0=newlab(), l1=newlab();
        e_ldr_imm(1,R_STATE,24); e_cmp_imm(1,0);
        e_bcond_label(CC_EQ,l0);
        e_mov_imm(2,128); e_b_label(l1);
        e_label(l0); e_mov_imm(2,0);
        e_label(l1);
        e_mov_imm(1,1); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,24);
        e_lsr_imm(0,1); e_alu2(ALU_ORR,0,2);
    } else if ((mid == MN_INC)) {
        e_add_imm(0,1); e_mov_imm(1,0xFF); e_alu2(ALU_AND,0,1);
    } else { /* DEC */
        e_sub_imm(0,1); e_mov_imm(1,0xFF); e_alu2(ALU_AND,0,1);
    }
    e_set_nz();
}

static int dyn_translate(unsigned int pc0, unsigned char *slot)
{
    unsigned int pc = pc0;
    int instrs = 0;
    ebuf = (unsigned short *)slot;
    eend = DYN_SLOT_SIZE / 2;
    elimit = eend - 40; /* reserve trampoline + pool (pool capped at 16) */
    epos = 0; nfix = 0; pool_n = 0; failed = 0; lab_ctr = 0;
    pend_clk = 0; pend_beam = 0; last_clkc = 0; instrs_done = 0;
    memset(lab_pos, 0xFF, (lab_hi + 1) * sizeof(lab_pos[0]));
    tr_bank = app_data.bank;
    tr_sc = app_data.sc;

    while (instrs < 12 && !failed) {
        unsigned int opc = theRom[pc & 0xFFF];
        struct lookup_tag *e = &lookup[opc];
        int mid = dyn_mn_id[opc];
        int mode = e->addr_mode;
        int cyc = dyn_clkc[opc];
        int len = clength[mode];
        unsigned int opbyte = theRom[(pc & 0xFFF) + 1];
        unsigned int absaddr = opbyte | (theRom[(pc & 0xFFF) + 2] << 8);
        int is_load = ((mid == MN_LDA)||(mid == MN_LDX)||(mid == MN_LDY));
        int is_store = ((mid == MN_STA)||(mid == MN_STX)||(mid == MN_STY));
        int is_alu = ((mid == MN_ORA)||(mid == MN_AND)||(mid == MN_EOR)||(mid == MN_ADC)||(mid == MN_SBC)||(mid == MN_CMP)||(mid == MN_CPX)||(mid == MN_CPY)||(mid == MN_BIT));
        int is_rmw = ((mid == MN_ASL)||(mid == MN_LSR)||(mid == MN_ROL)||(mid == MN_ROR)||(mid == MN_INC)||(mid == MN_DEC));
        int is_impl = (mode == IMPLIED || mode == ACCUMULATOR);
        int is_stack = ((mid == MN_PHA)||(mid == MN_PHP)||(mid == MN_PLA)||(mid == MN_PLP)||(mid == MN_JSR)||(mid == MN_RTS)||(mid == MN_RTI));

#define END_BEFORE() do {         if (instrs_done == 0) { return 0; }         e_exit_before(pc);         goto block_done;     } while (0)

        if (cyc == 0 || (!is_load && !is_store && !is_alu && !is_rmw && !is_impl && !is_stack && mode != RELATIVE)) { /* cyc==0: undocumented, slow path */
            END_BEFORE();
        }

        /* branches end the block (two exits) */
        if (mode == RELATIVE) {
            int off = (signed char)opbyte;
            unsigned int fall = pc + 2, tgt = pc + 2 + off;
            int tk = ((tgt & 0xFF00) == (fall & 0xFF00)) ? 3 : 4;
            int cond, ltaken = newlab();
            e_flush_adds(); /* prior instrs' clocks: both exits credit only the branch */
            if ((mid == MN_BPL)) { e_ldr_imm(1,R_STATE,20); e_mov_imm(2,0x80); e16(0x4200|(8<<6)|(2<<3)|1); cond=CC_EQ; } /* tst #0x80: Z=1 iff bit7 clear (sign_result may exceed 8 bits) */
            else if ((mid == MN_BMI)) { e_ldr_imm(1,R_STATE,20); e_mov_imm(2,0x80); e16(0x4200|(8<<6)|(2<<3)|1); cond=CC_NE; } /* tst #0x80: Z=0 iff bit7 set */
            else if ((mid == MN_BVC)) { e_ldr_imm(1,R_STATE,28); e_cmp_imm(1,0); cond=CC_EQ; }
            else if ((mid == MN_BVS)) { e_ldr_imm(1,R_STATE,28); e_cmp_imm(1,0); cond=CC_NE; }
            else if ((mid == MN_BCC)) { e_ldr_imm(1,R_STATE,24); e_cmp_imm(1,0); cond=CC_EQ; }
            else if ((mid == MN_BCS)) { e_ldr_imm(1,R_STATE,24); e_cmp_imm(1,0); cond=CC_NE; }
            else if ((mid == MN_BNE)) { e_ldr_imm(1,R_STATE,16); e_cmp_imm(1,0); cond=CC_NE; }
            else { e_ldr_imm(1,R_STATE,16); e_cmp_imm(1,0); cond=CC_EQ; }
            e_bcond_label(cond, ltaken);
            e_exit_chain(fall, 2);
            e_label(ltaken);
            e_exit_chain(tgt, tk);
            goto block_done;
        }

        if ((mid == MN_JMP) && mode == ABSOLUTE) {
            e_exit_chain(absaddr, 3);
            goto block_done;
        }

        /* stack ops */
        if (is_stack) {
            e_flush_adds(); e_store_clkc_last();
            if ((mid == MN_PHA) || (mid == MN_PHP)) {
                e_check_sp_push();
                ADVANCE(1);
                if ((mid == MN_PHA)) e_mov_reg(1, R_A);
                else {
                    /* GET_SR into r0, then to r1 */
                    e_mov_imm(0,0x20);
                    e_ldr_imm(1,R_STATE,20); e_mov_imm(2,0x80); e_tst_reg(1,2);
                    { int l1=newlab(), l2=newlab(), l3=newlab(), l4=newlab(), l5=newlab(), l6=newlab(), l7=newlab();
                      e_bcond_label(CC_EQ,l1); e_mov_imm(2,0x80); e_alu2(ALU_ORR,0,2); e_label(l1);
                      e_ldr_imm(1,R_STATE,28); e_cmp_imm(1,0); e_bcond_label(CC_EQ,l2);
                      e_mov_imm(2,0x40); e_alu2(ALU_ORR,0,2); e_label(l2);
                      e_ldr_imm(1,R_STATE,16); e_cmp_imm(1,0); e_bcond_label(CC_NE,l3);
                      e_mov_imm(2,2); e_alu2(ALU_ORR,0,2); e_label(l3);
                      e_ldr_imm(1,R_STATE,40); e_cmp_imm(1,0); e_bcond_label(CC_EQ,l4);
                      e_mov_imm(2,4); e_alu2(ALU_ORR,0,2); e_label(l4);
                      e_ldr_imm(1,R_STATE,32); e_cmp_imm(1,0); e_bcond_label(CC_EQ,l5);
                      e_mov_imm(2,8); e_alu2(ALU_ORR,0,2); e_label(l5);
                      e_ldr_imm(1,R_STATE,36); e_cmp_imm(1,0); e_bcond_label(CC_EQ,l6);
                      e_mov_imm(2,0x10); e_alu2(ALU_ORR,0,2); e_label(l6);
                      e_ldr_imm(1,R_STATE,24); e_cmp_imm(1,0); e_bcond_label(CC_EQ,l7);
                      e_mov_imm(2,1); e_alu2(ALU_ORR,0,2); e_label(l7); }
                    e_mov_reg(1, 0);
                }
                e_push_store_r1();
                goto next_instr;
            }
            if ((mid == MN_PLA)) {
                e_pull_r0(pc);
                ADVANCE(1);
                e_set_nz();
                e_mov_reg(R_A, 0);
                goto next_instr;
            }
            if ((mid == MN_PLP)) {
                int l1=newlab(), l2=newlab();
                e_pull_r0(pc);
                ADVANCE(1);
                e_mov_imm(1,0x80); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,20);
                e_mov_imm(2,2); e_alu2(ALU_AND,2,0); e_cmp_imm(2,0);
                e_bcond_label(CC_NE,l1);
                e_mov_imm(1,1); e_b_label(l2);
                e_label(l1); e_mov_imm(1,0);
                e_label(l2); e_str_imm(1,R_STATE,16);
                e_mov_imm(1,1); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,24);
                e_mov_imm(1,4); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,40);
                e_mov_imm(1,8); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,32);
                e_mov_imm(1,0x40); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,28);
                e_mov_imm(1,0x10); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,36);
                goto next_instr;
            }
            if ((mid == MN_JSR)) {
                e_check_sp_range(0x81, 0xFF);
                e_add_imm(R_PC, 2);
                e_mov_reg(0, R_PC); e_lsr_imm(0, 8); e_mov_reg(1, 0);
                e_push_store_r1();
                e_mov_imm(1,0xFF); e_mov_reg(0,R_PC); e_alu2(ALU_AND,0,1); e_mov_reg(1,0);
                e_push_store_r1();
                e_exit_chain(absaddr, 6);
                goto block_done;
            }
            if ((mid == MN_RTS)) {
                e_check_sp_range(0x7F, 0xFD);
                e_pull_r0_nc();
                ADVANCE(1);
                e16(0xB401); /* push {r0} lo */
                e_pull_r0_nc();
                e_lsl_imm(0,8);
                e16(0xBC02); /* pop {r1} lo */
                e_alu2(ALU_ORR,0,1);
                e_add_imm(0,1);
                e_lsl_imm(0,16); e_lsr_imm(0,16);
                e_mov_reg(R_PC, 0);
                e_flush_adds(); e_store_clkc_last();
                e_b_exit();
                goto block_done;
            }
            /* RTI */
            {
                int l1=newlab(), l2=newlab();
                e_check_sp_range(0x7D, 0xFC);
                e_pull_r0_nc();
                ADVANCE(1);
                e_mov_imm(1,0x80); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,20);
                e_mov_imm(2,2); e_alu2(ALU_AND,2,0); e_cmp_imm(2,0);
                e_bcond_label(CC_NE,l1);
                e_mov_imm(1,1); e_b_label(l2);
                e_label(l1); e_mov_imm(1,0);
                e_label(l2); e_str_imm(1,R_STATE,16);
                e_mov_imm(1,1); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,24);
                e_mov_imm(1,4); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,40);
                e_mov_imm(1,8); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,32);
                e_mov_imm(1,0x40); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,28);
                e_mov_imm(1,0x10); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,36);
                e_pull_r0_nc();
                e16(0xB401);
                e_pull_r0_nc();
                e_lsl_imm(0,8);
                e16(0xBC02);
                e_alu2(ALU_ORR,0,1);
                e_mov_reg(R_PC, 0);
                e_flush_adds(); e_store_clkc_last();
                e_b_exit();
                goto block_done;
            }
            END_BEFORE();
        }

        /* ADC/SBC decimal bail (before PC advance / fetch) */
        if ((mid == MN_ADC) || (mid == MN_SBC)) {
            e_flush_adds(); e_store_clkc_last();
            e_ldr_imm(1, R_STATE, 32);
            e_cmp_imm(1, 0);
            e_bcond_exit_far(CC_NE);
        }

        if (is_impl) {
            if (mode == ACCUMULATOR) {
                ADVANCE(1);
                e_mov_reg(0, R_A);
                e_rmw_compute(mid);
                e_mov_reg(R_A, 0);
                goto next_instr;
            }
            if ((mid != MN_TAX) && (mid != MN_TXA) && (mid != MN_TAY) && (mid != MN_TYA) && (mid != MN_TSX) && (mid != MN_TXS) && (mid != MN_INX) && (mid != MN_INY) && (mid != MN_DEX) && (mid != MN_DEY) && (mid != MN_CLC) && (mid != MN_SEC) && (mid != MN_CLI) && (mid != MN_SEI) && (mid != MN_CLV) && (mid != MN_CLD) && (mid != MN_SED) && (mid != MN_NOP)) END_BEFORE();
            ADVANCE(1);
            if ((mid == MN_TAX)) { e_mov_reg(R_X, R_A); e_mov_reg(0, R_A); e_set_nz(); }
            else if ((mid == MN_TXA)) { e_mov_reg(0, R_X); e_mov_reg(R_A, 0); e_set_nz(); }
            else if ((mid == MN_TAY)) { e_mov_reg(R_Y, R_A); e_mov_reg(0, R_A); e_set_nz(); }
            else if ((mid == MN_TYA)) { e_mov_reg(0, R_Y); e_mov_reg(R_A, 0); e_set_nz(); }
            else if ((mid == MN_TSX)) { e_mov_reg(0, R_SP); e_mov_reg(R_X, 0); e_set_nz(); }
            else if ((mid == MN_TXS)) { e_mov_reg(R_SP, R_X); }
            else if ((mid == MN_INX)) { e_add_imm(R_X,1); e_mov_imm(1,0xFF); e_alu2(ALU_AND,R_X,1); e_mov_reg(0,R_X); e_set_nz(); }
            else if ((mid == MN_INY)) { e_mov_reg(0,R_Y); e_add_imm(0,1); e_mov_imm(1,0xFF); e_alu2(ALU_AND,0,1); e_mov_reg(R_Y,0); e_set_nz(); }
            else if ((mid == MN_DEX)) { e_sub_imm(R_X,1); e_mov_imm(1,0xFF); e_alu2(ALU_AND,R_X,1); e_mov_reg(0,R_X); e_set_nz(); }
            else if ((mid == MN_DEY)) { e_mov_reg(0,R_Y); e_sub_imm(0,1); e_mov_imm(1,0xFF); e_alu2(ALU_AND,0,1); e_mov_reg(R_Y,0); e_set_nz(); }
            else if ((mid == MN_CLC)) { e_mov_imm(0,0); e_str_imm(0,R_STATE,24); }
            else if ((mid == MN_SEC)) { e_mov_imm(0,1); e_str_imm(0,R_STATE,24); }
            else if ((mid == MN_CLI)) { e_mov_imm(0,0); e_str_imm(0,R_STATE,40); }
            else if ((mid == MN_SEI)) { e_mov_imm(0,1); e_str_imm(0,R_STATE,40); }
            else if ((mid == MN_CLV)) { e_mov_imm(0,0); e_str_imm(0,R_STATE,28); }
            else if ((mid == MN_CLD)) { e_mov_imm(0,0); e_str_imm(0,R_STATE,32); }
            else if ((mid == MN_SED)) { e_mov_imm(0,1); e_str_imm(0,R_STATE,32); }
            else if ((mid == MN_NOP)) { }
            goto next_instr;
        }

        /* memory ops */
        {
            int valreg = is_store ? ((mid == MN_STA)?R_A:((mid == MN_STX)?R_X:R_Y)) : 0;
            int have_value = 0;
            if (mode == IMMEDIATE) {
                if (is_store || is_rmw) END_BEFORE();
                ADVANCE(2);
                e_mov_imm(0, (int)opbyte);
                have_value = 1;
            } else if (mode == ZERO_PAGE) {
                if (opbyte < 0x80) END_BEFORE();
                ADVANCE(2);
                e_mov_imm(0, (int)opbyte);
                if (is_store) {
                    e_mov_reg(1, valreg);
                    e_mov_imm(2, 0x7F); e_alu2(ALU_AND,0,2);
                    e_ldr_pool(2, (unsigned int)theRam);
                    e_strb_reg(1,2,0);
                } else if (is_rmw) {
                    e16(0xB401);
                    e_load_ram_ptr(); e_mov_imm(2,0x7F); e_alu2(ALU_AND,0,2); e_ldrb_reg(0,1,0);
                    e_rmw_compute(mid);
                    e_mov_reg(1,0);
                    e16(0xBC01);
                    e_mov_imm(2,0x7F); e_alu2(ALU_AND,0,2);
                    e_ldr_pool(3, (unsigned int)theRam);
                    e_strb_reg(1,3,0);
                } else {
                    e_load_ram_ptr(); e_mov_imm(2,0x7F); e_alu2(ALU_AND,0,2); e_ldrb_reg(0,1,0);
                    have_value = 1;
                }
            } else if (mode == ZERO_PAGE_X || mode == ZERO_PAGE_Y) {
                int idxreg = (mode == ZERO_PAGE_X) ? R_X : R_Y;
                e_flush_adds(); e_store_clkc_last();
                e_mov_imm(0, (int)opbyte);
                e_add_reg(0, 0, idxreg);
                e_mov_imm(2, 0xFF); e_alu2(ALU_AND,0,2);
                e_tst_imm(0, 0x80);
                e_bcond_exit_far(CC_EQ);
                ADVANCE(2);
                if (is_store) {
                    e_mov_reg(1, valreg);
                    e_mov_imm(2,0x7F); e_alu2(ALU_AND,0,2);
                    e_ldr_pool(2, (unsigned int)theRam);
                    e_strb_reg(1,2,0);
                } else if (is_rmw) {
                    e16(0xB401);
                    e_load_ram_ptr(); e_mov_imm(2,0x7F); e_alu2(ALU_AND,0,2); e_ldrb_reg(0,1,0);
                    e_rmw_compute(mid);
                    e_mov_reg(1,0);
                    e16(0xBC01);
                    e_mov_imm(2,0x7F); e_alu2(ALU_AND,0,2);
                    e_ldr_pool(3, (unsigned int)theRam);
                    e_strb_reg(1,3,0);
                } else {
                    e_load_ram_ptr(); e_mov_imm(2,0x7F); e_alu2(ALU_AND,0,2); e_ldrb_reg(0,1,0);
                    have_value = 1;
                }
            } else if (mode == ABSOLUTE) {
                if (is_store) {
                    if (!tr_is_ram(absaddr)) END_BEFORE();
                    ADVANCE(3);
                    e_mov_imm16(0, absaddr & 0x7F);
                    e_mov_reg(1, valreg);
                    e_ldr_pool(2, (unsigned int)theRam);
                    e_strb_reg(1,2,0);
                } else if (is_rmw) {
                    if (!tr_is_ram(absaddr)) END_BEFORE();
                    ADVANCE(3);
                    if (!tr_load_static_r0(absaddr)) END_BEFORE();
                    e_rmw_compute(mid);
                    e_mov_reg(1,0);
                    e_mov_imm16(0, absaddr & 0x7F);
                    e_ldr_pool(2, (unsigned int)theRam);
                    e_strb_reg(1,2,0);
                } else {
                    if (!tr_load_static_r0(absaddr)) END_BEFORE();
                    ADVANCE(3);
                    have_value = 1;
                }
            } else if (mode == ABSOLUTE_X || mode == ABSOLUTE_Y) {
                int idxreg = (mode == ABSOLUTE_X) ? R_X : R_Y;
                e_flush_adds(); e_store_clkc_last();
                /* page-cross check: (base&FF)+idx > 255 -> end-before */
                e_mov_imm(1, absaddr & 0xFF);
                if (idxreg == R_X) e_add_reg(1, 1, R_X);
                else { e_mov_reg(2, R_Y); e_add_reg(1, 1, 2); }
                e_cmp_imm(1, 255);
                e_bcond_exit_far(CC_HI);
                /* addr = base+idx in r0 */
                e_mov_imm16(0, absaddr);
                if (idxreg == R_X) e_add_reg(0, 0, R_X);
                else { e_mov_reg(2, R_Y); e_add_reg(0, 0, 2); }
                if (is_rmw) {
                    /* RAM mirror + ROM check first (exit-before on ROM) */
                    e_mov_imm(1, 0x10); e_lsl_imm(1, 8); e_tst_reg(0, 1);
                    e_bcond_exit_far(CC_NE);
                    e_tst_imm(0, 0x80);
                    e_bcond_exit_far(CC_EQ);
                    e_mov_imm(1, 2); e_lsl_imm(1, 8); e_tst_reg(0, 1);
                    e_bcond_exit_far(CC_NE);
                    ADVANCE(3);
                    e16(0xB401); /* push addr */
                    e_mov_imm(2,0x7F); e_alu2(ALU_AND,0,2);
                    e_load_ram_ptr(); e_ldrb_reg(0,1,0);
                    e_rmw_compute(mid);
                    e_mov_reg(1,0);
                    e16(0xBC01);
                    e_mov_imm(2,0x7F); e_alu2(ALU_AND,0,2);
                    e_ldr_pool(3, (unsigned int)theRam);
                    e_strb_reg(1,3,0);
                } else if (is_store) {
                    e_check_dynaddr_load(pc, 0);
                    ADVANCE(3);
                    e_mov_reg(1, valreg);
                    e_store_dynaddr_r0_r1();
                } else {
                    e_check_dynaddr_load(pc, tr_bank == 0 && !tr_sc);
                    ADVANCE(3);
                    e_load_dynaddr_r0();
                    have_value = 1;
                }
            } else if (mode == INDIRECT_X) {
                e_flush_adds(); e_store_clkc_last();
                e_mov_imm(0, (int)opbyte);
                e_add_reg(0, 0, R_X);
                e_mov_imm(2, 0xFF); e_alu2(ALU_AND,0,2);
                /* pointer load (theRam, wrap &7F both bytes) */
                e_mov_imm(1, 0x7F); e_alu2(ALU_AND,1,0);
                e_ldr_pool(2, (unsigned int)theRam);
                e_mov_reg(3, 0);
                e_ldrb_reg(3, 2, 1);
                e_add_imm(0, 1);
                e_mov_imm(1, 0x7F); e_alu2(ALU_AND,0,1);
                e_ldrb_reg(0, 2, 0);
                e_lsl_imm(0, 8); e_alu2(ALU_ORR,0,3);
                if (is_rmw || is_store) {
                    if (is_store) {
                        e_check_dynaddr_load(pc, 0);
                        ADVANCE(2);
                        e_mov_reg(1, valreg);
                        e_store_dynaddr_r0_r1();
                    } else END_BEFORE();
                } else {
                    e_check_dynaddr_load(pc, tr_bank == 0 && !tr_sc);
                    ADVANCE(2);
                    e_load_dynaddr_r0();
                    have_value = 1;
                }
            } else if (mode == INDIRECT_Y) {
                e_flush_adds(); e_store_clkc_last();
                e_mov_imm(0, (int)opbyte);
                e_mov_imm(1, 0x7F); e_alu2(ALU_AND,1,0);
                e_ldr_pool(2, (unsigned int)theRam);
                e_mov_reg(3, 0);
                e_ldrb_reg(3, 2, 1);
                e_add_imm(0, 1);
                e_mov_imm(1, 0x7F); e_alu2(ALU_AND,0,1);
                e_ldrb_reg(0, 2, 0);
                e_lsl_imm(0, 8); e_alu2(ALU_ORR,0,3);
                /* pagecross check on ptr lo + Y */
                e_mov_imm(1, 0xFF); e_mov_reg(2, 0); e_alu2(ALU_AND,2,1);
                e_mov_reg(1, R_Y); e_add_reg(2, 2, 1);
                e_cmp_imm(2, 255);
                e_bcond_exit_far(CC_HI);
                e_mov_reg(1, R_Y); e_add_reg(0, 0, 1);
                if (is_rmw) END_BEFORE();
                if (is_store) {
                    e_check_dynaddr_load(pc, 0);
                    ADVANCE(2);
                    e_mov_reg(1, valreg);
                    e_store_dynaddr_r0_r1();
                } else {
                    e_check_dynaddr_load(pc, tr_bank == 0 && !tr_sc);
                    ADVANCE(2);
                    e_load_dynaddr_r0();
                    have_value = 1;
                }
            } else {
                END_BEFORE();
            }
            if (have_value) {
                if (is_load) {
                    e_set_nz();
                    if ((mid == MN_LDA)) e_mov_reg(R_A,0);
                    else if ((mid == MN_LDX)) e_mov_reg(R_X,0);
                    else e_mov_reg(R_Y,0);
                } else if ((mid == MN_ORA)) { e_alu2(ALU_ORR,0,R_A); e_set_nz(); e_mov_reg(R_A,0); }
                else if ((mid == MN_AND)) { e_alu2(ALU_AND,0,R_A); e_set_nz(); e_mov_reg(R_A,0); }
                else if ((mid == MN_EOR)) { e_alu2(ALU_EOR,0,R_A); e_set_nz(); e_mov_reg(R_A,0); }
                else if ((mid == MN_BIT)) {
                    e_str_imm(0,R_STATE,20);
                    e_mov_imm(1,0x40); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,28);
                    e_alu2(ALU_AND,0,R_A); e_str_imm(0,R_STATE,16);
                } else if ((mid == MN_CMP)||(mid == MN_CPX)||(mid == MN_CPY)) {
                    int rr = (mid == MN_CMP)?R_A:((mid == MN_CPX)?R_X:R_Y);
                    int lcb = newlab(), lcs = newlab();
                    e_mov_reg(1,0); e_mov_reg(0,rr); e_sub_reg(0,0,1);
                    e_cmp_imm(0,255); e_bcond_label(CC_HI,lcb);
                    e_mov_imm(1,1); e_b_label(lcs);
                    e_label(lcb); e_mov_imm(1,0);
                    e_label(lcs); e_str_imm(1,R_STATE,24);
                    e_str_imm(0,R_STATE,20);
                    e_mov_imm(1,0xFF); e_alu2(ALU_AND,1,0); e_str_imm(1,R_STATE,16);
                } else if ((mid == MN_ADC)) {
                    int lc0=newlab(), lc1=newlab(), lov0=newlab(), lovs=newlab(), lbig=newlab(), lsk=newlab();
                    e_mov_reg(1,0);
                    e_ldr_imm(2,R_STATE,24); e_cmp_imm(2,0);
                    e_bcond_label(CC_EQ,lc0);
                    e_mov_imm(2,1); e_b_label(lc1);
                    e_label(lc0); e_mov_imm(2,0);
                    e_label(lc1);
                    e_mov_reg(0,1); e_add_reg(0,0,R_A); e_add_reg(0,0,2);
                    e_mov_imm(3,0xFF); e_alu2(ALU_AND,3,0); e_str_imm(3,R_STATE,16);
                    e_str_imm(0,R_STATE,20);
                    e_mov_reg(2,R_A); e_alu2(ALU_EOR,2,1);
                    e_mov_imm(3,0x80); e_tst_reg(2,3); e_bcond_label(CC_NE,lov0);
                    e_mov_reg(2,R_A); e_alu2(ALU_EOR,2,0); e_tst_reg(2,3); e_bcond_label(CC_EQ,lov0);
                    e_mov_imm(2,1); e_b_label(lovs);
                    e_label(lov0); e_mov_imm(2,0);
                    e_label(lovs); e_str_imm(2,R_STATE,28);
                    e_cmp_imm(0,255); e_bcond_label(CC_HI,lbig);
                    e_mov_imm(2,0); e_b_label(lsk);
                    e_label(lbig); e_mov_imm(2,1);
                    e_label(lsk); e_str_imm(2,R_STATE,24);
                    e_mov_imm(1,0xFF); e_alu2(ALU_AND,0,1); e_mov_reg(R_A,0);
                } else if ((mid == MN_SBC)) {
                    int lb0=newlab(), lb1=newlab(), lov0=newlab(), lovs=newlab(), lbig=newlab(), lsk=newlab();
                    e_mov_reg(1,0);
                    e_ldr_imm(2,R_STATE,24); e_cmp_imm(2,0);
                    e_bcond_label(CC_NE,lb0);
                    e_mov_imm(2,1); e_b_label(lb1);
                    e_label(lb0); e_mov_imm(2,0);
                    e_label(lb1);
                    e_mov_reg(0,R_A); e_sub_reg(0,0,1); e_sub_reg(0,0,2);
                    e_str_imm(0,R_STATE,20);
                    e_mov_imm(3,0xFF); e_alu2(ALU_AND,3,0); e_str_imm(3,R_STATE,16);
                    e_mov_reg(2,R_A); e_alu2(ALU_EOR,2,0);
                    e_mov_imm(3,0x80); e_tst_reg(2,3); e_bcond_label(CC_EQ,lov0);
                    e_mov_reg(2,R_A); e_alu2(ALU_EOR,2,1); e_tst_reg(2,3); e_bcond_label(CC_EQ,lov0);
                    e_mov_imm(2,1); e_b_label(lovs);
                    e_label(lov0); e_mov_imm(2,0);
                    e_label(lovs); e_str_imm(2,R_STATE,28);
                    e_cmp_imm(0,255); e_bcond_label(CC_HI,lbig);
                    e_mov_imm(2,1); e_b_label(lsk);
                    e_label(lbig); e_mov_imm(2,0);
                    e_label(lsk); e_str_imm(2,R_STATE,24);
                    e_mov_imm(1,0xFF); e_alu2(ALU_AND,0,1); e_mov_reg(R_A,0);
                }
            }
            goto next_instr;
        }
    next_instr:
        instrs++;
        pc += len;
        if ((instrs & 7) == 0) e_budget_check();
        if (failed) { return 0; }
        continue;
    block_done:
        break;
    }
    if (failed || instrs_done == 0) { return 0; }
    /* block end: flush + exit trampoline + pools */
    {
        int i, tramp, pool_base;
        elimit = eend;
        if (epos + 4 + pool_n * 2 > eend) { return 0; }
        e_flush_adds();
        e_store_clkc_last();
        tramp = epos;
        e_ldr_pool(3, (unsigned int)dyn_exit);
        e16(0x469F); /* mov pc, r3 */
        if (epos & 1) e16(0xBF00); /* word-align pool */
        pool_base = epos;
        for (i = 0; i < pool_n; i++) { e16(0); e16(0); }
        for (i = 0; i < pool_n; i++) {
            ebuf[pool_base + 2*i] = (unsigned short)(pool_vals[i] & 0xFFFF);
            ebuf[pool_base + 2*i + 1] = (unsigned short)(pool_vals[i] >> 16);
        }
        for (i = 0; i < nfix; i++) {
            int at = fixups[i].at;
            int bytepos = at * 2;
            if (fixups[i].kind == FX_POOL) {
                int pbyte = (pool_base + fixups[i].id * 2) * 2;
                int imm = (pbyte - (((bytepos + 4) & ~3))) / 4;
                if (imm < 0 || imm > 255) { return 0; }
                ebuf[at] = (unsigned short)(ebuf[at] | imm);
            } else if (fixups[i].kind == FX_BEXIT) {
                int diff = (tramp * 2 - (bytepos + 4)) / 2;
                if (fixups[i].id >= 0) {
                    if (diff < -128 || diff > 127) { return 0; }
                    ebuf[at] = (unsigned short)(0xD000 | (fixups[i].id << 8) | (diff & 0xFF));
                } else {
                    if (diff < -1024 || diff > 1023) { return 0; }
                    ebuf[at] = (unsigned short)(0xE000 | (diff & 0x7FF));
                }
            } else if (fixups[i].kind == FX_B) {
                int tgt = lab_pos[fixups[i].id], diff;
                if (tgt < 0) { return 0; }
                diff = (tgt * 2 - (bytepos + 4)) / 2;
                if (diff < -1024 || diff > 1023) { return 0; }
                ebuf[at] = (unsigned short)(0xE000 | (diff & 0x7FF));
            } else if (fixups[i].kind == FX_BCOND_LAB) {
                int lab = fixups[i].id & 0xFF, cond = fixups[i].id >> 8;
                int tgt = lab_pos[lab], diff;
                if (tgt < 0) { return 0; }
                diff = (tgt * 2 - (bytepos + 4)) / 2;
                if (diff < -128 || diff > 127) { return 0; }
                ebuf[at] = (unsigned short)(0xD000 | (cond << 8) | (diff & 0xFF));
            }
        }
        return (pool_base + pool_n * 2) * 2;
    }
}

/* ---------------- dispatcher ---------------- */
static int dyn_cacheable(unsigned int pc)
{
    return (pc & 0x1000) && !app_data.sc;
}

void mainloop(void)
{
    unsigned menu_poll = 0;
    init_hardware();
    tv_on();
    SET_SR(0x20);
    SP = 0xFF;
    dyn_flush();
    for (;;) {
        unsigned int pc, slot, tag;
        if (beam_offset >= 0) {
            if (beam_origin >= 0 || (menu_poll++ & 63) == 0) {
                if (((~(*KEYS)) & 0x300) == 0x300 && atari_menu()) return;
            }
            do_screen(0);
        }
        pc = a26_cpu_state.program_counter;
        if (!dyn_cacheable(pc)) goto slow1;
        slot = ((pc >> 2) ^ pc) & (DYN_SLOTS - 1);
        tag = dyn_tags[slot];
        if (tag != (pc | 0x10000u)) {
            int len;
            if (tag == (pc | 0x20000u)) goto slow1;
            len = dyn_translate(pc, dyn_cache + slot * DYN_SLOT_SIZE);
            if (len == 0) { dyn_tags[slot] = pc | 0x20000u; goto slow1; }
            dyn_tags[slot] = pc | 0x10000u;
            dyn_entry[slot] = (unsigned int)(dyn_cache + slot * DYN_SLOT_SIZE);
        }
        {
            int beam_entry = beam_offset;
            int frozen = (beam_entry >= 0 &&
                          (vbeam_state == 16 || hbeam_state == 16));
            dyn_enter(dyn_cache + slot * DYN_SLOT_SIZE, pc);
            if (frozen) beam_offset = beam_entry;
        }
        if (a26_cpu_state.program_counter == pc) goto slow1;
        continue;
    slow1:
        {
            BYTE b = (pc & 0x1000) ? theRom[pc & 0xFFF] : theRam[pc & 0x7F];
            exec_slow_op(b);
            if (vbeam_state == 16 || hbeam_state == 16) {
                int next_beam = beam_offset + (int)a26_cpu_state.instruction_clocks * 3;
                if (next_beam < 0) beam_offset = next_beam;
            } else
                beam_offset += (int)a26_cpu_state.instruction_clocks * 3;
            a26_cpu_state.clock += a26_cpu_state.instruction_clocks;
        }
    }
}
