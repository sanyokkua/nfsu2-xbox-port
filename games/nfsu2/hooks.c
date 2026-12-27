/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * Hand-written replacements and wrappers for lifted NFS Underground 2 (Xbox) functions.
 *
 * regen.sh passes THIS file to the lifter (--exclude-manual), which reads it by line shape:
 *   void sub_XXXXXXXX(void)               a function written by hand here
 *   extern void sub_XXXXXXXX_gen(void);   the lifted body is kept, renamed, and wrapped by the function above
 * and keeps the name of every sub_XXXXXXXX that appears anywhere in the file. Keep every override in this one
 * file, and keep those line shapes.
 *
 * Calling convention used here: thiscall has `this` in ecx, arguments on the guest stack, callee pops them;
 * cdecl callers pop. At entry [esp] is the guest return address and [esp+4] the first argument. A wrapper calls
 * the lifted body (sub_X_gen), which returns for the guest; a replacement must pop its own return address.
 * Memory means guest memory: MEM32(va) and friends. */
#define RECOMP_GENERATED_CODE
#include "recomp_funcs.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#include "nfsu2.h"
#include "common/game_api.h"
#include "xdk/xdk_hooks.h"
#include "kernel/nv2a_backend.h"
#include "kernel/xbox_memory_layout.h"

/* ---- the lifted functions this file replaces or wraps --------------------------------------------------------- */
/* Replaced: sub_002A7EE0, sub_002A9450 (CRT memmove), sub_0033518D (AC'97 channel reset). Wrapped: */

extern void sub_002EB7F0_gen(void);   /* D3D Swap */
extern void sub_002E8F20_gen(void);   /* D3D wait for a fence */
extern void sub_002F1D80_gen(void);   /* D3D vblank handler */
extern void sub_002F22F0_gen(void);   /* D3D PGRAPH software-method handler */
extern void sub_002F0D10_gen(void);   /* D3D: load the DAC palette (the scan-out gamma ramp) */
extern void sub_00072F90_gen(void);   /* stream: read what is buffered */
extern void sub_002535AC_gen(void);   /* asynchronous files: call me back when the operation is done */
extern void sub_0032EB65_gen(void);   /* DirectSound: post a command to the DSP */
extern void sub_000AEA90_gen(void);   /* render one frame: every view's projection, the 3D and the 2D passes */
extern void sub_00337EEC_gen(void);   /* XInputGetState(handle, state), stdcall */
extern void sub_001C6900_gen(void);   /* scenery: an object's size on a 640x480 screen */
extern void sub_0004B320_gen(void);   /* cosine of an angle word (the projection's vertical angle passes here) */
extern void sub_000A33F0_gen(void);   /* a view's projection and frustum */
extern void sub_0013A3C0_gen(void);   /* widescreen: move an FEng package's side objects outward */
extern void sub_001243C0_gen(void);   /* FEng object: offset every key of one animation track */
extern void sub_001890C0_gen(void);   /* game step from the frame time */
extern void sub_00189220_gen(void);   /* seed the random state at boot */
extern void sub_0004ADA0_gen(void);   /* the title's CPU counter read */
extern void sub_001FA720_gen(void);   /* the race world setup (load stage 6) */
extern void sub_0014AED0_gen(void);   /* a race's opponents and grid picked (the race starts) */
extern void sub_0004D8A0_gen(void);   /* ms since a counter stamp */
extern void sub_0004F0F0_gen(void);   /* profiling: a timed call */
extern void sub_002B1EA0_gen(void);   /* GetTickCount */
extern void sub_001842F0_gen(void);   /* seconds from the title's vblank count */
extern void sub_0004B150_gen(void);   /* random integer below n, global state */
extern void sub_0004B190_gen(void);   /* random float below x, global state */
extern void sub_0004B0D0_gen(void);   /* random integer below n, own state */
extern void sub_0004B100_gen(void);   /* random float below x, own state */
extern void sub_002618F0_gen(void);   /* VP6: decode one movie frame */
extern void sub_00129610_gen(void);   /* a movie's file name */
extern void sub_00076A70_gen(void);   /* audio: take the six volume levels */
extern void sub_001105C0_gen(void);   /* text: the string of a label hash (edx) */
extern void sub_000CE8D0_gen(void);   /* Options > Video: build the screen's rows */
extern void sub_000B5140_gen(void);   /* Speedometer Units row: a message (left, right ...) */
extern void sub_000B51A0_gen(void);   /* Speedometer Units row: show its label and value */
extern void sub_0012B7E0_gen(void);   /* a list row's destructor (thiscall, flags; bit 0 frees it) */

/* Lifted functions called from here (declared in recomp_funcs.h; named so that regen keeps their plain names):
 *   sub_0032BFF0 / sub_0032C012 DirectSound lock / unlock     sub_00334F97 AC'97 channel re-arm
 *   sub_00166300 front end: send a message to its listeners
 *   sub_0003ED50 operator new      sub_0012AF20 a list row's constructor    sub_0015B2E0 a screen: add a list row
 *   sub_0012B3B0 a row's arrow flash      sub_00118BF0 an FEng string: set its text hash
 *   sub_001160C0 a name's hash     sub_00144310 an FEng package: object by hash      sub_00118CE0 an FEng object: hide */

/* ---- guest addresses ------------------------------------------------------------------------------------------ */

#define FLOW_STATE      0x00428E34u   /* the game's flow: 3 front end, 6 race (docs/research/world-facts.md) */
#define STEP_COUNT      0x004289C0u   /* game steps so far */
#define VIDEO_FLAGS     0x003EA5DCu   /* XGetVideoFlags() as read at device creation; bit 0 widescreen */
#define WIDE_FENG       0x00406CD4u   /* byte: the HUD packages built from now on call sub_0013A3C0 (widescreen) */
#define WIDE_WIDTH_2D   0x003996ACu   /* float 853: the 2D pass's width in widescreen */
#define WIDE_SCALE_LOAD 0x0035CA44u   /* float 576/853: the loading screen's 2D x scale in widescreen */

#define DUMMY_RETURN    0x001C69BEu   /* int3 padding: the return address of calls made from here */

/* Call a lifted function with DUMMY_RETURN as its return address: push the arguments last to first, then that address.
 * No function called this way looks at its return address: the title's own code (below 0x221000) has no load from
 * [ebp+4] and no `mov reg, [esp]`, and none of them is one of this file's hooks that key on their caller. cdecl: the
 * caller drops the arguments. */
static void guest_call_cdecl(void (*fn)(void), int nargs, const uint32_t *args)
{
    for (int i = nargs - 1; i >= 0; i--)
        PUSH32(esp, args[i]);
    PUSH32(esp, DUMMY_RETURN);
    fn();
    esp += 4u * (uint32_t)nargs;
}

/* thiscall: the callee pops its own arguments. */
static void guest_call_this(void (*fn)(void), uint32_t self, int nargs, const uint32_t *args)
{
    for (int i = nargs - 1; i >= 0; i--)
        PUSH32(esp, args[i]);
    PUSH32(esp, DUMMY_RETURN);
    ecx = self;
    fn();
}

