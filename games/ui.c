/* Games collection - screens in the plain MOCOR list style: white page, title bar, one text row per item,
 * a flat highlight bar on the selected row, standard soft-key bar (select / back). Input logic: ui_key below. */
#include "ui.h"

#define C_PAGE  RGB(255,255,255)
#define C_TITLE RGB(36,70,130)
#define C_SEL   RGB(0,102,204)
#define C_SEP   RGB(222,224,228)
#define C_TXT   RGB(20,20,24)
#define C_SUB   RGB(110,114,122)
#define C_KEYS  RGB(238,239,242)
#define C_RED   RGB(200,40,40)
#define C_GREEN RGB(30,130,60)
#define ROW_Y   (HDR_Y + 30)                     /* first row under the 30 px title bar */

static const char *const k_cat_name[CAT_COUNT] = { "פעולה", "חשיבה ופאזלים", "משחקי לוח" };

static char *put_u(char *p, uint32_t v) {
    char t[10]; int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 10);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}
static char *put_time(char *p, uint32_t s) {
    uint32_t h = s / 3600, m = (s / 60) % 60;
    if (h) { p = put_u(p, h); *p++ = ':'; *p++ = (char)('0' + m / 10); *p++ = (char)('0' + m % 10); }
    else p = put_u(p, m);
    *p++ = ':'; *p++ = (char)('0' + (s % 60) / 10); *p++ = (char)('0' + s % 10); *p = 0;
    return p;
}
static void txt_time(app_t *a, int x, int y, int w, int h, uint32_t s, uint16_t col, uint32_t font, uint32_t align) {
    char t[16]; put_time(t, s); g_text(a, x, y, w, h, t, col, font, align);
}

/* page + title bar */
static void page(app_t *a, const char *title) {
    a->dy = 0;
    g_fill(a, 0, STATUS_H, LCD_W, BOT - STATUS_H, C_PAGE);
    g_fill(a, 0, HDR_Y, LCD_W, 30, C_TITLE);
    g_text(a, 6, HDR_Y, 228, 30, title, C_WHITE, 18, ALIGN_CENTER_VMID);
}
static void softkeys(app_t *a, const char *l, const char *r) {
    a->dy = 0;
    g_fill(a, 0, BOT, LCD_W, LCD_H - BOT, C_KEYS);
    g_fill(a, 0, BOT, LCD_W, 1, C_SEP);
    g_text(a, 6, BOT, 110, LCD_H - BOT, l, C_TXT, 16, ALIGN_LEFT_VMID);
    g_text(a, 124, BOT, 110, LCD_H - BOT, r, C_TXT, 16, ALIGN_RIGHT_VMID);
}
/* one list row: number (1..9) on the right, text, optional value on the left; returns the text colour */
static uint16_t row(app_t *a, int i, int h, int on, int num, const char *txt, const char *val) {
    int y = ROW_Y + i * h;
    uint16_t fg = on ? C_WHITE : C_TXT;
    if (on) g_fill(a, 0, y, LCD_W, h - 1, C_SEL);
    g_fill(a, 0, y + h - 1, LCD_W, 1, C_SEP);
    if (num) g_num(a, 212, y, 24, h - 1, (uint32_t)num, on ? C_WHITE : C_SUB, 14, ALIGN_CENTER_VMID);
    g_text(a, 76, y, num ? 134 : 158, h - 1, txt, fg, 16, ALIGN_RIGHT_VMID);
    if (val) g_text(a, 6, y, 70, h - 1, val, on ? C_WHITE : C_SUB, 14, ALIGN_LEFT_VMID);
    return fg;
}
static void best_txt(app_t *a, int g, char *t) {
    uint32_t b = a->rec[g].best;
    if (b) put_u(t, b); else { t[0] = '-'; t[1] = '-'; t[2] = 0; }
}
static int is_win_game(int g) { return (k_games[g]->flags & (GF_WINS | GF_LOWER)) != 0; }
static uint32_t total_plays(app_t *a, int cat) {
    uint32_t n = 0;
    for (int g = 0; g < N_GAMES; g++) if (cat < 0 || k_games[g]->cat == cat) n += a->rec[g].plays;
    return n;
}
static const char *best_label(int g) {
    return (k_games[g]->flags & GF_WINS) ? "ניצחונות" : (k_games[g]->flags & GF_LOWER) ? "שיא (מעט)" : "שיא";
}

