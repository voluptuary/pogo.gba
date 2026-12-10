import re, os

os.makedirs('harnesses/src/dynarec-hosttest', exist_ok=True)

# --- mnemonic macros -> strings ---
mn = {}
for line in open('a26/mnemonic.h'):
    m = re.match(r'#define\s+([A-Z_]+)\s+"([A-Z]+)"', line)
    if m:
        mn[m.group(1)] = m.group(2)

# --- addressing mode constants from cpu.h ---
modes = {}
for line in open('a26/cpu.h'):
    m = re.match(r'#define\s+(IMPLIED|ACCUMULATOR|IMMEDIATE|ZERO_PAGE|ZERO_PAGE_X|ZERO_PAGE_Y|ABSOLUTE|ABSOLUTE_X|ABSOLUTE_Y|ABS_INDIRECT|INDIRECT_X|INDIRECT_Y|RELATIVE|ASS_CODE)\s+(\d+)', line)
    if m:
        modes[m.group(1)] = int(m.group(2))
assert len(modes) == 14, modes

# --- lookup entries from table.c ---
tab = open('a26/table.c').read()
start = tab.index('struct lookup_tag lookup[] = {')
end = tab.index('};', start)
region = tab[start:end]
entries = re.findall(r'\{\s*([A-Z_][A-Z0-9_]*)\s*,\s*([A-Z_]+)\s*,', region)
assert len(entries) == 256, len(entries)

out = []
out.append('struct lookup_tag { const char *mnemonic; int addr_mode; };')
out.append('static const struct lookup_tag lookup[256] = {')
for name, mode in entries:
    s = mn.get(name, name)
    out.append(f'    {{"{s}", {modes[mode]}}},')
out.append('};')
m = re.search(r'int\s+clength\[\] = \{([^}]*)\}', tab)
nums = [x.strip() for x in m.group(1).split(',') if x.strip()]
out.append('static const int clength[] = {' + ', '.join(nums) + '};')
open('harnesses/src/dynarec-hosttest/lookup.inc', 'w').write('\n'.join(out) + '\n')
print('lookup.inc:', len(entries), 'entries,', len(nums), 'clength')

def strip_attrs(text):
    return re.sub(r'__attribute__\(\(.*?\)\)', '', text, flags=re.S)

dyn = open('a26/dynarec.c').read()

# dyn_clkc slice: comment + table
i0 = dyn.index('/* Per-opcode clkcount')
i1 = dyn.index('};', i0) + 2
clkc = dyn[i0:i1]

# emitter + translator slice
j0 = dyn.index('/* ---------------- emitter ---------------- */')
j1 = dyn.index('/* ---------------- dispatcher ---------------- */')
body = dyn[j0:j1]

trans = ('#define DYN_SLOT_SIZE 512\n#define DYN_SLOTS 128\n'
         'static unsigned int dyn_stats[12];\n'
         + clkc + '\n' + strip_attrs(body))
open('harnesses/src/dynarec-hosttest/translator.inc', 'w').write(trans)
print('translator.inc bytes:', len(trans))

cpu = open('a26/cpu.c').read()
# load_exec_operand slice (brace-matched)
k0 = cpu.index('ADDRESS __attribute__((noinline, section(".iwram"))) load_exec_operand')
k0 = cpu.index('load_exec_operand(ADDRESS address)', k0)
brace = cpu.index('{', k0)
depth = 0
k1 = brace
while True:
    c = cpu[k1]
    if c == '{':
        depth += 1
    elif c == '}':
        depth -= 1
        if depth == 0:
            break
    k1 += 1
loe = 'ADDRESS load_exec_operand(ADDRESS address)' + cpu[brace:k1+1]

# exec_slow_op slice: through switch close + function close
s0 = cpu.index('void exec_slow_op(BYTE b)')
sw = cpu.index('} /* switch */', s0)
s1 = cpu.index('}', sw + 10) + 1
slow = strip_attrs(cpu[s0:s1])
slow = re.sub(r'#define UNDOCUMENTED_CASE.*?undocumented_opcode\[b\]\(\);', 'undocumented_opcode[b]();', slow, flags=re.S)
open('harnesses/src/dynarec-hosttest/slowop.inc', 'w').write(loe + '\n\n' + slow)
print('slowop.inc bytes:', len(loe) + len(slow))
