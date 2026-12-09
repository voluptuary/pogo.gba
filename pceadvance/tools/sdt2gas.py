#!/usr/bin/env python3
"""One-shot SDT (ARM SDT 2.50) -> GNU as conversion for the PCEAdvance
sources in ../src. Mechanical transforms only; manual fixes after
running this are made directly in the converted files. Files NOT
converted (kept pristine, excluded from the plugin build):
boot.s (replaced by plugin-startup.S), bootclientirq.s, visoly.s
(legacy Pogoshell exit; replaced by the DSSMM plugin exit), vdc_new.s
(unused alternate VDC core in the upstream tree)."""
import os
import re
import sys

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
SKIP_S = {"boot.s", "bootclientirq.s", "visoly.s", "vdc_new.s"}
ASM_HEADERS = ["equates.h", "h6280mac.h", "memory.h", "vdc.h", "io.h",
               "sound.h", "h6280.h", "cart.h", "cdrom.h", "arcadecard.h"]
ASM_FILES = ["arcadecard.s", "cart.s", "cdrom.s", "h6280.s", "io.s",
             "memory.s", "sound.s", "vdc.s"]

HEADER_NOTE = (
    "@ Modified in this repository: converted from ARM SDT assembly to\n"
    "@ GNU as (see tools/sdt2gas.py and ../ADAPTATION.md).")

MNEMONICS = {
    "mov", "mvn", "add", "adc", "sub", "sbc", "rsb", "and", "eor", "orr",
    "bic", "tst", "teq", "cmp", "cmn", "ldr", "str", "ldrb", "strb",
    "ldrh", "strh", "ldrsb", "ldrd", "strd", "b", "bl", "bx", "blx",
    "svc", "swi", "mrs", "msr", "stm", "ldm", "stmfd", "ldmfd", "stmdb",
    "ldmdb", "stmia", "ldmia", "push", "pop", "nop", "clz", "swp", "swpb",
    "mul", "mla", "umull", "umlal", "smull", "smlal", "set", "end",
}
CONDS = ["eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "lo",
         "ge", "lt", "gt", "le", "al", "hs", "lo"]


def is_mnemonic(tok):
    t = tok.lower()
    if t in MNEMONICS:
        return True
    for c in CONDS:
        if t.endswith(c) and t[:-2] in MNEMONICS:
            return True
        if t.endswith(c + "s") and t[:-3] in MNEMONICS:
            return True
    return False


def split_comment(line):
    in_str = False
    for i, ch in enumerate(line):
        if ch == '"':
            in_str = not in_str
        elif ch == ";" and not in_str:
            return line[:i], line[i + 1:]
    return line, ""


def split_args(s):
    args, cur, in_str, depth = [], "", False, 0
    for ch in s:
        if ch == '"':
            in_str = not in_str
            cur += ch
        elif ch in "([{":
            depth += 1
            cur += ch
        elif ch in ")]}":
            depth -= 1
            cur += ch
        elif ch == "," and not in_str and depth == 0:
            args.append(cur.strip())
            cur = ""
        else:
            cur += ch
    if cur.strip():
        args.append(cur.strip())
    return args


CONDS_SET = {"eq","ne","cs","cc","mi","pl","vs","vc","hi","lo","ge","lt","gt","le","al","hs"}


def cond_of(token, base):
    """SDT mnemonic suffix after base: optional cond code and/or 'l' (long)."""
    r = token[base:]
    if r == "" or r in CONDS_SET:
        return r
    if r == "l":
        return ""
    if r.endswith("l") and (r[:-1] in CONDS_SET or r[:-1] == ""):
        return r[:-1]
    return r