/* ---------------- screens ---------------- */
static void render_home(app_t *a) {
    char t[12];
    page(a, "משחקים");
    for (int c = 0; c <= CAT_COUNT; c++) {
        if (c < CAT_COUNT) put_u(t, hub_cat_games((uint8_t)c, 0)); else put_u(t, total_plays(a, -1));
        row(a, c, 34, c == a->cat, c + 1, c < CAT_COUNT ? k_cat_name[c] : "שיאים וסטטיסטיקה", t);
    }
    g_text(a, 6, ROW_Y + 4 * 34 + 6, 228, 18, "17 משחקים", C_SUB, 13, ALIGN_CENTER_VMID);
    softkeys(a, "בחר", "יציאה");
}

static void render_list(app_t *a) {
    uint8_t idx[N_GAMES]; uint32_t n = hub_cat_games(a->cat, idx); char t[12];
    int h = n > 7 ? 27 : 30;
    page(a, k_cat_name[a->cat]);
    for (uint32_t i = 0; i < n; i++) { best_txt(a, idx[i], t); row(a, (int)i, h, i == a->sel, (int)i + 1, k_games[idx[i]]->name, t); }
    softkeys(a, "בחר", "חזור");
}

static void line(app_t *a, int i, const char *label, const char *val, uint16_t col) {   /* label : value */
    int y = ROW_Y + i * 24;
    g_fill(a, 0, y + 23, LCD_W, 1, C_SEP);
    g_text(a, 110, y, 124, 23, label, C_SUB, 14, ALIGN_RIGHT_VMID);
    g_text(a, 6, y, 104, 23, val, col, 15, ALIGN_LEFT_VMID);
}

static void render_card(app_t *a) {
    const game_t *g = k_games[a->game]; rec_t *r = &a->rec[a->game]; char t[16];
    page(a, g->name);
    g_text(a, 8, ROW_Y + 2, 224, 112, g->help, C_TXT, 14, ALIGN_RIGHT_VMID);
    g_fill(a, 0, ROW_Y + 118, LCD_W, 1, C_SEP);
    best_txt(a, a->game, t);              line(a, 5, best_label(a->game), t, C_TXT);
    put_u(t, r->plays);                   line(a, 6, "משחקים", t, C_TXT);
    if (a->game == 5) { put_u(t, (uint32_t)SOKO_LEVEL(a) + 1); line(a, 7, "שלב נוכחי", t, C_TXT); }
    else { put_time(t, r->secs); line(a, 7, "זמן משחק", t, C_TXT); }
    g_text(a, 6, ROW_Y + 8 * 24 + 2, 228, 18, a->game == 0 ? "#: סטטיסטיקה  0: הגדרות  חצים: משחק אחר" : "#: סטטיסטיקה  חצים: משחק אחר",
           C_SUB, 12, ALIGN_CENTER_VMID);
    softkeys(a, "שחק", "חזור");
}

