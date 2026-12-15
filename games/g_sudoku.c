/* Sudoku: generator with a unique solution and 4 real difficulty levels, pencil notes, highlighting,
 * optional error marking, limited hints, per-level records and a saved game in progress.
 *
 * Levels (clues are removed in random order while the solution stays unique):
 *   0 easy    >= 40 clues, solvable with naked singles only
 *   1 medium  >= 32 clues, solvable with naked + hidden singles
 *   2 hard    >= 27 clues, unique solution
 *   3 expert  >= 22 clues (as few as the order allows), unique solution
 * Keys: arrows move (2/4/6/8 are digits here), 1-9 digit (note mode: toggle the pencil mark), 0 clear,
 * * or OK note mode on/off, # hint (3 per game). Chooser: 1-4 level, 5 resume, 0 error marking on/off.
 * Files: ?:\Games\g07r.dat game in progress (saved when the game is left), g07s.dat per-level records. */
#include "games.h"

#define SU_GAME   7
#define SU_HINTED 0x20
#define SU_VAL(v) ((v) & 15)
#define C_SEL   RGB(255,225,120)
#define C_LINE  RGB(225,232,245)
#define C_SAME  RGB(200,230,200)

static const uint8_t k_min_clues[4] = { 40, 32, 27, 22 };
static const uint16_t k_base[4] = { 100, 200, 350, 500 };
static const char *const k_lvl[4] = { "קל", "בינוני", "קשה", "מומחה" };

typedef struct { sudoku_t s; uint32_t secs; } su_save_t;
typedef struct { uint32_t best[4]; uint16_t wins[4]; } su_stats_t;

static void cp(void *d, const void *src, uint32_t n) {           /* no memcpy in the cave */
    volatile uint8_t *o = (volatile uint8_t *)d; const uint8_t *p = (const uint8_t *)src;
    while (n--) *o++ = *p++;
}
static int box0(int i) { return (i / 27) * 27 + ((i % 9) / 3) * 3; }
static uint16_t su_free(const uint8_t *g, int i) {
    int r = i / 9, c = i % 9, b = box0(i); uint16_t m = 0;
    for (int k = 0; k < 9; k++) {
        uint8_t v1 = SU_VAL(g[r * 9 + k]), v2 = SU_VAL(g[k * 9 + c]), v3 = SU_VAL(g[b + (k / 3) * 9 + k % 3]);
        m |= (uint16_t)((1u << v1) | (1u << v2) | (1u << v3));
    }
    return (uint16_t)(~m & 0x3FE);
}
static int bits(uint16_t m) { int c = 0; for (; m; m &= (uint16_t)(m - 1)) c++; return c; }
static int low(uint16_t m) { int v = 1; while (!((m >> v) & 1)) v++; return v; }

/* Iterative backtracking with fewest-candidates cell choice. Counts solutions up to 'limit';
 * on reaching it, g holds the last solution found. rnd: try candidates in random order. */
int su_count(app_t *a, uint8_t *g, int limit, int rnd) {
    uint8_t cell[81]; uint16_t cand[81]; int d = 0, n = 0;
    for (;;) {
        int best = -1, bc = 10; uint16_t bm = 0;
        for (int i = 0; i < 81; i++) if (!g[i]) {
            uint16_t m = su_free(g, i); int c = bits(m);
            if (c < bc) { bc = c; best = i; bm = m; if (!c) break; }
        }
        if (best < 0) { if (++n >= limit) return n; }
        else if (bc) { cell[d] = (uint8_t)best; cand[d] = bm; d++; }
        for (;;) {                                                       /* advance / backtrack */
            if (!d) return n;
            int i = cell[d - 1];
            g[i] = 0;
            if (!cand[d - 1]) { d--; continue; }
            int pick = 0, cnt = bits(cand[d - 1]), v = 1;
            if (rnd) pick = (int)g_rnd(a, (uint32_t)cnt);
            for (;; v++) if ((cand[d - 1] >> v) & 1) { if (!pick) break; pick--; }
            cand[d - 1] &= (uint16_t)~(1u << v);
            g[i] = (uint8_t)v;
            break;
        }
    }
}

