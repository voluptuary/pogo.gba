/* Modified in this repository; see Git history for details. */
#include "ui.h"
/*
 * Originally from x64
 * Modified by Alex Hornby for use in x2600
 * Modified by Daniel Boris for use in Virtual VCS
 * See COPYING for license terms.
 */

#include <stdio.h>
#include <stdlib.h>
//#include <sys/types.h>
#include "cpu.h"
#include "macro.h"
#include "vmachine.h"
#include "extern.h"
#include "memory.h"
#include "display.h"
#include "misc.h"
#include "config.h"
#include "exmacro.h"
#include "resource.h"
typedef unsigned long u32;
#include "keypad.h"
int verflg=0;
int hexflg=0;

/* CPU internals */

ADDRESS program_counter;
BYTE    x_register, y_register, stack_pointer;
BYTE    accumulator, status_register;


/* Keep the results behind N and Z so opcodes can store them directly. */
unsigned int zero_result = 1;
unsigned int sign_result;
int     overflow_flag;
int     break_flag;
int     decimal_flag;
int     interrupt_flag;
int     carry_flag;

CLOCK   clk;
CLOCK clkcount=0;

#define BEAMNINE 5
#define BEAMTWELVE 9
int beamadj;
extern void test_irq(CLOCK clock);
void    u_stoshr(unsigned int val, ADDRESS address, BYTE index);
extern void tv_raster(int line);

void init_cpu(ADDRESS addr)
{
  SET_SR(0x20);SP = 0;
  PC = LOAD_ADDR(addr);
  /* A CPU restart does not discharge the paddle. */
  paddle_clock_base -= clk;
  clk=0;
  clkcount=0;
}

void invalid()
{
//		Set_Old_Int9();
		//setmode(TEXT_MODE);
		app_data.debug=1;
}

static void __attribute__((noinline)) undoc_100(void);
static void __attribute__((noinline)) undoc_103(void);
static void __attribute__((noinline)) undoc_107(void);
static void __attribute__((noinline)) undoc_11(void);
static void __attribute__((noinline)) undoc_111(void);
static void __attribute__((noinline)) undoc_114(void);
static void __attribute__((noinline)) undoc_115(void);
static void __attribute__((noinline)) undoc_116(void);
static void __attribute__((noinline)) undoc_119(void);
static void __attribute__((noinline)) undoc_12(void);
static void __attribute__((noinline)) undoc_122(void);
static void __attribute__((noinline)) undoc_123(void);
static void __attribute__((noinline)) undoc_124(void);
static void __attribute__((noinline)) undoc_127(void);
static void __attribute__((noinline)) undoc_128(void);
static void __attribute__((noinline)) undoc_130(void);
static void __attribute__((noinline)) undoc_131(void);
static void __attribute__((noinline)) undoc_135(void);
static void __attribute__((noinline)) undoc_137(void);
static void __attribute__((noinline)) undoc_139(void);
static void __attribute__((noinline)) undoc_143(void);
static void __attribute__((noinline)) undoc_146(void);
static void __attribute__((noinline)) undoc_147(void);
static void __attribute__((noinline)) undoc_15(void);
static void __attribute__((noinline)) undoc_151(void);
static void __attribute__((noinline)) undoc_155(void);
static void __attribute__((noinline)) undoc_156(void);
static void __attribute__((noinline)) undoc_158(void);
static void __attribute__((noinline)) undoc_159(void);
static void __attribute__((noinline)) undoc_163(void);
static void __attribute__((noinline)) undoc_167(void);
static void __attribute__((noinline)) undoc_171(void);
static void __attribute__((noinline)) undoc_175(void);
static void __attribute__((noinline)) undoc_178(void);
static void __attribute__((noinline)) undoc_179(void);
static void __attribute__((noinline)) undoc_18(void);
static void __attribute__((noinline)) undoc_183(void);
static void __attribute__((noinline)) undoc_187(void);
static void __attribute__((noinline)) undoc_19(void);
static void __attribute__((noinline)) undoc_191(void);
static void __attribute__((noinline)) undoc_194(void);
static void __attribute__((noinline)) undoc_195(void);
static void __attribute__((noinline)) undoc_199(void);
static void __attribute__((noinline)) undoc_2(void);
static void __attribute__((noinline)) undoc_20(void);
static void __attribute__((noinline)) undoc_203(void);
static void __attribute__((noinline)) undoc_207(void);
static void __attribute__((noinline)) undoc_210(void);
static void __attribute__((noinline)) undoc_211(void);
static void __attribute__((noinline)) undoc_212(void);
static void __attribute__((noinline)) undoc_215(void);
static void __attribute__((noinline)) undoc_218(void);
static void __attribute__((noinline)) undoc_219(void);
static void __attribute__((noinline)) undoc_220(void);
static void __attribute__((noinline)) undoc_223(void);
static void __attribute__((noinline)) undoc_226(void);
static void __attribute__((noinline)) undoc_227(void);
static void __attribute__((noinline)) undoc_23(void);
static void __attribute__((noinline)) undoc_231(void);
static void __attribute__((noinline)) undoc_235(void);
static void __attribute__((noinline)) undoc_239(void);
static void __attribute__((noinline)) undoc_242(void);
static void __attribute__((noinline)) undoc_243(void);
static void __attribute__((noinline)) undoc_244(void);
static void __attribute__((noinline)) undoc_247(void);
static void __attribute__((noinline)) undoc_250(void);
static void __attribute__((noinline)) undoc_251(void);
static void __attribute__((noinline)) undoc_252(void);
static void __attribute__((noinline)) undoc_255(void);
static void __attribute__((noinline)) undoc_26(void);
static void __attribute__((noinline)) undoc_27(void);
static void __attribute__((noinline)) undoc_28(void);
static void __attribute__((noinline)) undoc_3(void);
static void __attribute__((noinline)) undoc_31(void);
static void __attribute__((noinline)) undoc_34(void);
static void __attribute__((noinline)) undoc_35(void);
static void __attribute__((noinline)) undoc_39(void);
static void __attribute__((noinline)) undoc_4(void);
static void __attribute__((noinline)) undoc_43(void);
static void __attribute__((noinline)) undoc_47(void);
static void __attribute__((noinline)) undoc_50(void);
static void __attribute__((noinline)) undoc_51(void);
static void __attribute__((noinline)) undoc_52(void);
static void __attribute__((noinline)) undoc_55(void);
static void __attribute__((noinline)) undoc_58(void);
static void __attribute__((noinline)) undoc_59(void);
static void __attribute__((noinline)) undoc_60(void);
static void __attribute__((noinline)) undoc_63(void);
static void __attribute__((noinline)) undoc_66(void);
static void __attribute__((noinline)) undoc_67(void);
static void __attribute__((noinline)) undoc_68(void);
static void __attribute__((noinline)) undoc_7(void);
static void __attribute__((noinline)) undoc_71(void);
static void __attribute__((noinline)) undoc_75(void);
static void __attribute__((noinline)) undoc_79(void);
static void __attribute__((noinline)) undoc_82(void);
static void __attribute__((noinline)) undoc_83(void);
static void __attribute__((noinline)) undoc_84(void);
static void __attribute__((noinline)) undoc_87(void);
static void __attribute__((noinline)) undoc_90(void);
static void __attribute__((noinline)) undoc_91(void);
static void __attribute__((noinline)) undoc_92(void);
static void __attribute__((noinline)) undoc_95(void);
static void __attribute__((noinline)) undoc_98(void);
static void __attribute__((noinline)) undoc_99(void);
void __attribute__((section(".iwram"))) mainloop()
{
  register BYTE b;
  unsigned menu_poll = 0;

	/* Initialise the 2600 hardware */
	init_hardware();

	/* Turn the virtual TV on. */
	tv_on();
	SET_SR(0x20);
	SP = 0xFF;
	while (1) {
	  int next_beam_offset;
  if ((menu_poll++ & 63) == 0 && ((~(*KEYS)) & 0x300) == 0x300 && atari_menu()) return;
//	  keyboard();
	  next_beam_offset = beam_offset + (int)clkcount * 3;
	  if (next_beam_offset < 0) {
	    beam_offset = next_beam_offset;
	  } else {
	    do_screen(clkcount);
	  }
	//  if (app_data.debug) x_loop();
	  b=LOADEXEC(PC);

switch (b) {
case 0:
{
	PC+=2;

	SET_BREAK(1);           /* Set break status. */
	PUSH(UPPER(PC));
	PUSH(LOWER(PC));        /* Push return address into the stack. */
	PUSH(GET_SR());                /* Push status register into the stack. */
	SET_INTERRUPT(1);       /* Disable interrupts. */
	PC = LOAD_ADDR((ADDRESS)65534); /* Jump using BRK vector (0xfffe). */
	clkcount = 7;
}
break;

case 1:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
	PC += 2;

	src |= AC;
	SET_SIGN(src);
	SET_ZERO(src);

	AC = (src);;    clkcount = 6;
}

break;

case 2: { undoc_2(); } break;case 3: { undoc_3(); } break;case 4: { undoc_4(); } break;case 5:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD_ZERO(p1);
	PC += 2;

	src |= AC;
	SET_SIGN(src);
	SET_ZERO(src);

	AC = (src);;    clkcount = 3;
}

break;

case 6:
{
	register p1 = LOAD(PC+1);
	register unsigned src=LOAD_ZERO(p1);
	PC += 2;

	SET_CARRY(src & 0x80);
	src <<= 1;
	src &= 0xff;
	SET_SIGN(src);
	SET_ZERO(src);

	STORE_ZERO(p1, (src));;    clkcount = 5;
}

break;

case 7: { undoc_7(); } break;case 8:
{
    register unsigned src=GET_SR();
	PC++;

	PUSH(src);
	/* First push item onto stack and then decrement SP. */
		clkcount = 3;
}

break;

case 9:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=p1;
	PC += 2;

	src |= AC;
	SET_SIGN(src);
	SET_ZERO(src);

	AC = (src);;    clkcount = 2;
}

break;

case 10:
{
	register unsigned src=AC;
    PC++;

    SET_CARRY(src & 0x80);
	src <<= 1;
    src &= 0xff;
	SET_SIGN(src);
    SET_ZERO(src);

	AC = (src);;    clkcount = 2;
}

break;

case 11: { undoc_11(); } break;case 12: { undoc_12(); } break;case 13:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
	PC += 3;

	src |= AC;
	SET_SIGN(src);
	SET_ZERO(src);

	AC = (src);;    clkcount = 4;
}

break;

case 14:
{
	register p2 = load_abs_addr;
    register unsigned src=LOAD(p2);
    PC += 3;

    SET_CARRY(src & 0x80);
	src <<= 1;
    src &= 0xff;
	SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2, (src));;    clkcount = 6;
}

