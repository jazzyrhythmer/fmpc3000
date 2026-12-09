/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca menu (HOME held): COLOR, SPEAKER EQ (FLAT LOWCUT BASS+), USB LEVEL (MASTER FIXED), USB AUDIO (2 CH 10 CH; BLE build: 10 CH till Bluetooth starts), PERFORM (HOLD PAGE), ZOOM, KNOB ACCEL, BACKLIGHT (OFF DIM LO DIM HI INV INV LO INV HI), HARDWARE CALIBRATION, (BLE build: BLUETOOTH,) ABOUT. */
/* ------------------------------------------------------------ menu --- */
#if FELUCCA_BLE                                     /* the Bluetooth page's row (bt_page.c) before ABOUT */
enum { MI_COLOR, MI_SPKEQ, MI_USB, MI_USBAUD, MI_PERF, MI_ZOOM, MI_ACCEL, MI_BACKLIGHT, MI_PANEL, MI_BT, MI_ABOUT, MI_BACK,
       MI_COUNT };
static const char *const MI_NAME[MI_COUNT] = {"COLOR", "SPEAKER EQ", "USB LEVEL", "USB AUDIO", "PERFORM", "ZOOM",
                                              "ACCEL", "BACKLIGHT", "HARDWARE CALIBRATION", "BLUETOOTH", "ABOUT", "BACK"};
#define MENU_DY 13u                                 /* twelve rows above the hints (screen y) */
#define MENU_HY 196u
static void bt_page_open(void);                     /* bt_page.c (after ble/ble_core.h): ui.menu 3 */
static void bt_page_close(void);
static void bt_page_draw(void);
static void bt_page_input(uint32_t pressed);
static void bt_autostart(void);                     /* AUTOSTART: once, 5 s after power-on (ui_input only, gate 3) */
#else
enum { MI_COLOR, MI_SPKEQ, MI_USB, MI_USBAUD, MI_PERF, MI_ZOOM, MI_ACCEL, MI_BACKLIGHT, MI_PANEL, MI_ABOUT, MI_BACK,
       MI_COUNT };
static const char *const MI_NAME[MI_COUNT] = {"COLOR", "SPEAKER EQ", "USB LEVEL", "USB AUDIO", "PERFORM", "ZOOM",
                                              "ACCEL", "BACKLIGHT", "HARDWARE CALIBRATION", "ABOUT", "BACK"};
#define MENU_DY 14u                                 /* eleven rows above the hints (screen y) */
#define MENU_HY 196u
#endif
#define MENU_Y0 40u                                 /* the first row (screen y), inside the MENU window */
static const char *const SPK_EQ[3] = {"FLAT", "LOWCUT", "BASS+"};   /* settings.lowcut (fx_lowcut) */
static uint32_t *menu_onoff(uint32_t i)            /* an ON / OFF row's setting, 0 if none */
{
    return i == MI_USB ? &settings.usbfix : i == MI_PERF ? &settings.perfpage : i == MI_ZOOM ? &settings.zoom :
           i == MI_ACCEL ? &settings.accel : 0;
}
#if USB8_OK

