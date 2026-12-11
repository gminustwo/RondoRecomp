/* Smooth scrolling (Video > Smooth scrolling, off by default): the PC Engine scrolls by whole
 * pixels, so while Richter walks (1.3125 px a frame, the camera keeping him at screen X 128)
 * the scenery steps 1, 1, 2, 1, 1, 2 px, a judder sharp screens make plain. The camera's place
 * has a fraction (8.8 fixed point, $1E00 + layer in work RAM) the hardware cannot show; this
 * shows it. The picture is built SUBPIX_K_MAX (or fewer) times as wide, from the finished
 * picture (after the graphic enhancements): each row's background moved left by the fraction
 * of the scroll layer it shows, each sprite by its object's layer's (scenery, items and
 * enemies with the camera), except Richter or Maria (whom the camera follows exactly) and what
 * moves with them, the HUD, and anything fixed to the screen (with widescreen's Level ends
 * following the camera at a level's end, the level stands still and these move instead). The
 * game is untouched: only the
 * picture changes, so save states, rewind and RetroAchievements are the same with it on or off.
 * No SDL here, so the headless tool uses it too (rondo_headless --smooth-scroll K). */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pce/pce.h"

#define SUBPIX_K_MAX 8

/* Call before every emulated frame, after wide_frame: on, it watches the game build its sprites
 * (the object each one belongs to, the scroll layers' places) and has the renderer keep its
 * pixel notes (vdc_set_pixel_notes). */
void subpix_frame(Pce *p, bool on);
/* Call after every emulated frame: follows widescreen's Level ends, whose move of the picture
 * has a fraction of its own while it follows the camera. */
void subpix_after_frame(const Pce *p);

/* An object the game fixes to the screen that widescreen moves with the camera itself, in
 * whole pixels, as the room (the throne room's moon behind its window: wide.c): its sprites
 * moved as the camera's layer, not as the game's screen. Kept until turned off; slot < 0x58. */
void subpix_with_camera(int slot, bool on);

/* The last picture (src: w x h pixels, pitch pixels a row; its column 0 is framebuffer column
 * x_off) built k (1 to SUBPIX_K_MAX) times as wide into dst (w * k x h, dst_pitch pixels a row).
 * Returns whether anything in it was moved by a fraction. */
bool subpix_compose(const Pce *p, const uint32_t *src, int x_off, int w, int h, int pitch, uint32_t *dst, int dst_pitch,
                    int k);