/* Logic grader: fills g with naked singles (and hidden singles if 'hidden'); 1 = solved without guessing. */
int su_logic(uint8_t *g, int hidden) {
    for (;;) {
        int prog = 0, empty = 0;
        for (int i = 0; i < 81; i++) if (!g[i]) {
            uint16_t m = su_free(g, i);
            if (!m) return 0;
            if (bits(m) == 1) { g[i] = (uint8_t)low(m); prog = 1; } else empty++;
        }
        if (!empty) return 1;
        if (hidden && !prog) {
            for (int u = 0; u < 27 && !prog; u++) {                    /* rows, columns, boxes */
                uint8_t at[10]; uint8_t cnt[10];
                for (int v = 1; v <= 9; v++) cnt[v] = 0;
                for (int k = 0; k < 9; k++) {
                    int i = u < 9 ? u * 9 + k : u < 18 ? k * 9 + (u - 9) : ((u - 18) / 3) * 27 + ((u - 18) % 3) * 3 + (k / 3) * 9 + k % 3;
                    if (g[i]) continue;
                    uint16_t m = su_free(g, i);
                    for (int v = 1; v <= 9; v++) if ((m >> v) & 1) { cnt[v]++; at[v] = (uint8_t)i; }
                }
                for (int v = 1; v <= 9; v++) if (cnt[v] == 1) { g[at[v]] = (uint8_t)v; prog = 1; break; }
            }
        }
        if (!prog) return 0;
    }
}

void su_generate(app_t *a, sudoku_t *s, int level) {
    uint8_t order[81], tmp[81]; int givens = 81;
    g_zero(s->sol, 81);
    su_count(a, s->sol, 1, 1);
    for (int i = 0; i < 81; i++) { s->g[i] = s->sol[i]; order[i] = (uint8_t)i; }
    for (int i = 80; i > 0; i--) { int j = (int)g_rnd(a, (uint32_t)i + 1); uint8_t t = order[i]; order[i] = order[j]; order[j] = t; }
    for (int k = 0; k < 81 && givens > k_min_clues[level]; k++) {
        int i = order[k]; uint8_t keep = s->g[i], ok;
        s->g[i] = 0;
        for (int j = 0; j < 81; j++) tmp[j] = s->g[j];
        ok = su_count(a, tmp, 2, 0) == 1;
        if (ok && level < 2) { for (int j = 0; j < 81; j++) tmp[j] = s->g[j]; ok = (uint8_t)su_logic(tmp, level); }
        if (!ok) s->g[i] = keep; else givens--;
    }
    for (int i = 0; i < 81; i++) { if (s->g[i]) s->g[i] |= SU_GIVEN; s->notes[i] = 0; }
}

static void load_stats(app_t *a, sudoku_t *s) {
    su_stats_t t;
    if (g_xload(a, SU_GAME, 's', &t, sizeof(t))) { for (int i = 0; i < 4; i++) { s->best[i] = t.best[i]; s->wins[i] = t.wins[i]; } }
}
static void save_stats(app_t *a, const sudoku_t *s) {
    su_stats_t t;
    for (int i = 0; i < 4; i++) { t.best[i] = s->best[i]; t.wins[i] = s->wins[i]; }
    g_xsave(a, SU_GAME, 's', &t, sizeof(t));
}
/* a saved game must be a real one: every clue equals the solution, the solution is a valid grid */
static int save_ok(const su_save_t *v) {
    const sudoku_t *s = &v->s;
    if (s->state != 1 || s->level > 3 || s->cx > 8 || s->cy > 8 || s->hints > SU_HINTS) return 0;
    for (int i = 0; i < 81; i++) {
        if (s->sol[i] < 1 || s->sol[i] > 9 || SU_VAL(s->g[i]) > 9 || (s->g[i] & 0xC0) || (s->notes[i] & ~0x3FEu)) return 0;
        if ((s->g[i] & SU_GIVEN) && SU_VAL(s->g[i]) != s->sol[i]) return 0;
        int r = i / 9, c = i % 9, b = box0(i);
        for (int k = 0; k < 9; k++) {
            int p1 = r * 9 + k, p2 = k * 9 + c, p3 = b + (k / 3) * 9 + k % 3;
            if ((p1 != i && s->sol[p1] == s->sol[i]) || (p2 != i && s->sol[p2] == s->sol[i]) || (p3 != i && s->sol[p3] == s->sol[i])) return 0;
        }
    }
    return 1;
}
static int load_save(app_t *a, su_save_t *v) { return g_xload(a, SU_GAME, 'r', v, sizeof(*v)) && save_ok(v); }

