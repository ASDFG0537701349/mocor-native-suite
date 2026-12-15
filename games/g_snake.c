/* Snake (real-time, maps + stage mode). 16x16 cells of 14 px.
 * Settings (rec[0].opt[0]): bits 0-1 speed, 2 blocking screen walls, 3 double growth, 4-6 map, 7 stage mode.
 * Stage mode: start on the open field, every SN_STAGE_APPLES apples -> next map (1..4, then again), snake back to
 * length 3 at the start position, one speed step faster, bonus 50 x stage. */
#include "games.h"

#define SN_STAGE_APPLES 10

/* maps: row y = 16 bits, bit (15 - x) = wall. Row 8, x 4..15 and the start cells are always free (asserted by the
 * host tests, together with: every free cell reachable from the start, with and without wrap-around). */
static const uint16_t k_maps[SN_MAPS][16] = {
    { 0 },                                                                     /* open field */
    { 0x0000, 0x700E, 0x4002, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x4002, 0x700E, 0x0000 }, /* corners */
    { 0, 0, 0x1008, 0x1008, 0x1008, 0x1008, 0, 0, 0, 0, 0x1008, 0x1008, 0x1008, 0x1008, 0, 0 }, /* pillars */
    { 0, 0, 0, 0, 0, 0xFE7F, 0, 0, 0, 0, 0, 0xFE7F, 0, 0, 0, 0 },              /* tunnels */
    { 0, 0x7E7E, 0, 0x1008, 0x13C8, 0x1008, 0, 0, 0, 0, 0x1008, 0x13C8, 0x1008, 0, 0x7E7E, 0 }, /* maze */
};
static const char *const k_map_name[SN_MAPS] = { "שדה פתוח", "פינות", "עמודים", "מנהרות", "מבוך" };
const char *sn_map_name(int m) { return k_map_name[(unsigned)m < SN_MAPS ? m : 0]; }

int sn_wall(const snake_t *s, int x, int y) { return (k_maps[s->map][y] >> (15 - x)) & 1; }

