/* SPDX-License-Identifier: GPL-3.0-only
 * FMPC3000: 2026 FMPC3000 contributors */
/* A project of a backup as text (the tutorial's script is written from it):
 *   video_dump DATA_DIR SLOT(A..D)
 * The BPM and swing, then for each used variation each track: its sample and chop, LEN, DIV, SWG, and its steps
 * ("." off; a CHOP track's hit as its chop 1..9 A..G, another's x, X above VELO 96) with the VELO / MICRO / RATCH / PROB that differ
 * from the plain step. */
#include "sim_core.c"
#include "video_load.h"
#include "video_show.h"

static void frames(uint32_t n)
{
    while (n--)
        sim_render(FS / 30u);
}


int main(int argc, char **argv)
{
    static const uint8_t BLACK[8] = {1, 3, 5, 8, 10, 13, 15, 17};   /* black keys 1 .. 8: variations 1 .. 8 */
    uint32_t slot, v;
    if (argc != 3 || argv[2][0] < 'A' || argv[2][0] > 'D')
        return 2;
    slot = (uint32_t)(argv[2][0] - 'A');
    sim_flash_reset();
    sim_init(1);
    install(argv[1]);
    sim_init(0);
    project_load(slot);
    frames(10);
    printf("PROJECT %c: BPM %d SWING %d, variations mask 0x%02x\n", 'A' + slot, song.g[G_BPM], song.g[G_SWING],
           (unsigned)slot_var_mask(slot));
    for (v = 0; v < 8u; v++) {
        if (!((slot_var_mask(slot) >> v) & 1u) && v)
            continue;
        sim_key(BLACK[v], 1);
        frames(4);
        sim_key(BLACK[v], 0);
        frames(6);
        printf("\n== VARIATION %u ==\n", v + 1);
        dump_tracks();
    }
    return 0;
}