break;

case 15: { undoc_15(); } break;case 16:
/*  BPL,    RELATIVE */
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=p1;
	register BYTE hb;

	PC += 2;
	/* Branch if sign flag is clear. */
	if (!IF_SIGN())	{
		hb=UPPER(PC);
		PC = REL_ADDR(PC, src);
		if( brtest(hb))
			/* Same page */
			clkcount=3;
		else
			/* Different page */
			clkcount=4;
	}
	else
		clkcount = 2;
}

break;

case 17:
/* ORA,    INDIRECT_Y */
{
	register p1 = LOADEXEC(PC+1);
	register ADDRESS p2 = LOAD_ZERO_ADDR(p1);
	register unsigned src=LOAD(p2 + YR);
	PC += 2;

	/* If low byte of address  + index reg is > 0xff then extra cycle */
	if( pagetest(p2,YR))
	  /* Over page */
       clkcount = 6;
	else
      /* Same page */
      clkcount = 5;
    src |= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;
}

break;

case 18: { undoc_18(); } break;case 19: { undoc_19(); } break;case 20: { undoc_20(); } break;case 21:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

	src |= AC;
	SET_SIGN(src);
	SET_ZERO(src);

	AC = (src);;    clkcount = 4;
}

break;

case 22:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
	PC += 2;

    SET_CARRY(src & 0x80);
	src <<= 1;
	src &= 0xff;
	SET_SIGN(src);
	SET_ZERO(src);

    STORE_ZERO(p1 + XR, (src));;    clkcount = 6;
}

break;

case 23: { undoc_23(); } break;case 24:
{
    PC++;

    
    SET_CARRY((0));;    clkcount = 2;
}

break;

case 25:
/*  ORA,    ABSOLUTE_Y */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
    PC += 3;
    
    if( pagetest(p2,YR))
      /* Over page */
	  clkcount = 5;
    else
      /* Same page */
	  clkcount = 4;

    src |= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;  
}

break;

case 26: { undoc_26(); } break;case 27: { undoc_27(); } break;case 28: { undoc_28(); } break;case 29:
/*   ORA,    ABSOLUTE_X */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;

    if( pagetest(p2,XR))
      /* Over page */
       clkcount = 5;
    else
      /* Same page */
      clkcount = 4;

    src |= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;  
}

break;

case 30:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;

    SET_CARRY(src & 0x80);
    src <<= 1;
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2 + XR, (src));;    clkcount = 7;
}

break;

case 31: { undoc_31(); } break;case 32:
{
	register p2 = load_abs_addr;
    register unsigned src=p2;
    PC += 3;
		   /* Jump to subroutine. */
	PC--;
	PUSH((PC >> 8) & 0xff);	/* Push return address onto the stack. */
	PUSH(PC & 0xff);

	PC = (src);;    clkcount = 6;
}

break;

case 33:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
    PC += 2;

    src &= AC;
    SET_SIGN(src);
	SET_ZERO(src);
    
    AC = (src);;    clkcount = 6;
}

break;

case 34: { undoc_34(); } break;case 35: { undoc_35(); } break;case 36:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    SET_SIGN(src);
    SET_OVERFLOW(0x40 & src);	/* Copy bit 6 to OVERFLOW flag. */
    SET_ZERO(src & AC);
        clkcount = 3;
}

break;

case 37:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    src &= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 3;
}

break;

case 38:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    src <<= 1;
    if (IF_CARRY())
	src |= 0x1;
    SET_CARRY(src > 0xff);
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE_ZERO(p1, (src));;    clkcount = 5;
}

break;

case 39: { undoc_39(); } break;case 40:
{
    register unsigned src;
    PC++;

    /* First increment stack pointer and then pull item from stack. */
    src = PULL();
    
    SET_SR((src));;    clkcount = 4;
}

break;

case 41:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    PC += 2;

    src &= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 2;
}

break;

case 42:
{
    register unsigned src=AC;
    PC++;

    src <<= 1;
    if (IF_CARRY())
	src |= 0x1;
    SET_CARRY(src > 0xff);
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 2;
}

break;

case 43: { undoc_43(); } break;case 44:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    SET_SIGN(src);
    SET_OVERFLOW(0x40 & src);	/* Copy bit 6 to OVERFLOW flag. */
    SET_ZERO(src & AC);
        clkcount = 4;
}

break;

case 45:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    src &= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 4;
}

break;

case 46:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    src <<= 1;
    if (IF_CARRY())
	src |= 0x1;
    SET_CARRY(src > 0xff);
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2, (src));;    clkcount = 6;
}

break;

case 47: { undoc_47(); } break;case 48:
/*   BMI,    RELATIVE */
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    register BYTE hb;
    PC += 2;
	       /* Branch if sign flag is set. */
    if (IF_SIGN())
      {
	hb=UPPER(PC);
	PC = REL_ADDR(PC, src);
	if( brtest(hb))
	  /* Same page */
	  clkcount=3;
	else
	  /* Different page */
	  clkcount=4;
      }
    else
	clkcount = 2;
}

break;

case 49:
/*  AND,    INDIRECT_Y*/
{
	register p1 = LOADEXEC(PC+1);
    register ADDRESS p2 = LOAD_ZERO_ADDR(p1);
	register unsigned src=LOAD(p2 + YR);
    PC += 2;
    if( pagetest(p2,YR))
      /* Over page */
       clkcount = 6;
    else
      /* Same page */
      clkcount = 5;

    src &= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;  
}

break;

case 50: { undoc_50(); } break;case 51: { undoc_51(); } break;case 52: { undoc_52(); } break;case 53:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

    src &= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 4;
}

break;

case 54:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

    src <<= 1;
    if (IF_CARRY())
	src |= 0x1;
    SET_CARRY(src > 0xff);
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE_ZERO(p1 + XR, (src));;    clkcount = 6;
}

break;

case 55: { undoc_55(); } break;case 56:
{
    PC++;

    
    SET_CARRY((1));;    clkcount = 2;
}

break;

case 57:
/*  AND,    ABSOLUTE_Y */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
    PC += 3;
    if( pagetest(p2,YR))
      /* Over page */
       clkcount = 5;
    else
      /* Same page */
      clkcount = 4;
    src &= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);
}

break;

case 58: { undoc_58(); } break;case 59: { undoc_59(); } break;case 60: { undoc_60(); } break;case 61:
/*   AND,    ABSOLUTE_X */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;
    if( pagetest(p2,XR))
      /* Over page */
      clkcount = 5;
    else
      /* Same page */
      clkcount = 4;
    src &= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;
}

break;

case 62:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;

    src <<= 1;
    if (IF_CARRY())
	src |= 0x1;
    SET_CARRY(src > 0xff);
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2 + XR, (src));;    clkcount = 7;
}

break;

case 63: { undoc_63(); } break;case 64:
{
    register unsigned src;
    PC++;
	       /* Return from interrupt. */
    /* Load program status and program counter from stack. */
    src = PULL();
    SET_SR(src);
    src = PULL();
    src |= (PULL() << 8);	/* Load return address from stack. */

#ifdef DEBUG
    if (traceflg)
	print_stack(SP);
#endif

    
    PC = (src);;    clkcount = 6;
}

break;

case 65:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
    PC += 2;

    src ^= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src & 0xff);;    clkcount = 6;
}

break;

case 66: { undoc_66(); } break;case 67: { undoc_67(); } break;case 68: { undoc_68(); } break;case 69:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    src ^= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src & 0xff);;    clkcount = 3;
}

break;

case 70:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    SET_CARRY(src & 0x01);
    src >>= 1;

    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE_ZERO(p1, (src));;    clkcount = 5;
}

break;

case 71: { undoc_71(); } break;case 72:
/*   PHA,    IMPLIED */
{
    register unsigned src=AC;
    PC++;

    beamadj=BEAMNINE;
    PUSH(src);
    beamadj=0;
    /* First push item onto stack and then decrement SP. */
    clkcount = 3;
}

break;

case 73:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    PC += 2;

    src ^= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src & 0xff);;    clkcount = 2;
}

break;

case 74:
{
    register unsigned src=AC;
    PC++;

    SET_CARRY(src & 0x01);
    src >>= 1;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 2;
}

break;

case 75: { undoc_75(); } break;case 76:
{
	register p2 = load_abs_addr;
    register unsigned src=p2;
    PC += 3;

    
    PC = (src);;    clkcount = 3;
}

break;

case 77:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    src ^= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src & 0xff);;    clkcount = 4;
}

break;

case 78:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    SET_CARRY(src & 0x01);
    src >>= 1;

    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2, (src));;    clkcount = 6;
}

break;

case 79: { undoc_79(); } break;case 80:
/*   BVC,    RELATIVE */
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    register BYTE hb;
    PC += 2;
	       /* Branch if overflow flag is clear. */
    if (!IF_OVERFLOW())
      {
	hb=UPPER(PC);
	PC = REL_ADDR(PC, src);
	if( brtest(hb))
	  /* Same page */
	  clkcount=3;
	else
	  /* Different page */
	  clkcount=4;
      }
    else
        clkcount = 2;
}

break;

case 81:
/* EOR,    INDIRECT_Y */
{
	register p1 = LOADEXEC(PC+1);
    register p2=LOAD_ZERO_ADDR(p1);
	register unsigned src=LOAD(p2 + YR);
    PC += 2;
    if( pagetest(p2,YR))
      /* Over page */
       clkcount = 6;
    else
      /* Same page */
      clkcount = 5;

    src ^= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src & 0xff);;
}

break;

case 82: { undoc_82(); } break;case 83: { undoc_83(); } break;case 84: { undoc_84(); } break;case 85:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

    src ^= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src & 0xff);;    clkcount = 4;
}

break;

case 86:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

    SET_CARRY(src & 0x01);
    src >>= 1;

    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE_ZERO(p1 + XR, (src));;    clkcount = 6;
}

break;

case 87: { undoc_87(); } break;case 88:
{
    PC++;

    
    SET_INTERRUPT((0));;    clkcount = 2;
}

break;

case 89:
/*  EOR,    ABSOLUTE_Y */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
    PC += 3;
    if( pagetest(p2,YR))
      /* Over page */
      clkcount = 5;
    else
      /* Same page */
      clkcount = 4;

    src ^= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src & 0xff);
}

break;

case 90: { undoc_90(); } break;case 91: { undoc_91(); } break;case 92: { undoc_92(); } break;case 93:
/*  EOR,    ABSOLUTE_X */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;
    if( pagetest(p2,XR))
      /* Over page */
      clkcount = 5;
    else
      /* Same page */
      clkcount = 4;

    src ^= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src & 0xff);;
}

break;

case 94:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;

    SET_CARRY(src & 0x01);
    src >>= 1;

    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2 + XR, (src));;    clkcount = 7;
}