/* Hand-written code reached by an indirect call (the runtime asks before it gives up). None yet. */
recomp_func_t recomp_lookup_manual(uint32_t va)
{
    (void)va;
    return (recomp_func_t)0;
}

/* ---- XDK library functions (engine/src/xdk/xdk_hooks.h) ---------------------------------------------------------- */

static const XdkAddrs k_xdk = {
    .d3d_device_ptr = 0x002F7798u,
    .ac97_nabm_table = 0x00335DE0u,
    .ds_lock = sub_0032BFF0, .ds_unlock = sub_0032C012, .ac97_rearm = sub_00334F97,
    .ac97_reset_va = 0x0033518Du,
    .ac97_ret_lock = 0x14, .ac97_ret_rearm = 0x67, .ac97_ret_unlock = 0x6F,
};

void sub_002A7EE0(void) { xdk_memmove_cdecl(); }                                /* CRT memmove, linked twice */
void sub_002A9450(void) { xdk_memmove_cdecl(); }
void sub_002E8F20(void) { xdk_d3d_fence(&k_xdk, sub_002E8F20_gen); }
void sub_002F1D80(void) { xdk_d3d_vblank(sub_002F1D80_gen); }
void sub_002F22F0(void) { xdk_d3d_pgraph(sub_002F22F0_gen); }
void sub_002F0D10(void) { xdk_d3d_dac_palette(sub_002F0D10_gen); }
void sub_0032EB65(void) { xdk_dsound_dsp_post(sub_0032EB65_gen); }
void sub_0033518D(void) { xdk_ac97_reset(&k_xdk); }

/* D3D Swap (stdcall, flags): the frame ends before the Swap writes its fence, and the next one is drawn for the Picture
 * row's shape of this moment. */
void sub_002EB7F0(void)
{
    xdk_d3d_frame_end();
    sub_002EB7F0_gen();
}

/* ---- streams -------------------------------------------------------------------------------------------------- */

/*
 * Streaming: two locks are always taken in one order. The game's main thread takes the streaming lock, then a file
 * queue's lock (0x00186D00). The file thread took them the other way round: this function (asynchronous files: call me
 * back when the operation is done) runs the callback at once, inside the queue's lock, when the operation is done
 * already, and streaming's callbacks take the streaming lock. Each thread then waited for the other for ever. For those
 * two callbacks the streaming lock comes first. It is recursive; nothing here waits for the disc.
 */
#define NFSU2_STREAMING_LOCK  0x0042876Cu
#define NFSU2_STREAMING_OPENED 0x00185A10u   /* the file is open: queue its first read */
#define NFSU2_STREAMING_READ   0x00183B70u   /* the read is done */

void sub_002535AC(void)
{
    const uint32_t callback = MEM32(esp + 8);
    uint32_t result;

    if (callback != NFSU2_STREAMING_OPENED && callback != NFSU2_STREAMING_READ) {
        sub_002535AC_gen();
        return;
    }
    ecx = NFSU2_STREAMING_LOCK;
    PUSH32(esp, 0x002535ACu);
    sub_00251C41();                      /* take */
    sub_002535AC_gen();
    result = eax;
    ecx = NFSU2_STREAMING_LOCK;
    PUSH32(esp, 0x002535ACu);
    sub_00251C4C();                      /* release */
    eax = result;
}

/*
 * Stream reader at 0x00072F90. It looks at the pending bytes (+8) and the descriptor pointer (+0xC) before it takes
 * its lock. Another guest thread fills both, so the reader can see bytes while the pointer is not written yet, and
 * crashes. In that case we answer "nothing to read now"; the callers ask again later.
 */
#define NFSU2_STREAM_TAG 0x4d525453u /* "STRM" */

void sub_00072F90(void)
{
    const uint32_t stream = MEM32(esp + 4);

    /* A null stream and a wrong tag are handled by the game's code. */
    if (stream == 0 || MEM32(MEM32(stream)) != NFSU2_STREAM_TAG) {
        sub_00072F90_gen();
        return;
    }

    /*
     * The pointer alone decides. Once it is usable it stays so for the game's later reads. While it is not, the game's
     * code must not run even if nothing is pending now: it reads +8 again, and bytes may have arrived by then.
     */
    if (nfsu2_stream_desc_usable(MEM32(stream + 0xc))) {
        sub_00072F90_gen();
        return;
    }

    /* With nothing pending this is just what the game would answer, so only wait when bytes are there. */
    if (MEM32(stream + 8) != 0) {
        recomp_spin_yield();
    }
    eax = 0;
    esp += 4; /* ret: drop the return address, the caller removes the argument */
}

/* ---- NFSU2_WATCH=<dir>: a dev tool for finding game facts ------------------------------------------------------
 * Once per rendered frame (game thread): logs each change of the flow state, and looks in <dir> for request files,
 * which it deletes: "snap" (its text is a label) writes the first 64 MB of guest memory to <dir>/<label>.bin; "shot"
 * takes an overlay shot (NFSU2_OVERLAY_SHOT); "key" presses the key it names; "f1" presses F1 (opens or closes the settings menu). "peek" (kept)
 * lists guest addresses, one a line, "A" or "A+off" (the word at A, then +off); their values are logged each frame
 * one of them changes. Off unless set. */
static double wall_s(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + t.tv_nsec / 1e9;
}

static int take_file(const char *dir, const char *name, char *text, size_t cap)
{
    char path[600];
    FILE *f;
    size_t n = 0;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (access(path, F_OK) != 0)
        return 0;
    if ((f = fopen(path, "r")) != NULL) {
        n = fread(text, 1, cap - 1, f);
        fclose(f);
    }
    text[n] = 0;
    while (n && (text[n - 1] == '\n' || text[n - 1] == ' '))
        text[--n] = 0;
    unlink(path);
    return 1;
}

static unsigned s_lod_count[4];       /* sub_001C6900's counts for the [lod] line */
static float s_detail = 1.0f;          /* the detail factor in use this frame */