static void su_init(app_t *a) {
    sudoku_t *s = &a->u.su; su_save_t v;
    s->state = 0; s->sel = 0;
    load_stats(a, s);
    s->has_save = (uint8_t)load_save(a, &v);
}
static uint32_t su_score(app_t *a) {
    sudoku_t *s = &a->u.su;
    int sc = k_base[s->level] + (a->secs < 1800 ? (int)(1800 - a->secs) / 6 : 0) - 20 * s->mistakes - 50 * (SU_HINTS - s->hints);
    return (uint32_t)(sc < 10 ? 10 : sc);
}
static void start(app_t *a, int level) {
    sudoku_t *s = &a->u.su;
    su_generate(a, s, level);
    s->level = (uint8_t)level; s->state = 1; s->cx = s->cy = 4; s->nmode = 0; s->hints = SU_HINTS; s->mistakes = 0; s->msg = 0;
    a->secs = 0; a->score = 0;
}
static void resume(app_t *a) {
    sudoku_t *s = &a->u.su; su_save_t v; uint32_t best[4]; uint16_t wins[4];
    if (!load_save(a, &v)) { s->has_save = 0; return; }
    for (int i = 0; i < 4; i++) { best[i] = s->best[i]; wins[i] = s->wins[i]; }
    cp(s, &v.s, sizeof(*s));
    for (int i = 0; i < 4; i++) { s->best[i] = best[i]; s->wins[i] = wins[i]; }
    s->msg = 0; s->has_save = 1;
    a->secs = v.secs;
}
static void su_leave(app_t *a) {
    sudoku_t *s = &a->u.su;
    if (s->state != 1) return;
    su_save_t v; cp(&v.s, s, sizeof(*s)); v.secs = a->secs;
    g_xsave(a, SU_GAME, 'r', &v, sizeof(v));
}
static void drop_save(app_t *a) {
    su_save_t v; g_zero(&v, sizeof(v));                               /* state 0 = no game in progress */
    g_xsave(a, SU_GAME, 'r', &v, sizeof(v));
}
static void su_reset(app_t *a) {
    sudoku_t *s = &a->u.su;
    for (int i = 0; i < 4; i++) { s->best[i] = 0; s->wins[i] = 0; }
    save_stats(a, s);
    drop_save(a);
    s->has_save = 0;
}

