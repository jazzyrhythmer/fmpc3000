/* SPDX-License-Identifier: GPL-3.0-only
 * FMPC3000: 2026 FMPC3000 contributors */
/* A backup (tools/video/prep.py's DATA_DIR) into the simulator's flash: tests/video_render.c, tests/video_dump.c.
 * Include after sim_core.c. */
#include <stdio.h>
#include <stdlib.h>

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

