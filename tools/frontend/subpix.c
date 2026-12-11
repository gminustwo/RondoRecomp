/* See subpix.h. */
#include "subpix.h"

#include <string.h>

/* ---- what the game is drawing -----------------------------------------------------------
 * The sprite builder (72:8000, a frame's last step) draws the objects one by one: 72:8066
 * with X = the object's slot writes its sprites into the sprite table in VRAM, one entry
 * after another, zero page $17 counting the entries left from $3F down (so the next entry is
 * $3F - $17). The table goes to the VDC at the vertical blank and is shown with the next
 * picture, as are the scroll layers' places the game copies for the raster splits at that
 * blank (69:4206): both are those of the frame that built the table. So, as the building
 * starts, the layers' places are noted, and as each object is drawn, its sprites' entries
 * get the object's class; the renderer carries the notes along with the table
 * (vdc_sprite_tags_building / _shown). */
#define BUILD_PC 0x8000
#define OBJECT_PC 0x8066
#define BUILD_BANK 0x72
static const uint8_t BUILD_CODE[] = {0x20, 0x2A, 0x40, 0x23, 0x00};               /* JSR $402A; ST2 #0 */
static const uint8_t OBJECT_CODE[] = {0xBD, 0xD0, 0x2C, 0x18, 0x69, 0x40};        /* LDA $2CD0,X; CLC; ADC #$40 */
#define ENTRIES_LEFT 0x17      /* zero page */
#define LAYER_SUB 0x1E00       /* scroll layers 0-7 (0 the camera): X fraction, low byte, high byte */
#define LAYER_LO 0x1E08
#define LAYER_HI 0x1E10
#define OBJ_FLAGS 0x10F0       /* bit 0: fixed to the screen */
#define OBJ_LAYER 0x0F38       /* & 7: the scroll layer the object moves with (0 the camera) */
#define PLAYER_LAST 0x04       /* slots 0-4: Richter or Maria, and what moves with them (the whip) */
#define HUD_FIRST 0x54         /* slots $54-$57: the stage's title, the boss's bar, the HUD */

/* the tags (VDC_TAGS bytes) */
#define T_CLASS 0              /* 64: each sprite table entry's class: a scroll layer (0-7), */
#define SCREEN 0xFE            /* ... where the game's screen puts it (Richter: the camera follows
                                * him exactly; anything fixed to the screen), */
#define HUD 0xFF               /* ... or where the picture's edge puts it (the HUD, which widescreen
                                * keeps at the picture's edge; and entries nothing has claimed) */
#define T_SUB 64               /* 8 each: the layers' fraction, low and high byte */
#define T_LO 72
#define T_HI 80
#define T_STAMP 88             /* 2: the game frame (low 16 bits) the table was built in */
#define T_VALID 90             /* 1 once a build has been seen */
#define STALE_FRAMES 4         /* a table built longer ago than this is not trusted */

static bool with_camera[0x58];   /* (subpix_with_camera) */
void subpix_with_camera(int slot, bool on)
{
    if (slot >= 0 && slot < (int)sizeof with_camera) with_camera[slot] = on;
}

static void (*chain)(Pce *, void *);   /* the dispatch hook that was there (widescreen's) */
static void *chain_ctx;
static bool watching;

static bool code_is(const Pce *p, uint16_t pc, const uint8_t *code, size_t n)
{
    const uint8_t *g = p->page[BUILD_BANK];
    return g && (size_t)(pc & 0x1FFF) + n <= 0x2000 && !memcmp(g + (pc & 0x1FFF), code, n);
}

static void on_entry(Pce *p, void *ctx)
{
    (void)ctx;
    uint16_t pc = p->cpu.pc;
    if (watching && (pc == BUILD_PC || pc == OBJECT_PC) && p->cpu.mpr[4] == BUILD_BANK) {
        uint8_t *t = vdc_sprite_tags_building();
        const uint8_t *r = p->wram;
        if (pc == BUILD_PC && code_is(p, pc, BUILD_CODE, sizeof BUILD_CODE)) {
            /* (each entry keeps its class until an object's sprites are written there: in a
             * slow frame the table can go to the VDC half rebuilt, the rest last frame's) */
            if (!t[T_VALID]) memset(t + T_CLASS, HUD, 64);
            memcpy(t + T_SUB, r + LAYER_SUB, 8);
            memcpy(t + T_LO, r + LAYER_LO, 8);
            memcpy(t + T_HI, r + LAYER_HI, 8);
            t[T_STAMP] = (uint8_t)p->frame;
            t[T_STAMP + 1] = (uint8_t)(p->frame >> 8);
            t[T_VALID] = 1;
        } else if (pc == OBJECT_PC && code_is(p, pc, OBJECT_CODE, sizeof OBJECT_CODE)) {
            int slot = p->cpu.x, next = 0x3F - r[ENTRIES_LEFT];
            uint8_t c;
            if (slot >= HUD_FIRST) c = HUD;
            else if (slot < (int)sizeof with_camera && with_camera[slot]) c = 0;
            else if (slot <= PLAYER_LAST || (r[OBJ_FLAGS + slot] & 1)) c = SCREEN;
            else c = r[OBJ_LAYER + slot] & 7;
            /* (from here on: the next object's own overwrite theirs) */
            if (next >= 0 && next < 64) memset(t + T_CLASS + next, c, (size_t)(64 - next));
        }
    }
    if (chain) chain(p, chain_ctx);
}