static void peers_unnote(sudoku_t *s, int i, int v) {
    int r = i / 9, c = i % 9, b = box0(i);
    for (int k = 0; k < 9; k++) {
        s->notes[r * 9 + k] &= (uint16_t)~(1u << v); s->notes[k * 9 + c] &= (uint16_t)~(1u << v);
        s->notes[b + (k / 3) * 9 + k % 3] &= (uint16_t)~(1u << v);
    }
}
static void check_win(app_t *a) {
    sudoku_t *s = &a->u.su; int empty = 0, ok = 1;
    for (int j = 0; j < 81; j++) { if (!SU_VAL(s->g[j])) empty++; if (SU_VAL(s->g[j]) != s->sol[j]) ok = 0; }
    if (!ok) { a->score = (uint32_t)(81 - empty); return; }
    a->score = su_score(a);
    if (s->wins[s->level] < 0xFFFF) s->wins[s->level]++;
    if (a->secs && (!s->best[s->level] || a->secs < s->best[s->level])) s->best[s->level] = a->secs;
    s->state = 2;
    save_stats(a, s);
    drop_save(a);
    s->has_save = 0;
    g_finish(a, R_WIN);
}
static void put(app_t *a, int i, int v) {
    sudoku_t *s = &a->u.su;
    if (s->g[i] & (SU_GIVEN | SU_HINTED)) { s->msg = 1; return; }
    if (v && SU_VAL(s->g[i]) == v) v = 0;                               /* same digit again = erase */
    s->g[i] = (uint8_t)v;
    if (v) {
        s->notes[i] = 0;
        peers_unnote(s, i, v);
        if (v != s->sol[i] && s->mistakes < 255) s->mistakes++;
    }
    check_win(a);
}
static void hint(app_t *a) {
    sudoku_t *s = &a->u.su; int i = s->cy * 9 + s->cx;
    if (!s->hints) { s->msg = 2; return; }
    if ((s->g[i] & (SU_GIVEN | SU_HINTED)) || SU_VAL(s->g[i]) == s->sol[i]) {
        int k = 0;
        for (; k < 81; k++) { int j = (i + k) % 81; if (SU_VAL(s->g[j]) != s->sol[j]) { i = j; break; } }
        if (k == 81) return;
    }
    s->hints--;
    s->g[i] = (uint8_t)(s->sol[i] | SU_HINTED); s->notes[i] = 0;
    peers_unnote(s, i, s->sol[i]);
    s->cx = (uint8_t)(i % 9); s->cy = (uint8_t)(i / 9);
    check_win(a);
}
static void su_key(app_t *a, int k) {
    sudoku_t *s = &a->u.su;
    if (s->state == 0) {
        int n = s->has_save ? 6 : 5, pick = -1;                       /* rows: 4 levels, [resume], error marking */
        if (k == KEY_UP) s->sel = (uint8_t)((s->sel + n - 1) % n);
        else if (k == KEY_DOWN) s->sel = (uint8_t)((s->sel + 1) % n);
        else if (k >= KEY_1 && k <= KEY_4) pick = k - KEY_1;
        else if (k == KEY_5 && s->has_save) pick = 4;
        else if (k == KEY_0) pick = n - 1;
        else if (k == KEY_OK) pick = s->sel;
        if (pick < 0) return;
        if (pick < 4) start(a, pick);
        else if (pick == n - 1) { a->rec[SU_GAME].opt[0] ^= 1u; g_save(a); }
        else resume(a);
        return;
    }
    if (s->state != 1) return;
    s->msg = 0;
    int i = s->cy * 9 + s->cx;
    if (k == KEY_UP) s->cy = (uint8_t)((s->cy + 8) % 9);
    else if (k == KEY_DOWN) s->cy = (uint8_t)((s->cy + 1) % 9);
    else if (k == KEY_LEFT) s->cx = (uint8_t)((s->cx + 8) % 9);
    else if (k == KEY_RIGHT) s->cx = (uint8_t)((s->cx + 1) % 9);
    else if (k == KEY_STAR || k == KEY_OK) s->nmode ^= 1;
    else if (k == KEY_HASH) hint(a);
    else if (k == KEY_0) {
        if (s->g[i] & (SU_GIVEN | SU_HINTED)) s->msg = 1;
        else { s->g[i] = 0; s->notes[i] = 0; }
    } else if (k >= KEY_1 && k <= KEY_9) {
        int v = k - KEY_1 + 1;
        if (!s->nmode) put(a, i, v);
        else if (s->g[i] & (SU_GIVEN | SU_HINTED)) s->msg = 1;
        else if (!SU_VAL(s->g[i])) s->notes[i] ^= (uint16_t)(1u << v);
    }
}