static int sn_busy(const snake_t *s, int x, int y) {
    if (sn_wall(s, x, y) || (x == s->fx && y == s->fy)) return 1;
    for (uint16_t i = 0; i < s->len; i++) if (s->x[i] == x && s->y[i] == y) return 1;
    return 0;
}
static int sn_free_cell(app_t *a, uint8_t *ox, uint8_t *oy) {
    snake_t *s = &a->u.sn;
    for (int t = 0; t < 200; t++) {
        uint8_t x = (uint8_t)g_rnd(a, 16), y = (uint8_t)g_rnd(a, 16);
        if (!sn_busy(s, x, y)) { *ox = x; *oy = y; return 1; }
    }
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++)          /* full scan: never on a wall or the snake */
        if (!sn_busy(s, x, y)) { *ox = (uint8_t)x; *oy = (uint8_t)y; return 1; }
    return 0;
}
static void sn_food(app_t *a) {
    snake_t *s = &a->u.sn;
    s->fx = s->fy = 0xFF;
    if (!sn_free_cell(a, &s->fx, &s->fy)) { s->fx = s->fy = 0xFF; }
}
static void sn_bonus_spawn(app_t *a) {
    snake_t *s = &a->u.sn;
    if (sn_free_cell(a, &s->bx, &s->by)) s->b_ticks = 180;
}
static void sn_place(snake_t *s) {
    s->len = 3; s->dir = s->ndir = D_RIGHT; s->qdir = 0; s->grow_pend = 0; s->b_ticks = 0;
    for (int i = 0; i < 3; i++) { s->x[i] = (uint8_t)(8 - i); s->y[i] = 8; }
}
static void sn_init(app_t *a) {
    static const uint8_t spd_tbl[4] = { 7, 10, 4, 2 };
    snake_t *s = &a->u.sn;
    s->speed = spd_tbl[SN_SPEED(a)];
    s->level = 1; s->eaten = 0;
    s->stage = 1; s->stage_eaten = 0;
    s->map = (uint8_t)(SN_STAGES(a) ? 0 : (SN_MAP(a) < SN_MAPS ? SN_MAP(a) : 0));
    s->banner = SN_STAGES(a) ? 40 : 0;
    sn_place(s);
    sn_food(a);
}
static void sn_key(app_t *a, int k) {
    snake_t *s = &a->u.sn; int d = g_dir(k);
    if (d == D_NONE) return;
    /* two quick turns inside one step (e.g. up then left): the second one is queued for the next step */
    if (s->ndir != s->dir) { if ((d ^ 2) != s->ndir && d != s->ndir) s->qdir = (uint8_t)(d + 1); }
    else if ((d ^ 2) != s->dir) s->ndir = (uint8_t)d;
}
static void sn_next_stage(app_t *a) {
    snake_t *s = &a->u.sn;
    uint8_t min_spd = (SN_SPEED(a) == 3) ? 1 : 2;
    s->stage++; s->stage_eaten = 0; s->level = s->stage;
    s->map = (uint8_t)(1 + (s->stage - 2) % (SN_MAPS - 1));
    if (s->speed > min_spd) s->speed--;
    a->score += 50u * s->stage;
    s->banner = 40;
    sn_place(s);
    sn_food(a);
}
static void sn_step(app_t *a) {
    snake_t *s = &a->u.sn;
    if (s->b_ticks > 0) s->b_ticks--;
    if (s->banner) s->banner--;
    if (++s->wait < s->speed) return;
    s->wait = 0; s->dir = s->ndir;
    if (s->qdir) { if (((s->qdir - 1) ^ 2) != s->dir) s->ndir = (uint8_t)(s->qdir - 1); s->qdir = 0; }
    int nx = (int)s->x[0] + (s->dir == D_RIGHT) - (s->dir == D_LEFT);
    int ny = (int)s->y[0] + (s->dir == D_DOWN) - (s->dir == D_UP);
    if (SN_WALLS(a)) {
        if (nx < 0 || nx >= 16 || ny < 0 || ny >= 16) { g_finish(a, 0); return; }
    } else {
        nx = (nx + 16) & 15; ny = (ny + 16) & 15;
    }
    if (sn_wall(s, nx, ny)) { g_finish(a, 0); return; }
    for (uint16_t i = 0; i + 1 < s->len; i++) if (s->x[i] == nx && s->y[i] == ny) { g_finish(a, 0); return; }
    int eat = (nx == s->fx && ny == s->fy);
    int eat_b = (s->b_ticks > 0 && nx == s->bx && ny == s->by);
    if (eat) s->grow_pend = (uint8_t)(s->grow_pend + (SN_GROW(a) ? 2 : 1));
    if (eat_b && s->grow_pend < 200) s->grow_pend++;
    if (s->grow_pend && s->len < 250) { s->len++; s->grow_pend--; }
    for (int i = (int)s->len - 1; i > 0; i--) { s->x[i] = s->x[i - 1]; s->y[i] = s->y[i - 1]; }
    s->x[0] = (uint8_t)nx; s->y[0] = (uint8_t)ny;
    if (eat_b) {
        a->score += 20u + ((uint32_t)s->b_ticks * 80u) / 180u;
        s->b_ticks = 0;
    }
    if (eat) {
        a->score += SN_GROW(a) ? 20u : 10u;
        s->eaten++;
        if (SN_STAGES(a)) {
            if (++s->stage_eaten >= SN_STAGE_APPLES) { sn_next_stage(a); return; }
            s->level = s->stage;
        } else {
            s->level = (uint8_t)(1 + (s->len - 3) / 5);
            uint8_t min_spd = (SN_SPEED(a) == 3) ? 1 : 2;
            if ((s->eaten & 3u) == 0 && s->speed > min_spd) s->speed--;
        }
        sn_food(a);
        if ((s->eaten % 5u) == 0 && s->b_ticks == 0) sn_bonus_spawn(a);
    }
}
static void sn_draw(app_t *a) {
    static const char *const ranks[4] = { "מתחיל", "זריז", "נחש על", "אלוף" };
    snake_t *s = &a->u.sn;
    g_fill(a, 6, 58, 228, 228, SN_WALLS(a) ? RGB(200,50,50) : RGB(40,60,40));
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        int px = 8 + x * 14, py = 60 + y * 14;
        if (sn_wall(s, x, y)) { g_fill(a, px, py, 14, 14, RGB(120,90,60)); g_fill(a, px + 1, py + 1, 12, 5, RGB(160,124,84)); }
        else g_fill(a, px, py, 14, 14, ((x + y) & 1) ? RGB(14,22,14) : RGB(20,30,20));
    }
    if (s->fx < 16) {
        g_rrect(a, 8 + s->fx * 14 + 2, 60 + s->fy * 14 + 2, 10, 10, RGB(240,60,60));
        g_fill(a, 8 + s->fx * 14 + 6, 60 + s->fy * 14 + 1, 2, 3, RGB(90,200,90));
    }
    if (s->b_ticks > 0 && (s->b_ticks > 40 || (s->b_ticks & 4))) {
        g_fill(a, 8 + s->bx * 14 + 1, 60 + s->by * 14 + 1, 12, 12, RGB(255,215,0));
        g_fill(a, 8 + s->bx * 14 + 4, 60 + s->by * 14 + 4, 6, 6, RGB(255,255,220));
    }
    for (uint16_t i = s->len; i-- > 0; )
        g_fill(a, 8 + s->x[i] * 14 + 1, 60 + s->y[i] * 14 + 1, 12, 12, i ? ((i & 1) ? RGB(60,200,60) : RGB(50,180,55)) : RGB(160,255,160));
    {                                                                   /* eyes look where the head goes */
        int hx = 8 + s->x[0] * 14, hy = 60 + s->y[0] * 14;
        int ex = s->dir == D_LEFT ? 3 : s->dir == D_RIGHT ? 8 : 3, ey = s->dir == D_UP ? 3 : s->dir == D_DOWN ? 8 : 3;
        int ox = (s->dir == D_UP || s->dir == D_DOWN) ? 5 : 0, oy = ox ? 0 : 5;
        g_fill(a, hx + ex, hy + ey, 3, 3, C_BLACK); g_fill(a, hx + ex + ox, hy + ey + oy, 3, 3, C_BLACK);
    }
    if (s->banner) {                                                    /* "שלב N - <map>" */
        g_rrect(a, 30, 150, 180, 44, RGB(20,60,20));
        g_text(a, 34, 152, 110, 20, "שלב", C_WHITE, 16, ALIGN_RIGHT_VMID);
        g_num(a, 34, 152, 60, 20, s->stage, C_GOLD, 16, ALIGN_LEFT_VMID);
        g_text(a, 34, 172, 172, 20, sn_map_name(s->map), RGB(180,255,180), 14, ALIGN_CENTER_VMID);
    }
    int rk = (s->level >= 7) ? 3 : (s->level >= 4) ? 2 : (s->level >= 2) ? 1 : 0;
    if (s->b_ticks > 0) {
        int bw = (s->b_ticks * 38) / 180;
        g_fill(a, 88, 286, 38, 5, RGB(40,55,40));
        if (bw > 0) g_fill(a, 88, 286, bw, 5, RGB(255,215,0));
    }
    if (SN_STAGES(a)) {
        g_num(a, 130, 281, 30, 15, (uint32_t)(SN_STAGE_APPLES - s->stage_eaten), RGB(255,120,120), 12, ALIGN_LEFT_VMID);
        g_text(a, 160, 281, 72, 15, "לשלב הבא", RGB(180,255,180), 12, ALIGN_RIGHT_VMID);
    } else g_text(a, 130, 281, 102, 15, ranks[rk], RGB(180,255,180), 12, ALIGN_RIGHT_VMID);
    g_text(a, 46, 281, 42, 15, "שלב", C_WHITE, 12, ALIGN_RIGHT_VMID);
    g_num(a, 8, 281, 36, 15, s->level, RGB(255,230,150), 12, ALIGN_LEFT_VMID);
}
const game_t game_snake = { "נחש", "חצים או 2/4/6/8 לכיוון. אכול תפוחים כדי לגדול, ומטבע זהב לבונוס. אל תתנגש בעצמך או בקיר. "
    "מקש 0 בכרטיס: מהירות, מפה (5) ומצב שלבים - כל 10 תפוחים מפה חדשה ומהירות גבוהה יותר.",
    IC_SNAKE, CAT_ACTION, 3, 0, RGB(20,30,20), RGB(40,110,40), sn_init, sn_key, sn_step, sn_draw, 0, 0 };