break;

case 95: { undoc_95(); } break;case 96:
{
    register unsigned src;
    PC++;
	       /* Return from subroutine. */
    src = PULL();
    src += ((PULL()) << 8) + 1;	/* Load return address from stack and add 1. */

#ifdef DEBUG
    if (traceflg)
	print_stack(SP);
#endif

    
    PC = (src);;    clkcount = 6;
}

break;

case 97:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
    register unsigned int temp = src + AC + (IF_CARRY() ? 1 : 0);    PC += 2;


    SET_ZERO(temp & 0xff);	/* This is not valid in decimal mode */

    /*
     * In decimal mode this is "correct" but not exact emulation. However,
     * the probability of different result when using undefined BCD codes is
     * less than 6%
     * Sign and Overflow are set between BCD fixup of the two digits  -MSM
     */

    if (IF_DECIMAL()) {
        if (((AC & 0xf) + (src & 0xf) + (IF_CARRY() ? 1 : 0)) > 9)
            temp += 6;

	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));

	if (temp > 0x99)
	    temp += 96;

	SET_CARRY(temp > 0x99);
    } else {
	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));
	SET_CARRY(temp > 0xff);
    }
    
    AC = ((BYTE) temp);;    clkcount = 6;
}

break;

case 98: { undoc_98(); } break;case 99: { undoc_99(); } break;case 100: { undoc_100(); } break;case 101:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    register unsigned int temp = src + AC + (IF_CARRY() ? 1 : 0);    PC += 2;


    SET_ZERO(temp & 0xff);	/* This is not valid in decimal mode */

    /*
     * In decimal mode this is "correct" but not exact emulation. However,
     * the probability of different result when using undefined BCD codes is
     * less than 6%
     * Sign and Overflow are set between BCD fixup of the two digits  -MSM
     */

    if (IF_DECIMAL()) {
        if (((AC & 0xf) + (src & 0xf) + (IF_CARRY() ? 1 : 0)) > 9)
            temp += 6;

	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));

	if (temp > 0x99)
	    temp += 96;

	SET_CARRY(temp > 0x99);
    } else {
	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));
	SET_CARRY(temp > 0xff);
    }
    
    AC = ((BYTE) temp);;    clkcount = 3;
}

break;

case 102:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    if (IF_CARRY())
	src |= 0x100;
    SET_CARRY(src & 0x01);
    src >>= 1;

    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE_ZERO(p1, (src));;    clkcount = 5;
}

break;

case 103: { undoc_103(); } break;case 104:
/*   PLA,    IMPLIED */
{
    register unsigned src;
    PC++;

    clkcount=4;
    /* First increment stack pointer and then pull item from stack. */
    src = PULL();
    SET_SIGN(src);	/* Change sign and zero flag accordingly. */
    SET_ZERO(src);
    
    AC = (src);
}

break;

case 105:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    register unsigned int temp = src + AC + (IF_CARRY() ? 1 : 0);    PC += 2;


    SET_ZERO(temp & 0xff);	/* This is not valid in decimal mode */

    /*
     * In decimal mode this is "correct" but not exact emulation. However,
     * the probability of different result when using undefined BCD codes is
     * less than 6%
     * Sign and Overflow are set between BCD fixup of the two digits  -MSM
     */

    if (IF_DECIMAL()) {
        if (((AC & 0xf) + (src & 0xf) + (IF_CARRY() ? 1 : 0)) > 9)
            temp += 6;

	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));

	if (temp > 0x99)
	    temp += 96;

	SET_CARRY(temp > 0x99);
    } else {
	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));
	SET_CARRY(temp > 0xff);
    }
    
    AC = ((BYTE) temp);;    clkcount = 2;
}

break;

case 106:
{
    register unsigned src=AC;
    PC++;

    if (IF_CARRY())
	src |= 0x100;
    SET_CARRY(src & 0x01);
    src >>= 1;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 2;
}

break;

case 107: { undoc_107(); } break;case 108:
{
	register p2 = load_abs_addr;
    register unsigned src=LOAD_ADDR(p2);
    PC += 3;

    
    PC = (src);;    clkcount = 5;
}

break;

case 109:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    register unsigned int temp = src + AC + (IF_CARRY() ? 1 : 0);    PC += 3;


    SET_ZERO(temp & 0xff);	/* This is not valid in decimal mode */

    /*
     * In decimal mode this is "correct" but not exact emulation. However,
     * the probability of different result when using undefined BCD codes is
     * less than 6%
     * Sign and Overflow are set between BCD fixup of the two digits  -MSM
     */

    if (IF_DECIMAL()) {
        if (((AC & 0xf) + (src & 0xf) + (IF_CARRY() ? 1 : 0)) > 9)
            temp += 6;

	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));

	if (temp > 0x99)
	    temp += 96;

	SET_CARRY(temp > 0x99);
    } else {
	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));
	SET_CARRY(temp > 0xff);
    }
    
    AC = ((BYTE) temp);;    clkcount = 4;
}

break;

case 110:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    if (IF_CARRY())
	src |= 0x100;
    SET_CARRY(src & 0x01);
    src >>= 1;

    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2, (src));;    clkcount = 6;
}

break;

case 111: { undoc_111(); } break;case 112:
/*   BVS,    RELATIVE */
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    register BYTE hb;
    PC += 2;
	       /* Branch if overflow flag is set. */
    if (IF_OVERFLOW())
      {
	hb=UPPER(PC);
	PC = REL_ADDR(PC, src);
	if( brtest(hb))
	  /* Same page */
	  clkcount=3;
	else
	  /* Different page */
	  clkcount=4;
      }
    else
        clkcount = 2;
}

break;

case 113:
{
	register p1 = LOADEXEC(PC+1);
    register ADDRESS p2=LOAD_ZERO_ADDR(p1);
	register unsigned src=LOAD(p2 + YR);
    register unsigned int temp = src + AC + (IF_CARRY() ? 1 : 0);    PC += 2;

    if( pagetest(p2,YR))
      /* Over page */
       clkcount = 6;
    else
      /* Same page */
      clkcount = 5;

    SET_ZERO(temp & 0xff);	/* This is not valid in decimal mode */

    /*
     * In decimal mode this is "correct" but not exact emulation. However,
     * the probability of different result when using undefined BCD codes is
     * less than 6%
     * Sign and Overflow are set between BCD fixup of the two digits  -MSM
     */

    if (IF_DECIMAL()) {
        if (((AC & 0xf) + (src & 0xf) + (IF_CARRY() ? 1 : 0)) > 9)
            temp += 6;

	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));

	if (temp > 0x99)
	    temp += 96;

	SET_CARRY(temp > 0x99);
    } else {
	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));
	SET_CARRY(temp > 0xff);
    }
    
    AC = ((BYTE) temp);
}

break;

case 114: { undoc_114(); } break;case 115: { undoc_115(); } break;case 116: { undoc_116(); } break;case 117:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    register unsigned int temp = src + AC + (IF_CARRY() ? 1 : 0);    PC += 2;


    SET_ZERO(temp & 0xff);	/* This is not valid in decimal mode */

    /*
     * In decimal mode this is "correct" but not exact emulation. However,
     * the probability of different result when using undefined BCD codes is
     * less than 6%
     * Sign and Overflow are set between BCD fixup of the two digits  -MSM
     */

    if (IF_DECIMAL()) {
        if (((AC & 0xf) + (src & 0xf) + (IF_CARRY() ? 1 : 0)) > 9)
            temp += 6;

	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));

	if (temp > 0x99)
	    temp += 96;

	SET_CARRY(temp > 0x99);
    } else {
	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));
	SET_CARRY(temp > 0xff);
    }
    
    AC = ((BYTE) temp);;    clkcount = 4;
}

break;

case 118:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

    if (IF_CARRY())
	src |= 0x100;
    SET_CARRY(src & 0x01);
    src >>= 1;

    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE_ZERO(p1 + XR, (src));;    clkcount = 6;
}

break;

case 119: { undoc_119(); } break;case 120:
{
    PC++;

    
    SET_INTERRUPT((1));;    clkcount = 2;
}

break;

case 121:
/*   ADC,    ABSOLUTE_Y */
{  
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
    register unsigned int temp = src + AC + (IF_CARRY() ? 1 : 0);    PC += 3;

    if( pagetest(p2,YR))
      /* Over page */
       clkcount = 5;
    else
      /* Same page */
      clkcount = 4;

    SET_ZERO(temp & 0xff);	/* This is not valid in decimal mode */

    /*
     * In decimal mode this is "correct" but not exact emulation. However,
     * the probability of different result when using undefined BCD codes is
     * less than 6%
     * Sign and Overflow are set between BCD fixup of the two digits  -MSM
     */

    if (IF_DECIMAL()) {
        if (((AC & 0xf) + (src & 0xf) + (IF_CARRY() ? 1 : 0)) > 9)
            temp += 6;

	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));

	if (temp > 0x99)
	    temp += 96;

	SET_CARRY(temp > 0x99);
    } else {
	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));
	SET_CARRY(temp > 0xff);
    }
    
    AC = ((BYTE) temp);
}

break;

case 122: { undoc_122(); } break;case 123: { undoc_123(); } break;case 124: { undoc_124(); } break;case 125: 
/*  ADC,    ABSOLUTE_X */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    register unsigned int temp = src + AC + (IF_CARRY() ? 1 : 0);    PC += 3;

    if( pagetest(p2,XR))
      /* Over page */
       clkcount = 5;
    else
      /* Same page */
      clkcount = 4;

    SET_ZERO(temp & 0xff);	/* This is not valid in decimal mode */

    /*
     * In decimal mode this is "correct" but not exact emulation. However,
     * the probability of different result when using undefined BCD codes is
     * less than 6%
     * Sign and Overflow are set between BCD fixup of the two digits  -MSM
     */

    if (IF_DECIMAL()) {
        if (((AC & 0xf) + (src & 0xf) + (IF_CARRY() ? 1 : 0)) > 9)
            temp += 6;

	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));

	if (temp > 0x99)
	    temp += 96;

	SET_CARRY(temp > 0x99);
    } else {
	SET_SIGN(temp);
	SET_OVERFLOW(!((AC ^ src) & 0x80) && ((AC ^ temp) & 0x80));
	SET_CARRY(temp > 0xff);
    }
    
    AC = ((BYTE) temp);
}

break;

case 126:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;

    if (IF_CARRY())
	src |= 0x100;
    SET_CARRY(src & 0x01);
    src >>= 1;

    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2 + XR, (src));;    clkcount = 7;
}

break;

case 127: { undoc_127(); } break;case 128: { undoc_128(); } break;case 129:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=AC;
    PC += 2;

    
    STORE(LOAD_ZERO_ADDR(p1 + XR), (src));;    clkcount = 6;
}