static void watch_frame(void)
{
    static int on = -1;
    static const char *dir;
    static unsigned frame;
    static uint32_t watch_flow = ~0u, last_nis;
    static double t0;
    static uint32_t peek_a[16], peek_off[16], peek_v[16];
    static int peek_n, peek_deref[16];
    char text[256];
    uint32_t flow;
    int changed = 0;

    if (on < 0) {
        dir = getenv("NFSU2_WATCH");
        on = dir && *dir;
        t0 = wall_s();
    }
    if (!on)
        return;
    frame++;
    flow = MEM32(FLOW_STATE);
    if (flow != watch_flow) {
        fprintf(stderr, "[watch] frame %u, %.1f s: flow %u -> %u, step %u\n", frame, wall_s() - t0, watch_flow, flow,
                MEM32(STEP_COUNT));
        watch_flow = flow;
    }
    if (MEM32(0x0038DBB0u) != last_nis) {   /* the race intro's camera sequence ("playing" word) */
        fprintf(stderr, "[watch] frame %u, %.1f s: NIS %u -> %u, step %u\n", frame, wall_s() - t0, last_nis,
                MEM32(0x0038DBB0u), MEM32(STEP_COUNT));
        last_nis = MEM32(0x0038DBB0u);
    }
    if (frame % 60 == 0) {
        fprintf(stderr, "[lod] frames %u-%u, detail x%.0f: scenery sizes > 1: %u original, %u scaled; >= 32: %u, %u\n",
                frame - 59, frame, s_detail, s_lod_count[0], s_lod_count[1], s_lod_count[2], s_lod_count[3]);
        memset(s_lod_count, 0, sizeof s_lod_count);
    }
    if (frame % 8 == 0) {
        if (take_file(dir, "snap", text, sizeof text)) {
            char path[600];
            FILE *f;
            snprintf(path, sizeof path, "%s/%s.bin", dir, text[0] ? text : "snap");
            if ((f = fopen(path, "wb")) != NULL) {
                fwrite((const void *)XBOX_PTR(0), 1, 0x04000000u, f);
                fclose(f);
            }
            fprintf(stderr, "[watch] frame %u, %.1f s: snapshot %s (flow %u, step %u)\n", frame, wall_s() - t0, path,
                    flow, MEM32(STEP_COUNT));
        }
        if (take_file(dir, "shot", text, sizeof text)) {
            nfsu2_dev_overlay('s');
            fprintf(stderr, "[watch] frame %u, %.1f s: shot (flow %u, step %u)\n", frame, wall_s() - t0, flow,
                    MEM32(STEP_COUNT));
        }
        if (take_file(dir, "key", text, sizeof text)) {   /* a key name for the overlay: Down, Right, Return ... */
            nfsu2_dev_key(text);
            fprintf(stderr, "[watch] frame %u: key %s\n", frame, text);
        }
        if (take_file(dir, "f1", text, sizeof text)) {
            nfsu2_dev_overlay('f');
            fprintf(stderr, "[watch] frame %u, %.1f s: F1 (flow %u, step %u)\n", frame, wall_s() - t0, flow,
                    MEM32(STEP_COUNT));
        }
    }
    if (frame % 30 == 1) {
        char path[600], line[64];
        FILE *f;
        snprintf(path, sizeof path, "%s/peek", dir);
        peek_n = 0;
        if ((f = fopen(path, "r")) != NULL) {
            while (peek_n < 16 && fgets(line, sizeof line, f)) {
                char *plus = strchr(line, '+');
                peek_a[peek_n] = (uint32_t)strtoul(line, NULL, 16);
                peek_deref[peek_n] = plus != NULL;
                peek_off[peek_n] = plus ? (uint32_t)strtoul(plus + 1, NULL, 16) : 0;
                if (peek_a[peek_n])
                    peek_n++;
            }
            fclose(f);
        }
    }
    for (int i = 0; i < peek_n; i++) {
        uint32_t a = peek_a[i], v;
        if (peek_deref[i]) {
            uint32_t p = a < 0x04000000u ? MEM32(a) : 0;
            v = p >= 0x10000u && p < 0x04000000u - peek_off[i] ? MEM32(p + peek_off[i]) : 0xDEADDEADu;
        } else {
            v = a < 0x04000000u ? MEM32(a) : 0;
        }
        changed |= v != peek_v[i];
        peek_v[i] = v;
    }
    if (changed) {
        fprintf(stderr, "[peek] frame %u step %u flow %u:", frame, MEM32(STEP_COUNT), flow);
        for (int i = 0; i < peek_n; i++) {
            float fv;
            memcpy(&fv, &peek_v[i], 4);
            fprintf(stderr, " %08X=%08X(%g)", peek_a[i] + peek_off[i], peek_v[i], fv);
        }
        fprintf(stderr, "\n");
    }
}

/* ---- Detail distance -------------------------------------------------------------------------------------------
 * The game picks a model by an object's size on a 640x480 screen. Scenery: sub_001C6900 (cdecl: view, centre, radius)
 * returns that size (the view's 320 / tan(half the horizontal angle) x radius / distance, truncated); its only caller,
 * the instance drawer sub_001C69C0, draws nothing at 1 or less, then nothing under 16/17/23/32 (by flags and detail
 * level) and picks the model by the size. Cars: sub_0020BC50 and sub_00204D60 step down from the car's finest model
 * while its size (sub_00098370) is under the .rdata tables {120, 45, 20, 0} at 0x35EBA4 and {80, 40, 20, 0} at
 * 0x35EBB4; 18 at 0x35EBC4 is the same measure. NFSU2_DETAIL_DISTANCE (1 = the original, 2, 4, 6, 8) multiplies the
 * scenery size and divides the car values, so finer models hold that many times as far. Read every frame. */
#define CAR_LOD_TABLE 0x0035EBA4u
static const float k_car_lod[9] = {120.0f, 45.0f, 20.0f, 0.0f, 80.0f, 40.0f, 20.0f, 0.0f, 18.0f};
volatile float nfsu2_detail_distance = -1.0f;

static void detail_frame(void)
{
    static float applied = -1.0f;
    static int table_ok = -1;
    float k = nfsu2_detail_distance;

    if (k < 0.0f) {                                /* not set by the menu: the variable, else the original */
        k = nfsu2_detail_factor(getenv("NFSU2_DETAIL_DISTANCE"));
        nfsu2_detail_distance = k;
    }
    if (table_ok < 0) {
        table_ok = 1;
        for (int i = 0; i < 9; i++)
            table_ok &= MEMF(CAR_LOD_TABLE + 4u * (uint32_t)i) == k_car_lod[i];
        if (!table_ok)
            fprintf(stderr, "[detail] car tables not as expected: cars keep the original distances\n");
    }
    if (k != applied) {
        fprintf(stderr, "[detail] distance x%.0f%s\n", k, k == 1.0f ? " (original)" : "");
        if (table_ok)
            for (int i = 0; i < 9; i++)
                MEMF(CAR_LOD_TABLE + 4u * (uint32_t)i) = k_car_lod[i] / k;
        applied = k;
    }
    s_detail = k;
}

/* cdecl (object, centre, radius): the object's size on screen. The size is scaled by the factor; the [lod] line of
 * NFSU2_WATCH counts the sizes over 1 (drawn) and at 32 or more (past every cut-off), as computed and as scaled. */
void sub_001C6900(void)
{
    float k = s_detail;
    int raw;
    sub_001C6900_gen();
    raw = (int)eax;
    eax = (uint32_t)nfsu2_detail_size(raw, k);
    s_lod_count[0] += raw > 1;
    s_lod_count[1] += (int)eax > 1;
    s_lod_count[2] += raw >= 32;
    s_lod_count[3] += (int)eax >= 32;
}