def convert_line(code, state):
    """Returns list of output lines (code part)."""
    stripped = code.strip()
    if not stripped:
        return [""]
    # conditional assembly
    if stripped == "]":
        return ["\t.endif"]
    if stripped == "|":
        return ["\t.else"]
    m = re.match(r"\[\s*(.+)$", stripped)
    if m:
        expr = m.group(1).strip()
        if expr == 'BUILD = "DEBUG"':
            expr = "0"
        elif expr == 'BUILD <> "DEBUG"':
            expr = "1"
        else:
            expr = re.sub(r"\s*<>\s*", " != ", expr)
            expr = re.sub(r"\s*=\s*", " == ", expr) if "==" not in expr else expr
        return [f"\t.if {expr}"]
    # Register aliases: name RN rN  /  name: RN rN
    m = re.match(r"([A-Za-z_]\w*):?\s+RN\s+(\w+)\s*$", stripped)
    if m:
        return [f"\t{m.group(1)} .req {m.group(2)}"]
    # MAP allocation
    m = re.match(r"MAP\s+(\S+)\s*,\s*(\S+)", stripped, re.I)
    if m:
        state["map_off"] = 0
        state["in_map"] = True
        return []
    if state.get("in_map"):
        m = re.match(r"([A-Za-z_]\w*)\s*#\s*(.+)$", stripped)
        if m:
            size_expr = m.group(2).strip()
            # stop conditions: a token that is not a size expression
            try:
                val = eval(re.sub(r"[^0-9xXa-fA-F+\-*/() ]", "", size_expr), {}, {})
            except Exception:
                state["in_map"] = False
            else:
                off = state["map_off"]
                state["map_off"] += int(val)
                return [f"\t.equ {m.group(1)}, {off}"]
        state["in_map"] = False
    # AREA
    m = re.match(r"AREA\s+(\S+)\s*,\s*(\S+)(?:\s*,\s*(\S+))?", stripped, re.I)
    if m:
        name = m.group(1)
        state["cur_area"] = name
        state["data_mode"] = False
        state["force_rom"] = False
        override = state.get("area_override", {}).get(name)
        if override:
            out = [override]
        elif name == "rom_code" or name == "entrypoint":
            if state.get("merge_rom"):
                out = [f'\t.section .iwram.{state["merge_rom"]},"ax",%progbits']
            else:
                out = ['\t.section .text,"ax",%progbits']
        elif name.startswith("wram_code"):
            out = [f'\t.section .iwram.{name},"ax",%progbits']
        elif name.startswith("wram_globals"):
            out = [f'\t.section .iwram.{name},"aw",%progbits']
            if name == "wram_globals0":
                out += ["\t.global wram_globals0_base", "wram_globals0_base:"]
        else:
            out = [f'\t.section .text.{name},"ax",%progbits']
        state["cur_section"] = out[0]
        return out
    # EXPORT / IMPORT
    m = re.match(r"EXPORT\s+(\S+)", stripped, re.I)
    if m:
        return [f"\t.global {m.group(1)}"]
    m = re.match(r"IMPORT\s+(\S+)", stripped, re.I)
    if m:
        sym = m.group(1)
        if sym == "|wram_globals0$$Base|":
            sym = "wram_globals0_base"
        return [f"\t.extern {sym}"]
    # INCLUDE / INCBIN
    m = re.match(r"INCLUDE\s+(\S+)", stripped, re.I)
    if m:
        if m.group(1) == "visoly.s":
            return ["\t@ INCLUDE visoly.s excluded from the plugin build",
                    "\t@ (legacy Pogoshell exit replaced by plugin exit)"]
        return [f'\t.include "{m.group(1)}"']
    m = re.match(r"INCBIN\s+(\S+)", stripped, re.I)
    if m:
        return [f'\t.incbin "{m.group(1)}"']
    # MACRO start (name may be on the following line)
    if re.match(r"MACRO\s*$", stripped, re.I):
        state["macro_pending"] = True
        return []
    m = re.match(r"MACRO\s+(\S+)\s*(.*)$", stripped, re.I)
    if m or state.pop("macro_pending", False):
        if state.get("macro_pending"):
            pass
        if m:
            name, params = m.group(1), m.group(2)
        else:
            # name is the whole stripped line (handled below via flag)
            name, params = stripped, ""
        plist = [p.strip().lstrip("$") for p in params.split(",") if p.strip()]
        state["macro_params"] = plist
        state["macro_body"] = ""
        state["macro_name"] = name
        return [f"\t.macro {name}" + ((" " + ", ".join(plist)) if plist else "")]
    if re.match(r"MEND\s*$", stripped, re.I):
        state["macro_params"] = []
        out = []
        body = state.pop("macro_body", "")
        sizes = MACRO_SIZES
        nm = state.pop("macro_name", "")
        tot = 0
        for bl in body.split("\n"):
            bt = bl.strip().split()
            if bt:
                tot += sizes.get(bt[0], 1)
        if nm:
            sizes[nm] = max(tot, 1)
            if re.search(r"(ldr\w*\s+pc\b|mov\s+pc\s*,|bx\s+\w)", body):
                TRANSFER_MACROS.add(nm)
        out.append("\t.endm")
        return out
    # GBLL / SETL / SETA / SETS
    m = re.match(r"(?:GBLL|GBLS|GBLA)\s+(\w+)", stripped)
    if m:
        return [f"\t.set {m.group(1)}, 0"]
    m = re.match(r"(\w+)\s+(?:SETL|SETA|SETS)\s+(.+)$", stripped)
    if m:
        expr = m.group(2).strip().strip("{}")
        if expr == "FALSE":
            expr = "0"
        elif expr == "TRUE":
            expr = "1"
        expr = re.sub(r"\b2_([01]+)\b", r"0b\1", expr)
        return [f"\t.set {m.group(1)}, {expr}"]
    # EQU
    m = re.match(r"([A-Za-z_]\w*)\s+EQU\s+(.+)$", stripped)
    if m:
        expr = re.sub(r"\b2_([01]+)\b", r"0b\1", m.group(2))
        return [f"\t.equ {m.group(1)}, {expr}"]
    # END
    if re.match(r"END\s*$", stripped):
        return []
    # LTORG / ALIGN
    if re.match(r"LTORG\s*$", stripped, re.I):
        return ["\t.ltorg"]
    m = re.match(r"ALIGN\s*(\S*)\s*$", stripped, re.I)
    if m:
        return [f"\t.balign {m.group(1) or 4}"]
    # DCB/DCW/DCD with optional label prefix
    m = re.match(r"(?:([A-Za-z_.$][\w.$]*)\s+)?(DCB|DCW|DCD)\s+(.+)$", stripped, re.I)
    if m:
        label, directive, rest = m.group(1), m.group(2).upper(), m.group(3)
        # Read-only tables inside a merged rom_code AREA (h6280 op_table/
        # normalops, copied to RAM tables at reset) live in ROM, not IWRAM.
        if state.get("merge_rom") and state.get("cur_area") == "rom_code" and not state.get("data_mode"):
            state["data_mode"] = True
            return ['\t.section .text,"aw",%progbits'] + convert_line(code, state)
        conv = {"DCB": ".byte", "DCW": ".short", "DCD": ".word"}[directive]
        out = []
        for i, a in enumerate(split_args(rest)):
            if a.startswith('"'):
                line = f'\t.ascii {a}' if directive == "DCB" else f"{conv} {a}"
            else:
                line = f"{conv} {a}"
            if i == 0 and label:
                line = f"{label}: {line}"
            out.append(line)
        return out
    # SDT % reserve-space directive in data areas
    m = re.match(r"%\s+(.+)$", stripped)
    if m and not re.match(r"[FfBb]\d", m.group(1)):
        return [f"\t.space {m.group(1)}"]
    # digit-only label definition
    if re.match(r"^\d+$", stripped):
        return [f"{stripped}:"]
    # MAP symbols: SDT addressing is basereg+offset. Expand to direct
    # GAS addressing ([basereg,#off] for loads/stores, immediate-add
    # decomposition for adr/add) - no scratch register, no literal pool.
    def _map_total(expr):
        mm = re.match(r"([A-Za-z_]\w*)((?:\s*[+-]\s*[0-9xXa-fA-F]+(?:\s*\*\s*[0-9xXa-fA-F]+)?)?)\s*$", expr)
        if not mm or mm.group(1) not in MAPSYMS:
            return None
        base, off = MAPSYMS[mm.group(1)]
        delta = mm.group(2).strip()
        if delta:
            try:
                off += int(eval(re.sub(r"[^0-9xXa-fA-F+\-*/() ]", "", delta), {}, {}))
            except Exception:
                return None
        return base, off

    def _add_decomp(reg, base, off, cond):
        if off < 0:
            return None
        def rot_enc(v):
            v &= 0xFFFFFFFF
            for r in range(0, 32, 2):
                imm = ((v << r) | (v >> (32 - r))) & 0xFFFFFFFF if r else v
                if imm <= 0xFF:
                    return True
            return False
        if rot_enc(off):
            return [f"\tadd{cond} {reg},{base},#{off}"]
        out = []
        for shift in (0, 8, 16, 24):
            b = (off >> shift) & 0xFF
            if b:
                out.append(f"\tadd{cond} {reg},{base if not out else reg},#{b << shift}")
        return out or [f"\tadd{cond} {reg},{base},#0"]

    m = re.match(r"^(adr\w*)\s+(\w+),\s*(.+?)\s*$", stripped)
    if m:
        tot = _map_total(m.group(3))
        if tot:
            dec = _add_decomp(m.group(2), tot[0], tot[1], cond_of(m.group(1), 3))
            if dec:
                return dec
        cond = cond_of(m.group(1), 3)
        expr = re.sub(r"%[Ff](\d)", r"\1f", m.group(3))
        expr = re.sub(r"%[Bb](\d)", r"\1b", expr)
        return [f"\tldr{cond} {m.group(2)},={expr}"]
    m = re.match(r"^(add\w*)\s+(\w+),\s*(\w+),#(.+?)\s*$", stripped)
    if m:
        tot = _map_total(m.group(4))
        if tot and tot[0] == m.group(3):
            dec = _add_decomp(m.group(2), tot[0], tot[1], cond_of(m.group(1), 3))
            if dec:
                return dec
    m = re.match(r"^(ldr\w*)\s+(\w+),=(.+?)\s*$", stripped)
    if m:
        tot = _map_total(m.group(3))
        if tot:
            cond = cond_of(m.group(1), 3)
            if tot[0] == "globalptr":
                dec = _add_decomp(m.group(2), "globalptr", tot[1], cond)
                if dec:
                    return dec
            elif tot[0] == "pce_zpage":
                return [f"\tldr{cond} {m.group(2)},=PCE_RAM+{tot[1]}"]
    m = re.match(r"^((?:ldr|str)[a-z]*)\s+(\w+),\s*([A-Za-z_.][\w.$]*)((?:\s*[+-]\s*\d+(?:\s*\*\s*\d+)?)?)\s*$", stripped)
    if m:
        tot = _map_total(m.group(3) + m.group(4))
        if tot and not re.match(r"r\d+$", m.group(3)):
            base, off = tot
            if 0 <= off < 4096:
                addr = f"[{base}]" if off == 0 else f"[{base},#{off}]"
                return [f"\t{m.group(1)} {m.group(2)},{addr}"]
            cond = ""
            for cnd in ("eq","ne","cs","cc","mi","pl","vs","vc","hi","lo","ge","lt","gt","le","al"):
                if cnd in m.group(1)[3:]:
                    cond = cnd
                    break
            scr = "r2" if m.group(2) != "r2" else "r1"
            return [f"\tstmfd sp!,{{{scr}}}",
                    f"\tldr{cond} {scr},={off}",
                    f"\tadd{cond} {scr},{base},{scr}",
                    f"\t{m.group(1)} {m.group(2)},[{scr}]",
                    f"\tldmfd sp!,{{{scr}}}"]
    # SDT bare-symbol loads: `ldr<cond> reg, symbol` loads the word AT
    # symbol; GAS needs an explicit address + dereference via scratch.
    m = re.match(r"^((?:ldr|str)[a-z]*)\s+(\w+),\s*([A-Za-z_.$][\w.$]*(?:\s*[+-]\s*\d+)?)\s*$", stripped)
    if m and not re.match(r"r\d+$", m.group(3)) and re.match(r"^(?:(?:eq|ne|cs|cc|mi|pl|vs|vc|hi|lo|ge|lt|gt|le|al))?(?:b|h|sb|sh)?$|^(?:b|h|sb|sh)(?:(?:eq|ne|cs|cc|mi|pl|vs|vc|hi|lo|ge|lt|gt|le|al))?$", m.group(1)[3:]):
        mn, reg, sym = m.group(1), m.group(2), m.group(3)
        # First line must load the ADDRESS (ldr pseudo-op), even for stores.
        # The scratch register is preserved with push/pop: r12 is the
        # live addy alias, and r0-r2 hold live values around these loads
        # (e.g. r2 = REG_IE base in irqhandler, where clobbering it left
        # REG_IF uncleared and looped the IRQ dispatcher forever).
        scr = "r2" if reg != "r2" else "r1"
        cond = ""
        for cnd in ("eq","ne","cs","cc","mi","pl","vs","vc","hi","lo","ge","lt","gt","le","al"):
            if cnd in mn[3:]:
                cond = cnd
                break
        head = f"ldr{cond}"  # plain ldr: load the full ADDRESS, even for byte/half stores
        return [f"\tstmfd sp!,{{{scr}}}",
                f"\t{head} {scr},={sym}",
                f"\t{mn} {reg},[{scr}]",
                f"\tldmfd sp!,{{{scr}}}"]
    if state.get("macro_params") is not None and "macro_body" in state:
        state["macro_body"] += "\n" + stripped
    # generic line: transform tokens, handle leading label at column 0
    body = stripped
    body = body.replace("|wram_globals0$$Base|", "wram_globals0_base")
    body = re.sub(r"\b2_([01]+)\b", r"0b\1", body)
    body = re.sub(r"%[Ff](\d)", r"\1f", body)
    body = re.sub(r"%[Bb](\d)", r"\1b", body)
    for p in state.get("macro_params", []):
        body = re.sub(rf"\${re.escape(p)}\b", rf"\\{p}", body)
    # anonymous MACRO name line (handled by macro_pending state)
    if state.get("macro_pending_now"):
        pass
    leading_ws = code[:1] in (" ", "\t")
    if not leading_ws:
        parts = body.split(None, 1)
        if len(parts) == 1 and not is_mnemonic(parts[0]) and not parts[0].endswith(":"):
            body = parts[0] + ":"
        elif len(parts) == 2 and not is_mnemonic(parts[0]):
            body = parts[0] + ": " + parts[1]
    return ["\t" + body if (leading_ws or body.startswith("\t")) else body]