break;

case 130: { undoc_130(); } break;case 131: { undoc_131(); } break;case 132:
/*  STY,    ZERO_PAGE */
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=YR;

    clkcount = 3;
    PC += 2;

    beamadj=BEAMNINE;
    if (p1 >= 0x80)
        theRam[p1 & 0x7f] = (BYTE)src;
    else
        STORE_ZERO(p1, (src));
    beamadj=0;
}

break;

 case 133:
/*   STA,    ZERO_PAGE */
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=AC;

    clkcount = 3;
    PC += 2;

    beamadj=BEAMNINE;
    if (p1 >= 0x80)
        theRam[p1 & 0x7f] = (BYTE)src;
    else
        STORE_ZERO(p1, (src));
    beamadj=0;
}

break;

case 134:
/*  STX,    ZERO_PAGE */
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=XR;

    clkcount = 3;
    PC += 2;

    beamadj=BEAMNINE;    
	if (p1 >= 0x80)
		theRam[p1 & 0x7f] = (BYTE)src;
	else
		STORE_ZERO(p1, (src));
    beamadj=0;
}

break;

case 135: { undoc_135(); } break;case 136:
{
	PC++;
	YR--;
	SET_SIGN(YR);
	SET_ZERO(YR);
	clkcount = 2;
}

break;

case 137: { undoc_137(); } break;case 138:
{
    register unsigned src=XR;
    PC++;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 2;
}

break;

case 139: { undoc_139(); } break;case 140:
/*  STY,    ABSOLUTE */
{
	register p2 = load_abs_addr;
    register unsigned src=YR;
    PC += 3;

    beamadj=BEAMTWELVE;
    STORE(p2, (src));;    clkcount = 4;
    beamadj=0;
}

break;

case 141:
/*  STA,    ABSOLUTE */
{
	register p2 = load_abs_addr;
    register unsigned src=AC;
    PC += 3;

    beamadj=BEAMTWELVE;
    STORE(p2, (src));;    clkcount = 4;
    beamadj=0;
}

break;

case 142:
/*  STA,    ABSOLUTE */
{
	register p2 = load_abs_addr;
    register unsigned src=XR;
    PC += 3;

    beamadj=BEAMTWELVE;
    STORE(p2, (src));;    clkcount = 4;
    beamadj=0;
}

break;

case 143: { undoc_143(); } break;case 144:
/*  BCC,    RELATIVE */
{  
	register p1 = LOADEXEC(PC+1);
    register hb;
    register unsigned src=p1;
    PC += 2;
	       /* Branch if carry flag is clear. */
    if (!IF_CARRY())
      {
	hb=UPPER(PC);
	PC = REL_ADDR(PC, src);
	if( brtest(hb))
	  /* Same page */
	  clkcount=3;
	else
	  /* Different page */
	  clkcount=4;
      }
    else 
      clkcount = 2;
}

break;

case 145:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=AC;
    PC += 2;

    
    STORE(LOAD_ZERO_ADDR(p1) + YR, (src));;    clkcount = 6;
}

break;

case 146: { undoc_146(); } break;case 147: { undoc_147(); } break;case 148:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=YR;
    PC += 2;

    
    STORE_ZERO(p1 + XR, (src));;    clkcount = 4;
}

break;

case 149:
/*  STA,    ZERO_PAGE_X */ 
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=AC;
    clkcount = 4;
    PC += 2;

    beamadj=BEAMTWELVE;
    STORE_ZERO(p1 + XR, (src));
    beamadj=0;
}

break;

case 150:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=XR;
    PC += 2;

    
    STORE_ZERO(p1 + YR, (src));;    clkcount = 4;
}

break;

case 151: { undoc_151(); } break;case 152:
{
    register unsigned src=YR;
	PC++;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 2;
}

break;

case 153:
{
	register p2 = load_abs_addr;
	register unsigned src=AC;
    PC += 3;

    
    STORE(p2 + YR, (src));;    clkcount = 5;
}

break;

case 154:
{
    register unsigned src=XR;
    PC++;

    
    SP = (src);;    clkcount = 2;
}

break;

case 155: { undoc_155(); } break;case 156: { undoc_156(); } break;case 157:
{
	register p2 = load_abs_addr;
    register unsigned src=AC;
    PC += 3;

    
    STORE(p2 + XR, (src));;    clkcount = 5;
}

break;

case 158: { undoc_158(); } break;case 159: { undoc_159(); } break;case 160:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    PC += 2;

    SET_SIGN(src);
    SET_ZERO(src);
    
    YR = (src);;    clkcount = 2;
}

break;

case 161:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
    PC += 2;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 6;
}

break;

case 162:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    PC += 2;

    SET_SIGN(src);
    SET_ZERO(src);
    
    XR = (src);;    clkcount = 2;
}

break;

case 163: { undoc_163(); } break;case 164:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    SET_SIGN(src);
    SET_ZERO(src);

    YR = (src);;    clkcount = 3;
}

break;

case 165:
{
	register p1 = LOADEXEC(PC+1);

	if (p1 >= 0x80)
		AC = theRam[p1 & 0x7f];
	else
		AC = decRead(p1);
	PC += 2;

	SET_SIGN(AC);
	SET_ZERO(AC);

	clkcount = 3;
}

break;

case 166:
/*	LDX,   ZERO_PAGE*/
{
	register p1 = LOADEXEC(PC+1);
	XR=LOAD_ZERO(p1);

	clkcount = 3;
	PC += 2;

	SET_SIGN(XR);
	SET_ZERO(XR);
}

break;

case 167: { undoc_167(); } break;case 168:
{
	PC++;

	SET_SIGN(AC);
	SET_ZERO(AC);

	YR = AC;
	clkcount = 2;
}

break;

case 169:
{
	AC=LOADEXEC(PC+1);
	PC+=2;
	SET_SIGN(AC);
	SET_ZERO(AC);
	clkcount=2;
}
break;

case 170:
{
	PC++;

	SET_SIGN(AC);
	SET_ZERO(AC);

	XR = AC;;    clkcount = 2;
}

break;

case 171: { undoc_171(); } break;case 172:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    SET_SIGN(src);
    SET_ZERO(src);
    
    YR = (src);;    clkcount = 4;
}

break;

case 173: /* LDA absolute */
{
	register p2 = load_abs_addr;
    register unsigned src;
	clkcount=4;
	src=LOAD(p2);
    PC += 3;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);
}

break;

case 174:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    SET_SIGN(src);
    SET_ZERO(src);
    
    XR = (src);;    clkcount = 4;
}

break;

case 175: { undoc_175(); } break;case 176:
/*   BCS,    RELATIVE */
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    register BYTE hb;
    PC += 2;
	       /* Branch if carry flag is set. */
    if (IF_CARRY())
      {
	hb=UPPER(PC);
	PC = REL_ADDR(PC, src);
	if( brtest(hb))
	  /* Same page */
	  clkcount=3;
	else
	  /* Different page */
	  clkcount=4;
      }
    else
	clkcount = 2;
}

break;

case 177:
/*   LDA,    INDIRECT_Y */
{
	register p1 = LOADEXEC(PC+1);
    register ADDRESS p2 = LOAD_ZERO_ADDR(p1);
	register unsigned src=LOAD(p2 + YR);
    PC += 2;
    
    if( pagetest(p2,YR))
      /* Over page */
       clkcount = 6;
    else
      /* Same page */
	  clkcount = 5;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);
}

break;

case 178: { undoc_178(); } break;case 179: { undoc_179(); } break;case 180:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

    SET_SIGN(src);
	SET_ZERO(src);
    
    YR = (src);;    clkcount = 4;
}

break;

case 181:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

	SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 4;
}

break;

case 182:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + YR);
    PC += 2;

    SET_SIGN(src);
    SET_ZERO(src);
    
    XR = (src);;    clkcount = 4;
}

break;

case 183: { undoc_183(); } break;case 184:
{
    PC++;

    
    SET_OVERFLOW((0));;    clkcount = 2;
}

break;

case 185:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
    PC += 3;
    if( pagetest(p2,YR))
	  /* Over page */
      clkcount = 5;
    else
      /* Same page */
      clkcount = 4;    

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);
}

break;

case 186:
{
    register unsigned src=SP;
    PC++;

    SET_SIGN(src);
    SET_ZERO(src);
    
    XR = (src);;    clkcount = 2;
}

break;

case 187: { undoc_187(); } break;case 188:
/*   LDY,    ABSOLUTE_X */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
	PC += 3;
    if( pagetest(p2,XR))
      /* Over page */
       clkcount = 5;
    else
      /* Same page */
      clkcount = 4;


    SET_SIGN(src);
    SET_ZERO(src);
    
    YR = (src);
}

break;

case 189: 
/*  LDA,    ABSOLUTE_X */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;
    
    if( pagetest(p2,XR))
      /* Over page */
	   clkcount = 5;
    else
      /* Same page */
      clkcount = 4;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);
}

break;

case 190:
/*   LDX,    ABSOLUTE_Y */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
    PC += 3;
    if( pagetest(p2,YR))
      /* Over page */
      clkcount = 5;
    else
      /* Same page */
      clkcount = 4;

	SET_SIGN(src);
    SET_ZERO(src);
    
    XR = (src);
}

break;

case 191: { undoc_191(); } break;case 192:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    PC += 2;

    src = YR - src;
    SET_CARRY(src < 0x100);
    SET_SIGN(src);
    SET_ZERO(src &= 0xff);
		clkcount = 2;
}

break;

case 193:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
	PC += 2;

    src = AC - src;
    SET_CARRY(src < 0x100);
	SET_SIGN(src);
    SET_ZERO(src &= 0xff);
        clkcount = 6;
}

break;

case 194: { undoc_194(); } break;case 195: { undoc_195(); } break;case 196:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    src = YR - src;
    SET_CARRY(src < 0x100);
    SET_SIGN(src);
	SET_ZERO(src &= 0xff);
        clkcount = 3;
}

break;

case 197:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD_ZERO(p1);
	PC += 2;

	src = AC - src;
	SET_CARRY(src < 0x100);
	SET_SIGN(src);
	SET_ZERO(src &= 0xff);
		clkcount = 3;
}

break;

case 198:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    src = (src - 1) & 0xff;
    SET_SIGN(src);
    SET_ZERO(src);
    
	STORE_ZERO(p1, (src));;    clkcount = 5;
}

break;

case 199: { undoc_199(); } break;case 200:
{
	PC++;

	YR++;
	SET_SIGN(YR);
	SET_ZERO(YR);
	clkcount = 2;
}

break;

case 201:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=p1;
	PC += 2;

	src = AC - src;
	SET_CARRY(src < 0x100);
	SET_SIGN(src);
	SET_ZERO(src &= 0xff);
		clkcount = 2;
}