/* ---- Picture shape ---------------------------------------------------------------------------------------------
 * The title draws real 16:9 when the kernel's video flags say widescreen: it reads XGetVideoFlags once, at device
 * creation (sub_000A2680: [0x3EA5DC], byte [0x406CD4], the D3D widescreen present flag), and then, every frame:
 *   - each view's projection (sub_000A33F0): vertical angle = horizontal angle x 0.5625 (widescreen) or 0.75;
 *   - the 2D pass (sub_000AE590): x scale 576 / 853 (widescreen) or 576 / 640; the loading screen (sub_001C1920)
 *     576/853 from [0x35CA44];
 *   - FEng packages built while byte [0x406CD4] is set (the race HUD screens, Chyron_IG.fng) have their side objects
 *     moved outward by 106.67 (sub_0013A3C0).
 * Here one value, xbox_video_frame_aspect() (4:3, 16:9 or the screen's), read every frame, drives all of them: at 4:3 the
 * title's own 4:3 (widescreen bit off), at 16:9 its own 16:9 (bit on, nothing changed), in between the same rules with
 * the shape's own numbers (vertical ratio 1 / shape, 2D width 480 x shape, HUD shift 320 x (shape x 3/4 - 1)). */
static double s_aspect = 16.0 / 9.0;   /* this frame's shape */
static int s_wide;                     /* this frame: widescreen rules on */

static void hud_reshift(double a);

static int is_16_9(double a) { return fabs(a - 16.0 / 9.0) < 1e-6; }

static void picture_frame(void)
{
    static double said;
    static int boot_wide = -1;
    static uint32_t width_2d, scale_load;   /* the title's own 853 and 576/853 */
    double a = xbox_video_frame_aspect();

    if (boot_wide < 0) {
        boot_wide = (MEM32(VIDEO_FLAGS) & 1u) != 0;
        width_2d = MEM32(WIDE_WIDTH_2D);
        scale_load = MEM32(WIDE_SCALE_LOAD);
    }
    if (!boot_wide)                    /* the device was made 4:3 (RECOMP_WIDESCREEN=0): leave the title alone */
        return;
    s_aspect = a;
    s_wide = a > 4.0 / 3.0 + 1e-6;
    MEM32(VIDEO_FLAGS) = s_wide ? MEM32(VIDEO_FLAGS) | 1u : MEM32(VIDEO_FLAGS) & ~1u;
    MEM8(WIDE_FENG) = 1;               /* every HUD package is offered to sub_0013A3C0, which does nothing at 4:3 */
    if (is_16_9(a)) {
        MEM32(WIDE_WIDTH_2D) = width_2d;
        MEM32(WIDE_SCALE_LOAD) = scale_load;
    } else {
        MEMF(WIDE_WIDTH_2D) = (float)(480.0 * a);
        MEMF(WIDE_SCALE_LOAD) = (float)(576.0 / (480.0 * a));
    }
    if (a != said) {
        if (said != 0.0)
            hud_reshift(a);
        said = a;
        fprintf(stderr, "[picture] %.3f: %s\n", a, !s_wide ? "the title's 4:3" : is_16_9(a) ? "the title's 16:9"
                                                     : "the title's widescreen rules at this shape");
    }
}

/* Wide view (overlay row "Wide view", NFSU2_WIDE_VIEW: 0 the title's own widescreen, the
 * default, 1 Hor+). Hor+ changes the race slightly: replays of one drive at two shapes under Hor+ part after 2,500 to
 * 4,500 race steps (a traffic car's position in its last bits), while under the title's own view every shape gives the
 * same race. The wider view is also what the title's checks of what is on screen use.
 * The title's own widescreen is Vert-: the 4:3 horizontal angle, less vertical. Hor+ keeps the title's 4:3 vertical
 * angle at every shape and a horizontal angle whose tangent grows by shape x 3/4.
 * The projection builder reads the camera's angle word ([[view+0x40]+0xC4], 65536 a turn) twice: at 0x000A34EC for
 * the horizontal angle (word x 1.1 for player views x 0.5) and at 0x000A351B for the vertical one (word x ratio x 0.5).
 * The word is widened for the first read and put back before the second, where the ratio is the title's 4:3 one; the
 * focal length used for detail (sub_000A33A0 at 0x000A35A5) reads the original word. Read on every projection. */
volatile int nfsu2_wide_view = 0;

static int hor_plus(void)
{
    static int said = -1;
    int on = nfsu2_wide_view != 0;
    if (on != said) {
        said = on;
        fprintf(stderr, "[picture] wide view: %s\n", on ? "Hor+ (the 4:3 vertical angle at every shape)"
                                                        : "the title's own (Vert-)");
    }
    return on;
}

static uint32_t s_hp_cam;              /* Hor+: the camera whose angle word is widened in this projection, or 0 */
static uint16_t s_hp_word;             /* its own word */

static int player_view(uint32_t type) { return type == 1 || type == 2 || (type >= 4 && type <= 7); }

/* The vertical angle's cosine, called from the projection builder (return 0x000A3518) after the title has stored its
 * vertical ratio at [ebp+0xC] (0.5625 or 0.75, x 0.5 split screen, x 1.21 player views; types 9 and 10 a fixed 0.6),
 * which it reads again at 0x000A3531. Between 16:9 and 4:3 the widescreen ratio is scaled to 1 / shape; under Hor+
 * it is the title's 4:3 ratio, worked out as the title does, and the camera's word is put back. */
void sub_0004B320(void)
{
    if (MEM32(esp) == 0x000A3518u && s_wide) {
        uint32_t view = MEM32(g_ebp + 8), type = view ? MEM32(view + 4) : 0;
        if (s_hp_cam) {
            float k = 0.75f;
            if (MEM32(0x003EA648u) == 3u)
                k *= MEMF(0x003408BCu);
            if (player_view(type))
                k *= MEMF(0x0034A978u);
            MEMF(g_ebp + 0xC) = k;
            MEM16(s_hp_cam + 0xC4) = s_hp_word;
            s_hp_cam = 0;
        } else if (!is_16_9(s_aspect) && type != 9 && type != 10) {
            MEMF(g_ebp + 0xC) = nfsu2_wide_ratio(MEMF(g_ebp + 0xC), s_aspect);
        }
    }
    sub_0004B320_gen();
}

/* thiscall (view, ...): the view's matrix block in ecx, projection at +0x40 (m00 +0x40, m11 +0x54). NFSU2_WATCH logs
 * each view type's m00 / m11 when they change (a proof tool for the shapes). */
void sub_000A33F0(void)
{
    static int watch = -1;
    static uint32_t seen[32][2];
    uint32_t m = ecx, view = MEM32(esp + 4), type, cam;

    if (watch < 0)
        watch = getenv("NFSU2_WATCH") != NULL;
    type = view ? MEM32(view + 4) : 99;
    cam = view ? MEM32(view + 0x40) : 0;
    s_hp_cam = 0;
    if (hor_plus() && s_wide && cam && type != 9 && type != 10) {
        double mult = player_view(type) ? 1.1f : 1.0;
        s_hp_word = MEM16(cam + 0xC4);
        MEM16(cam + 0xC4) = nfsu2_hor_plus_word(s_hp_word, mult, s_aspect);
        s_hp_cam = cam;
    }
    sub_000A33F0_gen();
    if (s_hp_cam) {                    /* not put back by the vertical read: put back here */
        MEM16(s_hp_cam + 0xC4) = s_hp_word;
        s_hp_cam = 0;
    }
    if (watch && type < 32 && (MEM32(m + 0x40) != seen[type][0] || MEM32(m + 0x54) != seen[type][1])) {
        seen[type][0] = MEM32(m + 0x40);
        seen[type][1] = MEM32(m + 0x54);
        fprintf(stderr, "[proj] view type %u: m00 %08X (%.6f) m11 %08X (%.6f), picture %.3f\n", type, seen[type][0],
                MEMF(m + 0x40), seen[type][1], MEMF(m + 0x54), s_aspect);
    }
}