/* MENU > USB AUDIO: the change reaches the computer when the menu closes (not on each turn: one reconnect, however
 * often the row is stepped, none when it is stepped back; and no USB drop while the menu is still being read).
 * usb_mode_service (ui_input, the main loop) then: USB off (usb_detach: D+ pull-up off, the host sees the FM-1 leave;
 * nothing streams, MIDI out dropped: usb8_quiesce), USBM_WAIT_MS later on again (usb_start) with the other descriptor
 * set; the host enumerates it afresh (bcdDevice 3.11 / 3.83, "FMPC3000" / "FMPC3000 8ch"). The sequencer, the audio
 * and the UI run on throughout (the ISRs); MIDI in and out come back with the host's configuration. Following CLK USB,
 * the clock pauses with the cable: the steps wait for its pulses (the top bar says so), and the lost-clock stop (seq.c,
 * 0.5 s without a pulse) waits till USBM_GRACE_MS after the reconnect; a clock that has not come back by then stops
 * the sequencer as a pulled cable does (a DAW may see "FMPC3000 8ch" as another port and need it chosen again).
 * Inside 10 CH, MIX <-> FX (channels 9-10: the master or the send effects) needs no reconnect: usb_fxpair at once.
 * SAFE START, an unfinished update and the update loader never switch: they present 2 CH (usb_app.c's set).
 * The Bluetooth build (user 2026-12-10): 10 CH and Bluetooth alternately, the ring being the BT heap (usb_app8.c).
 * BLUETOOTH ON (bt_page.c bt_page_on, AUTOSTART's too; ble_start again: core_ble_heap_take) ends 10 CH at once,
 * menu open or not (usb_bt_2ch: USB off, nothing streams, usb10 0, so no ISR writes the ring again, the message),
 * before the stack is started; USBM_WAIT_MS later the USB is on again as 2 CH. From then on till power-off 10 CH is
 * refused: chosen in the menu, the menu's close says POWER OFF FOR 10 CH and 2 CH stays (usbaud is still saved: the
 * next power-on has it, unless AUTOSTART turns Bluetooth on: then 2 CH from the start, ui.c drum_boot_init). */
#define USBM_WAIT_MS 1000u
#define USBM_GRACE_MS 2000u                            /* CLK USB: after the reconnect, this long for the clock to return */
static struct { uint8_t state; uint32_t t; } usbm;
#if FELUCCA_BLE
static uint8_t usbm_aud;                               /* the usbaud the last refusal answered (usb_bt 2) */
#define USB_WANT10() (usbaud != UA_2CH && !usb_bt)    /* (panel.c usb_bt: 2 CH for Bluetooth this power session) */
#else
#define USB_WANT10() (usbaud != UA_2CH)
#endif
#if defined(DRUM_HOST) || defined(SIM_HOST)
static uint32_t host_usb_offs, host_usb_ons;          /* the host tests: no USB hardware */
static void usbm_hw_off(void) { host_usb_offs++; usb.up = 0; }
static void usbm_hw_on(void) { host_usb_ons++; }
#else
static void usbm_hw_off(void) { usb_detach(); }
static void usbm_hw_on(void)
{
    usb.detached = 0;                                  /* (usb_retry tries again each second if no host answers) */
    usb_start();
}
#endif
static void usb_mode_service(void)
{
    if (!USB8_OK || safe_start)
        return;
    usb_fxpair = (uint8_t)(usbaud == UA_10FX);         /* MIX <-> FX: at once, same descriptors (fx.c usb8_main fades) */
    if (usbm.state == 0) {
#if FELUCCA_BLE
        if (!ui.menu && usb_bt == 2u && usbaud != usbm_aud) {   /* 10 CH chosen after Bluetooth started: refused */
            if (usbaud != UA_2CH)
                ui_message("POWER OFF FOR 10 CH");
            usbm_aud = (uint8_t)usbaud;
        }
#endif
        if (ui.menu || USB_WANT10() == usb10 || usb.detached)
            return;                                    /* (usb.detached: UBOOT is on its way) */
        usbm_hw_off();
        usb8_quiesce();
        usb_hold_until = fm1_ms + USBM_WAIT_MS + USBM_GRACE_MS;   /* (seq.c: no lost-clock stop till then) */
        ui_say(song.g[G_CLOCK] == 1 ? "CLK USB PAUSED: " : "USB RECONNECT: ", USB_WANT10() ? "10 CH" : "2 CH");
        usbm.state = 1;
        usbm.t = fm1_ms;
        return;
    }
    if (fm1_ms - usbm.t < USBM_WAIT_MS)
        return;
    usb10 = (uint8_t)USB_WANT10();                    /* the set the next enumeration gets (usb_app8.c usb8_desc) */
    usbm.state = 0;
    usbm_hw_on();
}
#if FELUCCA_BLE
/* BLUETOOTH ON (bt_page.c bt_page_on; ble_start: core_ble_heap_take): 2 CH for this power session, 10 CH ended now if
 * it runs, the menu open or not: USB off (usb_mode_service's reconnect, on again as 2 CH USBM_WAIT_MS later), then
 * usb10 0: from that store on no ISR (audio.c uac8_render_start / uac8_tap, felucca.c uac8_service, fx.c's taps) goes
 * near the ring, which is the BT heap (usb_app8.c), the ISRs that read usb10 as 1 having run to their end before the
 * main loop goes on (they interrupt it). 1: it was 10 CH (or on its way to it) */