break;

case 202:
{
	PC++;
	XR--;
	SET_SIGN(XR);
	SET_ZERO(XR);
	clkcount = 2;
}

break;

case 203: { undoc_203(); } break;case 204:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

	src = YR - src;
    SET_CARRY(src < 0x100);
    SET_SIGN(src);
	SET_ZERO(src &= 0xff);
        clkcount = 4;
}

break;

case 205:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    src = AC - src;
	SET_CARRY(src < 0x100);
    SET_SIGN(src);
    SET_ZERO(src &= 0xff);
        clkcount = 4;
}

break;

case 206:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    src = (src - 1) & 0xff;
    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2, (src));;    clkcount = 6;
}

break;

case 207: { undoc_207(); } break;case 208:
/*  BNE,    RELATIVE */
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    register BYTE hb;
    PC += 2;
	       /* Branch if  zero flag is clear. */
    if (!IF_ZERO())
      {
      hb=UPPER(PC);
	  PC = REL_ADDR(PC, src);
      if( brtest(hb))
	/* Same page */
	clkcount=3;
	  else
	/* Different page */
	clkcount=4;
       }
    else
      clkcount = 2;
}

break;

case 209:
/*   CMP,    INDIRECT_Y */
{
	register p1 = LOADEXEC(PC+1);
    register ADDRESS p2=LOAD_ZERO_ADDR(p1);
	register unsigned src=LOAD(p2 + YR);
    PC += 2;
    if( pagetest(p2,YR))
      /* Over page */
       clkcount = 6;
    else
      /* Same page */
	  clkcount = 5;

	src = AC - src;
    SET_CARRY(src < 0x100);
    SET_SIGN(src);
    SET_ZERO(src &= 0xff);
}

break;

case 210: { undoc_210(); } break;case 211: { undoc_211(); } break;case 212: { undoc_212(); } break;case 213:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

	src = AC - src;
    SET_CARRY(src < 0x100);
    SET_SIGN(src);
    SET_ZERO(src &= 0xff);
        clkcount = 4;
}

break;

case 214:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

    src = (src - 1) & 0xff;
    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE_ZERO(p1 + XR, (src));;    clkcount = 6;
}

break;

case 215: { undoc_215(); } break;case 216:
{
    PC++;

    
    SET_DECIMAL((0));;    clkcount = 2;
}

break;

case 217:
/*   CMP,    ABSOLUTE_Y */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
    PC += 3;
    if( pagetest(p2,YR))
      /* Over page */
	  clkcount = 5;
	else
      /* Same page */
      clkcount = 4;

    src = AC - src;
    SET_CARRY(src < 0x100);
    SET_SIGN(src);
    SET_ZERO(src &= 0xff);
}

break;

case 218: { undoc_218(); } break;case 219: { undoc_219(); } break;case 220: { undoc_220(); } break;case 221:
/*   CMP,    ABSOLUTE_X */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;
    if( pagetest(p2,XR))
      /* Over page */
       clkcount = 5;
    else
      /* Same page */
	  clkcount = 4;

    src = AC - src;
    SET_CARRY(src < 0x100);
    SET_SIGN(src);
    SET_ZERO(src &= 0xff);
}

break;

case 222:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;

    src = (src - 1) & 0xff;
    SET_SIGN(src);
    SET_ZERO(src);

    STORE(p2 + XR, (src));;    clkcount = 7;
}

break;

case 223: { undoc_223(); } break;case 224:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    PC += 2;

    src = XR - src;
    SET_CARRY(src < 0x100);
    SET_SIGN(src);
    SET_ZERO(src &= 0xff);
        clkcount = 2;
}

break;

case 225:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
    register unsigned int temp = AC - src - (IF_CARRY() ? 0 : 1);    PC += 2;

    /*
     * SBC is not exact either. It has 6% different results too.
	 */


    SET_SIGN(temp);
    SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

	SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

    if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
	    temp -= 6;
	if (temp > 0x99)
		temp -= 0x60;
	}
	SET_CARRY(temp < 0x100);

	AC = (temp & 0xff);;    clkcount = 6;
}

break;

case 226: { undoc_226(); } break;case 227: { undoc_227(); } break;case 228:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    src = XR - src;
	SET_CARRY(src < 0x100);
    SET_SIGN(src);
	SET_ZERO(src &= 0xff);
        clkcount = 3;
}

break;

case 229:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    register unsigned int temp = AC - src - (IF_CARRY() ? 0 : 1);    PC += 2;

	/*
     * SBC is not exact either. It has 6% different results too.
     */


    SET_SIGN(temp);
    SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

    SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

    if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
		temp -= 6;
	if (temp > 0x99)
	    temp -= 0x60;
    }
    SET_CARRY(temp < 0x100);
    
    AC = (temp & 0xff);;    clkcount = 3;
}

break;

case 230:
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
	PC += 2;

	src = (src + 1) & 0xff;
	SET_SIGN(src);
	SET_ZERO(src);

	STORE_ZERO(p1, (src));;    clkcount = 5;
}

break;

case 231: { undoc_231(); } break;case 232:
{
	PC++;
	XR++;
	SET_SIGN(XR);
	SET_ZERO(XR);
	clkcount = 2;
}

break;

case 233:
/*  SBC,    IMMEDIATE */
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    register unsigned int temp = AC - src - (IF_CARRY() ? 0 : 1);    PC += 2;

    /*
	 * SBC is not exact either. It has 6% different results too.
	 */

    if (!IF_DECIMAL()) {
      SET_SIGN(temp);
      SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */
      
      SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));
      SET_CARRY(temp < 0x100);
      AC = (temp & 0xff);

	} else {
      int   bcd1, bcd2;
	  BYTE old_A;
      int C = IF_CARRY() ? 1 : 0;

      old_A = AC;
      
	  bcd1= fromBCD(AC);
      bcd2 = fromBCD(src);
      
      bcd1 = bcd1 - bcd2 - !C;
      
      if (bcd1 < 0) bcd1 = 100 - (-bcd1);
	  AC = toBCD(bcd1);

      SET_CARRY( (old_A < (src + !C)) ? 0 : 1);
      SET_OVERFLOW((old_A ^ AC) & 0x80);      
    }     
    clkcount = 2;
}

break;

case 234:
{
	PC++;
	clkcount = 2;
}

break;

case 235: { undoc_235(); } break;case 236:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
	PC += 3;

	src = XR - src;
	SET_CARRY(src < 0x100);
	SET_SIGN(src);
	SET_ZERO(src &= 0xff);
		clkcount = 4;
}

break;

case 237:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    register unsigned int temp = AC - src - (IF_CARRY() ? 0 : 1);    PC += 3;

    /*
	 * SBC is not exact either. It has 6% different results too.
	 */


	SET_SIGN(temp);
	SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

	SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

	if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
		temp -= 6;
	if (temp > 0x99)
		temp -= 0x60;
	}
	SET_CARRY(temp < 0x100);

	AC = (temp & 0xff);;    clkcount = 4;
}

break;

case 238:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
	PC += 3;

	src = (src + 1) & 0xff;
	SET_SIGN(src);
	SET_ZERO(src);

	STORE(p2, (src));;    clkcount = 6;
}

break;

case 239: { undoc_239(); } break;case 240:
/*   BEQ,    RELATIVE */
{
	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    register BYTE hb;
    PC += 2;
	       /* Branch if  zero flag is set. */
    if (IF_ZERO())
      {
	hb=UPPER(PC);
	PC = REL_ADDR(PC, src);
	if( brtest(hb))
	  /* Same page */
	  clkcount=3;
	else
	  /* Different page */
	  clkcount=4;
      }
    else
      clkcount = 2;
}

break;

case 241:
{
	register p1 = LOADEXEC(PC+1);
    register ADDRESS p2=LOAD_ZERO_ADDR(p1);
	register unsigned src=LOAD(p2 + YR);
    register unsigned int temp = AC - src - (IF_CARRY() ? 0 : 1);    PC += 2;

    if( pagetest(p2,YR))
      /* Over page */
      clkcount = 6;
    else
      /* Same page */
	  clkcount = 5;
    
    /*
     * SBC is not exact either. It has 6% different results too.
     */


    SET_SIGN(temp);
    SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

    SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

	if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
	    temp -= 6;
	if (temp > 0x99)
	    temp -= 0x60;
    }
	SET_CARRY(temp < 0x100);
    
    AC = (temp & 0xff);
}

break;

case 242: { undoc_242(); } break;case 243: { undoc_243(); } break;case 244: { undoc_244(); } break;case 245:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD_ZERO(p1 + XR);
    register unsigned int temp = AC - src - (IF_CARRY() ? 0 : 1);    PC += 2;

    /*
     * SBC is not exact either. It has 6% different results too.
     */


    SET_SIGN(temp);
    SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

    SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

	if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
	    temp -= 6;
	if (temp > 0x99)
	    temp -= 0x60;
    }
	SET_CARRY(temp < 0x100);
    
    AC = (temp & 0xff);;    clkcount = 4;
}

break;

case 246:
{
	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD_ZERO(p1 + XR);
	PC += 2;

	src = (src + 1) & 0xff;
	SET_SIGN(src);
	SET_ZERO(src);

	STORE_ZERO(p1 + XR, (src));;    clkcount = 6;
}

break;

case 247: { undoc_247(); } break;case 248:
/*  SED,    IMPLIED */
{
	PC++;
	SET_DECIMAL((1));;    clkcount = 2;
}

break;

case 249:
/*  SBC,    ABSOLUTE_Y */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
    register unsigned int temp = AC - src - (IF_CARRY() ? 0 : 1);    PC += 3;
    
	if( pagetest(p2,YR))
	  /* Over page */
      clkcount = 5;
    else
      /* Same page */
      clkcount = 4;

    /*
     * SBC is not exact either. It has 6% different results too.
	 */


    SET_SIGN(temp);
	SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

    SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

    if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
	    temp -= 6;
	if (temp > 0x99)
		temp -= 0x60;
    }
    SET_CARRY(temp < 0x100);
    
	AC = (temp & 0xff);
}

break;

case 250: { undoc_250(); } break;case 251: { undoc_251(); } break;case 252: { undoc_252(); } break;case 253:
/*   SBC,    ABSOLUTE_X */
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    register unsigned int temp = AC - src - (IF_CARRY() ? 0 : 1);    PC += 3;

    if( pagetest(p2,XR))
      /* Over page */
      clkcount = 5;
	else
      /* Same page */
      clkcount = 4;
    
    /*
     * SBC is not exact either. It has 6% different results too.
     */


    SET_SIGN(temp);
    SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

    SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

    if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
	    temp -= 6;
	if (temp > 0x99)
	    temp -= 0x60;
    }
	SET_CARRY(temp < 0x100);
    
    AC = (temp & 0xff);
}

