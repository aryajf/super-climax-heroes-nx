#!/usr/bin/env python3
"""What the harness's `sample SECONDS FILE` found: own time and time with callees, per function.

    samples.py FILE [rows] [-c NAME]   (-c: who calls NAME)
"""
import collections, subprocess, sys

args = sys.argv[1:]
who = args[args.index("-c") + 1] if "-c" in args else None
if who:
    i = args.index("-c")
    del args[i:i + 2]
rows = int(args[1]) if len(args) > 1 else 45
stacks = [l.rstrip("\n").split(";") for l in open(args[0]) if l.strip()]
names = sorted({n for s in stacks for n in s})
plain = dict(zip(names, subprocess.run(["c++filt"], input="\n".join(names), text=True, capture_output=True).stdout.split("\n")))
own, total, callers = collections.Counter(), collections.Counter(), collections.Counter()
for s in stacks:
    s = [s[0]] + s[2:] if len(s) > 2 and (s[1] == s[0] or s[1] in s[2:4]) else s  # (the link register, when stale)
    own[s[0]] += 1
    total.update(set(s))
    if who:
        for a, b in zip(s, s[1:]):
            if who in plain[a] and who not in plain[b]:
                callers[b] += 1
                break
n = len(stacks)
print(f"{n} samples")
if who:
    for f, c in callers.most_common(rows):
        print(f"{100*c/n:5.1f}%  {plain[f][:150]}")
else:
    print("-- own time")
    for f, c in own.most_common(rows):
        print(f"{100*c/n:5.1f}%  {100*total[f]/n:5.1f}% with callees  {plain[f][:140]}")
    print("-- with callees")
    for f, c in total.most_common(rows):
        print(f"{100*c/n:5.1f}%  {plain[f][:150]}")
