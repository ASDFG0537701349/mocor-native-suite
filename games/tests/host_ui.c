/* Host build of ui.c (menus) for tests/test_games_host.py: hub services stubbed, every draw call recorded.
 * k_games = 17 entries with the real names / categories / flags order of hub.c (names only matter for drawing). */
#include "../ui.h"
#include "../ui.c"

typedef struct { int kind, x, y, w, h; } draw_t;
static draw_t g_draws[4096]; static int g_nd;
static int g_started = -1, g_abandon, g_resets = -100, g_paused = -1;
static void rec(int kind, int x, int y, int w, int h) { if (g_nd < 4096) { draw_t d = { kind, x, y + 0, w, h }; g_draws[g_nd++] = d; } }

static void dummy_draw(app_t *a) { (void)a; }
#define GSTUB(n, c, f) static const game_t n = { #n, "help", 0, c, 0, f, 0, 0, 0, 0, 0, dummy_draw, 0, 0 };
GSTUB(gs0, CAT_ACTION, 0) GSTUB(gs1, CAT_ACTION, 0) GSTUB(gs2, CAT_ACTION, 0) GSTUB(gs3, CAT_ACTION, 0)
GSTUB(gs4, CAT_PUZZLE, 0) GSTUB(gs5, CAT_PUZZLE, 0) GSTUB(gs6, CAT_PUZZLE, GF_WINS) GSTUB(gs7, CAT_PUZZLE, GF_WINS)
GSTUB(gs8, CAT_PUZZLE, GF_LOWER) GSTUB(gs9, CAT_PUZZLE, GF_LOWER) GSTUB(gs10, CAT_PUZZLE, 0) GSTUB(gs11, CAT_BOARD, GF_WINS)
GSTUB(gs12, CAT_BOARD, GF_WINS) GSTUB(gs13, CAT_BOARD, GF_WINS) GSTUB(gs14, CAT_BOARD, GF_WINS) GSTUB(gs15, CAT_PUZZLE, 0)
GSTUB(gs16, CAT_ACTION, 0)
const game_t *const k_games[N_GAMES] = { &gs0, &gs1, &gs2, &gs3, &gs4, &gs5, &gs6, &gs7, &gs8, &gs9, &gs10, &gs11, &gs12, &gs13,
                                         &gs14, &gs15, &gs16 };
static app_t g_app;

void g_zero(void *p, uint32_t n) { uint8_t *d = p; while (n--) *d++ = 0; }
void g_fill(app_t *a, int x, int y, int w, int h, uint16_t c) { (void)c; rec(1, x, y + a->dy, w, h); }
void g_text(app_t *a, int x, int y, int w, int h, const char *u8, uint16_t col, uint32_t font, uint32_t align) {
    (void)u8; (void)col; (void)font; (void)align; rec(2, x, y + a->dy, w, h);
}
void g_num(app_t *a, int x, int y, int w, int h, uint32_t v, uint16_t col, uint32_t font, uint32_t align) {
    (void)v; (void)col; (void)font; (void)align; rec(3, x, y + a->dy, w, h);
}
int g_is_ok(int k) { return k == KEY_OK || k == KEY_5; }
const char *sn_map_name(int m) { (void)m; return "map"; }
void hub_start(app_t *a, uint8_t gi) { a->game = gi; a->screen = SC_PLAY; a->over = 0; a->menu = 0; g_started = gi; }
void hub_abandon(app_t *a) { (void)a; g_abandon++; }
void hub_pause(app_t *a, int on) { a->paused = (uint8_t)on; g_paused = on; }
void hub_reset(app_t *a, int g) { (void)a; g_resets = g; }
void hub_save_rec(app_t *a, int g) { (void)a; (void)g; }
void hub_anim(app_t *a, int kind, int frames) { (void)a; (void)kind; (void)frames; }
uint32_t hub_cat_games(uint8_t cat, uint8_t *idx) {
    uint32_t n = 0;
    for (uint8_t i = 0; i < N_GAMES; i++) if (k_games[i]->cat == cat) { if (idx) idx[n] = i; n++; }
    return n;
}

app_t *h_app(void) { return &g_app; }
void h_reset(void) {
    g_zero(&g_app, sizeof g_app); g_nd = 0; g_started = -1; g_abandon = 0; g_resets = -100; g_paused = -1;
}
int h_render(void) { g_nd = 0; ui_render(&g_app); return g_nd; }
draw_t *h_draw(int i) { return &g_draws[i]; }
int h_key(int k) { return ui_key(&g_app, (uint8_t)k); }
int h_started(void) { return g_started; }
int h_resets(void) { return g_resets; }
int h_paused(void) { return g_paused; }