break;

case 254:
{
	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;

    src = (src + 1) & 0xff;
    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2 + XR, (src));;    clkcount = 7;
}

break;

case 255: { undoc_255(); } break;default:
  __builtin_unreachable();


} /* switch */

clk+=clkcount;
} /* while(!reset_flag) */
} /* mainloop */

static void __attribute__((noinline)) undoc_2(void) {

	invalid();

}

static void __attribute__((noinline)) undoc_3(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
	PC += 2;

	/* src = asl(src); AC = ora(src); */

	SET_CARRY(src & 0x80);	/* ASL+ORA */
	src <<= 1;
	src |= AC;
	src &= 0xff;
	SET_SIGN(src);
	SET_ZERO(src);

	STORE(LOAD_ZERO_ADDR(p1 + XR), (src));;    clkcount = 8;

}

static void __attribute__((noinline)) undoc_4(void) {

	PC += 2;
	clkcount = 3;

}

static void __attribute__((noinline)) undoc_7(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    /* src = asl(src); AC = ora(src); */

	SET_CARRY(src & 0x80);	/* ASL+ORA */
	src <<= 1;
	src |= AC;
	src &= 0xff;
	SET_SIGN(src);
	SET_ZERO(src);
    
    STORE_ZERO(p1, (src));;    clkcount = 5;

}

static void __attribute__((noinline)) undoc_11(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=(AC & p1);
	PC += 2;

    src &= AC;
	SET_SIGN(src);
    SET_ZERO(src);
    
	AC = (src);;    clkcount = 2;

}

static void __attribute__((noinline)) undoc_12(void) {

    PC += 3;
	clkcount = 4;

}

static void __attribute__((noinline)) undoc_15(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
	PC += 3;

	/* src = asl(src); AC = ora(src); */

	SET_CARRY(src & 0x80);	/* ASL+ORA */
	src <<= 1;
	src |= AC;
	src &= 0xff;
	SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2, (src));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_18(void) {

	invalid();

}

static void __attribute__((noinline)) undoc_19(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1) + YR);
    PC += 2;

    /* src = asl(src); AC = ora(src); */

    SET_CARRY(src & 0x80);	/* ASL+ORA*/
    src <<= 1;
    src |= AC;
    src &= 0xff;
	SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(LOAD_ZERO_ADDR(p1) + YR, (src));;    clkcount = 8;

}

static void __attribute__((noinline)) undoc_20(void) {

    PC += 2;

        clkcount = 4;

}

static void __attribute__((noinline)) undoc_23(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

    /* src = asl(src); AC = ora(src); */

    SET_CARRY(src & 0x80);	/* ASL+ORA */
    src <<= 1;
    src |= AC;
    src &= 0xff;
    SET_SIGN(src);
	SET_ZERO(src);
    
    STORE_ZERO(p1 + XR, (src));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_26(void) {

    PC++;

        clkcount = 2;

}

static void __attribute__((noinline)) undoc_27(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
    PC += 3;

    /* src = asl(src); AC = ora(src); */

    SET_CARRY(src & 0x80);	/* ASL+ORA */
    src <<= 1;
    src |= AC;
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2 + YR, (src));;    clkcount = 7;

}

static void __attribute__((noinline)) undoc_28(void) {

    PC += 3;

        clkcount = 4;

}

static void __attribute__((noinline)) undoc_31(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;

    /* src = asl(src); AC = ora(src); */

    SET_CARRY(src & 0x80);	/* ASL+ORA */
    src <<= 1;
    src |= AC;
    src &= 0xff;
	SET_SIGN(src);
    SET_ZERO(src);
    
    STORE(p2 + XR, (src));;    clkcount = 7;

}

static void __attribute__((noinline)) undoc_34(void) {

	invalid();

}

static void __attribute__((noinline)) undoc_35(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
    PC += 2;

	/* src = rol(src); AC = and(src); */

	src <<= 1;
	if (IF_CARRY())	/* ROL+AND */
	src |= 0x1;
    SET_CARRY(src > 0xff);
    src &= 0xff;

    AC &= src;
    SET_SIGN(AC);
    SET_ZERO(AC);
    	/* rotated, not disturbed */
    STORE(LOAD_ZERO_ADDR(p1 + XR), (src));;    clkcount = 8;

}

static void __attribute__((noinline)) undoc_39(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    /* src = rol(src); AC = and(src); */

    src <<= 1;
    if (IF_CARRY())	/* ROL+AND */
	src |= 0x1;
    SET_CARRY(src > 0xff);
    src &= 0xff;

    AC &= src;
    SET_SIGN(AC);
    SET_ZERO(AC);
    	/* rotated, not disturbed */
    STORE_ZERO(p1, (src));;    clkcount = 5;

}

static void __attribute__((noinline)) undoc_43(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=(AC & p1);
    PC += 2;

    src &= AC;
    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 2;

}

static void __attribute__((noinline)) undoc_47(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    /* src = rol(src); AC = and(src); */

    src <<= 1;
    if (IF_CARRY())	/* ROL+AND */
	src |= 0x1;
    SET_CARRY(src > 0xff);
    src &= 0xff;

    AC &= src;
    SET_SIGN(AC);
    SET_ZERO(AC);
    	/* rotated, not disturbed */
    STORE(p2, (src));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_50(void) {

	invalid();

}

static void __attribute__((noinline)) undoc_51(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1) + YR);
    PC += 2;

    /* src = rol(src); AC = and(src); */

    src <<= 1;
    if (IF_CARRY())	/* ROL+AND */
	src |= 0x1;
    SET_CARRY(src > 0xff);
    src &= 0xff;

    AC &= src;
    SET_SIGN(AC);
    SET_ZERO(AC);
    	/* rotated, not disturbed */
    STORE(LOAD_ZERO_ADDR(p1) + YR, (src));;    clkcount = 8;

}

static void __attribute__((noinline)) undoc_52(void) {

    PC += 2;

        clkcount = 4;

}

static void __attribute__((noinline)) undoc_55(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

    /* src = rol(src); AC = and(src); */

    src <<= 1;
    if (IF_CARRY())	/* ROL+AND */
	src |= 0x1;
    SET_CARRY(src > 0xff);
    src &= 0xff;

    AC &= src;
    SET_SIGN(AC);
    SET_ZERO(AC);
    	/* rotated, not disturbed */
    STORE_ZERO(p1 + XR, (src));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_58(void) {

    PC++;

        clkcount = 2;

}

static void __attribute__((noinline)) undoc_59(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
    PC += 3;

    /* src = rol(src); AC = and(src); */

    src <<= 1;
    if (IF_CARRY())	/* ROL+AND */
	src |= 0x1;
    SET_CARRY(src > 0xff);
    src &= 0xff;

    AC &= src;
    SET_SIGN(AC);
    SET_ZERO(AC);
    	/* rotated, not disturbed */
    STORE(p2 + YR, (src));;    clkcount = 7;

}

static void __attribute__((noinline)) undoc_60(void) {

    PC += 3;

        clkcount = 4;

}

static void __attribute__((noinline)) undoc_63(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;

    /* src = rol(src); AC = and(src); */

    src <<= 1;
    if (IF_CARRY())	/* ROL+AND */
	src |= 0x1;
    SET_CARRY(src > 0xff);
    src &= 0xff;

    AC &= src;
    SET_SIGN(AC);
    SET_ZERO(AC);
    	/* rotated, not disturbed */
    STORE(p2 + XR, (src));;    clkcount = 7;

}

static void __attribute__((noinline)) undoc_66(void) {

	invalid();

}

static void __attribute__((noinline)) undoc_67(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
    PC += 2;

    /* src = lsr(src); AC = eor(src); */

    SET_CARRY(src & 0x01);	/* LSR+EOR */
    src >>= 1;
    src ^= AC;
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);

    
    STORE(LOAD_ZERO_ADDR(p1 + XR), (src));;    clkcount = 8;

}

static void __attribute__((noinline)) undoc_68(void) {

    PC += 2;

        clkcount = 3;

}

static void __attribute__((noinline)) undoc_71(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    /* src = lsr(src); AC = eor(src); */

    SET_CARRY(src & 0x01);	/* LSR+EOR */
    src >>= 1;
    src ^= AC;
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);

    
    STORE_ZERO(p1, (src));;    clkcount = 5;

}

static void __attribute__((noinline)) undoc_75(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=(AC & p1);
    PC += 2;

    SET_CARRY(src & 0x01);
    src >>= 1;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 2;

}

static void __attribute__((noinline)) undoc_79(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    /* src = lsr(src); AC = eor(src); */

    SET_CARRY(src & 0x01);	/* LSR+EOR */
    src >>= 1;
    src ^= AC;
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);

    
    STORE(p2, (src));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_82(void) {

	invalid();


}

static void __attribute__((noinline)) undoc_83(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1) + YR);
    PC += 2;

    /* src = lsr(src); AC = eor(src); */

    SET_CARRY(src & 0x01);	/* LSR+EOR */
    src >>= 1;
    src ^= AC;
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);

    
    STORE(LOAD_ZERO_ADDR(p1) + YR, (src));;    clkcount = 8;

}

static void __attribute__((noinline)) undoc_84(void) {

    PC += 2;

        clkcount = 4;

}

static void __attribute__((noinline)) undoc_87(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

    /* src = lsr(src); AC = eor(src); */

    SET_CARRY(src & 0x01);	/* LSR+EOR */
    src >>= 1;
    src ^= AC;
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);

    
    STORE_ZERO(p1 + XR, (src));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_90(void) {

    PC++;

        clkcount = 2;

}

static void __attribute__((noinline)) undoc_91(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
    PC += 3;

    /* src = lsr(src); AC = eor(src); */

    SET_CARRY(src & 0x01);	/* LSR+EOR */
    src >>= 1;
    src ^= AC;
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);

    
    STORE(p2 + YR, (src));;    clkcount = 7;

}

static void __attribute__((noinline)) undoc_92(void) {

    PC += 3;

        clkcount = 4;

}

static void __attribute__((noinline)) undoc_95(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;

    /* src = lsr(src); AC = eor(src); */

    SET_CARRY(src & 0x01);	/* LSR+EOR */
    src >>= 1;
    src ^= AC;
    src &= 0xff;
    SET_SIGN(src);
    SET_ZERO(src);

    
    STORE(p2 + XR, (src));;    clkcount = 7;

}

static void __attribute__((noinline)) undoc_98(void) {

	invalid();

}