static uint32_t usb_bt_2ch(void)
{
    uint32_t was = usb10 || (usbm.state && USB_WANT10());
    usb_bt = 2u;
    usbm_aud = (uint8_t)usbaud;                        /* (this choice answered: no refusal for it) */
    if (!was)
        return 0;
    if (usbm.state == 0 && !usb.detached) {
        usbm_hw_off();
        usb8_quiesce();
        usb_hold_until = fm1_ms + USBM_WAIT_MS + USBM_GRACE_MS;
        usbm.state = 1;
        usbm.t = fm1_ms;
    }
    usb10 = 0;
    ui_say(song.g[G_CLOCK] == 1 ? "CLK USB PAUSED: " : "USB RECONNECT: ", "2 CH");
    return 1;
}
#endif
#endif

/* ABOUT (owner 2026-10-22): the credits under the fixed logo, one string a credit, wrapped at its spaces to the text's
 * width (a credit's further lines indented); SELECT scrolls them a row a detent (ui.about_top), clamped at both ends;
 * a thumb at the right shows where. LICENSING.md and README's Credits say the same in full. */
static const char *const AB[] = {
    "FMPC3000", FELUCCA_VERSION, "FORK: DEADACTIVE", "HORTATOR BY DEADACTIVE",
    "FELUCCA: LEO KUROSHITA, H\xDCGELTON INSTRUMENTS", "GITHUB.COM/HUGELTON/FELUCCA",
    "MUTABLE INSTRUMENTS, EMILIE GILLET: PLAITS + STMLIB (DRUM ALGORITHMS, MIT), GRIDS (PATTERN ENGINE, GPL-3.0+), "
    "STREAMS (COMPRESSOR, MIT)",
    "DAISYSP, ELECTROSMITH + EMILIE GILLET: MODAL / MEMBRANE (SKIN, RESON; MIT)",
    "PIXEL FONT: DEADACTIVE",
    "MD VOICES MEASURED FROM JOE LANDERS' MACHINEDRUM EMULATOR, A FORK OF GEARMULATOR BY THE USUAL SUSPECTS (DSP56300 "
    "PROJECT): MEASUREMENTS ONLY, NO CODE OR DATA FROM IT",
    "MACHINEDRUM IS A TRADEMARK OF ELEKTRON. NOT AFFILIATED WITH ELEKTRON, JOE LANDERS OR THE USUAL SUSPECTS",
    "JIELI AC79 SDK (APACHE-2.0) IN THE PACKAGE",
    "RECOVERY TOOL: JL-UBOOT-TOOL BY KAGAIMIQ (ANDREY GRIGORYEV), MIT",
    "WEB FONT: TERMINUS (DIMITAR ZHEKOV, OFL)", "WEB ICONS: FUKIAI (H\xDCGELTON INSTRUMENTS, MIT)",
    "BOOT SCREEN STUDY: UNIFRAKTUR FONTS (J. 'MACH' WUST, PETER WIEGEL, OFL)",
    "GPL-3.0, NO WARRANTY"};
#define AB_Y0 78                                    /* the first row (under the logo), 14 px rows, eleven shown */
#define AB_DY 14
#define AB_ROWS 11u
#define AB_X 6
#define AB_IND 12                                   /* a credit's further lines */
#define AB_R 228                                    /* the text's right edge (exclusive) */
#define AB_BX 232                                   /* the thumb: x 232..234 in rows 78..227 */
#define AB_BH (int32_t)(AB_ROWS * AB_DY - 4u)
#define AB_MAXL 64u
static struct { uint8_t c, at, n; } ab_line[AB_MAXL];   /* the wrapped rows: credit, first character, length */
static uint32_t ab_lines;

