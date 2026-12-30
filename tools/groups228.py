"""v228: fifteen fighters are too much code for one fight program (each is about 11 KB), so an arena has several: the
fighters are in eight groups of one or two and there is a program for every two groups, up to four fighters each, which
covers every pair. Pairs that still leave too little memory get a program of their own (tools/build_windows.py --exact).
Noob's Dorfen, where the opponent is always Noob Saibot, needs one program per group.
The launcher picks the program from the two picks (launch/launch201.c l228_prog, launch/roster225.h group228)."""
GROUPS = (('robo1', 'robo2'), ('smoke', 'indian'), ('jax', 'kano'), ('sonya', 'sheeva'), ('lia', 'subzero'), ('shang', 'lao'), ('swat', 'liukang'), ('tusk',))
N = len(GROUPS)


def index(a, b):
    """the program (its place in programs()) that has both fighters"""
    x, y = sorted(next(i for i, g in enumerate(GROUPS) if f in g) for f in (a, b))
    if x == y: x, y = (x, x + 1) if x < N - 1 else (x - 1, x)
    return x * (2 * N - x - 1) // 2 + y - x - 1


def programs(noob=False, boss=None):
    if noob: return [g + ('noob',) for g in GROUPS]
    # v253: one per fighter, by his number (v244: one per group): 20 KB less code, a memory page more for the boss's pictures
    if boss: return [(f, boss) for f in 'kano sonya jax indian subzero swat lia robo1 robo2 lao tusk sheeva shang liukang smoke'.split()]
    return [GROUPS[a] + GROUPS[b] for a in range(N) for b in range(a + 1, N)]