static void __attribute__((noinline)) undoc_99(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
   register unsigned int temp;    PC += 2;


    /* src = ror(src); AC = adc(src);
     * the real operation discovered by msmakela
     * ADC only does the BCD fixup */

    temp = src >>1;	/* ROR+ADC */
    if (IF_CARRY())
	temp |= 0x80;

    SET_SIGN(temp);
    SET_ZERO(temp);			/* Set flags like ROR does */

    SET_OVERFLOW((temp ^ src) & 0x40);	/* ROR causes this ? */

    if (IF_DECIMAL()) {
        if ((src & 0x0f) > 4)		/* half of the normal */
            temp = (temp & 0xf0) | ((temp + 6) & 0xf);
        if (src > 0x4f)
            temp += 96;

	SET_CARRY(src > 0x4f);
    } else {
	SET_CARRY(src & 0x80);		/* 8502 behaviour */
    }

    
    STORE(LOAD_ZERO_ADDR(p1 + XR), ((BYTE) temp));;    clkcount = 8;

}

static void __attribute__((noinline)) undoc_100(void) {

    PC += 2;

        clkcount = 3;

}

static void __attribute__((noinline)) undoc_103(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
   register unsigned int temp;    PC += 2;


    /* src = ror(src); AC = adc(src);
     * the real operation discovered by msmakela
     * ADC only does the BCD fixup */

    temp = src >>1;	/* ROR+ADC */
    if (IF_CARRY())
	temp |= 0x80;

    SET_SIGN(temp);
    SET_ZERO(temp);			/* Set flags like ROR does */

    SET_OVERFLOW((temp ^ src) & 0x40);	/* ROR causes this ? */

    if (IF_DECIMAL()) {
        if ((src & 0x0f) > 4)		/* half of the normal */
            temp = (temp & 0xf0) | ((temp + 6) & 0xf);
        if (src > 0x4f)
            temp += 96;

	SET_CARRY(src > 0x4f);
    } else {
	SET_CARRY(src & 0x80);		/* 8502 behaviour */
    }

    
    STORE_ZERO(p1, ((BYTE) temp));;    clkcount = 5;

}

static void __attribute__((noinline)) undoc_107(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=(AC & p1);
    PC += 2;

    if (IF_CARRY())
	src |= 0x100;
    SET_CARRY(src & 0x01);
    src >>= 1;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 2;

}

static void __attribute__((noinline)) undoc_111(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
   register unsigned int temp;    PC += 3;


    /* src = ror(src); AC = adc(src);
     * the real operation discovered by msmakela
     * ADC only does the BCD fixup */

    temp = src >>1;	/* ROR+ADC */
    if (IF_CARRY())
	temp |= 0x80;

    SET_SIGN(temp);
    SET_ZERO(temp);			/* Set flags like ROR does */

    SET_OVERFLOW((temp ^ src) & 0x40);	/* ROR causes this ? */

    if (IF_DECIMAL()) {
        if ((src & 0x0f) > 4)		/* half of the normal */
            temp = (temp & 0xf0) | ((temp + 6) & 0xf);
        if (src > 0x4f)
            temp += 96;

	SET_CARRY(src > 0x4f);
    } else {
	SET_CARRY(src & 0x80);		/* 8502 behaviour */
    }

    
    STORE(p2, ((BYTE) temp));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_114(void) {

	invalid();

}

static void __attribute__((noinline)) undoc_115(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1) + YR);
   register unsigned int temp;    PC += 2;


    /* src = ror(src); AC = adc(src);
     * the real operation discovered by msmakela
     * ADC only does the BCD fixup */

    temp = src >>1;	/* ROR+ADC */
    if (IF_CARRY())
	temp |= 0x80;

    SET_SIGN(temp);
    SET_ZERO(temp);			/* Set flags like ROR does */

    SET_OVERFLOW((temp ^ src) & 0x40);	/* ROR causes this ? */

    if (IF_DECIMAL()) {
        if ((src & 0x0f) > 4)		/* half of the normal */
            temp = (temp & 0xf0) | ((temp + 6) & 0xf);
        if (src > 0x4f)
            temp += 96;

	SET_CARRY(src > 0x4f);
    } else {
	SET_CARRY(src & 0x80);		/* 8502 behaviour */
    }

    
    STORE(LOAD_ZERO_ADDR(p1) + YR, ((BYTE) temp));;    clkcount = 8;

}

static void __attribute__((noinline)) undoc_116(void) {

    PC += 2;

        clkcount = 4;

}

static void __attribute__((noinline)) undoc_119(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
   register unsigned int temp;    PC += 2;


    /* src = ror(src); AC = adc(src);
     * the real operation discovered by msmakela
     * ADC only does the BCD fixup */

    temp = src >>1;	/* ROR+ADC */
    if (IF_CARRY())
	temp |= 0x80;

    SET_SIGN(temp);
    SET_ZERO(temp);			/* Set flags like ROR does */

    SET_OVERFLOW((temp ^ src) & 0x40);	/* ROR causes this ? */

    if (IF_DECIMAL()) {
        if ((src & 0x0f) > 4)		/* half of the normal */
            temp = (temp & 0xf0) | ((temp + 6) & 0xf);
        if (src > 0x4f)
            temp += 96;

	SET_CARRY(src > 0x4f);
    } else {
	SET_CARRY(src & 0x80);		/* 8502 behaviour */
    }

    
    STORE_ZERO(p1 + XR, ((BYTE) temp));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_122(void) {

    PC++;

        clkcount = 2;

}

static void __attribute__((noinline)) undoc_123(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
   register unsigned int temp;    PC += 3;


    /* src = ror(src); AC = adc(src);
     * the real operation discovered by msmakela
     * ADC only does the BCD fixup */

    temp = src >>1;	/* ROR+ADC */
    if (IF_CARRY())
	temp |= 0x80;

    SET_SIGN(temp);
    SET_ZERO(temp);			/* Set flags like ROR does */

    SET_OVERFLOW((temp ^ src) & 0x40);	/* ROR causes this ? */

    if (IF_DECIMAL()) {
        if ((src & 0x0f) > 4)		/* half of the normal */
            temp = (temp & 0xf0) | ((temp + 6) & 0xf);
        if (src > 0x4f)
            temp += 96;

	SET_CARRY(src > 0x4f);
    } else {
	SET_CARRY(src & 0x80);		/* 8502 behaviour */
    }

    
    STORE(p2 + YR, ((BYTE) temp));;    clkcount = 7;

}

static void __attribute__((noinline)) undoc_124(void) {

    PC += 3;

        clkcount = 4;

}

static void __attribute__((noinline)) undoc_127(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
   register unsigned int temp;    PC += 3;


    /* src = ror(src); AC = adc(src);
     * the real operation discovered by msmakela
     * ADC only does the BCD fixup */

    temp = src >>1;	/* ROR+ADC */
    if (IF_CARRY())
	temp |= 0x80;

    SET_SIGN(temp);
    SET_ZERO(temp);			/* Set flags like ROR does */

    SET_OVERFLOW((temp ^ src) & 0x40);	/* ROR causes this ? */

    if (IF_DECIMAL()) {
        if ((src & 0x0f) > 4)		/* half of the normal */
            temp = (temp & 0xf0) | ((temp + 6) & 0xf);
        if (src > 0x4f)
            temp += 96;

	SET_CARRY(src > 0x4f);
    } else {
	SET_CARRY(src & 0x80);		/* 8502 behaviour */
    }

    
    STORE(p2 + XR, ((BYTE) temp));;    clkcount = 7;

}

static void __attribute__((noinline)) undoc_128(void) {

    PC += 2;

        clkcount = 2;

}

static void __attribute__((noinline)) undoc_130(void) {

    PC += 2;

        clkcount = 2;

}

static void __attribute__((noinline)) undoc_131(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=(AC & XR);
    PC += 2;

    
    STORE(LOAD_ZERO_ADDR(p1 + XR), (src));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_135(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=(AC & XR);
    PC += 2;

    
    STORE_ZERO(p1, (src));;    clkcount = 3;

}

static void __attribute__((noinline)) undoc_137(void) {

    PC += 2;

        clkcount = 2;

}

static void __attribute__((noinline)) undoc_139(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=((AC | 0xee) & XR & p1);
    PC += 2;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = (src);;    clkcount = 2;

}

static void __attribute__((noinline)) undoc_143(void) {

	register p2 = load_abs_addr;
    register unsigned src=(AC & XR);
    PC += 3;

    beamadj=BEAMTWELVE;
    STORE(p2, (src));;    clkcount = 4;
    beamadj=0;

}

static void __attribute__((noinline)) undoc_146(void) {

	invalid();

}

static void __attribute__((noinline)) undoc_147(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=(AC & XR);
    PC += 2;

    
    u_stoshr(src, LOAD_ZERO_ADDR(p1), YR);;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_151(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=(AC & XR);
    PC += 2;

    
    STORE_ZERO(p1 + YR, (src));;    clkcount = 4;

}

static void __attribute__((noinline)) undoc_155(void) {

    register unsigned src=(AC & XR);
    PC += 3;

    
	SP = src;	/* SHS */;    clkcount = 5;

}

static void __attribute__((noinline)) undoc_156(void) {

	register p2 = load_abs_addr;
    register unsigned src=YR;
    PC += 3;

    
    u_stoshr(src, p2, XR);;    clkcount = 5;

}

static void __attribute__((noinline)) undoc_158(void) {

	register p2 = load_abs_addr;
    register unsigned src=XR;
    PC += 3;

    
    u_stoshr(src, p2, YR);;    clkcount = 5;

}

static void __attribute__((noinline)) undoc_159(void) {

	register p2 = load_abs_addr;
    register unsigned src=(AC & XR);
    PC += 3;

    
    u_stoshr(src, p2, YR);;    clkcount = 5;

}

static void __attribute__((noinline)) undoc_163(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
    PC += 2;

    SET_SIGN(src);
    SET_ZERO(src);
    
	AC = XR = (src);;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_167(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD_ZERO(p1);
	PC += 2;

	SET_SIGN(src);
	SET_ZERO(src);

	AC = XR = (src);;    clkcount = 3;

}

static void __attribute__((noinline)) undoc_171(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=(AC & p1);
    PC += 2;

	SET_SIGN(src);
    SET_ZERO(src);
    
    AC = XR = (src);;    clkcount = 2;

}

static void __attribute__((noinline)) undoc_175(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = XR = (src);;    clkcount = 4;

}

static void __attribute__((noinline)) undoc_178(void) {

	invalid();

}

static void __attribute__((noinline)) undoc_179(void) {

	register p1 = LOADEXEC(PC+1);
    register ADDRESS p2=LOAD_ZERO_ADDR(p1);
	register unsigned src=LOAD(p2 + YR);
    PC += 2;
    if( pagetest(p2,YR))
      /* Over page */
       clkcount = 6;
    else
      /* Same page */
      clkcount = 5;
    
    SET_SIGN(src);
    SET_ZERO(src);

    AC = XR = (src);

}

static void __attribute__((noinline)) undoc_183(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + YR);
	PC += 2;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = XR = (src);;    clkcount = 4;

}

static void __attribute__((noinline)) undoc_187(void) {

	register p2 = load_abs_addr;
	register unsigned src=(SP & LOAD(p2 + YR));
    PC += 3;
    if( pagetest(p2,YR))
      /* Over page */
      clkcount = 5;
    else
      /* Same page */
      clkcount = 4;
    
	SET_SIGN(src);
    SET_ZERO(src);
    
    AC = XR = SP = (src);

}

static void __attribute__((noinline)) undoc_191(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
	PC += 3;
    if( pagetest(p2,YR))
      /* Over page */
       clkcount = 5;
    else
      /* Same page */
      clkcount = 4;

    SET_SIGN(src);
    SET_ZERO(src);
    
    AC = XR = (src);

}

static void __attribute__((noinline)) undoc_194(void) {

	PC += 2;

        clkcount = 2;

}

static void __attribute__((noinline)) undoc_195(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
    PC += 2;

	/* cmp(--src & 0xff));  */

    src = (src - 1) & 0xff;	/* DEC+CMP */
    SET_CARRY(AC >= src);
	SET_SIGN(AC - src);
    SET_ZERO(AC != src);
    
    STORE(LOAD_ZERO_ADDR(p1 + XR), (src));;    clkcount = 8;

}

static void __attribute__((noinline)) undoc_199(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
    PC += 2;

    /* cmp(--src & 0xff));  */

	src = (src - 1) & 0xff;	/* DEC+CMP */
    SET_CARRY(AC >= src);
    SET_SIGN(AC - src);
	SET_ZERO(AC != src);

    STORE_ZERO(p1, (src));;    clkcount = 5;

}

static void __attribute__((noinline)) undoc_203(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
	PC += 2;

    src = (AC & XR) - src;	/* Carry is ignored (CMP) */
    /* Overflow flag may be affected */
    SET_CARRY(src < 0x100);

    src &= 0xff;	/* No decimal mode */
    SET_SIGN(src);
	SET_ZERO(src);

	XR = (src);;    clkcount = 2;

}

static void __attribute__((noinline)) undoc_207(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
    PC += 3;

    /* cmp(--src & 0xff));  */

    src = (src - 1) & 0xff;	/* DEC+CMP */
	SET_CARRY(AC >= src);
    SET_SIGN(AC - src);
    SET_ZERO(AC != src);
    
    STORE(p2, (src));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_210(void) {

	invalid();

}

static void __attribute__((noinline)) undoc_211(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1) + YR);
    PC += 2;

    /* cmp(--src & 0xff));  */

    src = (src - 1) & 0xff;	/* DEC+CMP */
	SET_CARRY(AC >= src);
    SET_SIGN(AC - src);
    SET_ZERO(AC != src);
    
    STORE(LOAD_ZERO_ADDR(p1) + YR, (src));;    clkcount = 8;

}

static void __attribute__((noinline)) undoc_212(void) {

    PC += 2;

        clkcount = 4;

}

static void __attribute__((noinline)) undoc_215(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1 + XR);
    PC += 2;

    /* cmp(--src & 0xff));  */

    src = (src - 1) & 0xff;	/* DEC+CMP */
    SET_CARRY(AC >= src);
    SET_SIGN(AC - src);
	SET_ZERO(AC != src);

    STORE_ZERO(p1 + XR, (src));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_218(void) {

    PC++;

        clkcount = 2;

}

static void __attribute__((noinline)) undoc_219(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
    PC += 3;

    /* cmp(--src & 0xff));  */

    src = (src - 1) & 0xff;	/* DEC+CMP */
    SET_CARRY(AC >= src);
    SET_SIGN(AC - src);
    SET_ZERO(AC != src);
    
    STORE(p2 + YR, (src));;    clkcount = 7;

}

static void __attribute__((noinline)) undoc_220(void) {

    PC += 3;

        clkcount = 4;

}

static void __attribute__((noinline)) undoc_223(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + XR);
    PC += 3;

    /* cmp(--src & 0xff));  */

    src = (src - 1) & 0xff;	/* DEC+CMP */
    SET_CARRY(AC >= src);
    SET_SIGN(AC - src);
	SET_ZERO(AC != src);
    
    STORE(p2 + XR, (src));;    clkcount = 7;

}

static void __attribute__((noinline)) undoc_226(void) {

    PC += 2;

        clkcount = 2;

}

static void __attribute__((noinline)) undoc_227(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1 + XR));
  register unsigned int temp;    PC += 2;


    /* src = ++src & 0xff; AC = sbc(src); */

    src = ((src + 1) & 0xff);	/* INC+SBC */

   temp = AC - src - (IF_CARRY() ? 0 : 1);

    SET_SIGN(temp);
	SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

    SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

	if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
	    temp -= 6;
	if (temp > 0x99)
	    temp -= 0x60;
    }
    SET_CARRY(temp < 0x100);

    AC = temp;
		/* src saved */
    STORE(LOAD_ZERO_ADDR(p1 + XR), (src));;    clkcount = 8;

}