static void ab_str(char *b, uint32_t r)              /* row r's text */
{
    memcpy(b, AB[ab_line[r].c] + ab_line[r].at, ab_line[r].n);
    b[ab_line[r].n] = 0;
}

static void about_wrap(void)                         /* once: the credits as rows */
{
    uint32_t c, len, at, end, cut, fit, n = 0;
    char b[64];
    if (ab_lines)
        return;
    for (c = 0; c < sizeof AB / sizeof AB[0]; c++) {
        const char *s = AB[c];
        for (len = 0; s[len]; len++)
            ;
        for (at = 0; at < len && n < AB_MAXL;) {
            int32_t x = at ? AB_X + AB_IND : AB_X;
            for (cut = fit = 0, end = at + 1u; end <= len && end - at < sizeof b; end++) {
                memcpy(b, s + at, end - at);
                b[end - at] = 0;
                if (x + md_text_w(&MD_F3, 2, b) > AB_R)
                    break;
                fit = end;
                if (end == len || s[end] == ' ')
                    cut = end;                      /* the last word end that fits */
            }
            if (!cut)                               /* (a word wider than the row: as much as fits) */
                cut = fit > at ? fit : at + 1u;
            ab_line[n].c = (uint8_t)c;
            ab_line[n].at = (uint8_t)at;
            ab_line[n].n = (uint8_t)(cut - at);
            n++;
            for (at = cut; at < len && s[at] == ' '; at++)
                ;
        }
    }
    ab_lines = n;
}

static uint32_t about_max(void)                      /* the last first row: the last credit on the last row */
{
    about_wrap();
    return ab_lines > AB_ROWS ? ab_lines - AB_ROWS : 0u;
}

static void draw_about(void)                         /* the credits' rows and the thumb (into the band's canvas) */
{
    uint32_t i, r;
    char b[64];
    int32_t th, ty, mx = (int32_t)about_max();
    for (i = 0; i < AB_ROWS && (r = ui.about_top + i) < ab_lines; i++) {
        int32_t y = AB_Y0 + (int32_t)i * AB_DY;
        ab_str(b, r);
        md_text(ab_line[r].at ? AB_X + AB_IND : AB_X, y, &MD_F3, 2, b, C_INK);
        if (ab_line[r].c == 1u && !ab_line[r].at)   /* the version's row: the build date at the right */
            md_text(AB_R - md_text_w(&MD_F3, 2, __DATE__), y, &MD_F3, 2, __DATE__, C_INK);
    }
    th = mx ? AB_BH * (int32_t)AB_ROWS / (int32_t)ab_lines : AB_BH;
    th = th < 10 ? 10 : th;
    ty = AB_Y0 + (mx ? (AB_BH - th) * (int32_t)ui.about_top / mx : 0);
    cv_rect(AB_BX, ty, 3, th, C_INK);
}

