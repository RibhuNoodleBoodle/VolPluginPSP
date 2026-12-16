#include <pspkernel.h>
#include <pspctrl.h>
#include <pspctrl_kernel.h>
#include <pspdisplay.h>
#include <pspdisplay_kernel.h>
#include <pspimpose_driver.h>
#include <pspinit.h>
#include <psploadcore.h>
#include <systemctrl.h>

#include "osd.h"

PSP_MODULE_INFO("VolPluginXMB", PSP_MODULE_KERNEL, 1, 0);

#define MAX_VOL            30
#define MIN_BRT            10
#define MAX_BRT            100
#define BRT_STEP           5
#define POLL_INTERVAL_US   16000     /* ~60 Hz */
#define REPEAT_DELAY_US    350000    /* Initial hold delay before stepping */
#define REPEAT_RATE_US     180000    /* Step interval while holding */
#define BRT_REPEAT_RATE_US 120000    /* Brightness step interval while holding */
#define FULL_HOLD_US       5000000   /* 5 seconds for full mute / full volume */

/* NIDs verified against PSPSDK 6.6x libraries */
#define NID_DISPLAY_SET_FRAMEBUF   0x289D82FE
#define NID_CTRL_PEEK_POSITIVE     0x3A622550
#define NID_CTRL_PEEK_NEGATIVE     0xC152080A
#define NID_CTRL_READ_POSITIVE     0x1F803938
#define NID_CTRL_READ_NEGATIVE     0x60B81F86

typedef int (*DisplaySetFrameBufFn)(void *topaddr, int bufferwidth, int pixelformat, int sync);
typedef int (*CtrlBufferFn)(SceCtrlData *pad_data, int count);

static DisplaySetFrameBufFn orig_sceDisplaySetFrameBuf = NULL;
static CtrlBufferFn orig_sceCtrlPeekPos = NULL;
static CtrlBufferFn orig_sceCtrlPeekNeg = NULL;
static CtrlBufferFn orig_sceCtrlReadPos = NULL;
static CtrlBufferFn orig_sceCtrlReadNeg = NULL;

static volatile int g_running = 1;
static volatile int g_vol_mode = 0;
static volatile int g_vol = 0;
static volatile int g_muted = 0;
static volatile int g_brightness = 60;
static volatile int g_brt_unk = 0;
static volatile int g_hold_dir = 0;
static volatile int g_hold_pct = 0;
static volatile u32 g_suppress_home_until_release = 0;

/* Sub-system VSH modules that indicate the user is NOT on the base XMB screen. */
static const char *const g_sub_modules[] = {
    "VshCtrlSatelite",
    "htmlviewer_plugin_module",
    "sceVshOSK_Module",
    "camera_plugin_module",
    "music_player_module",
    "music_player_plugin_module",
    "video_plugin_module",
    "video_main_plugin_module",
    "photo_player_module",
    "photo_player_plugin_module",
    "savedata_plugin_module",
    "netconf_plugin_module",
    "update_plugin_module",
    "rss_main_plugin_module",
    "skype_main_plugin_module",
    "oneseg_plugin_module",
    "premo_plugin_module",
    "np_signup_plugin_module",
    "store_browser_plugin_module",
    "dd_helper_module",
};

static int is_base_xmb(void) {
    if (sceKernelInitKeyConfig() != PSP_INIT_KEYCONFIG_VSH)
        return 0;
    if (!sceKernelFindModuleByName("vsh_module"))
        return 0;

    for (unsigned int i = 0; i < sizeof(g_sub_modules) / sizeof(g_sub_modules[0]); i++) {
        if (sceKernelFindModuleByName(g_sub_modules[i]))
            return 0;
    }
    return 1;
}

static void sync_impose_state(void) {
    int v = sceImposeGetParam(PSP_IMPOSE_MAIN_VOLUME);
    int m = sceImposeGetParam(PSP_IMPOSE_MUTE);
    int b = 0, u = 0;
    sceDisplayGetBrightness(&b, &u);
    if (v >= 0) g_vol = v;
    if (m >= 0) g_muted = (m != 0);
    if (b >= MIN_BRT && b <= MAX_BRT) {
        g_brightness = b;
        g_brt_unk = u;
    }
}

static void apply_brightness(int brt) {
    if (brt < MIN_BRT) brt = MIN_BRT;
    if (brt > MAX_BRT) brt = MAX_BRT;
    sceDisplaySetBrightness(brt, g_brt_unk);
    g_brightness = brt;
}

static void apply_volume(int vol, int mute) {
    if (vol < 0) vol = 0;
    if (vol > MAX_VOL) vol = MAX_VOL;
    sceImposeSetParam(PSP_IMPOSE_MUTE, mute ? 1 : 0);
    sceImposeSetParam(PSP_IMPOSE_MAIN_VOLUME, vol);
    g_vol = vol;
    g_muted = mute ? 1 : 0;
}

