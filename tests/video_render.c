/* SPDX-License-Identifier: GPL-3.0-only
 * FMPC3000: 2026 FMPC3000 contributors */
/* The videos' renderer (docs/superpowers/plans/2026-12-09-fmpc3000-videos.md): the firmware (sim_core.c) from a
 * backup the web editor made (tools/video/prep.py's DATA_DIR), driven by a timed script, offline and frame exact.
 *   video_render DATA_DIR|- SCRIPT OUTDIR          (- : the simulator's demo, as the web page starts)
 * OUTDIR/frames.rgb565  240x240 RGB565 frames (native order), one every 1/30 s
 * OUTDIR/leds.txt       per frame: "frame btnmask keymask" (sim_leds, sim_key_leds)
 * OUTDIR/audio.wav      44.1 kHz (the firmware's FS) 16-bit stereo, exactly frames x 1470 samples (one clock: sim_render)
 * OUTDIR/info.json      frames, seconds, the BPM at the end
 * Script lines "<seconds> <verb> <args>" (# comments), in time order:
 *   btn NAME | btndown NAME | btnup NAME     FX SCL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCTDN OCTUP
 *   key N | keydown N | keyup N             note key 0 (F3) .. 26 (G5)
 *   step N | stepdown N | stepup N          the white keys 1 .. 16
 *   enc ROLE N                              SELECT ALGO PRESET K1 K2 K3 K4, N detents (+ clockwise)
 *   sweep ROLE N FRAMES                     N detents every frame for FRAMES frames
 *   seek ROLE ID V                          the knob turned until parameter ID reads V, as a hand watching the
 *                                           screen: one click a frame (accelerated) while more than 5 away, then
 *                                           single clicks (ID: a track parameter of the selected track, 1000 + a
 *                                           global's index)
 *   turn ROLE N                             |N| single detents, one every 0.1 s (slower than the knob's acceleration,
 *                                           ui_input.c ACC_GAP: one detent, one unit), its sign the direction
 *   load S                                  LOAD of slot A .. D (project.c project_load, as the SAVE page's LOAD)
 *   master V                                MASTER 0 .. 1023
 *   bpm N                                   the tempo (song.g[G_BPM], as the BPM knob sets it)
 *   dump                                    the live tracks as text on stdout (video_show.h), "@ <seconds>" first
 *   pdump                                   every track parameter and global (video_show.h dump_params), "@" first
 *   end                                     the last frame
 * A tap holds for 4 frames (0.13 s), as a finger. */
#include "sim_core.c"
#include <stdio.h>
#include <stdlib.h>

#define FPS 30u
#define FRAME_SAMPLES (FS / FPS)
#define TAP_FRAMES 4u
#define MAX_ACTS 20000u

typedef struct { uint32_t frame; char verb[12]; char a[12]; int32_t n, m; } vact_t;
static vact_t acts[MAX_ACTS];
static uint32_t nacts, end_frame;

static const char *const BN[] = {"FX", "SCL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC",
                                 "OCTDN", "OCTUP"};
static const char *const EN[] = {"SELECT", "ALGO", "PRESET", "K1", "K2", "K3", "K4"};
static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};

static int find(const char *const *t, uint32_t n, const char *s)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (!strcmp(t[i], s))
            return (int)i;
    fprintf(stderr, "video_render: unknown name %s\n", s);
    exit(2);
}

static void read_script(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[256];
    uint32_t ln = 0;
    float last = 0;
    if (!f) {
        perror(path);
        exit(2);
    }
    while (fgets(line, sizeof line, f)) {
        float t;
        vact_t *a = &acts[nacts];
        char *h = strchr(line, '#');
        ln++;
        if (h)
            *h = 0;
        a->a[0] = 0;
        a->n = a->m = 0;
        if (sscanf(line, "%f %11s %11s %d %d", &t, a->verb, a->a, &a->n, &a->m) < 2)
            continue;
        if (t < last) {
            fprintf(stderr, "video_render: %s:%u: out of time order\n", path, ln);
            exit(2);
        }
        last = t;
        a->frame = (uint32_t)(t * FPS + 0.5f);
        if (!strcmp(a->verb, "end")) {
            end_frame = a->frame;
            break;
        }
        if (++nacts == MAX_ACTS)
            exit(2);
    }
    fclose(f);
    if (!end_frame) {
        fprintf(stderr, "video_render: %s has no end\n", path);
        exit(2);
    }
}

