#!/usr/bin/env python3
# Match one game's GAME.OVR overlays to another's (Gateway's program is Curse's
# one step on) and show where the code differs, so a check that takes its
# expected values from the older game's code knows which routines it may trust.
#
#   ovrmatch.py <imgA> <ovrA> <imgB> <ovrB> [--anchor TEXT ...] [--diff N]
#
# img = the unpacked program (tools/unpack), ovr = its GAME.OVR. Each overlay
# is disassembled straight through (capstone, 16-bit), each instruction made a
# token: mnemonic + operands with values of 0x100 and up written N, jump /
# call targets T (addresses move between builds; small constants are rules). B's overlays get A's most
# alike one (difflib on the tokens). --anchor lists only B's overlays holding
# that text (a Pascal string in the overlay); --diff N prints overlay N's
# (B's index in the list) differing stretches with both file offsets;
# --routines splits each overlay at its procedures' `push bp; mov bp, sp` and
# gives each of B's the most alike of A's ("same" = the same instructions),
# --show adds the differing instructions.
# Needs capstone (a venv: python -m pip install capstone). Nothing of a game
# is written out - offsets and instructions only, for the reader.
import difflib, re, struct, sys
from capstone import Cs, CS_ARCH_X86, CS_MODE_16

def overlays(img):
    out = []
    for seg in range(0, len(img) // 16):
        s = seg * 16
        if img[s:s + 2] != b'\xcd\x3f' or img[s + 0x20:s + 0x22] != b'\xcd\x3f':
            continue
        fo = struct.unpack_from('<I', img, s + 4)[0]
        size = struct.unpack_from('<H', img, s + 8)[0]
        out.append((seg, fo, size))
    return out

md = Cs(CS_ARCH_X86, CS_MODE_16)
NUM = re.compile(r'0x[0-9a-f]+|\b\d+\b')

def norm(mn, op):
    if mn in ('lcall', 'ljmp', 'call', 'jmp') or mn.startswith('j') or mn.startswith('loop'):
        return 'T' if re.fullmatch(r'[0-9a-fx:, ]+', op) else NUM.sub('N', op)   # (targets move)
    op = re.sub(r'\[bp [-+] 0x[0-9a-f]+\]|\[bp [-+] \d+\]', '[bp+L]', op)  # (locals move too)
    op = NUM.sub(lambda m: m.group(0) if int(m.group(0), 0) < 0x100 else 'N', op)
    return op.replace('- N', '+ N')

def tokens(ovr, fo, size):
    code = ovr[fo:fo + size]
    toks, offs = [], []
    i = 0
    while i < len(code):
        got = False
        for ins in md.disasm(code[i:], fo + i):
            toks.append(ins.mnemonic + ' ' + norm(ins.mnemonic, ins.op_str))
            offs.append(ins.address)
            i = ins.address - fo + ins.size
            got = True
        if not got:
            toks.append('db')
            offs.append(fo + i)
            i += 1
    return toks, offs

def routines(ovr, fo, size):
    # (each `push bp; mov bp, sp` starts one - Turbo Pascal's procedures)
    code = ovr[fo:fo + size]
    starts = [m.start() for m in re.finditer(b'\x55\x89\xe5', code)]
    out = []
    for k, st in enumerate(starts):
        en = starts[k + 1] if k + 1 < len(starts) else len(code)
        t, o = tokens(ovr, fo + st, en - st)
        # (a stack check after the frame - Gateway's build has them, Curse's not)
        if len(t) > 3 and t[1] == 'mov bp, sp' and t[2].startswith('mov ax,') and t[3] == 'lcall T':
            del t[2:4], o[2:4]
        out.append((fo + st, t, o))
    return out

def routine_report(a_ovr, a, b_ovr, b, show):
    # B's routines each against A's most alike: the same, or how alike (and the
    # differing instructions when `show`)
    ar = routines(a_ovr, *a)
    for at_b, bt, bo in routines(b_ovr, *b):
        best, br = None, -1.0
        for at_a, t, o in ar:
            r = difflib.SequenceMatcher(None, t, bt, autojunk=False).ratio()
            if r > br:
                best, br = (at_a, t, o), r
        print('  B 0x%X (%d ins) ~ A 0x%X  %s' % (at_b, len(bt), best[0], 'same' if br == 1.0 else '%.3f' % br))
        if show and br < 1.0:
            sm = difflib.SequenceMatcher(None, best[1], bt, autojunk=False)
            for tag, i1, i2, j1, j2 in sm.get_opcodes():
                if tag == 'equal':
                    continue
                for q in range(i1, i2):
                    print('      A %05X  %s' % (best[2][q], best[1][q]))
                for q in range(j1, j2):
                    print('      B %05X  %s' % (bo[q], bt[q]))
                print('      --')

def main():
    a_img, a_ovr, b_img, b_ovr = (open(p, 'rb').read() for p in sys.argv[1:5])
    args = sys.argv[5:]
    anchors = [args[k + 1].encode() for k, v in enumerate(args) if v == '--anchor']
    diff = int(args[args.index('--diff') + 1]) if '--diff' in args else None
    A = [(s, fo, n) + tokens(a_ovr, fo, n) for s, fo, n in overlays(a_img)]
    B = [(s, fo, n) + tokens(b_ovr, fo, n) for s, fo, n in overlays(b_img)]
    for k, (s, fo, n, bt, bo) in enumerate(B):
        if anchors and not any(t in b_ovr[fo:fo + n] for t in anchors):
            continue
        best = max(range(len(A)), key=lambda j: difflib.SequenceMatcher(None, A[j][3], bt, autojunk=False).quick_ratio())
        sm = difflib.SequenceMatcher(None, A[best][3], bt, autojunk=False)
        print('B[%d] seg %04X file 0x%X size 0x%X ~ A seg %04X file 0x%X  same %.3f' %
              (k, s, fo, n, A[best][0], A[best][1], sm.ratio()))
        if '--routines' in args and (diff is None or diff == k):
            routine_report(a_ovr, A[best][1:3], b_ovr, (fo, n), '--show' in args)
        elif diff == k:
            at, ao = A[best][3], A[best][4]
            for tag, i1, i2, j1, j2 in sm.get_opcodes():
                if tag == 'equal':
                    continue
                print('  %s A 0x%X-0x%X  B 0x%X-0x%X' % (tag, ao[i1] if i1 < len(ao) else 0, ao[i2 - 1] if i2 else 0,
                                                        bo[j1] if j1 < len(bo) else 0, bo[j2 - 1] if j2 else 0))
                for t in at[i1:i2][:12]:
                    print('      A  ' + t)
                for t in bt[j1:j2][:12]:
                    print('      B  ' + t)

main()
