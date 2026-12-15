"""Host logic tests for the games and menus (native cc + ctypes, hub services stubbed; no firmware UI).

usage: python tests/test_games_host.py          (from games/; needs cc)

Sudoku : generator per level vs an independent Python solver (valid grid, clues = solution, unique solution,
         clue counts, easy/medium solvable by singles), chooser, input, mistakes, erase, notes + auto-clean,
         hints (limit, next cell), win -> per-level records + saved game dropped, resume (leave -> file -> 5),
         corrupted save rejected, error-marking option, reset hook.
Snake  : 5 maps (start row free, every free cell reachable with and without wrap), wall death, food never on a
         wall / the snake, stage mode (10 apples -> next map, length 3, faster, bonus), fixed map in free mode.
Memory : 3 sizes, every face exactly twice, match / miss / 800 ms close / combo score / win.
Race   : lanes, nitro, crash + shield + lives, fuel, coins, fairness invariant over a long fuzz (never 3+ lanes
         blocked on one line), a dodging bot survives.
Menus  : ui.c in the plain list style: every screen draws inside 0..240 x 18..320, rows above the soft keys,
         17 games / 8 in the puzzle list, D-pad + number navigation unchanged.
"""
import ctypes, os, random, subprocess, sys, tempfile
from collections import deque

HERE = os.path.dirname(os.path.abspath(__file__))
K = dict(UP=0x01, DOWN=0x02, LEFT=0x03, RIGHT=0x04, LSK=0x05, K0=0x07, K1=0x08, K2=0x09, K3=0x0A, K4=0x0B, K5=0x0C, K6=0x0D,
         K8=0x0F, K9=0x10, STAR=0x11, HASH=0x12, OK=0x16, RSK=0x17)
ok = fail = 0


def check(name, cond, info=""):
    global ok, fail
    if cond: ok += 1; print("PASS", name)
    else: fail += 1; print("FAIL", name, info)


def build(src, defs, out):
    out = os.path.join(tempfile.gettempdir(), f"{out}_{os.getpid()}.dylib")
    subprocess.check_call(["cc", "-shared", "-fPIC", "-O1", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function",
                           *defs, "-I", os.path.join(HERE, ".."), os.path.join(HERE, src), "-o", out])
    lib = ctypes.CDLL(out)
    for f in ("h_u", "h_app", "h_xfile"):
        if hasattr(lib, f): getattr(lib, f).restype = ctypes.c_void_p
    return lib


U8, U16, U32, I16 = ctypes.c_uint8, ctypes.c_uint16, ctypes.c_uint32, ctypes.c_int16


class Sudoku(ctypes.Structure):
    _fields_ = [("g", U8 * 81), ("sol", U8 * 81), ("notes", U16 * 81), ("cx", U8), ("cy", U8), ("level", U8), ("state", U8),
                ("nmode", U8), ("hints", U8), ("mistakes", U8), ("msg", U8), ("sel", U8), ("has_save", U8), ("pad", U8 * 2),
                ("best", U32 * 4), ("wins", U16 * 4)]


class Snake(ctypes.Structure):
    _fields_ = [("x", U8 * 256), ("y", U8 * 256), ("len", U16)] + [(n, U8) for n in
                ("dir", "ndir", "qdir", "fx", "fy", "wait", "speed", "level", "grow_pend", "bx", "by", "b_ticks", "eaten",
                 "map", "stage", "stage_eaten", "banner")]


class Memory(ctypes.Structure):
    _fields_ = [("card", U8 * 30), ("st", U8 * 30)] + [(n, U8) for n in
                ("cols", "rows", "n", "cx", "cy", "first", "second", "wait", "left", "level", "state", "combo")] + \
               [("moves", U16), ("misses", U16)]