static void su_draw_chooser(app_t *a) {
    sudoku_t *s = &a->u.su; int n = s->has_save ? 6 : 5;
    g_text(a, 8, 54, 224, 24, "בחר רמת קושי", RGB(60,80,140), 18, ALIGN_CENTER_VMID);
    for (int r = 0; r < n; r++) {
        int y = 80 + r * 34, on = r == s->sel;
        g_rrect(a, 10, y, 220, 30, on ? RGB(60,80,140) : RGB(214,220,234));
        uint16_t fg = on ? C_WHITE : RGB(30,40,70);
        g_num(a, 196, y, 30, 30, (uint32_t)(r < 4 ? r + 1 : r == 4 && s->has_save ? 5 : 0), on ? C_GOLD : RGB(90,100,130), 14, ALIGN_CENTER_VMID);
        if (r < 4) {
            g_text(a, 110, y, 84, 30, k_lvl[r], fg, 16, ALIGN_RIGHT_VMID);
            if (s->best[r]) {
                char t[12]; uint32_t v = s->best[r], m = v / 60; int p = 0;
                if (m >= 100) m = 99;
                t[p++] = (char)('0' + m / 10); t[p++] = (char)('0' + m % 10); t[p++] = ':';
                t[p++] = (char)('0' + (v % 60) / 10); t[p++] = (char)('0' + v % 10); t[p] = 0;
                g_text(a, 14, y, 56, 30, t, on ? C_GOLD : RGB(40,120,60), 14, ALIGN_LEFT_VMID);
            } else g_text(a, 14, y, 56, 30, "--:--", fg, 13, ALIGN_LEFT_VMID);
            g_num(a, 70, y, 36, 30, s->wins[r], fg, 13, ALIGN_CENTER_VMID);
        } else if (r == 4 && s->has_save) g_text(a, 14, y, 180, 30, "המשך משחק שמור", fg, 16, ALIGN_RIGHT_VMID);
        else g_text(a, 14, y, 180, 30, SU_MARK(a) ? "סימון שגיאות: פעיל" : "סימון שגיאות: כבוי", fg, 15, ALIGN_RIGHT_VMID);
    }
    g_text(a, 8, 286 - 14, 224, 14, "זמן שיא  |  ניצחונות  |  רמה", RGB(110,120,150), 11, ALIGN_CENTER_VMID);
}
static void su_draw(app_t *a) {
    sudoku_t *s = &a->u.su;
    if (s->state == 0) { su_draw_chooser(a); return; }
    int ci = s->cy * 9 + s->cx; uint8_t cur = SU_VAL(s->g[ci]);
    g_fill(a, 6, 54, 228, 228, RGB(40,40,60));
    for (int i = 0; i < 81; i++) {
        int x = i % 9, y = i / 9, px = 8 + x * 25 + x / 3, py = 56 + y * 25 + y / 3; uint8_t v = s->g[i], d = SU_VAL(v);
        uint16_t bg = i == ci ? (s->nmode ? RGB(255,200,160) : C_SEL) : (cur && d == cur) ? C_SAME :
                      (x == s->cx || y == s->cy || box0(i) == box0(ci)) ? C_LINE : C_WHITE;
        g_fill(a, px, py, 24, 24, bg);
        if (d) {
            int wrong = SU_MARK(a) && !(v & SU_GIVEN) && d != s->sol[i];
            uint16_t col = (v & SU_GIVEN) ? C_BLACK : wrong ? RGB(220,30,30) : (v & SU_HINTED) ? RGB(30,140,60) : RGB(30,80,200);
            g_num(a, px, py, 24, 24, d, col, (v & SU_GIVEN) ? 16 : 15, ALIGN_CENTER_VMID);
        } else if (s->notes[i]) {
            for (int n = 1; n <= 9; n++) if ((s->notes[i] >> n) & 1)
                g_num(a, px + ((n - 1) % 3) * 8, py + ((n - 1) / 3) * 8, 8, 8, (uint32_t)n,
                      n == cur ? RGB(200,60,0) : RGB(90,90,110), 9, ALIGN_CENTER_VMID);
        }
    }
    static const char *const msgs[3] = { 0, "תא קבוע - לא ניתן לשנות", "נגמרו הרמזים" };
    if (s->msg && s->msg < 3) g_text(a, 8, 283, 224, 13, msgs[s->msg], RGB(200,40,40), 12, ALIGN_CENTER_VMID);
    else {
        g_text(a, 160, 283, 72, 13, k_lvl[s->level], RGB(60,80,140), 12, ALIGN_RIGHT_VMID);
        g_text(a, 84, 283, 76, 13, s->nmode ? "עיפרון: פעיל" : "*: עיפרון", s->nmode ? RGB(200,90,0) : RGB(90,100,130), 12, ALIGN_CENTER_VMID);
        g_text(a, 30, 283, 52, 13, "רמזים #", RGB(90,100,130), 12, ALIGN_RIGHT_VMID);
        g_num(a, 8, 283, 20, 13, s->hints, RGB(30,140,60), 12, ALIGN_LEFT_VMID);
    }
}
const game_t game_sudoku = { "סודוקו", "4 רמות. חצים לתנועה, 1-9 מילוי, 0 מחיקה, * או אישור: מצב עיפרון (סימונים), # רמז (3 למשחק). "
    "מספרים זהים, שורה, עמודה וריבוע מודגשים. משחק שלא הסתיים נשמר. במסך הפתיחה 0: סימון שגיאות.",
    IC_SUDOKU, CAT_PUZZLE, 0, GF_WINS, RGB(236,238,244), RGB(60,80,140), su_init, su_key, 0, su_draw, su_leave, su_reset };
