/* Modified in this repository; see Git history for details. */
/*
 * $Id: macro.h,v 1.4 1996/02/26 17:41:48 alex Exp alex $
 *
 * This file is part x2600.
 *
 * Originally from x64 by
 *   Vesa-Matti Puro (vmp@lut.fi)
 *   Jarkko Sonninen (sonninen@lut.fi)
 * 
 * Modified by
 *   Alex Hornby
 * NOTE: Can add zero page optimizations
 */

#ifndef X2600_MACRO_H
#define X2600_MACRO_H


#include "types.h"
#include "extern.h"
#include "cpu.h"
#include "memory.h"
extern BYTE theRom[4096];
extern BYTE theRam[128];
BYTE hotspot_fetch(ADDRESS a);	/* memory.c: rare path for fetches at $FE0-$FFF */

#define LOAD(a)      		decRead(a)
static inline BYTE fast_exec_read(ADDRESS a) {
	return (a & 0x1000) ? theRom[a & 0xfff] : theRam[a & 0x7f];
}

/* The ordinary cart path has room for the longest instruction, even
 * at $FDF. Operand reads use the active bank without switching. For
 * RAM mirrors and hotspots, decode each byte separately so a fetch
 * can switch banks first and operands can wrap across a bus boundary. */
static inline const BYTE *fetch_instruction(ADDRESS a, BYTE scratch[3]) {
	/* Sign-extend A12 so ROM occupies -4096..-1, with hotspots at -32..-1. */
	int offset = (int)((unsigned)a << 19) >> 19;
	if (__builtin_expect(offset < -32, 1))
		return theRom + sizeof(theRom) + offset;
	scratch[0] = (a & 0x1000) ? hotspot_fetch(a & 0xfff) : theRam[a & 0x7f];
	scratch[1] = fast_exec_read(a + 1);
	scratch[2] = fast_exec_read(a + 2);
	return scratch;
}
#define LOADEXEC(a)      	fast_exec_read(a)
#define DLOAD(a)                dbgRead(a)
#define LOAD_ZERO(a) 		(((((unsigned)(a)) & 0x280u) == 0x80u) ? (BYTE)theRam[((unsigned)(a)) & 0x7fu] : decRead((ADDRESS)(a)))
#define LOAD_ADDR(a)		((LOADEXEC(a+1)<<8)+LOADEXEC(a))
#define LOAD_ZERO_ADDR(a)	LOAD_ADDR(a)

#define STORE(a,b)     	 	decWrite((a),(b))
/* Zero page and stack share the same 128 RAM bytes. A7 clear selects
 * the mirrored TIA registers, including for indexed stores past $FF. */
void write_tia(BYTE a, BYTE b);
static inline void store_low(BYTE a, BYTE value) {
	if (a & 0x80)
		theRam[a & 0x7f] = value;
	else
		write_tia(a, value);
}
#define STORE_ZERO(a,b)         store_low((a),(b))


#define PUSH(b) 		store_low(SP,(b));SP--
static inline BYTE pull_byte(void) {
	BYTE sp = ++SP;
	return (sp & 0x80) ? theRam[sp & 0x7f] : decRead(0x100 + sp);
}
#define PULL()			pull_byte()

#define UPPER(ad)		(((ad)>>8)&0xff)
#define LOWER(ad)		((ad)&0xff)
#define LOHI(lo,hi)             ((lo)|((hi)<<8))

extern int pagetest( ADDRESS a, BYTE b);
extern int brtest( BYTE a);

#define REL_ADDR(pc,src) 	(pc+((SIGNED_CHAR)src))
/*#define REL_ADDR(pc,src) 	(pc+((src&0x80)?-1-(src^0xff):src))*/


#define SET_SIGN(a)		(a26_cpu_state.sign_result=(a))
#define SET_ZERO(a)		(a26_cpu_state.zero_result=(a))
#define SET_CARRY(a)  		(CF=(a))

#define SET_INTERRUPT(a)	(IF=(a))
#define SET_DECIMAL(a)		(DF=(a))
#define SET_OVERFLOW(a)		(OF=(a))
#define SET_BREAK(a)		(BF=(a))

#define SET_SR(a)		(SET_SIGN((a) & S_SIGN),\
				 SET_ZERO(!((a) & S_ZERO)),\
				 CF=(a) & S_CARRY,\
				 IF=(a) & S_INTERRUPT,\
				 DF=(a) & S_DECIMAL,\
				 OF=(a) & S_OVERFLOW,\
				 BF=(a) & S_BREAK)

#define GET_SR()		(IF_SIGN() |\
				 (IF_ZERO() ? S_ZERO : 0) |\
				 (CF ? S_CARRY : 0) |\
				 (IF ? S_INTERRUPT : 0) |\
				 (DF ? S_DECIMAL : 0) |\
				 (OF ? S_OVERFLOW : 0) |\
				 (BF ? S_BREAK : 0) | S_NOTUSED)

#define IF_SIGN()		(a26_cpu_state.sign_result & S_SIGN)
#define IF_ZERO()		(!a26_cpu_state.zero_result)
#define IF_CARRY()		CF
#define IF_INTERRUPT()		IF
#define IF_DECIMAL()		DF
#define IF_OVERFLOW()		OF
#define IF_BREAK()		BF


#define sprint_status()	 sprint_binary(GET_SR())


#endif  /* X2600_MACRO_H */