static void render_stats(app_t *a) {
    const game_t *g = k_games[a->game]; rec_t *r = &a->rec[a->game]; char t[24], *p; int i = 0;
    page(a, g->name);
    best_txt(a, a->game, t); line(a, i++, (g->flags & GF_WINS) ? "ניצחונות" : (g->flags & GF_LOWER) ? "שיא (הכי מעט)" : "שיא אישי", t, C_TXT);
    put_u(t, r->plays); line(a, i++, "משחקים ששוחקו", t, C_TXT);
    if (is_win_game(a->game) || r->wins) {
        p = put_u(t, r->wins); *p++ = '/'; p = put_u(p, r->losses); *p++ = '/'; put_u(p, r->draws);
        line(a, i++, "ניצחון/הפסד/תיקו", t, C_TXT);
        p = put_u(t, r->plays ? (uint32_t)r->wins * 100u / r->plays : 0); *p++ = '%'; *p = 0;
        line(a, i++, "אחוז הצלחה", t, C_GREEN);
        p = put_u(t, r->streak); *p++ = '/'; put_u(p, r->best_streak);
        line(a, i++, "רצף נוכחי/שיא", t, C_TXT);
    } else {
        put_u(t, r->plays ? r->total / r->plays : 0); line(a, i++, "תוצאה ממוצעת", t, C_TXT);
        put_u(t, r->last); line(a, i++, "תוצאה אחרונה", t, C_TXT);
        put_u(t, r->total); line(a, i++, "ניקוד מצטבר", t, C_TXT);
    }
    put_time(t, r->secs); line(a, i++, "זמן משחק כולל", t, C_TXT);
    if (r->best_time) put_time(t, r->best_time); else { t[0] = '-'; t[1] = '-'; t[2] = 0; }
    line(a, i++, "ניצחון מהיר ביותר", t, C_TXT);
    p = t;                                                   /* last 5 results, newest first */
    for (int h = 0; h < REC_HIST; h++) {
        uint32_t e = r->hist[h], kind = e >> 28;
        if (!kind) break;
        if (h) *p++ = ' ';
        *p++ = kind == H_WIN ? 'W' : kind == H_LOSS ? 'L' : kind == H_DRAW ? 'D' : '#';
        if (kind == H_SCORE) p = put_u(p, (e & 0x0FFFFFFFu) > 99999u ? 99999u : e & 0x0FFFFFFFu);
    }
    if (p == t) { *p++ = '-'; }
    *p = 0;
    line(a, i++, "אחרונים", t, C_TXT);
    softkeys(a, "איפוס", "חזור");
}

static void render_confirm(app_t *a) {
    page(a, "איפוס נתונים");
    g_text(a, 10, ROW_Y + 20, 220, 24, "למחוק את כל הנתונים של:", C_TXT, 16, ALIGN_CENTER_VMID);
    g_text(a, 10, ROW_Y + 48, 220, 28, a->confirm < N_GAMES ? k_games[a->confirm]->name : "כל המשחקים", C_TITLE, 18, ALIGN_CENTER_VMID);
    g_text(a, 10, ROW_Y + 82, 220, 40, "שיאים, היסטוריה, זמנים וסטטיסטיקה", C_SUB, 14, ALIGN_CENTER_VMID);
    g_text(a, 10, ROW_Y + 128, 220, 24, "לא ניתן לבטל פעולה זו", C_RED, 14, ALIGN_CENTER_VMID);
    softkeys(a, "מחק", "ביטול");
}

static void render_scores(app_t *a) {
    uint8_t idx[N_GAMES]; uint32_t n = hub_cat_games(a->cat, idx); char t[24], *p;
    int h = n > 7 ? 27 : 30;
    page(a, k_cat_name[a->cat]);
    for (uint32_t i = 0; i < n; i++) {
        p = t; best_txt(a, idx[i], t); while (*p) p++;
        *p++ = ' '; *p++ = '('; p = put_u(p, a->rec[idx[i]].plays); *p++ = ')'; *p = 0;
        row(a, (int)i, h, i == a->ssel, 0, k_games[idx[i]]->name, t);
    }
    g_text(a, 6, BOT - 18, 228, 16, "חצים ימינה/שמאלה: קטגוריה", C_SUB, 12, ALIGN_CENTER_VMID);
    softkeys(a, "איפוס הכל", "חזור");
}

static void render_snake_set(app_t *a) {
    static const char *const labels[6] = { "מהירות", "קירות המסך", "גדילה וניקוד", "מפה", "מצב שלבים", "התחל משחק" };
    static const char *const spds[4] = { "רגיל", "איטי", "מהיר", "טורבו" };
    page(a, "הגדרות נחש");
    for (int i = 0; i < 6; i++) {
        const char *val = 0;
        if (i == 0) val = spds[SN_SPEED(a)];
        else if (i == 1) val = SN_WALLS(a) ? "חוסמים" : "פתוחים";
        else if (i == 2) val = SN_GROW(a) ? "כפול" : "רגיל";
        else if (i == 3) val = SN_STAGES(a) ? "לפי שלב" : sn_map_name((int)SN_MAP(a));
        else if (i == 4) val = SN_STAGES(a) ? "פעיל" : "כבוי";
        row(a, i, 32, i == a->sel, 0, labels[i], val);
    }
    g_text(a, 6, ROW_Y + 6 * 32 + 4, 228, 18, "ימינה/שמאלה לשינוי, נשמר אוטומטית", C_SUB, 12, ALIGN_CENTER_VMID);
    softkeys(a, "שנה", "חזור");
}

