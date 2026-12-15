/* Memory: find the pairs. 3 board sizes: 4x4 (8 pairs), 5x4 (10 pairs), 6x5 (15 pairs).
 * Keys: arrows / 2,4,6,8 move, 5 or OK turn a card. Two different cards stay open 0.8 s (or until the next key).
 * Score = 50 per pair + combo bonus (consecutive pairs) - 5 per miss, at least 10; best = highest score. */
#define ASSET_ICONS
#include "games.h"

static const uint8_t k_cols[3] = { 4, 5, 6 }, k_rows[3] = { 4, 4, 5 };
static const uint16_t k_face_col[15] = {
    RGB(220,70,60), RGB(60,140,220), RGB(50,170,90), RGB(230,160,40), RGB(150,80,200), RGB(40,170,170), RGB(220,100,160),
    RGB(120,120,40), RGB(90,90,220), RGB(200,120,60), RGB(60,110,70), RGB(170,50,90), RGB(40,90,130), RGB(140,100,60), RGB(100,40,160) };

static void me_deal(app_t *a, int level) {
    memory_t *m = &a->u.me;
    m->level = (uint8_t)level; m->cols = k_cols[level]; m->rows = k_rows[level];
    m->n = (uint8_t)(m->cols * m->rows); m->left = (uint8_t)(m->n / 2);
    for (int i = 0; i < m->n; i++) { m->card[i] = (uint8_t)(i / 2); m->st[i] = 0; }
    for (int i = m->n - 1; i > 0; i--) { int j = (int)g_rnd(a, (uint32_t)i + 1); uint8_t t = m->card[i]; m->card[i] = m->card[j]; m->card[j] = t; }
    m->cx = m->cy = 0; m->first = m->second = 0xFF; m->wait = 0; m->moves = 0; m->misses = 0; m->combo = 0; m->state = 1;
    a->score = 0; a->secs = 0;
}
static void me_init(app_t *a) { a->u.me.state = 0; a->u.me.level = 0; }

static void me_close(memory_t *m) {                         /* hide a non-matching pair */
    if (m->first != 0xFF) m->st[m->first] = 0;
    if (m->second != 0xFF) m->st[m->second] = 0;
    m->first = m->second = 0xFF; m->wait = 0;
}
static void me_step(app_t *a) { memory_t *m = &a->u.me; if (m->wait) me_close(m); }