static void __attribute__((noinline)) undoc_231(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=LOAD_ZERO(p1);
  register unsigned int temp;    PC += 2;


    /* src = ++src & 0xff; AC = sbc(src); */

    src = ((src + 1) & 0xff);	/* INC+SBC */

   temp = AC - src - (IF_CARRY() ? 0 : 1);

	SET_SIGN(temp);
    SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

    SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

    if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
	    temp -= 6;
	if (temp > 0x99)
	    temp -= 0x60;
    }
    SET_CARRY(temp < 0x100);

	AC = temp;
    	/* src saved */
    STORE_ZERO(p1, (src));;    clkcount = 5;

}

static void __attribute__((noinline)) undoc_235(void) {

	register p1 = LOADEXEC(PC+1);
    register unsigned src=p1;
    register unsigned int temp = AC - src - (IF_CARRY() ? 0 : 1);    PC += 2;

    /*
	 * SBC is not exact either. It has 6% different results too.
     */


	SET_SIGN(temp);
	SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

	SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

	if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
	    temp -= 6;
	if (temp > 0x99)
		temp -= 0x60;
    }
    SET_CARRY(temp < 0x100);
    
    AC = (temp & 0xff);;    clkcount = 2;

}

static void __attribute__((noinline)) undoc_239(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2);
  register unsigned int temp;    PC += 3;


    /* src = ++src & 0xff; AC = sbc(src); */

    src = ((src + 1) & 0xff);	/* INC+SBC */

   temp = AC - src - (IF_CARRY() ? 0 : 1);

    SET_SIGN(temp);
    SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

    SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

    if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
	    temp -= 6;
	if (temp > 0x99)
		temp -= 0x60;
	}
    SET_CARRY(temp < 0x100);

    AC = temp;
    	/* src saved */
    STORE(p2, (src));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_242(void) {

	invalid();

}

static void __attribute__((noinline)) undoc_243(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD(LOAD_ZERO_ADDR(p1) + YR);
  register unsigned int temp;    PC += 2;


    /* src = ++src & 0xff; AC = sbc(src); */

    src = ((src + 1) & 0xff);	/* INC+SBC */

   temp = AC - src - (IF_CARRY() ? 0 : 1);

    SET_SIGN(temp);
    SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

	SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

    if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
	    temp -= 6;
	if (temp > 0x99)
	    temp -= 0x60;
    }
    SET_CARRY(temp < 0x100);

    AC = temp;
    	/* src saved */
	STORE(LOAD_ZERO_ADDR(p1) + YR, (src));;    clkcount = 8;

}

static void __attribute__((noinline)) undoc_244(void) {

    PC += 2;

        clkcount = 4;

}

static void __attribute__((noinline)) undoc_247(void) {

	register p1 = LOADEXEC(PC+1);
	register unsigned src=LOAD_ZERO(p1 + XR);
  register unsigned int temp;    PC += 2;


	/* src = ++src & 0xff; AC = sbc(src); */

	src = ((src + 1) & 0xff);	/* INC+SBC */

   temp = AC - src - (IF_CARRY() ? 0 : 1);

	SET_SIGN(temp);
	SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

	SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

	if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
		temp -= 6;
	if (temp > 0x99)
		temp -= 0x60;
	}
	SET_CARRY(temp < 0x100);

	AC = temp;
		/* src saved */
	STORE_ZERO(p1 + XR, (src));;    clkcount = 6;

}

static void __attribute__((noinline)) undoc_250(void) {

	PC++;
	clkcount = 2;

}

static void __attribute__((noinline)) undoc_251(void) {

	register p2 = load_abs_addr;
	register unsigned src=LOAD(p2 + YR);
	register unsigned int temp;    PC += 3;


	/* src = ++src & 0xff; AC = sbc(src); */

	src = ((src + 1) & 0xff);	/* INC+SBC */

	temp = AC - src - (IF_CARRY() ? 0 : 1);

	SET_SIGN(temp);
	SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */

	SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));

	if (IF_DECIMAL()) {
	if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
		temp -= 6;
	if (temp > 0x99)
		temp -= 0x60;
	}
	SET_CARRY(temp < 0x100);

	AC = temp;
    	/* src saved */
    STORE(p2 + YR, (src));;    clkcount = 7;

}

static void __attribute__((noinline)) undoc_252(void) {

    PC += 3;
	clkcount = 4;

}

static void __attribute__((noinline)) undoc_255(void) {

  register p2 = load_abs_addr;
  register unsigned src=LOAD( p2 + XR);
  register unsigned int temp;    PC += 3;
  
  
  /* src = ++src & 0xff; AC = sbc(src); */
  
  src = ((src + 1) & 0xff);	/* INC+SBC */
  
  temp = AC - src - (IF_CARRY() ? 0 : 1);

  SET_SIGN(temp);
  SET_ZERO(temp & 0xff);	/* Sign and Zero are invalid in decimal mode */
  
  SET_OVERFLOW(((AC ^ temp) & 0x80) && ((AC ^ src) & 0x80));
  
  if (IF_DECIMAL()) {
    if ( ((AC & 0xf) + (IF_CARRY() ? 1 : 0)) < (src & 0xf))
      temp -= 6;
    if (temp > 0x99)
      temp -= 0x60;
  }
  SET_CARRY(temp < 0x100);
  
  AC = temp;
  /* src saved */
  STORE(p2 + XR, (src));;    clkcount = 7;

}



#ifndef NO_UNDOC_CMDS

void    u_stoshr(unsigned int val, ADDRESS address, BYTE index)
{
    val &= (((address >> 8) + 1) & 0xff);
    if (((address & 0xff) + index) > 0xff)
        address = val;
	STORE((address + index), val);
}
#endif   /* UNDOC */