def convert_file(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()
    out = [HEADER_NOTE.rstrip("\n")]
    if path.endswith(".s"):
        out += ["\t.syntax unified", "\t.arm"]
    state = {"in_map": False, "map_off": 0, "macro_params": []}
    instr_count = [0]
    in_macro = [False]
    merge = {"h6280.s": "wram_code0"}.get(os.path.basename(path))
    if merge:
        state["merge_rom"] = merge
    # Per-file section placement: cold code lives in ROM (.text) instead
    # of IWRAM to fit the PCE_RAM budget (see ADAPTATION.md). Cross-file
    # calls go through linker veneers; labels promoted to .global below
    # cover the remaining intra-file cross-section branches.
    text_sec = '\t.section .text,"ax",%progbits'
    state["area_override"] = {
        "sound.s": {"wram_code2": text_sec},
        "io.s": {"wram_code1": text_sec},
        "cart.s": {"wram_code4": text_sec},
        "memory.s": {"wram_code2": text_sec},
    }.get(os.path.basename(path), {})
    state["global_labels"] = {
        "vdc.s": {"_VDC0W", "showfps_"},
    }.get(os.path.basename(path), set())
    # Read-only tables that sit inside otherwise-RAM AREAs; their data
    # (and label) goes to ROM .text from the label to the next AREA.
    # NOTE: h6280's op_table must NOT be listed here: it is the opz
    # storage at wram_globals0+0 (MAP offset 0) and is patched in place
    # by pce_reset, so it has to stay in writable IWRAM.
    state["rom_data_labels"] = {}.get(os.path.basename(path), set())
    i = 0
    while i < len(lines):
        line = lines[i]
        i += 1
        code, comment = split_comment(line)
        if state.get("macro_pending") and code.strip():
            # this line is the macro name (+ optional params)
            parts = code.strip().split()
            name = parts[0]
            plist = [p.strip().lstrip("$") for p in " ".join(parts[1:]).split(",") if p.strip()]
            state["macro_params"] = plist
            state["macro_body"] = ""
            state["macro_name"] = name
            state["macro_pending"] = False
            out.append(f"\t.macro {name}" + ((" " + ", ".join(plist)) if plist else ""))
            continue
        if state.get("rom_data_labels") and not in_macro[0]:
            s0 = code.strip()
            tok0 = s0.split()[0].rstrip(":") if s0 else ""
            at_col0 = code[:1] not in (" ", "\t")
            if at_col0 and tok0 in state["rom_data_labels"] and not state.get("force_rom"):
                out.append('\t.section .text,"aw",%progbits')
                state["force_rom"] = True
            elif state.get("force_rom") and ((at_col0 and tok0 and tok0 not in state["rom_data_labels"]) or s0.startswith("%")):
                # Writable storage resumes after the table.
                out.append(state["cur_section"])
                state["force_rom"] = False
        # Merged rom_code split: read-only tables (DCB/DCW/DCD/% data and
        # their labels) go to ROM .text; code (and its labels) stays in
        # the IWRAM section. Decide by lookahead to the next code line.
        if state.get("merge_rom") and state.get("cur_area") == "rom_code" and not in_macro[0]:
            def _kind(s0):
                if re.match(r"^(?:[A-Za-z_.$][\w.$]*\s+)?(DCB|DCW|DCD)\s", s0, re.I) or s0.startswith("%"):
                    return "data"
                if re.match(r"AREA\b", s0, re.I):
                    return "area"
                if re.match(r"^[A-Za-z_.$][\w.$]*:?$", s0) or re.match(r"^\d+$", s0):
                    return "label"
                return "code"
            k0 = _kind(code.strip()) if code.strip() else "blank"
            if k0 == "label":
                k0 = "code"
                for j in range(i, len(lines)):
                    cj = lines[j].split(";")[0].strip()
                    if not cj:
                        continue
                    kj = _kind(cj)
                    if kj == "label":
                        continue
                    k0 = kj
                    break
            if state.get("data_mode") and k0 == "code":
                out.append(f'\t.section .iwram.{state["merge_rom"]},"ax",%progbits')
                state["data_mode"] = False
                instr_count[0] = 0
            elif not state.get("data_mode") and k0 in ("data",):
                out.append('\t.section .text,"aw",%progbits')
                state["data_mode"] = True
        # Type exported code labels as functions: without STT_FUNC the
        # linker emits no interwork veneers and Thumb C code calls the
        # ARM asm directly (executing ARM bytes as Thumb).
        if not in_macro[0] and code[:1] not in (" ", "\t") and code.strip():
            tok0 = code.strip().split()[0].rstrip(":")
            if tok0 in EXPORTED_ALL and '"ax"' in state.get("cur_section", "") \
                    and tok0 not in state.setdefault("typed", set()):
                state["typed"].add(tok0)
                out.append(f"\t.type {tok0},%function")
        glabels = state.get("global_labels") or ()
        # SDT labels sit at column 0 without a colon (e.g. "_VDC0W").
        if glabels and not in_macro[0] and code[:1] not in (" ", "\t"):
            tok0 = code.strip().split()[0].rstrip(":") if code.strip() else ""
            if tok0 in glabels:
                out.append(f"\t.global {tok0}")
        emitted = convert_line(code, state)
        for ol in emitted:
            out.append(ol + (f" @ {comment}" if comment and not ol.startswith("\t@") else ""))
            if ol.strip().startswith(".macro"):
                in_macro[0] = True
            elif ol.strip().startswith(".endm"):
                in_macro[0] = False
        if not in_macro[0] and code.strip():
            toks0 = code.strip().split()
            if toks0 and (is_mnemonic(toks0[0]) or toks0[0] in MACRO_SIZES):
                instr_count[0] += MACRO_SIZES.get(toks0[0], 1)
        toks = code.strip().split()
        is_xfer = bool(re.match(r"\s*(bx\s+\w+|b\s+\S+|mov\s+pc\s*,)", code)) or \
            (toks and toks[0] in TRANSFER_MACROS)
        if any(ol.strip().startswith(".section") for ol in emitted):
            instr_count[0] = 0
        # io.s has long straight-line init routines with few unconditional
        # transfers; it keeps a literal pool after every transfer.
        threshold = 0 if os.path.basename(path) == "io.s" else 250
        if emitted and is_xfer and instr_count[0] >= threshold:
            out.append("\t.ltorg")
            instr_count[0] = 0
    text = "\n".join(out) + "\n"
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)


