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
 *   load S                                  LOAD of slot A .. D (project.c project_load, as the SAVE page's LOAD)
 *   master V                                MASTER 0 .. 1023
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

static long slurp(const char *path, uint8_t *buf, long max)
{
    FILE *f = fopen(path, "rb");
    long n;
    if (!f)
        return -1;
    n = (long)fread(buf, 1, (size_t)max, f);
    fclose(f);
    return n;
}

static void install(const char *dir)                     /* the backup into flash, as RESTORE and SMP_END write it */
{
    static uint8_t buf[1u << 17];
    char p[1024];
    uint32_t s, k;
    for (k = 0; k < SMP_USER_SLOTS; k++) {               /* the samples: header + cuts + data, the slot's image */
        long n;
        snprintf(p, sizeof p, "%s/slot%u.fsmp", dir, k);
        n = slurp(p, buf, sizeof buf);
        if (n < 0)
            continue;
        if ((uint32_t)n > smp_user_size(k)) {
            fprintf(stderr, "video_render: %s is larger than SAMPLE%u\n", p, k + 1u);
            exit(1);
        }
        memset(hflash + smp_user_base(k), 0xFF, smp_user_size(k));
        memcpy(hflash + smp_user_base(k), buf, (size_t)n);
        printf("video_render: SAMPLE%u <- %s (%ld bytes)\n", k + 1u, p, n);
    }
    for (s = 0; s < 4u; s++) {                           /* the projects: variations, lock bank, record (the save order) */
        static const char *const PART[3] = {"vars", "locks", "record"};
        static const uint32_t OBJ[3] = {OBJ_VAR0, OBJ_LOCKS0, OBJ_PROJECT0};
        uint32_t i;
        for (i = 0; i < 3u; i++) {
            long n;
            snprintf(p, sizeof p, "%s/proj_%c_%s.bin", dir, 'A' + s, PART[i]);
            n = slurp(p, buf, sizeof buf);
            if (n <= 0)
                continue;
            if (st_save(OBJ[i] + s, buf, (uint32_t)n)) {
                fprintf(stderr, "video_render: saving %s failed\n", p);
                exit(1);
            }
            if (i == 2u)
                printf("video_render: project %c <- %s\n", 'A' + s, dir);
        }
    }
}

static void put16(FILE *f, uint32_t v) { fputc((int)(v & 255u), f); fputc((int)(v >> 8), f); }
static void put32(FILE *f, uint32_t v) { put16(f, v & 0xFFFFu); put16(f, v >> 16); }

int main(int argc, char **argv)
{
    FILE *fr, *fl, *fw, *fi;
    char p[1024];
    uint32_t frame, next = 0, i, k;
    uint32_t btn_up[NB] = {0}, key_up[27] = {0}, sweep_left[NE] = {0};
    int32_t sweep_val[NE] = {0};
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
            } else if (!strcmp(v, "load")) {
                if (a->a[0] < 'A' || a->a[0] > 'D')
                    return 2;
                project_load((uint32_t)(a->a[0] - 'A'));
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