/* The widescreen HUD shift. The title moves the side objects of a few FEng packages (HUD_SingleRace.fng,
 * Chyron_IG.fng, ...) once, when they are built: sub_0013A3C0 (cdecl, package name) walks the package's objects and
 * offsets each one's position track by -106.67 (left of the centre) or +106.67 (right) through sub_001243C0
 * (return 0x0013A4E9); objects at the centre stay. Here the offset is this shape's 320 x (shape x 3/4 - 1) (the title's
 * own 106.67 at 16:9) plus 40 toward the edges (nfsu2_hud_edge_shift: no TV overscan on a Mac), and a package already
 * on screen is moved again by the difference when the shape changes, so the Picture row is live. */
typedef struct { uint32_t name, pkg; float applied; } HudPackage;
static HudPackage s_hud[8];
static int s_hud_n;
static float s_hud_move;               /* the offset the running sub_0013A3C0 applies */

/* The loaded package of this name, or 0: sub_0013A230 (cdecl), the title's own lookup at the start of sub_0013A3C0. */
static uint32_t hud_package(uint32_t name)
{
    uint32_t arg = name;
    guest_call_cdecl(sub_0013A230, 1, &arg);
    return eax;
}

/* thiscall (track, vector, relative) on an FEng object. */
void sub_001243C0(void)
{
    if (MEM32(esp) == 0x0013A4E9u) {
        uint32_t v = MEM32(esp + 8);
        float x = MEMF(v), want = x < 0.0f ? -s_hud_move : s_hud_move;
        if (MEMF(v) != want)
            MEMF(v) = want;
    }
    sub_001243C0_gen();
}

static void hud_text(uint32_t name, char *text, int cap)
{
    int i = 0;
    for (; i < cap - 1 && name && MEM8(name + i); i++)
        text[i] = (char)MEM8(name + i);
    text[i] = 0;
}

/* cdecl (package name), called by the title while byte [0x406CD4] is set: always, so that a package built at 4:3 is
 * known too and moves when the shape changes later (the title gates its only two calls, 0x000C659C and 0x0010AC71, on
 * that byte alone; both callers overwrite eax after it). At 4:3 the package is remembered with no offset and the title's
 * function is not run, as the title's own 4:3 does not call it. */
void sub_0013A3C0(void)
{
    uint32_t name = MEM32(esp + 4), pkg = hud_package(name);
    char text[40];
    int i;

    s_hud_move = nfsu2_hud_edge_shift(s_aspect);
    for (i = 0; i < s_hud_n && s_hud[i].name != name; i++)
        ;
    if (i < 8) {
        s_hud[i].name = name;
        s_hud[i].pkg = pkg;
        s_hud[i].applied = s_hud_move;
        s_hud_n += i == s_hud_n;
    }
    hud_text(name, text, sizeof text);
    if (!s_wide) {
        fprintf(stderr, "[picture] HUD package %s: built at 4:3 (the title's layout)\n", text);
        esp += 4;
        return;
    }
    fprintf(stderr, "[picture] HUD package %s: side objects moved out by %.2f\n", text, s_hud_move);
    sub_0013A3C0_gen();
}

/* A shape change: move the packages on screen by the difference. A package built again since (another address) and
 * not seen by sub_0013A3C0 has no offset. */
static void hud_reshift(double a)
{
    float want = nfsu2_hud_edge_shift(a);
    for (int i = 0; i < s_hud_n; i++) {
        uint32_t pkg = hud_package(s_hud[i].name), arg = s_hud[i].name;
        float applied = pkg == s_hud[i].pkg ? s_hud[i].applied : 0.0f;
        char text[40];
        if (!pkg || fabsf(want - applied) < 0.01f)
            continue;
        s_hud_move = want - applied;
        guest_call_cdecl(sub_0013A3C0_gen, 1, &arg);
        s_hud[i].pkg = pkg;
        s_hud[i].applied = want;
        hud_text(s_hud[i].name, text, sizeof text);
        fprintf(stderr, "[picture] HUD package %s on screen: moved by %.2f more (now %.2f)\n", text, s_hud_move, want);
    }
}

/* ---- movies ----------------------------------------------------------------------------------------------------
 * The movies (EA and THX logos, the presenter, the story) are VP6 streams; the title's own decoder runs lifted.
 * Decoding is timed: every 300 frames a [movie] line gives the mean and worst decode time and the frames per second.
 * A held for 1.5 s ends the movie on the screen (NFSU2_SKIP=0: off). When is decided in logic.c; the end is the title's
 * own, for a movie it cannot play: a message to the front end. */
#define MOVIE_SHOWN     0x003FBBF4u   /* not 0, and MOVIE_STATE 1: a movie is on the screen */
#define MOVIE_STATE     0x003FBBFCu
#define FRONT_END       0x00406C60u
#define MSG_MOVIE_END   0xC3960EB9u

static Nfsu2MovieSkip s_movie;
static char s_movie_path[128];

static int movie_skip_on(void)
{
    static int on = -1;
    if (on < 0) {
        on = nfsu2_movie_skip_on(getenv("NFSU2_SKIP"));
        fprintf(stderr, "[movie] hold A for %.1f s to skip a movie: %s\n", NFSU2_MOVIE_HOLD_S,
                on ? "on" : "off (NFSU2_SKIP=0)");
    }
    return on;
}

static int movie_on_screen(void)
{
    return MEM32(MOVIE_SHOWN) != 0 && MEM32(MOVIE_STATE) == 1;
}

/* One pad was read: state is its XINPUT_STATE. A movie that ended is seen here too, as no frame follows its last. */
static void movie_pad(uint32_t handle, uint32_t state)
{
    if (!movie_skip_on())
        return;
    if (!movie_on_screen())
        nfsu2_movie_off(&s_movie);
    nfsu2_movie_pad(&s_movie, handle, MEM8(state + 6), wall_s());
}

/* A frame is about to be decoded. The title's code around the decoder goes on with eax, ecx and edx as they were. */
static void movie_frame(uint32_t decoder)
{
    static const uint32_t end_movie[2] = { MSG_MOVIE_END, 0 };
    uint32_t keep_eax = eax, keep_ecx = ecx, keep_edx = edx;

    if (!movie_skip_on() || !nfsu2_movie_frame(&s_movie, decoder, movie_on_screen(), wall_s()))
        return;
    fprintf(stderr, "[movie] skipped (A held): %s\n", s_movie.path_ok ? s_movie_path : "path not known");
    guest_call_this(sub_00166300, FRONT_END, 2, end_movie);
    eax = keep_eax;
    ecx = keep_ecx;
    edx = keep_edx;
}

static unsigned long s_decode_batch;   /* frames in the current timing batch; a new movie starts a new one */