MAPSYMS = {}
MACRO_SIZES = {}
TRANSFER_MACROS = set()
EXPORTED_ALL = set()


def collect_exports():
    for name in ASM_FILES + ASM_HEADERS:
        try:
            text = open(os.path.join(SRC, name), encoding="utf-8", errors="replace").read()
        except OSError:
            continue
        for m in re.finditer(r"^\s*EXPORT\s+([A-Za-z_.$][\w.$]*)", text, re.M | re.I):
            EXPORTED_ALL.add(m.group(1))


def _eval_int(expr):
    return int(eval(re.sub(r"[^0-9xXa-fA-F+\-*/() ]", "", expr), {}, {}))


def collect_mapsyms():
    try:
        lines = open(os.path.join(SRC, "equates.h"), encoding="utf-8", errors="replace").read().splitlines()
    except OSError:
        return
    in_map = False
    base = None
    off = 0
    for ln in lines:
        code = ln.split(";")[0].strip()
        m = re.match(r"MAP\s+\S+\s*,\s*(\S+)", code)
        if m:
            in_map, base, off = True, m.group(1), 0
            continue
        if in_map:
            if not code:
                continue
            m = re.match(r"([A-Za-z_]\w*)\s*#\s*(.+)$", code)
            if m:
                try:
                    val = _eval_int(m.group(2))
                except Exception:
                    in_map = False
                    continue
                MAPSYMS[m.group(1)] = (base, off)
                off += val
            else:
                in_map = False


def main():
    collect_mapsyms()
    collect_exports()
    # Headers first so macro sizes/transfer info (e.g. fetch in
    # h6280mac.h) are known when spacing literal pools in the .s files.
    files = ASM_HEADERS + ASM_FILES
    for name in files:
        path = os.path.join(SRC, name)
        if not os.path.isfile(path):
            print(f"skip missing {name}")
            continue
        convert_file(path)
        print(f"converted {name}")


if __name__ == "__main__":
    main()