#include "video_load.h"
#include "video_show.h"

static void put16(FILE *f, uint32_t v) { fputc((int)(v & 255u), f); fputc((int)(v >> 8), f); }
static void put32(FILE *f, uint32_t v) { put16(f, v & 0xFFFFu); put16(f, v >> 16); }

int main(int argc, char **argv)
{
    FILE *fr, *fl, *fw, *fi;
    char p[1024];
    uint32_t frame, next = 0, i, k;
    uint32_t btn_up[NB] = {0}, key_up[27] = {0}, sweep_left[NE] = {0};
    int32_t sweep_val[NE] = {0}, turn_left[NE] = {0};
    uint32_t turn_at[NE] = {0};
    int32_t seek_id[NE], seek_v[NE];
    uint32_t seek_on[NE] = {0}, seek_fine[NE] = {0}, seek_at[NE] = {0}, seek_n[NE] = {0};
    uint64_t peak = 0;
    if (argc != 4) {
        fprintf(stderr, "usage: video_render DATA_DIR|- SCRIPT OUTDIR\n");
        return 2;
    }
    read_script(argv[2]);
    sim_flash_reset();
    sim_init(1);                                          /* the demo (storage formatted, the demo's samples) */
    if (strcmp(argv[1], "-")) {
        install(argv[1]);
        sim_init(0);                                      /* a power cycle on the user's flash */
    }
#define OPEN(fp, name, mode)                                                                                           \
    snprintf(p, sizeof p, "%s/" name, argv[3]);                                                                        \
    if (!(fp = fopen(p, mode))) {                                                                                      \
        perror(p);                                                                                                     \
        return 1;                                                                                                      \
    }
    OPEN(fr, "frames.rgb565", "wb");
    OPEN(fl, "leds.txt", "w");
    OPEN(fw, "audio.wav", "wb");
    fwrite("RIFF", 1, 4, fw);
    put32(fw, 36u + end_frame * FRAME_SAMPLES * 4u);
    fwrite("WAVEfmt ", 1, 8, fw);
    put32(fw, 16);
    put16(fw, 1);
    put16(fw, 2);
    put32(fw, FS);
    put32(fw, FS * 4u);
    put16(fw, 4);
    put16(fw, 16);
    fwrite("data", 1, 4, fw);
    put32(fw, end_frame * FRAME_SAMPLES * 4u);
    for (frame = 0; frame < end_frame; frame++) {
        while (next < nacts && acts[next].frame <= frame) {
            const vact_t *a = &acts[next++];
            const char *v = a->verb;
            if (!strcmp(v, "btn") || !strcmp(v, "btndown")) {
                k = (uint32_t)find(BN, NB, a->a);
                sim_btn(k, 1);
                btn_up[k] = v[3] ? 0u : frame + TAP_FRAMES;
            } else if (!strcmp(v, "btnup"))
                sim_btn((uint32_t)find(BN, NB, a->a), 0);
            else if (!strncmp(v, "key", 3) || !strncmp(v, "step", 4)) {
                int n = atoi(a->a);
                const char *mode = v + (v[0] == 'k' ? 3 : 4);
                if (v[0] == 's') {
                    if (n < 1 || n > 16)
                        return 2;
                    n = WHITE[n - 1];
                }
                if (n < 0 || n > 26)
                    return 2;
                if (!strcmp(mode, "up"))
                    sim_key((uint32_t)n, 0);
                else {
                    sim_key((uint32_t)n, 1);
                    key_up[n] = *mode ? 0u : frame + TAP_FRAMES;
                }
            } else if (!strcmp(v, "enc"))
                sim_enc((uint32_t)find(EN, NE, a->a), a->n);
            else if (!strcmp(v, "sweep")) {
                k = (uint32_t)find(EN, NE, a->a);
                sweep_val[k] = a->n;
                sweep_left[k] = (uint32_t)a->m;
            } else if (!strcmp(v, "seek")) {
                k = (uint32_t)find(EN, NE, a->a);
                seek_id[k] = a->n;
                seek_v[k] = a->m;
                seek_on[k] = 1;
                seek_fine[k] = 0;
                seek_n[k] = 0;
            } else if (!strcmp(v, "turn")) {
                k = (uint32_t)find(EN, NE, a->a);
                turn_left[k] = a->n;
                turn_at[k] = frame;
            } else if (!strcmp(v, "load")) {
                if (a->a[0] < 'A' || a->a[0] > 'D')
                    return 2;
                project_load((uint32_t)(a->a[0] - 'A'));
            } else if (!strcmp(v, "bpm"))                /* the tempo, as turning BPM to it would set */
                song.g[G_BPM] = (int16_t)atoi(a->a);
            else if (!strcmp(v, "dump")) {
                printf("@ %.2f  BPM %d, variation %u\n", (double)frame / FPS, song.g[G_BPM], (unsigned)var_cur + 1u);
                dump_tracks();
            } else if (!strcmp(v, "pdump")) {
                printf("@ %.2f  params\n", (double)frame / FPS);
                dump_params();
            } else if (!strcmp(v, "master"))
                sim_master((uint32_t)atoi(a->a));
            else {
                fprintf(stderr, "video_render: unknown verb %s\n", v);
                return 2;
            }
        }
        for (k = 0; k < NE; k++)
            if (sweep_left[k]) {
                sim_enc(k, sweep_val[k]);
                sweep_left[k]--;
            }
        for (k = 0; k < NE; k++)
            if (seek_on[k]) {
                int32_t cur = seek_id[k] >= 1000 ? song.g[seek_id[k] - 1000] : TSEL->p[seek_id[k]], d = seek_v[k] - cur;
                if (!d || ++seek_n[k] > 900u) {
                    if (d)
                        fprintf(stderr, "video_render: seek %s %d %d gave up at %d\n", EN[k], seek_id[k], seek_v[k], cur);
                    seek_on[k] = 0;
                } else if (!seek_fine[k] && (d > 5 || d < -5)) {
                    sim_enc(k, d > 0 ? 1 : -1);
                } else {
                    if (!seek_fine[k]) {
                        seek_fine[k] = 1;
                        seek_at[k] = frame + 3u;             /* a pause: the next click is a new turn, one step */
                    }
                    if (frame >= seek_at[k]) {
                        sim_enc(k, d > 0 ? 1 : -1);
                        seek_at[k] = frame + 3u;
                    }
                }
            }
        for (k = 0; k < NE; k++)
            if (turn_left[k] && frame >= turn_at[k]) {
                sim_enc(k, turn_left[k] > 0 ? 1 : -1);
                turn_left[k] += turn_left[k] > 0 ? -1 : 1;
                turn_at[k] = frame + 3u;
            }
        for (k = 0; k < NB; k++)
            if (btn_up[k] == frame && frame) {
                sim_btn(k, 0);
                btn_up[k] = 0;
            }
        for (k = 0; k < 27u; k++)
            if (key_up[k] == frame && frame) {
                sim_key(k, 0);
                key_up[k] = 0;
            }
        for (i = 0; i < FRAME_SAMPLES;) {                /* one video frame of audio */
            uint32_t n = FRAME_SAMPLES - i < SIM_MAX_FRAMES ? FRAME_SAMPLES - i : SIM_MAX_FRAMES, j;
            const float *o = sim_audio();
            sim_render(n);
            for (j = 0; j < 2u * n; j++) {
                float x = o[j] * 32767.0f;
                int32_t s = x > 32767.0f ? 32767 : x < -32768.0f ? -32768 : (int32_t)x;
                uint32_t m = (uint32_t)(s < 0 ? -s : s);
                if (m > peak)
                    peak = m;
                put16(fw, (uint32_t)(uint16_t)(int16_t)s);
            }
            i += n;
        }
        fwrite(sim_fb(), 2, 240u * 240u, fr);
        fprintf(fl, "%u %u %u\n", frame, sim_leds(), sim_key_leds());
    }
    fclose(fr);
    fclose(fl);
    fclose(fw);
    OPEN(fi, "info.json", "w");
    fprintf(fi, "{\"frames\": %u, \"fps\": %u, \"seconds\": %.3f, \"bpm\": %u, \"peak\": %u}\n", end_frame, FPS,
            (double)end_frame / FPS, (unsigned)song.g[G_BPM], (unsigned)peak);
    fclose(fi);
    printf("video_render: %u frames (%.2f s), audio peak %u -> %s\n", end_frame, (double)end_frame / FPS,
           (unsigned)peak, argv[3]);
    return 0;
}