void subpix_frame(Pce *p, bool on)
{
    watching = on;
    vdc_set_pixel_notes(on);
    if (p->on_entry != on_entry) {   /* (after widescreen's, which it calls on) */
        chain = p->on_entry;
        chain_ctx = p->on_entry_ctx;
        p->on_entry = on_entry;
        p->on_entry_ctx = NULL;
    }
}

/* Widescreen's Level ends moves the picture over at a level's ends (vdc_fb_shift), and while
 * the camera is within the width it adds, the move follows the camera pixel for pixel, the
 * other way: the level stands still on the screen and the game's screen (Richter, the HUD's
 * old place) slides across it. The move is whole pixels, worked out from the camera's whole
 * pixels, so then the camera's fraction belongs to the game's screen, not the level. It is
 * seen from the pictures themselves: the shift going one way by as much as the camera goes the
 * other. (In 4:3 the shift is 0.) */
static struct {
    bool seen;
    int cam, shift;
    bool tracks;
} level;

void subpix_after_frame(const Pce *p)
{
    const uint8_t *t = vdc_sprite_tags_shown();
    if (!t[T_VALID] || !p->vdc.fb_wide) {
        level.seen = level.tracks = false;
        return;
    }
    int cam = t[T_HI] << 8 | t[T_LO], shift = vdc_fb_shift();
    if (level.seen) {
        int dc = (int16_t)(uint16_t)(cam - level.cam), ds = shift - level.shift;
        if (dc != 0 && dc >= -16 && dc <= 16) {
            if (ds == -dc) level.tracks = true;
            else if (ds == 0) level.tracks = false;
        } else if (dc != 0) {
            level.tracks = false;   /* (a jump: a new room) */
        }
    }
    level.seen = true;
    level.cam = cam;
    level.shift = shift;
}

/* ---- the picture ------------------------------------------------------------------------ */

static inline void fill(uint32_t *o, int a, int b, int limit, uint32_t c)
{
    if (a < 0) a = 0;
    if (b > limit) b = limit;
    for (int i = a; i < b; i++) o[i] = c;
}

/* a fraction (1/256 px, any sign) in 1/k px, rounded down */
static inline int in_k(int v, int k) { return v >= 0 ? v * k >> 8 : -((-v * k + 255) >> 8); }

bool subpix_compose(const Pce *p, const uint32_t *src, int x_off, int w, int h, int pitch, uint32_t *dst, int dst_pitch,
                    int k)
{
    const uint8_t *t = vdc_sprite_tags_shown();
    uint16_t stamp = (uint16_t)(t[T_STAMP] | t[T_STAMP + 1] << 8);
    bool valid = t[T_VALID] && (uint16_t)((uint16_t)p->frame - stamp) <= STALE_FRAMES;
    if (k < 1) k = 1;
    if (k > SUBPIX_K_MAX) k = SUBPIX_K_MAX;
    /* how far each class moves left, in 1/k px: a layer by its fraction, less the picture's own
     * while Level ends follows the camera (see above); the game's screen by the picture's */
    int pic = valid && level.tracks ? t[T_SUB] : 0;
    int shift[8] = {0}, layer_x[8], screen = valid ? in_k(-pic, k) : 0;
    for (int l = 0; l < 8; l++) {
        if (valid) shift[l] = in_k(t[T_SUB + l] - pic, k);
        layer_x[l] = (t[T_HI + l] << 8 | t[T_LO + l]) & 0x1FF;
    }
    const uint16_t *rows = vdc_row_scroll();
    const uint8_t *entries = vdc_sprite_entries();
    const uint32_t *under = vdc_bg_pixels();
    int W = w * k;
    bool moved = false;
    for (int y = 0; y < h; y++) {
        const uint32_t *s = src + (size_t)y * (size_t)pitch;
        const uint8_t *e = entries + (size_t)y * PCE_FB_MAX_W + x_off;
        const uint32_t *u = under + (size_t)y * VDC_BG_PITCH + x_off;
        uint32_t *o = dst + (size_t)y * (size_t)dst_pitch;
        /* the row's background: the layer whose X it was drawn with (the camera's first) */
        int sb = 0;
        if (valid) {
            int bx = rows[y] & 0x1FF;
            for (int l = 0; l < 8; l++)
                if (layer_x[l] == bx) {
                    sb = shift[l];
                    break;
                }
        }
        moved |= sb != 0;
        for (int x = 0; x <= w; x++) {   /* (and the column past the edge, as far as it shows) */
            uint32_t c = x < w && e[x] == VDC_ENTRY_NONE ? s[x] : u[x];
            /* (moved right, the first column stands in for the one before it) */
            fill(o, x ? x * k - sb : 0, x * k - sb + k, W, c);
        }
        /* the sprites, each by its class */
        for (int x = 0; x < w; x++) {
            if (e[x] == VDC_ENTRY_NONE) continue;
            int sh = 0;
            if (valid && e[x] < 64) {
                uint8_t c = t[T_CLASS + e[x]];
                sh = c < 8 ? shift[c] : c == SCREEN ? screen : 0;
            }
            moved |= sh != 0;
            fill(o, x * k - sh, x * k - sh + k, W, s[x]);
        }
    }
    return moved;
}