/* ---------------- play screen ---------------- */
static void box(app_t *a, int x, int y, int w, int h, const char *title) {   /* flat dialog */
    g_fill(a, x - 1, y - 1, w + 2, h + 2, C_SUB);
    g_fill(a, x, y, w, h, C_PAGE);
    g_fill(a, x, y, w, 26, C_TITLE);
    g_text(a, x + 4, y, w - 8, 26, title, C_WHITE, 16, ALIGN_CENTER_VMID);
}

static void render_menu(app_t *a, const game_t *g) {
    static const char *const items[4] = { "המשך משחק", "משחק חדש", "איך משחקים?", "יציאה" };
    if (a->menu == 2) {
        box(a, 12, 60, 216, 222, "איך משחקים");
        g_text(a, 18, 90, 204, 186, g->help, C_TXT, 14, ALIGN_RIGHT_VMID);
        return;
    }
    box(a, 30, 84, 180, 26 + 4 * 30, "המשחק מושהה");
    for (int i = 0; i < 4; i++) {
        int y = 110 + i * 30, on = i == a->msel;
        if (on) g_fill(a, 30, y, 180, 29, C_SEL);
        g_fill(a, 30, y + 29, 180, 1, C_SEP);
        g_num(a, 182, y, 24, 29, (uint32_t)i + 1, on ? C_WHITE : C_SUB, 13, ALIGN_CENTER_VMID);
        g_text(a, 36, y, 144, 29, items[i], on ? C_WHITE : C_TXT, 16, ALIGN_RIGHT_VMID);
    }
}

static void render_result(app_t *a, const game_t *g) {
    rec_t *r = &a->rec[a->game];
    const char *title = a->over == 2 ? (a->game == 5 ? "השלב הושלם!" : "ניצחון!") : a->over == 3 ? "תיקו" : (g->flags ? "הפסד" : "המשחק נגמר");
    box(a, 24, 90, 192, 150, title);
    int y = 122;
    if (a->newrec) {
        g_text(a, 28, y, 184, 20, (g->flags & GF_WINS) ? "רצף ניצחונות שיא!" : "שיא חדש!", C_GREEN, 15, ALIGN_CENTER_VMID);
        y += 24;
    }
    g_text(a, 120, y, 90, 20, "תוצאה", C_SUB, 14, ALIGN_RIGHT_VMID);
    g_num(a, 30, y, 88, 20, a->score, C_TXT, 16, ALIGN_LEFT_VMID);
    g_text(a, 120, y + 22, 90, 20, (g->flags & GF_WINS) ? "ניצחונות" : "שיא", C_SUB, 14, ALIGN_RIGHT_VMID);
    g_num(a, 30, y + 22, 88, 20, r->best, C_TXT, 16, ALIGN_LEFT_VMID);
    g_text(a, 120, y + 44, 90, 20, "זמן", C_SUB, 14, ALIGN_RIGHT_VMID);
    txt_time(a, 30, y + 44, 88, 20, a->secs, C_TXT, 16, ALIGN_LEFT_VMID);
}

static void render_play(app_t *a) {
    const game_t *g = k_games[a->game];
    a->dy = 0;
    g_fill(a, 0, STATUS_H, LCD_W, BOT - STATUS_H, g->bg);
    g_fill(a, 0, HDR_Y, LCD_W, 32, C_TITLE);
    g_num(a, 4, HDR_Y, 64, 20, a->score, C_WHITE, 18, ALIGN_LEFT_VMID);
    g_text(a, 4, HDR_Y + 19, 64, 13, "ניקוד", C_DIM, 11, ALIGN_LEFT_VMID);
    g_num(a, 172, HDR_Y, 64, 20, a->rec[a->game].best, C_GOLD, 16, ALIGN_RIGHT_VMID);
    g_text(a, 172, HDR_Y + 19, 64, 13, (g->flags & GF_WINS) ? "ניצחונות" : "שיא", C_DIM, 11, ALIGN_RIGHT_VMID);
    g_text(a, 68, HDR_Y, 104, 19, g->name, C_WHITE, 14, ALIGN_CENTER_VMID);
    txt_time(a, 68, HDR_Y + 18, 104, 14, a->secs, C_DIM, 12, ALIGN_CENTER_VMID);
    g->draw(a);
    if (a->over) { render_result(a, g); softkeys(a, "שוב", "יציאה"); }
    else if (a->menu == 2) { render_menu(a, g); softkeys(a, "", "חזור"); }
    else if (a->menu) { render_menu(a, g); softkeys(a, "בחר", "המשך"); }
    else softkeys(a, "תפריט", "השהה");
}

