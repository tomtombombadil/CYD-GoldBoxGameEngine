#!/usr/bin/env python3
"""ac_check.py <playsim ACMAX output>: every ACROLL / ACDMG / ACHP line checked against the stored bytes.
A roll's modifiers = the attacker's to-hit byte - 40 + the fight's own (Bless, prayer, range ... - noted, not a fault);
needed = the target's AC byte - 40 (front, or rear from behind; a missile's range, Shield etc. noted); a hit = a natural
20, or not a 1 and roll + modifiers >= needed (a miss that should hit: Displacement / Mirror Image / blinking - noted);
hit points lost = the damage rolled (less when the target had fewer). Anything a byte would wrap to - a to-hit byte over
127, an AC byte outside 0 - 255, a needed number past what the AC allows - is a FAULT."""
import re, sys
faults = notes = rolls = 0
def fault(m):
    global faults; faults += 1; print("  FAULT", m)
def note(m):
    global notes; notes += 1
    if notes <= 12: print("  note", m)
for line in open(sys.argv[1], errors="replace"):
    m = re.search(r"ACROLL (BY|AT) round (\d+): (\d+) -> (\d+) hitbyte (-?\d+) acbyte (\d+) rear (\d+) \| nat (-?\d+) mod (-?\d+) need (-?\d+) -> (\w+)(.*)", line)
    if m:
        rolls += 1
        side, rnd, a, t, hb, ac, rear, nat, mod, need, res, tags = m.groups()
        hb, ac, rear, nat, mod, need = map(int, (hb, ac, rear, nat, mod, need))
        if hb < 0 or hb > 127: fault(f"to-hit byte {hb} (wrapped): {line.strip()}")
        if not 0 <= ac <= 255: fault(f"AC byte {ac}: {line.strip()}")
        if mod != hb - 40: note(f"modifiers {mod} vs byte {hb - 40} ({mod - hb + 40:+d} the fight's): {line.strip()}")
        if need not in (ac - 40, rear - 40): note(f"needed {need} vs AC {ac - 40} / rear {rear - 40}: {line.strip()}")
        if need < -60 or need > 127: fault(f"needed {need} out of range: {line.strip()}")
        should = nat == 20 or (nat != 1 and nat + mod >= need)
        if should != (res == "hit"):
            (note if should else fault)(f"{'hit expected' if should else 'MISS expected'}: {line.strip()}")
        continue
    m = re.search(r"ACHP (\d+) -> (\d+): hit points (-?\d+) -> (-?\d+) \(lost (-?\d+), the rolls (-?\d+)\)", line)
    if m:
        a, t, before, after, lost, sumr = map(int, m.groups())
        if lost != min(sumr, before) and not (after <= 0 and lost >= before):
            note(f"hit points lost {lost}, damage rolled {sumr} (before {before}): {line.strip()}")
        if lost < 0: fault(f"hit points went UP from a blow: {line.strip()}")
print(f"  {rolls} rolls checked: {faults} faults, {notes} notes")