#if USB10_BUILD
static const char *const USBAUD_NAME[UA_COUNT] = {"2 CH", "10 CH MIX", "10 CH FX"};
#define USBAUD_SIG (usbaud * 2654435761u)
#else
#define USBAUD_SIG 0u
#endif
static void draw_menu(void)
{
    static uint32_t pf;                             /* the logo's frame shown */
    uint32_t i, pass, fr = fm1_ms / 66u,
                      sig = ui.menu * 7u + ui.menu_sel * 131u + settings.palette * 1009u + settings.lowcut * 7919u +
                            settings.zoom * 104729u + settings.accel * 15485863u + settings.usbfix * 32452843u +
                            settings.perfpage * 49979687u + backlight * 67867967u + USBAUD_SIG +
                            ui.about_top * 86028121u;
#if FELUCCA_BLE
    if (ui.menu == 3u) {                            /* the Bluetooth page: its own drawing and signature */
        bt_page_draw();
        return;
    }
#endif
    if (!ui.force && sig == ui.menu_sig) {
        if (ui.menu == 2 && fr != pf) {             /* ABOUT: the logo moves (15 fps), alone: rows 17..77, x 82..157
                                                     * (an even x: the dither keeps its phase) */
            pf = fr;
            cv_begin_at(76, 61, 17, C_BG);
            cv_oy = -17;
            cv_pads(2, 18, fr, 1);
            cv_blit(82, 17);
            cv_oy = 0;                              /* (the next drawing, the top bar's, at its own rows) */
        }
        return;
    }
    ui.menu_sig = sig;
    ui.force = 1;
    draw_head();                                    /* the top bar as everywhere */
    for (pass = 0; pass < 2u; pass++) {             /* the canvas holds 124 rows: two bands, screen rows 16..239 */
        uint32_t y0 = H_HEAD + pass * 124u, h = pass ? 240u - H_HEAD - 124u : 124u;
        cv_begin_at(240, h, y0, C_BG);
        cv_oy = -(int32_t)y0;                       /* (drawn in screen rows) */
        cv_rect(0, (int32_t)y0, 1, (int32_t)h, C_INK);
        cv_rect(239, (int32_t)y0, 1, (int32_t)h, C_INK);
        cv_rect(0, 239, 240, 1, C_INK);
        if (ui.menu == 2) {                         /* ABOUT: the logo, the credits (scrolled) */
            pf = fr;
            cv_pads(84, 18, fr, 1);
            draw_about();
        } else {                                    /* MENU: a window, the cursor an inverted bar */
            cv_popup(6, 30, 228, 184, "MENU", C_INK, C_BG);
            for (i = 0; i < MI_COUNT; i++) {
                int32_t y = (int32_t)(MENU_Y0 + i * MENU_DY);
                int sel = i == ui.menu_sel;
                const char *v = 0;
                if (menu_onoff(i))
                    v = i == MI_USB ? (*menu_onoff(i) ? "FIXED" : "MASTER") : i == MI_PERF ? (*menu_onoff(i) ? "PAGE" : "HOLD") :
                        *menu_onoff(i) ? "ON" : "OFF";
#if USB10_BUILD
                if (i == MI_USBAUD)
                    v = USBAUD_NAME[usbaud % UA_COUNT];
#endif
                if (i == MI_SPKEQ)
                    v = SPK_EQ[settings.lowcut % 3u];
                if (i == MI_BACKLIGHT)              /* (item 9: upstream's LEDS levels) */
                    v = BL_NAME[backlight % BL_COUNT];
                if (i == MI_COLOR)                  /* the theme's name (owner 2026-10-23) */
                    v = THEMES[theme_index(settings.palette)].name;
                list_row(10, 225, y, MI_NAME[i], v, sel);
            }
            i = (uint32_t)cv_keycap(12, (int32_t)MENU_HY, "OCT+", "OK", C_INK);
            i = (uint32_t)cv_keycap((int32_t)i + 8, (int32_t)MENU_HY, "OCT-", "BACK", C_INK);
            cv_keycap((int32_t)i + 8, (int32_t)MENU_HY, "SEL", "MOVE", C_INK);
        }
        cv_oy = 0;
        cv_blit(0, y0);
    }
    ui.force = 0;
}

static void enc_drop(void)                             /* knob turns nobody takes */
{
    uint32_t k;
    for (k = 0; k < NE; k++)
        panel_enc(k);
}

static void menu_close(void)
{
#if FELUCCA_BLE
    if (ui.menu == 3u)                                 /* HOME held on the Bluetooth page: it closes too */
        bt_page_close();
#endif
    settings_save();                                   /* palette / panel table, if changed */
    ui.menu = 0;
    ui.force = 1;
    go_home();                                         /* HOME in the mode last shown */
}