static int filter_ctrl_call(CtrlBufferFn orig, SceCtrlData *pad_data, int count, int negative) {
    int ret = orig(pad_data, count);
    if (ret > 0 && pad_data) {
        u32 mask = 0;
        if (g_vol_mode)
            mask |= PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_UP | PSP_CTRL_DOWN | PSP_CTRL_HOME;
        else if (g_suppress_home_until_release)
            mask |= PSP_CTRL_HOME;

        if (mask) {
            for (int i = 0; i < ret; i++) {
                if (negative)
                    pad_data[i].Buttons |= mask;
                else
                    pad_data[i].Buttons &= ~mask;
            }
        }
    }
    return ret;
}

static int hooked_sceCtrlPeekPos(SceCtrlData *pad_data, int count) {
    return filter_ctrl_call(orig_sceCtrlPeekPos, pad_data, count, 0);
}
static int hooked_sceCtrlPeekNeg(SceCtrlData *pad_data, int count) {
    return filter_ctrl_call(orig_sceCtrlPeekNeg, pad_data, count, 1);
}
static int hooked_sceCtrlReadPos(SceCtrlData *pad_data, int count) {
    return filter_ctrl_call(orig_sceCtrlReadPos, pad_data, count, 0);
}
static int hooked_sceCtrlReadNeg(SceCtrlData *pad_data, int count) {
    return filter_ctrl_call(orig_sceCtrlReadNeg, pad_data, count, 1);
}

static int hooked_sceDisplaySetFrameBuf(void *topaddr, int bufferwidth, int pixelformat, int sync) {
    if (g_vol_mode && topaddr) {
        osd_draw_volume(topaddr, bufferwidth, pixelformat,
                        g_vol, g_muted, g_brightness, g_hold_dir, g_hold_pct);
    }
    return orig_sceDisplaySetFrameBuf(topaddr, bufferwidth, pixelformat, sync);
}

static int install_hooks(void) {
    orig_sceDisplaySetFrameBuf = (DisplaySetFrameBufFn)sctrlHENFindFunction(
        "sceDisplay_Service", "sceDisplay", NID_DISPLAY_SET_FRAMEBUF);
    orig_sceCtrlPeekPos = (CtrlBufferFn)sctrlHENFindFunction(
        "sceController_Service", "sceCtrl", NID_CTRL_PEEK_POSITIVE);
    orig_sceCtrlPeekNeg = (CtrlBufferFn)sctrlHENFindFunction(
        "sceController_Service", "sceCtrl", NID_CTRL_PEEK_NEGATIVE);
    orig_sceCtrlReadPos = (CtrlBufferFn)sctrlHENFindFunction(
        "sceController_Service", "sceCtrl", NID_CTRL_READ_POSITIVE);
    orig_sceCtrlReadNeg = (CtrlBufferFn)sctrlHENFindFunction(
        "sceController_Service", "sceCtrl", NID_CTRL_READ_NEGATIVE);

    if (!orig_sceDisplaySetFrameBuf || !orig_sceCtrlPeekPos ||
        !orig_sceCtrlPeekNeg || !orig_sceCtrlReadPos || !orig_sceCtrlReadNeg)
        return -1;

    sctrlHENPatchSyscall(orig_sceDisplaySetFrameBuf, hooked_sceDisplaySetFrameBuf);
    sctrlHENPatchSyscall(orig_sceCtrlPeekPos, hooked_sceCtrlPeekPos);
    sctrlHENPatchSyscall(orig_sceCtrlPeekNeg, hooked_sceCtrlPeekNeg);
    sctrlHENPatchSyscall(orig_sceCtrlReadPos, hooked_sceCtrlReadPos);
    sctrlHENPatchSyscall(orig_sceCtrlReadNeg, hooked_sceCtrlReadNeg);
    return 0;
}

