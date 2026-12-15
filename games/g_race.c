/* Race: top-down 4-lane road. 4/6 or arrows: change lane, 5/OK: nitro (3 per game, 3 s, double points),
 * 2/up: brake (slower for a moment). Cars and trucks come down, coins +25, fuel cans refill the tank.
 * 3 lives, 2 s shield after a crash. Fuel runs out -> game over. Speed and traffic grow every 500 m (stage).
 * Timer 30 ms; positions in px of the play area (y 54..282, road x 32..208).
 * Fairness: every object moves at the same relative speed (v - 1), so the layout never changes after a spawn;
 * a car/truck is spawned only if no horizontal band (+-80 px) would then hold obstacles in 3 or 4 lanes. */
#include "games.h"

#define RD_X 32
#define RD_W 176
#define LANE_W 44
#define PLAY_Y 54
#define PLAY_H 228
#define CAR_Y (PLAY_Y + PLAY_H - 46)      /* player car top */
#define CAR_H 38
#define N_OBJ 8
#define FUEL_MAX 1000
enum { O_NONE, O_CAR, O_TRUCK, O_COIN, O_FUEL };

static int obj_h(int t) { return t == O_TRUCK ? 56 : t == O_CAR ? 38 : 18; }

static void ra_init(app_t *a) {
    race_t *r = &a->u.ra;
    r->lane = 1; r->lives = 3; r->nitro = 3; r->speed = 4; r->units = 0; r->stage = 1;
    r->fuel_ticks = FUEL_MAX; r->gap = 30;
    for (int i = 0; i < N_OBJ; i++) r->ot[i] = O_NONE;
}
static int lane_free(const race_t *r, int lane, int top) {     /* nothing in this lane near the spawn line */
    for (int i = 0; i < N_OBJ; i++) if (r->ot[i] && r->ol[i] == lane && r->oy[i] < top + 70) return 0;
    return 1;
}
/* lanes holding a car/truck that overlaps y0..y1 (bit mask) */
static int band(const race_t *r, int y0, int y1) {
    int m = 0;
    for (int i = 0; i < N_OBJ; i++)
        if ((r->ot[i] == O_CAR || r->ot[i] == O_TRUCK) && r->oy[i] < y1 && r->oy[i] + obj_h(r->ot[i]) > y0) m |= 1 << r->ol[i];
    return m;
}
static int lanes(int m) { return (m & 1) + ((m >> 1) & 1) + ((m >> 2) & 1) + ((m >> 3) & 1); }
static void spawn(app_t *a) {
    race_t *r = &a->u.ra; int slot = -1;
    for (int i = 0; i < N_OBJ; i++) { if (!r->ot[i] && slot < 0) slot = i; }
    if (slot < 0) return;
    uint32_t p = g_rnd(a, 100); int t;
    t = p < 12 ? O_COIN : (p < 17 && r->fuel_ticks < FUEL_MAX * 2 / 3) ? O_FUEL : p < 35u + r->stage * 3u ? O_TRUCK : O_CAR;
    int h = obj_h(t), busy = band(r, -h - 80, 80);
    if ((t == O_CAR || t == O_TRUCK) && lanes(busy) >= 2) { t = O_COIN; h = obj_h(t); }   /* at most 2 blocked lanes */
    for (int tries = 0; tries < 4; tries++) {
        int l = (int)g_rnd(a, 4);
        if (!lane_free(r, l, -60) || ((busy >> l) & 1)) continue;
        r->ot[slot] = (uint8_t)t; r->ol[slot] = (uint8_t)l; r->oy[slot] = (int16_t)(-h);
        return;
    }
}
static void crash(app_t *a) {
    race_t *r = &a->u.ra;
    r->crash = 12;
    if (r->lives) r->lives--;
    if (!r->lives) { g_finish(a, R_LOSS); return; }
    r->inv = 66;                                                 /* 2 s shield */
}
static void ra_step(app_t *a) {
    race_t *r = &a->u.ra;
    int v = r->speed + (r->boost ? 3 : 0) - (r->crash ? 2 : 0);
    if (v < 1) v = 1;
    if (r->inv) r->inv--;
    if (r->crash) r->crash--;
    if (r->boost) r->boost--;
    r->scroll = (uint16_t)((r->scroll + v) % 40);
    r->dist = (uint16_t)(r->dist + v);
    if (r->dist >= 500) {                                        /* 500 px = 50 m per stage step */
        r->dist -= 500; a->score += 10u;
        if (++r->units >= 10) { r->units = 0; if (r->speed < 12) r->speed++; if (r->stage < 99) r->stage++; }
    }
    a->score += r->boost ? 2u : 1u;
    if (r->fuel_ticks) r->fuel_ticks--;
    if (!r->fuel_ticks) { g_finish(a, R_LOSS); return; }
    if (r->gap) r->gap--;
    else { spawn(a); r->gap = (uint8_t)(10 + g_rnd(a, 26u > r->stage * 2u ? 26u - r->stage * 2u : 6u)); }
    int px = RD_X + r->lane * LANE_W + 6;
    for (int i = 0; i < N_OBJ; i++) {
        if (!r->ot[i]) continue;
        int t = r->ot[i];
        r->oy[i] = (int16_t)(r->oy[i] + v - 1);
        int y = r->oy[i], h = obj_h(t);
        if (y > PLAY_H + 10) { r->ot[i] = O_NONE; continue; }
        int ox = RD_X + r->ol[i] * LANE_W + 6;
        if (ox + 32 > px && ox < px + 32 && PLAY_Y + y + h > CAR_Y + 2 && PLAY_Y + y < CAR_Y + CAR_H - 2) {
            if (t == O_COIN) { a->score += 25u; r->coins++; r->ot[i] = O_NONE; }
            else if (t == O_FUEL) { r->fuel_ticks = FUEL_MAX; a->score += 10u; r->ot[i] = O_NONE; }
            else if (!r->inv) { r->ot[i] = O_NONE; crash(a); if (a->over) return; }
        }
    }
}
static void ra_key(app_t *a, int k) {
    race_t *r = &a->u.ra; int d = g_dir(k);
    if (d == D_LEFT && r->lane > 0) r->lane--;
    else if (d == D_RIGHT && r->lane < 3) r->lane++;
    else if (d == D_UP) { r->crash = 6; }                        /* brake: slower for a moment */
    else if (g_is_ok(k) && r->nitro && !r->boost) { r->nitro--; r->boost = 100; }
}
static void car(app_t *a, int x, int y, int h, uint16_t body, uint16_t glass) {
    g_rrect(a, x, y, 32, h, body);
    g_fill(a, x + 5, y + 6, 22, h / 5, glass);
    g_fill(a, x + 5, y + h - 6 - h / 6, 22, h / 6, glass);
    g_fill(a, x - 2, y + 6, 3, 8, C_BLACK); g_fill(a, x + 31, y + 6, 3, 8, C_BLACK);
    g_fill(a, x - 2, y + h - 14, 3, 8, C_BLACK); g_fill(a, x + 31, y + h - 14, 3, 8, C_BLACK);
}
static void ra_draw(app_t *a) {
    race_t *r = &a->u.ra;
    g_fill(a, 6, PLAY_Y, RD_X - 6, PLAY_H, RGB(40,120,50));
    g_fill(a, RD_X + RD_W, PLAY_Y, 234 - RD_X - RD_W, PLAY_H, RGB(40,120,50));
    g_fill(a, RD_X, PLAY_Y, RD_W, PLAY_H, RGB(70,70,78));
    g_fill(a, RD_X, PLAY_Y, 3, PLAY_H, C_WHITE); g_fill(a, RD_X + RD_W - 3, PLAY_Y, 3, PLAY_H, C_WHITE);
    for (int l = 1; l < 4; l++)
        for (int y = -40 + r->scroll; y < PLAY_H; y += 40)
            if (y + 20 > 0) g_fill(a, RD_X + l * LANE_W - 1, PLAY_Y + (y < 0 ? 0 : y), 3, y < 0 ? 20 + y : 20, RGB(230,230,200));
    for (int i = 0; i < N_OBJ; i++) {
        int t = r->ot[i]; if (!t) continue;
        int x = RD_X + r->ol[i] * LANE_W + 6, y = r->oy[i], h = obj_h(t);
        if (y + h <= 0 || y >= PLAY_H) continue;
        int yy = PLAY_Y + y, hh = h;
        if (y < 0) { yy = PLAY_Y; hh = h + y; }
        if (y + h > PLAY_H) hh = PLAY_H - y;
        if (t == O_COIN) { g_rrect(a, x + 7, yy, 18, hh, RGB(255,205,40)); g_fill(a, x + 14, yy + 3, 4, hh > 6 ? hh - 6 : 1, RGB(200,150,20)); }
        else if (t == O_FUEL) { g_rrect(a, x + 6, yy, 20, hh, RGB(210,40,40)); g_text(a, x + 6, yy, 20, hh, "ד", C_WHITE, 12, ALIGN_CENTER_VMID); }
        else if (hh >= 12) car(a, x, yy, hh, t == O_TRUCK ? RGB(90,120,200) : RGB(200,180,40), RGB(30,40,60));
    }
    if (!(r->inv & 4)) car(a, RD_X + r->lane * LANE_W + 6, CAR_Y, CAR_H, r->boost ? RGB(255,120,40) : RGB(220,40,40), RGB(150,200,240));
    if (r->boost) g_fill(a, RD_X + r->lane * LANE_W + 14, CAR_Y + CAR_H, 16, 6, RGB(255,200,60));
    for (int i = 0; i < 3; i++) g_fill(a, 10, 60 + i * 14, 12, 10, i < r->lives ? RGB(230,60,60) : RGB(30,70,40));
    for (int i = 0; i < 3; i++) g_fill(a, 216, 60 + i * 14, 12, 10, i < r->nitro ? RGB(255,150,40) : RGB(30,70,40));
    int fh = (int)r->fuel_ticks * 120 / FUEL_MAX;
    g_fill(a, 214, 150, 16, 124, RGB(20,40,25));
    g_fill(a, 216, 152 + 120 - fh, 12, fh, r->fuel_ticks < FUEL_MAX / 5 ? RGB(230,60,60) : RGB(240,200,60));
    g_text(a, 6, 256, 26, 16, "שלב", C_WHITE, 11, ALIGN_CENTER_VMID);
    g_num(a, 6, 270, 26, 12, r->stage, C_GOLD, 12, ALIGN_CENTER_VMID);
}
const game_t game_race = { "מרוץ", "4/6 או חצים: החלפת נתיב. 5: ניטרו (3 למשחק, ניקוד כפול), 2: בלימה. "
    "התחמק ממכוניות ומשאיות, אסוף מטבעות ומכלי דלק (ד). 3 חיים; הדלק נגמר - המשחק נגמר.",
    IC_RACE, CAT_ACTION, 3, 0, RGB(40,120,50), RGB(170,50,40), ra_init, ra_key, ra_step, ra_draw, 0, 0 };