static void me_flip(app_t *a) {
    memory_t *m = &a->u.me; int i = m->cy * m->cols + m->cx;
    if (m->wait) me_close(m);
    if (m->st[i]) return;                                     /* open or matched */
    m->st[i] = 1;
    if (m->first == 0xFF) { m->first = (uint8_t)i; return; }
    m->second = (uint8_t)i; m->moves++;
    if (m->card[m->first] == m->card[i]) {
        m->st[m->first] = m->st[i] = 2; m->first = m->second = 0xFF;
        m->combo++; m->left--;
        a->score += 50u + 10u * (uint32_t)(m->combo - 1);
        if (!m->left) { m->state = 2; g_finish(a, R_WIN); }
    } else {
        m->combo = 0; m->misses++;
        a->score = a->score > 5 ? a->score - 5 : 0;
        m->wait = 1;
        g_kick_ms(a, 800);
    }
}
static void me_key(app_t *a, int k) {
    memory_t *m = &a->u.me;
    if (m->state == 0) {
        if (k >= KEY_1 && k <= KEY_3) me_deal(a, k - KEY_1);           /* digits first: 2 = size 2, not "up" */
        else if (k == KEY_UP) m->level = (uint8_t)((m->level + 2) % 3);
        else if (k == KEY_DOWN || k == KEY_8) m->level = (uint8_t)((m->level + 1) % 3);
        else if (g_is_ok(k)) me_deal(a, m->level);
        return;
    }
    if (m->state != 1) return;
    int d = g_dir(k);
    if (d == D_UP) m->cy = (uint8_t)((m->cy + m->rows - 1) % m->rows);
    else if (d == D_DOWN) m->cy = (uint8_t)((m->cy + 1) % m->rows);
    else if (d == D_LEFT) m->cx = (uint8_t)((m->cx + m->cols - 1) % m->cols);
    else if (d == D_RIGHT) m->cx = (uint8_t)((m->cx + 1) % m->cols);
    else if (g_is_ok(k)) me_flip(a);
}
static void me_draw(app_t *a) {
    memory_t *m = &a->u.me;
    if (m->state == 0) {
        static const char *const sz[3] = { "קטן  4x4  (8 זוגות)", "בינוני  5x4  (10 זוגות)", "גדול  6x5  (15 זוגות)" };
        g_text(a, 8, 60, 224, 26, "בחר גודל לוח", RGB(255,230,160), 18, ALIGN_CENTER_VMID);
        for (int r = 0; r < 3; r++) {
            int y = 100 + r * 44, on = r == m->level;
            g_rrect(a, 16, y, 208, 38, on ? RGB(70,110,200) : RGB(40,50,80));
            g_num(a, 190, y, 30, 38, (uint32_t)r + 1, on ? C_GOLD : C_DIM, 15, ALIGN_CENTER_VMID);
            g_text(a, 22, y, 166, 38, sz[r], C_WHITE, 15, ALIGN_RIGHT_VMID);
        }
        g_text(a, 8, 250, 224, 30, "מצא את כל הזוגות בכמה שפחות ניסיונות", C_DIM, 13, ALIGN_CENTER_VMID);
        return;
    }
    int cw = 228 / m->cols, chh = 224 / m->rows, s = (cw < chh ? cw : chh) - 4;
    int ox = 6 + (228 - m->cols * (s + 4)) / 2, oy = 56 + (224 - m->rows * (s + 4)) / 2, sc = s >= 40 ? 3 : 2;
    for (int i = 0; i < m->n; i++) {
        int x = ox + (i % m->cols) * (s + 4), y = oy + (i / m->cols) * (s + 4);
        int cur = (i % m->cols) == m->cx && (i / m->cols) == m->cy;
        if (cur) g_rrect(a, x - 2, y - 2, s + 4, s + 4, C_GOLD);
        if (m->st[i]) {
            uint16_t c = k_face_col[m->card[i]];
            g_rrect(a, x, y, s, s, m->st[i] == 2 ? RGB(230,240,230) : C_WHITE);
            g_icon(a, g_icons[m->card[i]], x + (s - 12 * sc) / 2, y + (s - 12 * sc) / 2, sc, c);
        } else {
            g_rrect(a, x, y, s, s, RGB(60,80,160));
            g_fill(a, x + 4, y + 4, s - 8, s - 8, RGB(80,104,190));
            g_fill(a, x + s / 2 - 2, y + s / 2 - 2, 4, 4, RGB(140,160,230));
        }
    }
    g_text(a, 120, 281, 112, 15, "ניסיונות", C_DIM, 12, ALIGN_RIGHT_VMID);
    g_num(a, 84, 281, 34, 15, m->moves, C_WHITE, 12, ALIGN_LEFT_VMID);
    g_text(a, 30, 281, 52, 15, "זוגות", C_DIM, 12, ALIGN_RIGHT_VMID);
    g_num(a, 8, 281, 22, 15, (uint32_t)(m->n / 2 - m->left), C_GOLD, 12, ALIGN_LEFT_VMID);
}
const game_t game_memory = { "זיכרון", "הפוך שני קלפים בכל תור: חצים לבחירה, 5 או אישור להפיכה. זוג זהה נשאר גלוי. "
    "3 גדלי לוח. ניקוד: 50 לזוג, בונוס לרצף, הורדה על טעות.",
    IC_MEMORY, CAT_PUZZLE, 0, 0, RGB(22,28,48), RGB(70,90,170), me_init, me_key, me_step, me_draw, 0, 0 };