void ui_render(app_t *a) {
    switch (a->screen) {
    case SC_HOME: render_home(a); break;
    case SC_LIST: render_list(a); break;
    case SC_SCORES: render_scores(a); break;
    case SC_SNAKE_SET: render_snake_set(a); break;
    case SC_CARD: render_card(a); break;
    case SC_STATS: render_stats(a); break;
    case SC_CONFIRM: render_confirm(a); break;
    default: render_play(a); break;
    }
}

/* ---------------- input ---------------- */
static int up(int k) { return k == KEY_UP || k == KEY_2; }
static int down(int k) { return k == KEY_DOWN || k == KEY_8; }
static int left(int k) { return k == KEY_LEFT || k == KEY_4; }
static int right(int k) { return k == KEY_RIGHT || k == KEY_6; }
static uint8_t wrap(int v, uint32_t n) { return (uint8_t)((v + (int)n) % (int)n); }

static void open_card(app_t *a, uint8_t gi) { a->game = gi; a->screen = SC_CARD; }
static void list_pos(app_t *a) {                     /* a->cat / a->sel follow a->game */
    uint8_t idx[N_GAMES]; uint32_t n;
    a->cat = k_games[a->game]->cat; n = hub_cat_games(a->cat, idx);
    for (uint32_t i = 0; i < n; i++) if (idx[i] == a->game) a->sel = (uint8_t)i;
}
static void ask_reset(app_t *a, uint8_t target) { a->confirm = target; a->back = a->screen; a->screen = SC_CONFIRM; }

static int key_play(app_t *a, int k) {
    const game_t *g = k_games[a->game];
    if (a->over) {
        if (g_is_ok(k) || k == KEY_LSK) hub_start(a, a->game);
        else if (k == KEY_RSK) open_card(a, a->game);
        return 0;
    }
    if (a->menu == 2) { a->menu = 1; return 0; }
    if (a->menu) {
        int pick = -1;
        if (up(k)) a->msel = wrap(a->msel - 1, 4);
        else if (down(k)) a->msel = wrap(a->msel + 1, 4);
        else if (k >= KEY_1 && k <= KEY_4) pick = k - KEY_1;
        else if (g_is_ok(k) || k == KEY_LSK) pick = a->msel;
        else if (k == KEY_RSK) pick = 0;
        if (pick == 0) { a->menu = 0; hub_pause(a, 0); }
        else if (pick == 1) hub_start(a, a->game);
        else if (pick == 2) a->menu = 2;
        else if (pick == 3) { hub_abandon(a); open_card(a, a->game); }
        return 0;
    }
    if (k == KEY_LSK || k == KEY_RSK) {
        a->menu = 1; a->msel = k == KEY_RSK ? 3 : 0;
        hub_pause(a, 1);
        return 0;
    }
    a->active = 1;
    g->key(a, k);
    return 0;
}

