#ifndef OSD_H
#define OSD_H

#include <psptypes.h>

/**
 * Draw the persistent Volume Control Mode overlay onto the PSP framebuffer.
 *
 * @param topaddr     Framebuffer base address passed to sceDisplaySetFrameBuf.
 * @param bufferwidth Line stride in pixels.
 * @param pixelformat PSP_DISPLAY_PIXEL_FORMAT_* value.
 * @param vol         Current volume (0..30).
 * @param muted       Non-zero when hardware mute is active.
 * @param brightness  Current backlight brightness (10..100).
 * @param hold_dir    -1 when holding Left, +1 when holding Right, 0 otherwise.
 * @param hold_pct    Hold progress (0..100) toward the 5-second full mute/max action.
 */
void osd_draw_volume(void *topaddr, int bufferwidth, int pixelformat,
                     int vol, int muted, int brightness,
                     int hold_dir, int hold_pct);

#endif