static uint8_t persist_init;                        /* project.c: this boot erased Hortator's data (data_area_init) */
/* the start screen (main.c fm1_main, right after lcd_init; spec 2026-10-19-md-ui §9a), animated (user 2026-12-08):
 * the FMPC3000 16-pad logo (gfx.c cv_pads) still on its frame 0, FMPC3000 under it in MD_F3 at 4x, a letter every
 * 60 ms from the left while the pads play a step a letter (one bar: from 960 ms on frame 16, frame 0's look), then the
 * accent playhead sweeps under it, then BOOT_BY pops in; FMPC3000 INIT at the bottom when this boot re-initialised the
 * data area (once: the next boot finds nothing to erase); in the stored theme (BLUE by default: white ink, the yellow
 * accent on the playhead and the pads hit). main.c draws its first frame (the logo, no title) before the engine starts;
 * the main loop's ui_draw draws the rest frame by frame from fm1_ms (boot_anim_draw), never waiting: the audio runs
 * from then on. Any key or button skips to the normal screen (boot_anim_input). */
#define BOOT_TITLE "FMPC3000"
#define BOOT_PX 58                                /* the pads' block (gfx.c cv_pads: 124 x 124, the title's width), 5 */
#define BOOT_PY 34                                /* px over the title (row 163); the block (rows 34..205) with 34 px
                                                   * above and below, as the 58 px left and right are even */
#define BOOT_BY "by Jazzy Rhythmer"               /* (MD_F3 has capitals only: shown BY JAZZY RHYTHMER) */
#define BOOT_LETTER_MS 60u
#define BOOT_SWEEP_MS 480u                        /* the playhead: 480 .. 680 ms */
#define BOOT_BY_MS 700u
#define BOOT_END_MS 2200u                         /* the last frame (by 960 ms) held ~1.2 s, so it can be read (user 2026-12-09) */
static struct {
    uint8_t on, started, drawn;                     /* on: armed by draw_boot_title, until its end or a key */
    uint32_t t0, sig;                               /* t0: fm1_ms at the loop's first frame; sig: the state last drawn */
} boot_anim;
/* the start screen with n letters of the title, the playhead's sweep bar px wide, by: BOOT_BY shown; whole (two bands
 * of 120 rows: the canvas holds 124), or only the part that moves (part: x 40..199, rows 159..230, ~11,500 px; the LCD
 * transfer is the cost) */
/* s at MD_F3 2x spread to exactly w px from x (user 2026-12-09: BOOT_BY as wide as the title): its letters as they
 * are, the gaps between them shared out (the spare pixels to the first ones); wider than w by itself: drawn plain */
static void boot_fit(int32_t x, int32_t y, int32_t w, const char *s)
{
    int32_t g = 0, n = 0, gap, extra, i;
    char c[2] = {0, 0};
    for (i = 0; s[i]; i++, n++) {
        c[0] = s[i];
        g += md_text_w(&MD_F3, 2, c);
    }
    if (n < 2 || g + n - 1 > w) {
        md_text(x + w / 2 - md_text_w(&MD_F3, 2, s) / 2, y, &MD_F3, 2, s, C_INK);
        return;
    }
    gap = (w - g) / (n - 1);
    extra = (w - g) % (n - 1);
    for (i = 0; s[i]; i++) {
        c[0] = s[i];
        md_text(x, y, &MD_F3, 2, c, C_INK);
        x += md_text_w(&MD_F3, 2, c) + gap + (i < extra);
    }
}
static void boot_screen(uint32_t n, uint32_t bar, int by, int part)
{
    uint32_t pass, tw = (uint32_t)md_text_w(&MD_F3, 4, BOOT_TITLE), tx = 120u - tw / 2u, i;
    for (pass = 0; pass < (part ? 1u : 2u); pass++) {
        if (part) {
            cv_begin_win(40, 159, 160, 72, 0, C_BG);
        } else {
            cv_begin_at(240, 120, pass * 120u, C_BG);
            cv_oy = -(int32_t)(pass * 120u);         /* (drawn in screen rows) */
            cv_pads(BOOT_PX, BOOT_PY, 0, 0);
        }
        for (i = 0; i < n && BOOT_TITLE[i]; i++) {   /* letter by letter, where the whole title puts it */
            char c[2] = {BOOT_TITLE[i], 0};
            uint32_t x = tx + (uint32_t)md_text_w(&MD_F3, 4, BOOT_TITLE) - (uint32_t)md_text_w(&MD_F3, 4, BOOT_TITLE + i);
            md_text((int32_t)x, 163, &MD_F3, 4, c, C_INK);
        }
        if (bar)
            cv_rect((int32_t)tx, 187, (int32_t)(bar < tw ? bar : tw), 3, C_ACC);
        if (by)
            boot_fit((int32_t)tx, 196, (int32_t)tw, BOOT_BY);
        if (persist_init)
            md_text(120 - md_text_w(&MD_F3, 2, "FMPC3000 INIT") / 2, 219, &MD_F3, 2, "FMPC3000 INIT", C_INK);
        if (!part)
            cv_frame(0, 0, 240, 240, C_INK);
        cv_oy = 0;
        cv_blit(0, part ? 0u : pass * 120u);
    }
}
static void boot_logo(uint32_t f)                   /* the logo alone (x 58..181, rows 34..157): its frame f */
{
    cv_begin_win(BOOT_PX, BOOT_PY, 124, 124, 0, C_BG);
    cv_pads(BOOT_PX, BOOT_PY, f, 0);
    cv_blit(0, 0);
}
static void draw_boot_title(void)                   /* main.c: the first frame; the animation armed */
{
    boot_screen(0, 0, 0, 0);
    boot_anim.on = 1;
    boot_anim.started = boot_anim.drawn = 0;
}
static void boot_anim_end(void)                     /* the normal screen, drawn whole (as after an update session) */
{
    boot_anim.on = 0;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.force = 1;
}
/* ui_draw: the animation's frame (1), or 0 (not running: the normal screen). After the first, only the part that
 * moves is drawn, and only when its state moved on */