/* cdecl (decoder, data, size, width, height): one frame into the decoder's next buffer. */
void sub_002618F0(void)
{
    static unsigned long frames;
    unsigned long batch;
    static double sum, worst, batch_t0;
    double t0 = wall_s(), dt;

    movie_frame(MEM32(esp + 4));
    sub_002618F0_gen();
    dt = (wall_s() - t0) * 1000.0;
    if ((batch = ++s_decode_batch) == 1) {
        batch_t0 = t0;
        sum = worst = 0.0;
    }
    frames++;
    sum += dt;
    worst = dt > worst ? dt : worst;
    if (batch == 300) {
        fprintf(stderr, "[movie] decoder: %lu frames so far; the last 300 took %.2f ms each (worst %.2f), "
                        "%.1f frames a second\n", frames, sum / 300.0, worst, 300.0 / (wall_s() - batch_t0));
        s_decode_batch = 0;
    }
}

/* cdecl (buffer, size, name): the title writes a movie's path (a path to the MOVIES folder, the name, a language suffix) into buffer. */
void sub_00129610(void)
{
    uint32_t buf = MEM32(esp + 4);
    sub_00129610_gen();
    s_decode_batch = 0;
    hud_text(buf, s_movie_path, sizeof s_movie_path);
    nfsu2_movie_path(&s_movie);
    fprintf(stderr, "[movie] next: %s\n", s_movie_path);
}

/* ---- the game's volume levels ----------------------------------------------------------------------------------
 * The Xbox game never keeps its Options > Audio levels: they live in the options object (0x406CA0), and the block at
 * 0x406CE8 (+4 speech, +8 menu music, +0xC game music, +0x10 effects, +0x14 engine, +0x18 tires; floats 0..1) is
 * handed to the audio manager by sub_00076A70 (thiscall, the block, ret 4). The profile writer copies them, but
 * nothing reads them back. Here they go to nfsu2x_options.txt. The saved levels are written into the block before the
 * call that applies a profile (from sub_00141070, return 0x00141262), and once at start, for a player without a
 * profile: at the first frame where the audio manager ([0x391F84]) exists and the block holds the game's defaults
 * (non-zero levels), the hook hands them over itself, as a slider does. Every other call (a slider moved) saves the
 * levels that changed. */
#define VOLUME_BLOCK     0x00406CE8u
#define PROFILE_APPLIED  0x00141262u
#define AUDIO_MANAGER    0x00391F84u

static int s_volume_at_start;          /* the start's own hand-over is running */

static void volume_log(const float v[6], const char *how)
{
    fprintf(stderr, "[options] volumes: speech %.0f%%, menu music %.0f%%, game music %.0f%%, effects %.0f%%, "
                    "engine %.0f%%, tires %.0f%%%s\n", v[0] * 100, v[1] * 100, v[2] * 100, v[3] * 100, v[4] * 100,
            v[5] * 100, how);
}

void sub_00076A70(void)
{
    uint32_t from = MEM32(esp), block = MEM32(esp + 4);
    float level[6], saved[6];
    unsigned known = nfsu2_volumes_saved(saved);

    if (block == VOLUME_BLOCK) {
        for (int i = 0; i < 6; i++)
            level[i] = MEMF(block + 4u + 4u * (uint32_t)i);
        if (from == PROFILE_APPLIED || s_volume_at_start) {
            unsigned changed = nfsu2_volumes_restore(level, saved, known);
            for (int i = 0; i < 6; i++)
                MEMF(block + 4u + 4u * (uint32_t)i) = level[i];
            volume_log(level, !known ? " (the game's own; none saved)" : !changed ? " (as saved)"
                              : s_volume_at_start ? " (from the file, at start)" : " (from the file, as the player loads)");
        } else if (nfsu2_volumes_differ(level, saved, known)) {
            nfsu2_volumes_save(level);
            volume_log(level, " (saved)");
        }
    }
    sub_00076A70_gen();
}

/* Once a frame until done: the start's hand-over, when levels are saved. */
static void volume_frame(void)
{
    static int done;
    float saved[6];
    uint32_t mgr, block = VOLUME_BLOCK;
    if (done || !(mgr = MEM32(AUDIO_MANAGER)) || MEMF(VOLUME_BLOCK + 8) == 0.0f || MEMF(VOLUME_BLOCK + 0x10) == 0.0f)
        return;
    done = 1;
    if (!nfsu2_volumes_saved(saved))
        return;
    uint32_t keep_eax = eax, keep_ecx = ecx, keep_edx = edx;
    s_volume_at_start = 1;
    guest_call_this(sub_00076A70, mgr, 1, &block);
    s_volume_at_start = 0;
    eax = keep_eax;
    ecx = keep_ecx;
    edx = keep_edx;
}

/* ---- text for the port's rows -----------------------------------------------------------------------------------
 * The title keeps its language table as (label hash, string address) pairs ([0x3FBC28], [0x3FBC20] of them) and finds
 * a string with sub_001105C0 (hash in edx, address in eax, 0 when missing). The rows below use hashes of their own
 * (0x4E465300 + n, not in the table: checked once it is loaded); their strings live in guest memory taken once. */
#define TEXT_TABLE       0x003FBC28u
#define TEXT_COUNT       0x003FBC20u
#define OWN_HASH(n)      (0x4E465300u + (uint32_t)(n))
#define TEXT_OFF         0x0000CCFAu    /* the title's own "Off" and "On" (Jump Camera's) */
#define TEXT_ON          0x0000063Cu

static const char *const k_own_text[] = {
    "Resolution Scale", "1x", "1.5x", "2x", "2.5x", "3x", "4x", "5x", "6x", "7x", "8x",
    "Aspect Ratio", "4:3", "16:9", "Screen", "Car Reflections", "Every frame",
};
enum { OWN_TEXTS = (int)(sizeof k_own_text / sizeof k_own_text[0]) };
static uint32_t s_own_addr[OWN_TEXTS];

static void own_text_init(void)
{
    uint32_t size = 0, at;
    if (s_own_addr[0])
        return;
    for (int i = 0; i < OWN_TEXTS; i++)
        size += (uint32_t)strlen(k_own_text[i]) + 1;
    at = xbox_ContiguousAlloc(size, 16);
    if (!at) {
        fprintf(stderr, "[options] no guest memory for the rows' text\n");
        return;
    }
    for (int i = 0; i < OWN_TEXTS; i++) {
        uint32_t n = (uint32_t)strlen(k_own_text[i]) + 1;
        memcpy((void *)XBOX_PTR(at), k_own_text[i], n);
        s_own_addr[i] = at;
        at += n;
    }
}

void sub_001105C0(void)
{
    static uint32_t checked_table;
    uint32_t h = edx;

    if (h - OWN_HASH(0) < (uint32_t)OWN_TEXTS && s_own_addr[0]) {
        uint32_t table = MEM32(TEXT_TABLE), count = MEM32(TEXT_COUNT);
        if (table && table != checked_table) {      /* a hash of ours that the title also uses would lose its text */
            checked_table = table;
            for (uint32_t i = 0; i < count; i++)
                if (MEM32(table + 8u * i) - OWN_HASH(0) < (uint32_t)OWN_TEXTS)
                    fprintf(stderr, "[options] text hash %08X is also the title's\n", MEM32(table + 8u * i));
        }
        eax = s_own_addr[h - OWN_HASH(0)];
        esp += 4;
        return;
    }
    sub_001105C0_gen();
}

