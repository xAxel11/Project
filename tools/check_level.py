#!/usr/bin/env python3
"""Sanity-checks a level file against the rules the game actually enforces.

    python3 tools/check_level.py assets/levels/kestrel.txt
"""
import sys
from collections import deque

SOLID = set('# T=%+')          # blocks a walking body ('+' opens, handled below)
BLOCK_SIGHT = set('#C+%=')
GUARD_BLOCKED = set('#T=v%X')  # walls, furniture, glass, ducts, locked doors, gates
PLAYER_BLOCKED = set('#T=%')   # locked doors and glass stay shut in this check


def load(path):
    name, brief = '', ''
    section, mp, pr, guards = 0, [], [], []
    for raw in open(path):
        line = raw.rstrip('\n')
        t = line.strip()
        if t.startswith(';'):
            continue
        low = t.lower()
        if low == 'map:':
            section = 1; continue
        if low == 'props:':
            section = 2; continue
        if low == 'guards:':
            section = 3; continue
        if section == 0:
            if ':' in line:
                k, v = line.split(':', 1)
                if k.strip().lower() == 'name':
                    name = v.strip()
                elif k.strip().lower() == 'brief':
                    brief = v.strip()
        elif section == 1:
            mp.append(line)
        elif section == 2:
            pr.append(line)
        elif section == 3 and t:
            guards.append(t)
    while mp and not mp[-1].strip():
        mp.pop()
    while pr and not pr[-1].strip():
        pr.pop()
    w = max(len(r) for r in mp + pr)
    mp = [r.ljust(w) for r in mp]
    pr = [r.ljust(w) for r in pr] + [' ' * w] * (len(mp) - len(pr))
    # 'X' in the props layer replaces the terrain with a gate, as the loader does
    mp = [list(r) for r in mp]
    for y, row in enumerate(pr):
        for x, c in enumerate(row):
            if c == 'X':
                mp[y][x] = 'X'
    mp = [''.join(r) for r in mp]
    return name, brief, mp, pr, guards


def flood(mp, start, blocked):
    h, w = len(mp), len(mp[0])
    seen = {start}
    q = deque([start])
    while q:
        x, y = q.popleft()
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, ny = x + dx, y + dy
            if not (0 <= nx < w and 0 <= ny < h) or (nx, ny) in seen:
                continue
            if mp[ny][nx] in blocked or mp[ny][nx] == ' ':
                continue
            seen.add((nx, ny))
            q.append((nx, ny))
    return seen


def main(path):
    name, brief, mp, pr, guards = load(path)
    h, w = len(mp), len(mp[0])
    problems, notes = [], []
    notes.append('%s  (%dx%d)' % (name, w, h))
    if not brief:
        problems.append('no brief')

    found = {}
    for y in range(h):
        for x in range(w):
            c = pr[y][x]
            if c != ' ':
                found.setdefault(c, []).append((x, y))

    for need, what in (('@', 'player start'), ('X', 'exit'), ('$', 'the Ledger')):
        if need not in found:
            problems.append('missing %s (%s)' % (need, what))
    if problems:
        return report(problems, notes)

    start = found['@'][0]
    ledger = found['$'][0]
    exits = found['X']

    # props must not be buried inside geometry
    for ch, spots in found.items():
        for (x, y) in spots:
            if ch == 'X':
                continue
            if mp[y][x] in set('#T=%'):
                problems.append("prop '%s' at %d,%d sits inside '%s'" % (ch, x, y, mp[y][x]))

    # the mains only matters if it can reach water
    for (x, y) in found.get('P', []):
        if not any(mp[y + dy][x + dx] == 'w'
                   for dx in (-1, 0, 1) for dy in (-1, 0, 1)
                   if 0 <= x + dx < w and 0 <= y + dy < h):
            problems.append('mains panel at %d,%d touches no water' % (x, y))

    reach = flood(mp, start, PLAYER_BLOCKED)
    if ledger not in reach:
        problems.append('the Ledger is unreachable without breaking glass or picking locks')
    else:
        notes.append('Ledger reachable with no tools (the duct route works)')
    if not any(e in reach for e in exits):
        problems.append('no exit reachable from the start')
    else:
        notes.append('%d exit(s), %d reachable' % (len(exits), sum(1 for e in exits if e in reach)))

    for line in guards:
        head, _, tail = line.partition(':')
        bits = head.split()
        gname, gx, gy = bits[0], int(bits[-2]), int(bits[-1])
        route = []
        for hop in tail.split(';'):
            n = hop.split()
            if len(n) >= 2:
                route.append((int(n[0]), int(n[1])))
        spots = [(gx, gy)] + route
        for (x, y) in spots:
            if mp[y][x] in GUARD_BLOCKED or mp[y][x] == ' ':
                problems.append("%s cannot stand at %d,%d ('%s')" % (gname, x, y, mp[y][x]))
        walk = flood(mp, (gx, gy), GUARD_BLOCKED)
        for (x, y) in route:
            if (x, y) not in walk:
                problems.append('%s cannot walk from its post to waypoint %d,%d' % (gname, x, y))
        notes.append('%-9s %d waypoints, %d tiles of ground to work' % (gname, len(route), len(walk)))

    return report(problems, notes)


def report(problems, notes):
    for n in notes:
        print('  ' + n)
    if problems:
        print('\nFAIL')
        for p in problems:
            print('  ! ' + p)
        return 1
    print('\nOK')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else 'assets/levels/kestrel.txt'))