static int boot_anim_draw(void)
{
    uint32_t t, n, bar, by, pf, sig, tw = (uint32_t)md_text_w(&MD_F3, 4, BOOT_TITLE);
    if (!boot_anim.on)
        return 0;
    if (!boot_anim.started) {
        boot_anim.started = 1;
        boot_anim.t0 = fm1_ms;
    }
    t = fm1_ms - boot_anim.t0;
    if (t >= BOOT_END_MS) {
        boot_anim_end();
        return 0;
    }
    n = t / BOOT_LETTER_MS + 1u;
    bar = t < BOOT_SWEEP_MS ? 0u : t >= BOOT_BY_MS - 20u ? tw : (t - BOOT_SWEEP_MS) * tw / (BOOT_BY_MS - 20u - BOOT_SWEEP_MS);
    by = t >= BOOT_BY_MS;
    pf = t / BOOT_LETTER_MS < 16u ? t / BOOT_LETTER_MS : 16u;   /* the pads: a step a letter, one bar */
    sig = (n > 8u ? 8u : n) | bar << 4 | by << 12 | pf << 13;
    if (boot_anim.drawn && (sig ^ boot_anim.sig) >> 13)
        boot_logo(pf);
    if (!boot_anim.drawn || (sig ^ boot_anim.sig) & 0x1FFFu)
        boot_screen(n, bar, (int)by, boot_anim.drawn);   /* (the first: the whole screen, main.c's black fill
                                                         * over it) */
    boot_anim.drawn = 1;
    boot_anim.sig = sig;
    return 1;
}
/* ui_input: while it runs, a key or button pressed ends it, and does nothing else (1: the panel owned) */
static int boot_anim_input(uint32_t pressed, uint32_t notes)
{
    if (!boot_anim.on)
        return 0;
    if (pressed || notes)
        boot_anim_end();
    return 1;
}