int ui_key(app_t *a, uint8_t k) {
    uint8_t idx[N_GAMES];
    switch (a->screen) {
    case SC_HOME:
        if (up(k)) a->cat = wrap(a->cat - 1, CAT_COUNT + 1);
        else if (down(k)) a->cat = wrap(a->cat + 1, CAT_COUNT + 1);
        else if (k == KEY_RSK) return 1;
        else if (k == KEY_HASH) { a->back = SC_HOME; a->cat = a->cat < CAT_COUNT ? a->cat : 0; a->ssel = 0; a->screen = SC_SCORES; }
        else if (g_is_ok(k) || k == KEY_LSK || (k >= KEY_1 && k <= KEY_4)) {
            if (k >= KEY_1 && k <= KEY_4) a->cat = (uint8_t)(k - KEY_1);
            if (a->cat == CAT_COUNT) { a->back = SC_HOME; a->cat = 0; a->ssel = 0; a->screen = SC_SCORES; }
            else { a->screen = SC_LIST; a->sel = 0; }
        }
        break;
    case SC_LIST: {
        uint32_t n = hub_cat_games(a->cat, idx);
        if (up(k)) a->sel = wrap(a->sel - 1, n);
        else if (down(k)) a->sel = wrap(a->sel + 1, n);
        else if (k == KEY_HASH) { a->back = SC_LIST; a->ssel = a->sel; a->screen = SC_SCORES; }
        else if (k == KEY_0 && idx[a->sel] == 0) { a->game = 0; a->screen = SC_SNAKE_SET; a->sel = 0; }
        else if (k >= KEY_1 && k <= KEY_9 && (uint32_t)(k - KEY_1) < n) { a->sel = (uint8_t)(k - KEY_1); hub_start(a, idx[a->sel]); }
        else if (g_is_ok(k) || k == KEY_LSK) open_card(a, idx[a->sel]);
        else if (k == KEY_RSK) a->screen = SC_HOME;
        break;
    }
    case SC_CARD: {
        uint32_t n = hub_cat_games(k_games[a->game]->cat, idx);
        list_pos(a);
        if (g_is_ok(k) || k == KEY_LSK) hub_start(a, a->game);
        else if (k == KEY_HASH) { a->back = SC_CARD; a->screen = SC_STATS; }
        else if (k == KEY_0 && a->game == 0) { a->screen = SC_SNAKE_SET; a->sel = 0; }
        else if (left(k) || right(k)) { a->sel = wrap(a->sel + (left(k) ? 1 : -1), n); a->game = idx[a->sel]; }
        else if (k == KEY_RSK) { a->screen = SC_LIST; }
        break;
    }
    case SC_STATS:
        if (k == KEY_LSK) ask_reset(a, a->game);
        else if (k == KEY_RSK || g_is_ok(k)) a->screen = a->back == SC_SCORES ? SC_SCORES : SC_CARD;
        break;
    case SC_CONFIRM:
        if (k == KEY_LSK || g_is_ok(k)) hub_reset(a, a->confirm < N_GAMES ? a->confirm : -1);
        if (k == KEY_LSK || g_is_ok(k) || k == KEY_RSK) a->screen = a->back;
        if (a->screen == SC_STATS) a->back = SC_CARD;
        break;
    case SC_SCORES: {
        uint32_t n = hub_cat_games(a->cat, idx);
        if (a->ssel >= n) a->ssel = 0;
        if (left(k)) { a->cat = wrap(a->cat + 1, CAT_COUNT); a->ssel = 0; }
        else if (right(k)) { a->cat = wrap(a->cat - 1, CAT_COUNT); a->ssel = 0; }
        else if (up(k)) a->ssel = wrap(a->ssel - 1, n);
        else if (down(k)) a->ssel = wrap(a->ssel + 1, n);
        else if (g_is_ok(k)) { a->game = idx[a->ssel]; a->screen = SC_STATS; a->back = SC_SCORES; }
        else if (k == KEY_LSK) { a->back = SC_SCORES; a->confirm = 0xFF; a->screen = SC_CONFIRM; }
        else if (k == KEY_RSK) { a->screen = SC_HOME; if (a->cat > CAT_COUNT) a->cat = 0; }
        break;
    }
    case SC_SNAKE_SET:
        if (up(k)) a->sel = wrap(a->sel - 1, 6);
        else if (down(k)) a->sel = wrap(a->sel + 1, 6);
        else if (k == KEY_RSK) { a->game = 0; a->screen = SC_CARD; }
        else if (left(k) || right(k) || g_is_ok(k) || k == KEY_LSK) {
            uint8_t *o = &a->rec[0].opt[0];
            if (a->sel == 0) *o = (uint8_t)((*o & ~3u) | ((*o + (left(k) ? 3u : 1u)) & 3u));
            else if (a->sel == 1) *o ^= 4u;
            else if (a->sel == 2) *o ^= 8u;
            else if (a->sel == 3) *o = (uint8_t)((*o & 0x8Fu) | (wrap((int)SN_MAP(a) + (left(k) ? -1 : 1), SN_MAPS) << 4));
            else if (a->sel == 4) *o ^= 0x80u;
            else { hub_start(a, 0); break; }
            hub_save_rec(a, 0);
        }
        break;
    default:
        key_play(a, k);
        break;
    }
    return 0;
}