class Race(ctypes.Structure):
    _fields_ = [("oy", I16 * 8), ("ol", U8 * 8), ("ot", U8 * 8)] + [(n, U8) for n in
                ("lane", "lives", "inv", "nitro", "boost", "speed", "gap", "units", "stage", "crash")] + \
               [("scroll", U16), ("dist", U16), ("coins", U16), ("fuel_ticks", U16)]


# ======================================================= Sudoku
def py_valid(sol):
    for u in range(9):
        if sorted(sol[u * 9:u * 9 + 9]) != list(range(1, 10)): return False
        if sorted(sol[u::9]) != list(range(1, 10)): return False
        b = (u // 3) * 27 + (u % 3) * 3
        if sorted(sol[b + r * 9 + c] for r in range(3) for c in range(3)) != list(range(1, 10)): return False
    return True


def py_count(g, limit=2):
    """independent backtracking counter (MRV)"""
    g = list(g); n = [0]
    def cand(i):
        r, c, b = i // 9, i % 9, (i // 27) * 27 + (i % 9 // 3) * 3
        used = {g[r * 9 + k] for k in range(9)} | {g[k * 9 + c] for k in range(9)} | {g[b + k // 3 * 9 + k % 3] for k in range(9)}
        return [v for v in range(1, 10) if v not in used]
    def rec():
        best = None
        for i in range(81):
            if not g[i]:
                cs = cand(i)
                if best is None or len(cs) < len(best[1]): best = (i, cs)
                if not cs: return
        if best is None: n[0] += 1; return
        for v in best[1]:
            g[best[0]] = v; rec(); g[best[0]] = 0
            if n[0] >= limit: return
    rec(); return n[0]


S = build("host_games.c", ["-DGAME=1"], "libsudoku")
su = lambda: Sudoku.from_address(S.h_u())
MIN = [40, 32, 27, 22]
avg = []
for lvl in range(4):
    good = True; clues = []
    for seed in range(5):
        S.h_reset(); S.h_seed(1000 + 97 * seed + lvl); S.h_gen(lvl); s = su()
        sol = list(s.sol); puz = [v & 15 for v in s.g]; clues.append(sum(1 for v in puz if v))
        given_ok = all((s.g[i] & 0x10) == (0x10 if puz[i] else 0) and (not puz[i] or puz[i] == sol[i]) for i in range(81))
        if not (py_valid(sol) and given_ok and py_count(puz) == 1 and clues[-1] >= MIN[lvl]): good = False; break
        if lvl < 2:
            g = (U8 * 81)(*puz)
            if not S.h_logic(g, lvl) or list(g) != sol: good = False; break
    avg.append(sum(clues) / len(clues))
    check(f"SU-G{lvl} level {lvl}: 5 boards valid, clues = solution, UNIQUE (Python solver), >= {MIN[lvl]} clues"
          + (", singles-solvable" if lvl < 2 else ""), good, clues)
check("SU-G4 difficulty order: average clues easy > medium > hard > expert", avg[0] > avg[1] > avg[2] > avg[3], avg)
check("SU-G5 expert near the minimum (< 27 clues on average)", avg[3] < 27, avg)

S.h_init(); s = su()
check("SU-C1 init -> level chooser, no saved game", s.state == 0 and s.has_save == 0)
S.h_key(K["DOWN"]); S.h_key(K["DOWN"])
check("SU-C2 chooser arrows move the selection", s.sel == 2)
S.h_key(K["K1"])
check("SU-C3 key 1 -> easy game, cursor centre, 3 hints, 0 mistakes, clock 0", s.state == 1 and s.level == 0 and (s.cx, s.cy) == (4, 4)
      and s.hints == 3 and s.mistakes == 0 and S.h_secs() == 0)

def goto(i):
    s = su()
    while s.cy != i // 9: S.h_key(K["DOWN"])
    while s.cx != i % 9: S.h_key(K["RIGHT"])

s = su(); empty = [i for i in range(81) if not s.g[i]]; given = [i for i in range(81) if s.g[i] & 0x10]
e = empty[0]; right = s.sol[e]; wrong = right % 9 + 1
goto(e); S.h_key(K["K1"] + wrong - 1)
check("SU-I1 wrong digit entered, mistakes 1", s.g[e] == wrong and s.mistakes == 1)
S.h_key(K["K1"] + wrong - 1)
check("SU-I2 same digit again erases", s.g[e] == 0)
S.h_key(K["K1"] + right - 1); S.h_key(K["K0"])
check("SU-I3 0 clears a cell", s.g[e] == 0 and s.mistakes == 1)
goto(given[0]); before = s.g[given[0]]; S.h_key(K["K1"] + (before & 15) % 9)
check("SU-I4 given cell unchanged, message 'fixed'", s.g[given[0]] == before and s.msg == 1)
S.h_key(K["UP"])
check("SU-I5 next key clears the message", s.msg == 0)
s.cx, s.cy = 0, 0; S.h_key(K["LEFT"]); S.h_key(K["UP"])
check("SU-I6 cursor wraps (0,0) left/up -> (8,8)", (s.cx, s.cy) == (8, 8))

goto(e); S.h_key(K["STAR"])
check("SU-N1 * -> note mode", s.nmode == 1)
for d in (1, 3, 5): S.h_key(K["K1"] + d - 1)
S.h_key(K["K1"] + 3 - 1)
check("SU-N2 note digits toggle (1,3,5 then 3 again -> 1,5)", s.notes[e] == (1 << 1) | (1 << 5) and s.g[e] == 0)
S.h_key(K["OK"])
check("SU-N3 OK toggles note mode off", s.nmode == 0)
r, c = e // 9, e % 9; peer = next(i for i in range(81) if i != e and not s.g[i] and (i // 9 == r or i % 9 == c))
s.notes[peer] = (1 << right) | (1 << 2); S.h_key(K["K1"] + right - 1)
check("SU-N4 placing a digit clears its own notes and that digit in peer notes", s.notes[e] == 0 and not (s.notes[peer] >> right) & 1
      and (s.notes[peer] >> 2) & 1 if right != 2 else s.notes[e] == 0)

S.h_init(); S.h_key(K["K3"]); s = su()
e = next(i for i in range(81) if not s.g[i]); goto(e); S.h_key(K["HASH"])
check("SU-H1 # on an empty cell -> solution, marked hinted, 2 hints left", s.g[e] == (s.sol[e] | 0x20) and s.hints == 2)
S.h_key(K["HASH"])
e2 = s.cy * 9 + s.cx
check("SU-H2 # on a solved cell -> next empty cell gets the hint", e2 != e and s.g[e2] == (s.sol[e2] | 0x20) and s.hints == 1)
S.h_key(K["HASH"]); S.h_key(K["HASH"])
check("SU-H3 after 3 hints -> 'no hints' message, nothing filled", s.hints == 0 and s.msg == 2)
S.h_key(K["K0"])
check("SU-H4 hinted cell is fixed", s.g[e2] & 0x20 and s.msg == 1)

S.h_init(); S.h_key(K["K2"]); s = su(); S.h_set_secs(321)
for i in range(81):
    if not s.g[i] & 0x30 and s.g[i] != s.sol[i]:
        goto(i); S.h_key(K["K1"] + s.sol[i] - 1)
sv = S.h_score()
check("SU-W1 all cells correct -> win (over, result 1)", S.h_over() and S.h_finished() == 1)
check("SU-W2 score = 200 + (1800-321)/6 - 20*mistakes", sv == 200 + (1800 - 321) // 6 - 20 * s.mistakes, (sv, s.mistakes))
n = U32(); p = S.h_xfile(7, ord("s"), ctypes.byref(n)); st = (U8 * n.value).from_address(p) if p else None
check("SU-W3 per-level record file g07s: medium best 321 s, 1 win", st is not None and int.from_bytes(bytes(st[4:8]), "little") == 321
      and int.from_bytes(bytes(st[18:20]), "little") == 1)

def rfile():
    n = U32(); p = S.h_xfile(7, ord("r"), ctypes.byref(n))
    return bytes((U8 * n.value).from_address(p)) if p else None
check("SU-W4 saved game dropped after the win (state 0)", rfile() is not None and rfile()[327] == 0)

S.h_init(); S.h_key(K["K4"]); s = su(); S.h_set_secs(77)
e = next(i for i in range(81) if not s.g[i]); goto(e); S.h_key(K["K1"] + s.sol[e] % 9); S.h_key(K["STAR"])
e3 = next(i for i in range(81) if not s.g[i]); goto(e3); S.h_key(K["K7"] if "K7" in K else 0x0E); S.h_key(K["HASH"])
snap = (bytes(s.g), bytes(s.sol), bytes(s.notes), s.cx, s.cy, s.level, s.hints, s.mistakes, s.nmode)
S.h_leave()
check("SU-R1 leave during a game -> g07r written (state 1)", rfile() is not None and rfile()[327] == 1 and len(rfile()) == S.h_save_size())
S.h_init_keep(); s = su()
check("SU-R2 next start: chooser offers resume", s.state == 0 and s.has_save == 1)
S.h_key(K["K5"])
check("SU-R3 key 5 restores board, notes, cursor, level, hints, mistakes, note mode and clock",
      (bytes(s.g), bytes(s.sol), bytes(s.notes), s.cx, s.cy, s.level, s.hints, s.mistakes, s.nmode) == snap and S.h_secs() == 77)
S.h_init_keep(); s = su(); S.h_key(K["K1"])
check("SU-R4 chooser 1-4 with a saved game still starts a new game", s.state == 1 and s.level == 0)
S.h_init_keep()
n = U32(); p = S.h_xfile(7, ord("r"), ctypes.byref(n)); raw = (U8 * n.value).from_address(p)
gi = next(i for i in range(81) if raw[i] & 0x10); raw[gi] = ((raw[gi] & 15) % 9 + 1) | 0x10
S.h_init_keep(); s = su()
check("SU-R5 corrupted save (clue != solution) rejected", s.has_save == 0)
S.h_set_opt(7, 0); S.h_init_keep(); s = su(); nrows = 6 if s.has_save else 5
S.h_key(K["K0"])
check("SU-O1 chooser 0 toggles error marking (opt bit, record saved)", S.h_get_opt(7) & 1 and S.h_saves() >= 1 and s.state == 0)
S.h_greset(); s = su()
n = U32(); p = S.h_xfile(7, ord("s"), ctypes.byref(n))
check("SU-X1 reset hook: per-level records zeroed, saved game dropped", p and not any(bytes((U8 * n.value).from_address(p)))
      and rfile()[327] == 0 and s.has_save == 0)
check("SU-X2 sudoku game definition: turn-based, wins, leave + reset hooks", S.h_tick() == 0 and S.h_flags() == 2)

# ======================================================= Snake
N = build("host_games.c", ["-DGAME=2"], "libsnake")
sn = lambda: Snake.from_address(N.h_u())
MAPS = 5
for m in range(MAPS):
    wall = [[N.h_wall(m, x, y) for x in range(16)] for y in range(16)]
    start_free = all(not wall[8][x] for x in range(4, 16))
    free = [(x, y) for y in range(16) for x in range(16) if not wall[y][x]]
    for wrap in (0, 1):
        seen = {(8, 8)}; q = deque([(8, 8)])
        while q:
            x, y = q.popleft()
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if wrap: nx, ny = nx % 16, ny % 16
                elif not (0 <= nx < 16 and 0 <= ny < 16): continue
                if not wall[ny][nx] and (nx, ny) not in seen: seen.add((nx, ny)); q.append((nx, ny))
        check(f"SN-M{m} map {m} wrap={wrap}: start row free, all {len(free)} free cells reachable, >= 200 free",
              start_free and len(seen) == len(free) and len(free) >= 200)
check("SN-M5 map 0 is empty, maps 1-4 have walls", sum(N.h_wall(0, x, y) for x in range(16) for y in range(16)) == 0 and
      all(sum(N.h_wall(m, x, y) for x in range(16) for y in range(16)) > 0 for m in range(1, MAPS)))
bad = 0
for seed in range(60):
    m = seed % MAPS
    N.h_reset(); N.h_set_opt(0, m << 4); N.h_seed(seed * 7919 + 1); N.h_init_keep(); s = sn()
    for _ in range(30):
        if N.h_wall(m, s.fx, s.fy) or any((s.x[i], s.y[i]) == (s.fx, s.fy) for i in range(s.len)): bad += 1
        s.fx, s.fy = s.x[0] + 1 if s.x[0] < 15 else 0, s.y[0]                  # eat: food just ahead
        if N.h_wall(m, s.fx, s.fy): break
        s.dir = s.ndir = 1; s.wait = 200; N.h_step()
        if N.h_over(): break
check("SN-F1 food never on a wall or on the snake (60 games x 30 apples, all maps)", bad == 0, bad)
N.h_reset(); N.h_set_opt(0, 4 << 4 | 4); N.h_init_keep(); s = sn()
check("SN-W1 free mode keeps the chosen map (maze)", s.map == 4 and s.stage == 1)
s.x[0], s.y[0] = 5, 2; s.dir = s.ndir = 0; s.wait = 200; N.h_step()
check("SN-W2 moving into a map wall -> game over", N.h_over() and N.h_finished() == 0)
N.h_reset(); N.h_set_opt(0, 0x80); N.h_init_keep(); s = sn(); sp0 = s.speed
check("SN-S1 stage mode starts on the open field, stage 1, banner", s.map == 0 and s.stage == 1 and s.banner > 0)
for k in range(10):
    s.fx, s.fy = (s.x[0] + 1) % 16, s.y[0]; s.dir = s.ndir = 1; s.wait = 200; N.h_step()
check("SN-S2 10 apples -> stage 2, map 1, length 3 at the start, faster, +100 bonus", s.stage == 2 and s.map == 1 and s.len == 3
      and (s.x[0], s.y[0]) == (8, 8) and s.speed == sp0 - 1 and N.h_score() == 10 * 10 + 100 and s.level == 2, (s.stage, s.map, N.h_score()))
for st in range(3, 8):
    for k in range(10):
        s.fx, s.fy = (s.x[0] + 1) % 16, s.y[0]; s.dir = s.ndir = 1; s.wait = 200; N.h_step()
    if s.map != 1 + (st - 2) % 4: break
check("SN-S3 stages cycle the 4 maps (3..7 -> maps 2,3,4,1,2)", s.map == 1 + (7 - 2) % 4 and not N.h_over(), s.map)
N.h_init(); s = sn(); s.dir = s.ndir = 1; s.x[0] = 15; s.wait = 200; N.h_step()
check("SN-E1 open screen edges wrap (x 15 -> 0)", s.x[0] == 0 and not N.h_over())

# ======================================================= Memory
M = build("host_games.c", ["-DGAME=3"], "libmemory")
me = lambda: Memory.from_address(M.h_u())
M.h_init(); m = me()
check("ME-C1 init -> size chooser", m.state == 0)
okd = True
for lvl, (c, r) in enumerate(((4, 4), (5, 4), (6, 5))):
    M.h_init(); M.h_key(K["K1"] + lvl); m = me()
    faces = list(m.card[:m.n])
    okd &= m.state == 1 and (m.cols, m.rows, m.n) == (c, r, c * r) and all(faces.count(f) == 2 for f in set(faces)) and m.left == c * r // 2
check("ME-D1 sizes 4x4 / 5x4 / 6x5, every face exactly twice", okd)

def at(i):
    m = me()
    while m.cy != i // m.cols: M.h_key(K["DOWN"])
    while m.cx != i % m.cols: M.h_key(K["RIGHT"])
    M.h_key(K["OK"])

M.h_init(); M.h_key(K["K1"]); m = me(); faces = list(m.card[:16])
a0 = 0; b0 = faces.index(faces[0], 1); c0 = next(i for i in range(16) if faces[i] != faces[0])
at(a0); at(c0)
check("ME-P1 two different cards -> stay open, miss counted, 800 ms close timer", m.st[a0] == 1 and m.st[c0] == 1 and m.wait == 1
      and m.misses == 1 and M.h_kick_last() == 800)
M.h_step()
check("ME-P2 timer -> both cards hidden again", m.st[a0] == 0 and m.st[c0] == 0 and m.first == 255)
at(a0); at(c0); at(a0)
check("ME-P3 a key during the wait closes the pair first, then turns the card", m.st[c0] == 0 and m.st[a0] == 1 and m.first == a0)
at(a0)
check("ME-P4 turning an open card again does nothing", m.st[a0] == 1 and m.moves == 2)
sc = M.h_score(); at(b0)
check("ME-P5 matching pair -> matched, +50", m.st[a0] == 2 and m.st[b0] == 2 and M.h_score() == sc + 50 and m.left == 7)
done = {a0, b0}
pairs = {}
for i, f in enumerate(faces): pairs.setdefault(f, []).append(i)
combo_scores = []
for f, (x, y) in pairs.items():
    if x in done: continue
    s0 = M.h_score(); at(x); at(y); combo_scores.append(M.h_score() - s0)
check("ME-P6 consecutive pairs: combo bonus 60, 70, 80 ...", combo_scores[:3] == [60, 70, 80], combo_scores)
check("ME-W1 all pairs -> win, state 2", M.h_over() and M.h_finished() == 1 and m.state == 2)

# ======================================================= Race
R = build("host_games.c", ["-DGAME=4"], "librace")
ra = lambda: Race.from_address(R.h_u())
OH = {1: 38, 2: 56, 3: 18, 4: 18}

def max_blocked(r):
    obs = [(r.oy[i], r.oy[i] + OH[r.ot[i]], r.ol[i]) for i in range(8) if r.ot[i] in (1, 2)]
    best = 0
    for y0, _, _ in obs:
        for yy in (y0, y0 + 1):
            best = max(best, len({l for a, b, l in obs if a <= yy < b}))
    return best

R.h_init(); r = ra()
check("RA-I1 start: lane 1, 3 lives, 3 nitro, full tank", (r.lane, r.lives, r.nitro, r.fuel_ticks) == (1, 3, 3, 1000))
for _ in range(5): R.h_key(K["LEFT"])
lo = r.lane
for _ in range(5): R.h_key(K["RIGHT"])
check("RA-L1 lanes clamp 0..3", lo == 0 and r.lane == 3)
R.h_key(K["K5"])
check("RA-N1 5 -> nitro (2 left, boost on)", r.nitro == 2 and r.boost == 100)
R.h_key(K["K5"])
check("RA-N2 no second nitro while boosting", r.nitro == 2)
worst, steps, crashes = 0, 0, 0
for seed in range(12):
    R.h_init(); R.h_seed(seed * 1013 + 7); r = ra()
    for t in range(2500):
        r.fuel_ticks = 1000                                   # fuel is tested separately
        R.h_step(); steps += 1
        if R.h_over(): break
        worst = max(worst, max_blocked(r))
check(f"RA-F1 fairness: never 3+ lanes blocked on one line ({steps} steps, 12 games)", worst <= 2, worst)
for seed in range(6):                                         # dodging bot: picks a lane free around the car
    R.h_init(); R.h_seed(seed * 31 + 5); r = ra()
    for t in range(3000):
        r.fuel_ticks = 1000
        CY = 282 - 46 - 54
        def blocked(l):
            return any(r.ot[i] in (1, 2) and r.ol[i] == l and r.oy[i] < CY + 38 + 4 and r.oy[i] + OH[r.ot[i]] > CY - 90 for i in range(8))
        if blocked(r.lane):
            free = [l for l in range(4) if not blocked(l)]
            if free:
                tgt = min(free, key=lambda l: abs(l - r.lane))
                while r.lane != tgt: R.h_key(K["LEFT"] if tgt < r.lane else K["RIGHT"])
        lives = r.lives; R.h_step()
        if r.lives < lives: crashes += 1
        if R.h_over(): break
check("RA-B1 dodging bot: 6 x 3000 steps without a crash (always an open lane)", crashes == 0, crashes)
R.h_init(); r = ra(); r.ot[0], r.ol[0], r.oy[0] = 1, r.lane, 182 - 10; R.h_step()
check("RA-C1 hit a car -> 2 lives, shield", r.lives == 2 and r.inv > 0 and r.ot[0] == 0)
r.ot[0], r.ol[0], r.oy[0] = 1, r.lane, 182 - 10; R.h_step()
check("RA-C2 shield: no second life lost", r.lives == 2)
r.inv = 0
for _ in range(2):
    r.inv = 0; r.ot[0], r.ol[0], r.oy[0] = 2, r.lane, 182 - 10; R.h_step()
check("RA-C3 third crash -> game over (loss)", R.h_over() and R.h_finished() == 0 and r.lives == 0)
R.h_init(); r = ra(); s0 = R.h_score(); r.ot[1], r.ol[1], r.oy[1] = 3, r.lane, 182 - 5; R.h_step()
check("RA-P1 coin: +25 (+1 per step)", R.h_score() == s0 + 25 + 1 and r.coins == 1)
r.fuel_ticks = 100; r.ot[1], r.ol[1], r.oy[1] = 4, r.lane, 182 - 5; R.h_step()
check("RA-P2 fuel can refills the tank", r.fuel_ticks == 1000)
r.fuel_ticks = 1; R.h_step()
check("RA-P3 empty tank -> game over", R.h_over() and R.h_finished() == 0)
R.h_init(); r = ra(); sp = r.speed
for _ in range(2000):
    r.fuel_ticks = 1000; r.lives = 3; r.inv = 100; R.h_step()
check("RA-S1 distance raises speed and stage", r.speed > sp and r.stage > 1, (r.speed, r.stage))

# ======================================================= Menus (ui.c, plain list style)
class Draw(ctypes.Structure):
    _fields_ = [("kind", ctypes.c_int), ("x", ctypes.c_int), ("y", ctypes.c_int), ("w", ctypes.c_int), ("h", ctypes.c_int)]

UI = build("host_ui.c", [], "libui")
UI.h_draw.restype = ctypes.POINTER(Draw)
# app_t field offsets (mirror of games.h struct app head)
APP = [("magic", U32), ("win", U32), ("fb", ctypes.c_void_p), ("stride", U32), ("bpp32", U8)] + [(n, U8) for n in
       ("screen", "cat", "sel", "game", "timer", "paused", "over", "kick", "clock", "utimer", "fx", "fxkind", "menu", "msel",
        "back", "confirm", "newrec", "active", "dy", "ssel")] + [(n, U32) for n in ("rng", "score", "moves", "secs")] + \
      [("rec0", U8 * 16)]                                       # rec[0]: magic, seq, game, ver, opt[2] (opt at +10)
class App(ctypes.Structure): _fields_ = APP
app = lambda: App.from_address(UI.h_app())

def draws():
    n = UI.h_render(); return [UI.h_draw(i).contents for i in range(n)]

def inside(ds):
    return all(0 <= d.x and d.x + d.w <= 240 and d.y >= 18 and d.y + d.h <= 320 for d in ds)

UI.h_reset(); a = app()
screens_ok, rows_ok = True, True
for scr, cat, extra in ((0, 0, None), (1, 0, None), (1, 1, None), (1, 2, None), (5, 0, None), (6, 0, None), (7, 0, None),
                        (3, 1, None), (4, 0, None), (2, 0, "menu"), (2, 0, "help"), (2, 0, "over")):
    UI.h_reset(); a = app(); a.screen, a.cat = scr, cat; a.game = 7
    if extra == "menu": a.menu = 1
    if extra == "help": a.menu = 2
    if extra == "over": a.over = 2
    ds = draws()
    screens_ok &= bool(ds) and inside(ds)
    if scr in (0, 1, 3, 4):
        rows_ok &= all(d.y + d.h <= 296 for d in ds if not (d.y >= 296))
check("UI-1 every menu / dialog screen draws inside the screen", screens_ok)
check("UI-2 list rows end above the soft-key bar (8 puzzle games fit)", rows_ok)
UI.h_reset(); a = app(); a.screen = 1; a.cat = 1; ds = draws()
sel_bars = [d for d in ds if d.kind == 1 and d.w == 240 and d.h in (26, 29)]
check("UI-3 puzzle list: 8 rows, one full-width highlight bar", len([d for d in ds if d.kind == 3 and d.x == 212]) == 8 and len(sel_bars) == 1,
      len(sel_bars))
check("UI-4 no icons, no gradients: only flat fills/text (<= 60 draw calls on the list)", len(ds) <= 60, len(ds))
UI.h_reset(); a = app()
UI.h_key(K["DOWN"]); UI.h_key(K["OK"])
check("UI-N1 home: down + OK -> puzzle list", a.screen == 1 and a.cat == 1)
UI.h_key(K["K8"] - 0 if False else 0x0F)  # 8 = down in lists
UI.h_key(K["UP"]); UI.h_key(K["UP"])
sel = a.sel
check("UI-N2 list wraps with arrows (8 items)", sel == 7, sel)
UI.h_key(K["K1"] + 6)                                          # 7 -> quick start of the 7th puzzle game (2/8 = navigation)
check("UI-N3 digit 7 = quick start of the 7th puzzle game", UI.h_started() == 10 and a.screen == 2)
UI.h_reset(); a = app(); a.screen = 1; a.cat = 0; UI.h_key(K["K0"])
check("UI-N4 snake settings: 0 on snake row, 6 rows, map cycles", a.screen == 4)
UI.h_key(K["DOWN"]); UI.h_key(K["DOWN"]); UI.h_key(K["DOWN"]); UI.h_key(K["RIGHT"])
o = a.rec0[10]; UI.h_key(K["LEFT"]); o2 = a.rec0[10]; UI.h_key(K["DOWN"]); UI.h_key(K["OK"])
check("UI-N5 settings: map row right -> map 1 (opt bits 4-6), left -> back to 0; stage row OK -> bit 7",
      (o >> 4) & 7 == 1 and (o2 >> 4) & 7 == 0 and a.rec0[10] & 0x80, (o, o2, a.rec0[10]))
UI.h_reset(); a = app(); a.screen = 1; a.cat = 0; UI.h_key(K["OK"])
check("UI-N6 OK -> game card", a.screen == 5 and a.game == 0)
UI.h_key(K["HASH"]); UI.h_key(K["LSK"]); UI.h_key(K["RSK"])
check("UI-N7 card # -> stats, left soft key -> confirm, right -> back to stats", a.screen == 6)
UI.h_reset(); a = app(); a.screen = 2; a.game = 3; UI.h_key(K["RSK"])
check("UI-N8 in game right soft key -> pause menu on 'exit'", a.menu == 1 and a.msel == 3 and UI.h_paused() == 1)
UI.h_key(K["OK"])
check("UI-N9 pause 'exit' -> back to the game card", a.screen == 5)
UI.h_reset(); a = app(); r = UI.h_key(K["RSK"])
check("UI-N10 home right soft key -> close (return to the main menu)", r == 1)

print(f"\n{ok}/{ok + fail} passed")
sys.exit(1 if fail else 0)