/* menu: SELECT moves, OCT+ confirms, OCT- cancels (ABOUT -> list -> close) */
static void menu_input(uint32_t pressed)
{
    int32_t s;
    uint32_t ok = (pressed >> panel.btn[B_OCTUP]) & 1u, back = (pressed >> panel.btn[B_OCTDN]) & 1u;
#if FELUCCA_BLE
    if (ui.menu == 3u) {                               /* the Bluetooth page (OCT-: back to the list) */
        bt_page_input(pressed);
        enc_drop();
        return;
    }
#endif
    if (back) {
        if (ui.menu == 2)
            ui.menu = 1, ui.force = 1;
        else
            menu_close();
        return;
    }
    if ((s = panel_enc(EN_SELECT)) != 0 && ui.menu == 1)
        ui.menu_sel = (uint8_t)((ui.menu_sel + (s > 0 ? 1u : MI_COUNT - 1u)) % MI_COUNT);
    else if (s != 0 && ui.menu == 2) {                 /* ABOUT: the credits a row a detent, clamped */
        int32_t t = (int32_t)ui.about_top + s, mx = (int32_t)about_max();
        ui.about_top = (uint8_t)(t < 0 ? 0 : t > mx ? mx : t);
    }
    s = panel_enc(EN_K1);
    if (s != 0 && ui.menu == 1 && ui.menu_sel == MI_COLOR) {
        settings.palette = theme_step(settings.palette, s);
        theme_set(settings.palette);
        ui.force = 1;                               /* every region in the new colours */
    }
    if ((s != 0 || ok) && ui.menu == 1 && ui.menu_sel == MI_SPKEQ) {
        /* KNOB 1 steps FLAT LOWCUT BASS+ and stops at the ends; OCT+ steps and wraps (upstream 1.0.2) */
        settings.lowcut = s > 0 ? (settings.lowcut < 2u ? settings.lowcut + 1u : 2u)
                        : s < 0 ? (settings.lowcut ? settings.lowcut - 1u : 0u) : (settings.lowcut + 1u) % 3u;
        fx_lowcut = (uint8_t)settings.lowcut;
        ok = 0;
        s = 0;
    }
#if USB10_BUILD
    if ((s != 0 || ok) && ui.menu == 1 && ui.menu_sel == MI_USBAUD) {
        /* USB AUDIO: KNOB 1 steps 2 CH, 10 CH MIX, 10 CH FX and stops at the ends; OCT+ steps and wraps (as SPEAKER EQ).
         * 2 CH <-> 10 CH reconnects when the menu closes; MIX <-> FX does not (usb_mode_service) */
        usbaud = s > 0 ? (usbaud + 1u < UA_COUNT ? usbaud + 1u : UA_COUNT - 1u)
               : s < 0 ? (usbaud ? usbaud - 1u : 0u) : (usbaud + 1u) % UA_COUNT;
        ok = 0;
        s = 0;
    }
#endif
    if ((s != 0 || ok) && ui.menu == 1 && ui.menu_sel == MI_BACKLIGHT) {
        /* BACKLIGHT (item 9): KNOB 1 steps OFF DIM LO DIM HI INV INV LO INV HI and stops at the ends; OCT+ steps and
         * wraps (as SPEAKER EQ) */
        backlight = s > 0 ? (backlight + 1u < BL_COUNT ? backlight + 1u : BL_COUNT - 1u)
                  : s < 0 ? (backlight ? backlight - 1u : 0u) : (backlight + 1u) % BL_COUNT;
        ok = 0;
        s = 0;
    }
    if ((s != 0 || ok) && ui.menu == 1 && menu_onoff(ui.menu_sel)) {
        /* KNOB 1: right = ON, left = OFF; OCT+ toggles */
        uint32_t *v = menu_onoff(ui.menu_sel);
        *v = s > 0 ? 1u : s < 0 ? 0u : !*v;
        fx_usb_fixed = (uint8_t)settings.usbfix;
        ok = 0;
    }
    if (ok && ui.menu == 1) {
        switch (ui.menu_sel) {
        case MI_COLOR:                                 /* OCT+ steps through the themes too */
            settings.palette = theme_step(settings.palette, 1);
            theme_set(settings.palette);
            ui.force = 1;
            break;
        case MI_PANEL:
            panel_setup();
            ui.force = 1;
            break;
#if FELUCCA_BLE
        case MI_BT:
            bt_page_open();
            break;
#endif
        case MI_ABOUT:
            ui.menu = 2;
            ui.about_top = 0;                          /* the credits from the top */
            ui.force = 1;
            break;
        default:
            menu_close();
            break;
        }
    }
    enc_drop();                                        /* swallow the rest while the menu is up */
}