/* ---- rows in the game's Options > Video screen ------------------------------------------------------------------
 * The screen (sub_000CE8D0) has one row, Screen Size, and the colour calibration panel. Three rows are added after it,
 * the same rows as in the settings menu, and both always show the same value: Resolution Scale, Picture and Car
 * Reflections. Each is a list row of the kind the Gameplay screen builds (0x54 bytes: sub_0003ED50, then
 * sub_0012AF20 on the screen's +0x100 +0x110 +0x118 +0x120 lists, then sub_0015B2E0 adds it), and it gets the
 * Speedometer Units row's own method table (0x34EFD0), as that row does. Only that table points at the row's message
 * handler (slot 1, sub_000B5140) and text refresh (slot 3, sub_000B51A0), and the title reaches them only through it
 * (the handler calls the refresh the same way); both are hooked here and pick out the port's rows by their address,
 * kept from the moment a row is built until the row's destructor (slot 0, sub_0012B7E0) runs. The panel would cover
 * the new rows: its three objects are hidden. */
#define SPEEDO_VTABLE    0x0034EFD0u

enum { VROW_SCALE, VROW_PICTURE, VROW_REFLECT, VROW_N };
static uint32_t s_vrow_live[VROW_N];       /* each port row's address (0 when none) and the choice it shows: the */
static int s_vrow_shown[VROW_N];           /* settings menu can change a value while the screen is up */

static int vrow_kind(uint32_t row)
{
    for (int k = 0; k < VROW_N; k++)
        if (row && row == s_vrow_live[k])
            return k;
    return -1;
}

static int vrow_count(int k)
{
    return k == VROW_SCALE ? nfsu2_option_count(1) : k == VROW_PICTURE ? 3 : nfsu2_option_count(0);
}

static int vrow_get(int k)
{
    return k == VROW_SCALE ? nfsu2_option_get(1) : k == VROW_PICTURE ? nfsu2_picture_get() : nfsu2_option_get(0);
}

static void vrow_set(int k, int choice)
{
    if (k == VROW_SCALE)
        nfsu2_option_set(1, choice);
    else if (k == VROW_PICTURE)
        nfsu2_picture_choose(choice);
    else
        nfsu2_option_set(0, choice);
}

static uint32_t vrow_label(int k)
{
    return OWN_HASH(k == VROW_SCALE ? 0 : k == VROW_PICTURE ? 11 : 15);
}

static uint32_t vrow_value(int k, int choice)
{
    if (k == VROW_SCALE)
        return OWN_HASH(1 + choice);
    if (k == VROW_PICTURE)
        return OWN_HASH(12 + choice);
    return choice == 2 ? OWN_HASH(16) : choice ? TEXT_ON : TEXT_OFF;
}

/* The row's two FEng strings (+0x2C label, +0x30 value) get their text hashes, as the title's refresh does. */
static void vrow_show(uint32_t row, int k)
{
    uint32_t args[2];
    args[0] = MEM32(row + 0x2C);
    args[1] = vrow_label(k);
    guest_call_cdecl(sub_00118BF0, 2, args);
    s_vrow_shown[k] = vrow_get(k);
    args[0] = MEM32(row + 0x30);
    args[1] = vrow_value(k, s_vrow_shown[k]);
    guest_call_cdecl(sub_00118BF0, 2, args);
}

/* Once a frame (game thread): a row on screen whose value was changed elsewhere (the settings menu) shows it. */
static void vrow_frame(void)
{
    for (int k = 0; k < VROW_N; k++) {
        uint32_t row = s_vrow_live[k];
        if (row && vrow_get(k) != s_vrow_shown[k]) {
            uint32_t keep_eax = eax, keep_ecx = ecx, keep_edx = edx;
            vrow_show(row, k);
            eax = keep_eax;
            ecx = keep_ecx;
            edx = keep_edx;
        }
    }
}

/* thiscall (row; flags), ret 4: the destructor of every list row (slot 0 of their tables). A port row that goes is
 * forgotten here, before its memory can be handed to another row. */
void sub_0012B7E0(void)
{
    for (int k = 0; k < VROW_N; k++)
        if (s_vrow_live[k] == ecx)
            s_vrow_live[k] = 0;
    sub_0012B7E0_gen();
}

/* thiscall (row), no stack arguments. */
void sub_000B51A0(void)
{
    uint32_t row = ecx;
    int k = vrow_kind(row);
    if (k < 0) {
        sub_000B51A0_gen();
        return;
    }
    vrow_show(row, k);
    esp += 4;
}

/* thiscall (row; ?, message), ret 8. Left and right step the value (and wrap); then, as for the title's rows, the arrow
 * flash for the message and the text refresh. */
void sub_000B5140(void)
{
    uint32_t row = ecx, msg = MEM32(esp + 8);
    int k = vrow_kind(row), now, next;
    if (k < 0) {
        sub_000B5140_gen();
        return;
    }
    now = vrow_get(k);
    next = nfsu2_menu_step(msg, now, vrow_count(k));
    if (next != now)
        vrow_set(k, next);
    guest_call_this(sub_0012B3B0, row, 1, &msg);
    vrow_show(row, k);
    esp += 12;
}

/* The row is known as the port's before sub_0015B2E0 adds it: adding calls its text refresh. */
static void vrow_add(uint32_t screen, int k)
{
    uint32_t size = 0x54, row, lists[5], add[2];

    guest_call_cdecl(sub_0003ED50, 1, &size);
    row = eax;
    if (!row)
        return;
    lists[0] = screen + 0x100;
    lists[1] = screen + 0x110;
    lists[2] = screen + 0x118;
    lists[3] = screen + 0x120;
    lists[4] = 1;
    guest_call_this(sub_0012AF20, row, 5, lists);
    MEM32(row) = SPEEDO_VTABLE;
    if (s_vrow_live[k])
        fprintf(stderr, "[options] Video row %d: the previous one (0x%08X) was never destroyed\n", k, s_vrow_live[k]);
    s_vrow_live[k] = row;
    add[0] = row;
    add[1] = 1;
    guest_call_this(sub_0015B2E0, screen, 2, add);
}

static void hide_object(uint32_t screen, uint32_t name)
{
    uint32_t args[2];
    guest_call_cdecl(sub_001160C0, 1, &name);
    args[0] = MEM32(screen + 4);
    args[1] = eax;
    guest_call_cdecl(sub_00144310, 2, args);
    if (eax) {
        args[0] = eax;
        guest_call_cdecl(sub_00118CE0, 1, args);
    }
}

