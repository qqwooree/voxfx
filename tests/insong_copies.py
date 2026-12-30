#!/usr/bin/env python3
"""Do Insong's own melodies sound like known songs?

Compares them with the melodies of 909 songs (POP909, see insong_songs.py): the longest run of notes with the
same steps and the same rhythm. How much two different songs share by chance is measured the same way.

    InsongTest ideas 2000 ideas.txt
    insong_copies.py ideas.txt pieces.txt
"""
import collections, random, sys

def runs(path, field=2):
    out = []
    for line in open(path):
        part = line.rstrip("\n").split("|")
        if len(part) <= field: continue
        notes = sorted((float(a), int(c)) for a, b, c in (n.split()[:3] for n in part[field].split(";") if n.strip()))
        # step and time to the next note, in sixteenths
        out.append((part[0], [(b[1] - a[1], round((b[0] - a[0]) * 4)) for a, b in zip(notes, notes[1:])]))
    return out

def index(songs, n):
    where = collections.defaultdict(set)
    for name, r in songs:
        for i in range(len(r) - n + 1): where[tuple(r[i:i + n])].add(name)
    return where

def longest(r, indexes, own=None):
    best = 0
    for n, where in indexes.items():
        if any(where.get(tuple(r[i:i + n]), set()) - {own} for i in range(len(r) - n + 1)): best = max(best, n)
    return best

ideas, songs = runs(sys.argv[1]), runs(sys.argv[2])
indexes = {n: index(songs, n) for n in range(3, 25)}
random.seed(1)
some = [s for s in songs if len(s[1]) >= 12]
some = random.sample(some, min(1000, len(some)))
def show(what, values):
    c = collections.Counter(values); total = len(values)
    print(f"{what}: " + ", ".join(f"{k + 1} notes {100 * c[k] / total:.1f} %" for k in sorted(c)))
    return total
mine = [longest(r, indexes) for _, r in ideas]
show("longest passage shared with one of the songs", mine)
show("two different songs share", [longest(r[:20], indexes, name) for name, r in some])
sys.exit(1 if max(mine) + 1 >= 12 else 0)
