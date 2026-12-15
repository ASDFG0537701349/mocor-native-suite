/* Games - extra per-game files ?:\Games\gNN<tag>.dat (sudoku: 'r' game in progress, 's' per-level records).
 * Format: {u32 magic "GX27", u8 game, u8 tag, u16 n} + n payload bytes + u32 FNV-1a over header and payload.
 * Written to D:, E: if D: fails; read from D:, then E: (first valid file wins). Same SFS calls as hub.c records. */
#include "games.h"

#define X_MAGIC 0x37325847u                      /* "GX27" */

static uint32_t fnv(uint32_t h, const uint8_t *p, uint32_t n) {
    while (n--) { h ^= *p++; h *= 16777619u; }
    return h;
}
static void x_path(app_t *a, char drive, int g, char tag, int dir_only) {
    static const char base[] = "?:\\Games\\g00x.dat";
    uint32_t i = 0;
    for (; base[i]; i++) a->wpath[i] = (uint8_t)base[i];
    a->wpath[i] = 0;
    a->wpath[0] = (uint8_t)drive;
    a->wpath[10] = (uint16_t)('0' + g / 10); a->wpath[11] = (uint16_t)('0' + g % 10); a->wpath[12] = (uint16_t)tag;
    if (dir_only) a->wpath[8] = 0;
}
int g_xload(app_t *a, int g, char tag, void *buf, uint32_t n) {
    for (int d = 0; d < 2; d++) {
        uint32_t hdr[2], crc = 0, rd = 0, ok = 0;
        x_path(a, d ? 'E' : 'D', g, tag, 0);
        SFS_HANDLE h = FN_SFS_CreateFile(a->wpath, SFS_MODE_READ_EXIST, 0, 0);
        if (!h) continue;
        if (!FN_SFS_ReadFile(h, hdr, 8, &rd, 0) && rd == 8 && hdr[0] == X_MAGIC &&
            hdr[1] == ((uint32_t)(uint8_t)g | (uint32_t)(uint8_t)tag << 8 | n << 16) &&
            !FN_SFS_ReadFile(h, buf, n, &rd, 0) && rd == n && !FN_SFS_ReadFile(h, &crc, 4, &rd, 0) && rd == 4)
            ok = crc == fnv(fnv(2166136261u, (const uint8_t *)hdr, 8), (const uint8_t *)buf, n);
        FN_SFS_CloseFile(h);
        if (ok) return 1;
    }
    return 0;
}
int g_xsave(app_t *a, int g, char tag, const void *buf, uint32_t n) {
    uint32_t hdr[2] = { X_MAGIC, (uint32_t)(uint8_t)g | (uint32_t)(uint8_t)tag << 8 | n << 16 };
    uint32_t crc = fnv(fnv(2166136261u, (const uint8_t *)hdr, 8), (const uint8_t *)buf, n);
    for (int d = 0; d < 2; d++) {
        uint32_t w1 = 0, w2 = 0, w3 = 0, r1, r2, r3;
        x_path(a, d ? 'E' : 'D', g, tag, 1);
        FN_SFS_CreateDirectory(a->wpath, 0);         /* fails harmlessly if it exists */
        x_path(a, d ? 'E' : 'D', g, tag, 0);
        SFS_HANDLE h = FN_SFS_CreateFile(a->wpath, SFS_MODE_WRITE_CREATE, 0, 0);
        if (!h) continue;
        r1 = FN_SFS_WriteFile(h, hdr, 8, &w1, 0);
        r2 = FN_SFS_WriteFile(h, buf, n, &w2, 0);
        r3 = FN_SFS_WriteFile(h, &crc, 4, &w3, 0);
        FN_SFS_CloseFile(h);
        if (!r1 && !r2 && !r3 && w1 == 8 && w2 == n && w3 == 4) return 1;
    }
    return 0;
}