/* thiscall (screen), no stack arguments: Options > Video is being built. */
void sub_000CE8D0(void)
{
    uint32_t screen = ecx, keep_esi = esi, keep_edi = edi;
    sub_000CE8D0_gen();
    own_text_init();
    if (!s_own_addr[0])
        return;
    for (int k = 0; k < VROW_N; k++)
        vrow_add(screen, k);
    hide_object(screen, 0x0034F424u);   /* ColorCal_Logo */
    hide_object(screen, 0x0034F414u);   /* ColorCal_Blurb */
    hide_object(screen, 0x0034F3F8u);   /* Colour_Calibration_Backing */
    esi = keep_esi;
    edi = keep_edi;
    fprintf(stderr, "[options] Options > Video: Resolution Scale, Picture and Car Reflections added\n");
}

/* ---- frame and pad --------------------------------------------------------------------------------------------- */

/* cdecl, no arguments: one rendered frame. */
void sub_000AEA90(void)
{
    watch_frame();
    detail_frame();
    picture_frame();
    vrow_frame();
    volume_frame();
    sub_000AEA90_gen();
}


/* ---- game clock: the step lock and its proof tools (steplock.c) ------------------------------------------ */

/* The game step (cdecl, the frame time in seconds at [esp+4]). The step lock gives the main loop's steps the Xbox's
 * frame time; NFSU2_STEP_LOCK=0 leaves the argument as measured. */
void sub_001890C0(void)
{
    uint32_t from = MEM32(esp);
    float dt = MEMF(esp + 4), use = nfsu2_steplock_dt(dt, from);

    if (use != dt)
        MEMF(esp + 4) = use;
    sub_001890C0_gen();
    nfsu2_steplock_after_step();
}

/* NFSU2_PAD_STEPS: the script replaces what the title reads, on its own thread. Then the settings menu's pause press. */
void sub_00337EEC(void)
{
    uint32_t handle = MEM32(esp + 4), state = MEM32(esp + 8);
    sub_00337EEC_gen();
    if (eax == 0) {
        nfsu2_steplock_pad_state(state);
        movie_pad(handle, state);               /* what the title sees, so a pad script can skip too */
        nfsu2_pause_pad_state(state);
    }
}

/* The caller's caller, for the probes: the return address in the caller's frame, when ebp holds a guest frame and
 * that word is a return address into the title's code (it follows a call rel32 or a call through a register or
 * memory); else 0. */
static uint32_t caller_ret(void)
{
    uint32_t f = g_ebp, r;
    if (f < 0x10000u || f >= 0x04000000u - 8)
        return 0;
    r = MEM32(f + 4);
    if (r < 0x00011006u || r >= 0x002E61E0u)
        return 0;
    if (MEM8(r - 5) == 0xE8 || MEM8(r - 2) == 0xFF || MEM8(r - 3) == 0xFF || MEM8(r - 6) == 0xFF)
        return r;
    return 0;
}

/* The title's CPU counter (sub_0004ADA0, no arguments, eax). In a race the reads that feed game state follow the
 * steps (the step clock); NFSU2_PROBE lists every reader. */
void sub_0004ADA0(void)
{
    uint32_t from = MEM32(esp);
    nfsu2_steplock_probe(2, from, caller_ret());
    sub_0004ADA0_gen();
    eax = nfsu2_steplock_clock(eax, from, esi);
}

/* A race starts: its opponents and grid are picked with the game's random numbers (sub_0010F660, called from the
 * race-mode starters sub_0014B1F0 ... sub_0014BF50). NFSU2_SEED seeds here. */
void sub_0014AED0(void)
{
    nfsu2_steplock_race_pick();
    sub_0014AED0_gen();
}

/* The race world setup (thiscall, from the load's stage 6 in sub_0018B840): the step lock's fixed point. */
void sub_001FA720(void)
{
    nfsu2_steplock_race_setup();
    sub_001FA720_gen();
}

void sub_0004D8A0(void) { nfsu2_steplock_probe(4, MEM32(esp), caller_ret()); sub_0004D8A0_gen(); }
void sub_0004F0F0(void) { nfsu2_steplock_probe(5, MEM32(esp), caller_ret()); sub_0004F0F0_gen(); }
void sub_002B1EA0(void) { nfsu2_steplock_probe(6, MEM32(esp), caller_ret()); sub_002B1EA0_gen(); }
void sub_001842F0(void) { nfsu2_steplock_probe(7, MEM32(esp), caller_ret()); sub_001842F0_gen(); }

/* NFSU2_PROBE: who draws random numbers in a race, and from which state ([0x38E094], or a state of its own). */
void sub_0004B150(void)
{
    uint32_t from = MEM32(esp);
    int own = nfsu2_steplock_draw_begin(from);
    nfsu2_steplock_probe(1, from, caller_ret());
    sub_0004B150_gen();
    if (own) nfsu2_steplock_draw_end();
}

void sub_0004B190(void)
{
    uint32_t from = MEM32(esp);
    int own = nfsu2_steplock_draw_begin(from);
    nfsu2_steplock_probe(1, from, caller_ret());
    sub_0004B190_gen();
    if (own) nfsu2_steplock_draw_end();
}
void sub_0004B0D0(void) { nfsu2_steplock_probe(3, MEM32(esp), MEM32(esp + 8)); sub_0004B0D0_gen(); }
void sub_0004B100(void) { nfsu2_steplock_probe(3, MEM32(esp), MEM32(esp + 8)); sub_0004B100_gen(); }

/* The random state is seeded once at boot from the CPU counter (+0x12345678). NFSU2_SEED (a proof tool) sets it
 * again when a race starts loading (steplock.c); here only the boot seed is logged. */
void sub_00189220(void)
{
    sub_00189220_gen();
    if (getenv("NFSU2_PROBE"))
        fprintf(stderr, "[probe] boot random state %08X\n", MEM32(0x0038E094u));
}


/* ==== Car reflections: the cube faces the title redraws each frame =============================================
 * The title keeps a schedule of 4 rows of 6 flags (count at 0x39CE18, rows of 24 bytes from 0x39CE20, static data)
 * and each rendered frame takes row (frame counter [0x3EA5E8] mod count): a face whose flag is set is redrawn this
 * frame, the others keep an older picture. The disc's rows redraw faces 1-3 every frame and faces 0, 4 and 5 every
 * other frame. "Every frame" (Settings > Car Reflections) sets every flag; the other choices put the disc's rows
 * back. Called from the options (options_game.c), after the XBE is in memory; the game thread reads the rows
 * once per frame, so a change shows from the next frame. */
#define REFL_ROW_COUNT 0x0039CE18u
#define REFL_ROWS      0x0039CE20u
#define REFL_ROWS_MAX  16

void nfsu2_refl_faces_every_frame(int on)
{
    static uint32_t disc[REFL_ROWS_MAX * 6];
    static uint32_t rows = 0xFFFFFFFFu;
    if (rows == 0xFFFFFFFFu) {                       /* first call: keep the disc's rows */
        rows = MEM32(REFL_ROW_COUNT);
        if (rows > REFL_ROWS_MAX)
            rows = 0;
        for (uint32_t i = 0; i < rows * 6; i++)
            disc[i] = MEM32(REFL_ROWS + 4 * i);
    }
    for (uint32_t i = 0; i < rows * 6; i++)
        MEM32(REFL_ROWS + 4 * i) = on ? 1u : disc[i];
}
