/* Host build of the games for tests/test_games_host.py: one library per game, chosen with -DGAME=<n>
 * (1 sudoku, 2 snake, 3 memory, 4 race). Exports: state pointer, init/key/step/leave/reset, game helpers. */
#if GAME == 1
#define GAME_SRC "../g_sudoku.c"
#define GDEF game_sudoku
#elif GAME == 2
#define GAME_SRC "../g_snake.c"
#define GDEF game_snake
#elif GAME == 3
#define GAME_SRC "../g_memory.c"
#define GDEF game_memory
#define ASSET_ICONS                 /* g_memory.c needs the icons; the shim includes games.h first */
#else
#define GAME_SRC "../g_race.c"
#define GDEF game_race
#endif
#include "host_shim.c"
void *h_u(void) { return &g_app.u; }
void h_init(void) { h_reset(); g_app.rng = 0x12345u; GDEF.init(&g_app); }
void h_init_keep(void) { GDEF.init(&g_app); }      /* no reset: records / files / opt stay */
void h_seed(uint32_t s) { g_app.rng = s; }
void h_key(int k) { GDEF.key(&g_app, k); }
void h_step(void) { if (GDEF.step) GDEF.step(&g_app); }
void h_leave(void) { if (GDEF.leave) GDEF.leave(&g_app); }
void h_greset(void) { if (GDEF.reset) GDEF.reset(&g_app); }
uint32_t h_score(void) { return g_app.score; }
uint32_t h_secs(void) { return g_app.secs; }
void h_set_secs(uint32_t s) { g_app.secs = s; }
int h_over(void) { return g_app.over; }
void h_set_opt(int g, int v) { g_app.rec[g].opt[0] = (uint8_t)v; }
int h_get_opt(int g) { return g_app.rec[g].opt[0]; }
uint32_t h_rng(void) { return g_app.rng; }
const char *h_help(void) { return GDEF.help; }
int h_tick(void) { return GDEF.tick; }
int h_flags(void) { return GDEF.flags; }
#if GAME == 1
int h_count(uint8_t *g, int limit) { return su_count(&g_app, g, limit, 0); }
int h_logic(uint8_t *g, int hidden) { return su_logic(g, hidden); }
void h_gen(int level) { su_generate(&g_app, &g_app.u.su, level); }
int h_save_size(void) { return (int)sizeof(su_save_t); }
#elif GAME == 2
int h_wall(int map, int x, int y) { snake_t s; s.map = (uint8_t)map; return sn_wall(&s, x, y); }
#endif