static int plugin_thread(SceSize args, void *argp) {
    (void)args;
    (void)argp;

    while (g_running && !sceKernelFindModuleByName("vsh_module"))
        sceKernelDelayThread(100000);

    while (g_running && install_hooks() < 0)
        sceKernelDelayThread(100000);

    sync_impose_state();

    u32 prev_buttons = 0;
    int active_dir = 0;
    SceInt64 hold_start = 0;
    SceInt64 last_step = 0;
    int full_triggered = 0;
    int active_vdir = 0;
    SceInt64 vhold_start = 0;
    SceInt64 vlast_step = 0;

    while (g_running) {
        SceCtrlData pad;
        if (sceCtrlPeekBufferPositive(&pad, 1) <= 0) {
            sceKernelDelayThread(POLL_INTERVAL_US);
            continue;
        }

        u32 btn = pad.Buttons;
        u32 pressed = btn & ~prev_buttons;
        prev_buttons = btn;

        if (!(btn & PSP_CTRL_HOME))
            g_suppress_home_until_release = 0;

        int on_xmb = is_base_xmb();
        if (!on_xmb) {
            if (g_vol_mode) {
                g_vol_mode = 0;
                g_hold_dir = 0;
                g_hold_pct = 0;
                active_dir = 0;
                active_vdir = 0;
            }
            sceKernelDelayThread(POLL_INTERVAL_US);
            continue;
        }

        /* Toggle Volume Control Mode only on base XMB screen */
        if (pressed & PSP_CTRL_HOME) {
            g_vol_mode = !g_vol_mode;
            g_suppress_home_until_release = 1;
            active_dir = 0;
            active_vdir = 0;
            g_hold_dir = 0;
            g_hold_pct = 0;
            full_triggered = 0;
            if (g_vol_mode)
                sync_impose_state();
            sceKernelDelayThread(POLL_INTERVAL_US);
            continue;
        }

        if (!g_vol_mode) {
            sceKernelDelayThread(POLL_INTERVAL_US);
            continue;
        }

        /* Keep OSD synced with hardware volume */
        sync_impose_state();

        int dir = 0;
        if ((btn & PSP_CTRL_LEFT) && !(btn & PSP_CTRL_RIGHT))
            dir = -1;
        else if ((btn & PSP_CTRL_RIGHT) && !(btn & PSP_CTRL_LEFT))
            dir = 1;

        SceInt64 now = sceKernelGetSystemTimeWide();

        if (dir == 0) {
            active_dir = 0;
            full_triggered = 0;
            g_hold_dir = 0;
            g_hold_pct = 0;
        } else if (dir != active_dir) {
            /* Initial D-pad press: step volume by 1 immediately */
            active_dir = dir;
            hold_start = now;
            last_step = now + REPEAT_DELAY_US - REPEAT_RATE_US;
            full_triggered = 0;
            g_hold_dir = dir;
            g_hold_pct = 0;

            if (dir < 0)
                apply_volume(g_vol > 0 ? g_vol - 1 : 0, (g_vol <= 1 && g_muted) ? 1 : 0);
            else
                apply_volume(g_vol < MAX_VOL ? g_vol + 1 : MAX_VOL, 0);
        } else {
            SceInt64 held = now - hold_start;
            int pct = (held >= FULL_HOLD_US) ? 100 : (int)((u32)held / (FULL_HOLD_US / 100));
            g_hold_dir = dir;
            g_hold_pct = full_triggered ? 100 : pct;

            if (!full_triggered && held >= FULL_HOLD_US) {
                /* Held for 5 seconds: jump to full mute or full volume */
                full_triggered = 1;
                if (dir < 0)
                    apply_volume(0, 1);
                else
                    apply_volume(MAX_VOL, 0);
            } else if (!full_triggered && held >= REPEAT_DELAY_US && (now - last_step) >= REPEAT_RATE_US) {
                last_step = now;
                if (dir < 0)
                    apply_volume(g_vol > 0 ? g_vol - 1 : 0, (g_vol == 0) ? g_muted : 0);
                else
                    apply_volume(g_vol < MAX_VOL ? g_vol + 1 : MAX_VOL, 0);
            }
        }

        /* D-pad Up / Down controls screen brightness */
        int vdir = 0;
        if ((btn & PSP_CTRL_UP) && !(btn & PSP_CTRL_DOWN))
            vdir = 1;
        else if ((btn & PSP_CTRL_DOWN) && !(btn & PSP_CTRL_UP))
            vdir = -1;

        if (vdir == 0) {
            active_vdir = 0;
        } else if (vdir != active_vdir) {
            active_vdir = vdir;
            vhold_start = now;
            vlast_step = now + REPEAT_DELAY_US - BRT_REPEAT_RATE_US;
            apply_brightness(g_brightness + vdir * BRT_STEP);
        } else if ((now - vhold_start) >= REPEAT_DELAY_US && (now - vlast_step) >= BRT_REPEAT_RATE_US) {
            vlast_step = now;
            apply_brightness(g_brightness + vdir * BRT_STEP);
        }

        sceKernelDelayThread(POLL_INTERVAL_US);
    }

    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args;
    (void)argp;

    SceUID thid = sceKernelCreateThread("vol_xmb_thread", plugin_thread, 0x18, 0x2000, 0, NULL);
    if (thid >= 0)
        sceKernelStartThread(thid, 0, NULL);

    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args;
    (void)argp;
    g_running = 0;
    g_vol_mode = 0;
    return 0;
}
