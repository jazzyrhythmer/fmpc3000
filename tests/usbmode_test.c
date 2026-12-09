/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE */
/* MENU > USB AUDIO (ui_menu.c usb_mode_service, usb_app8.c) on the host, the USB hardware replaced by counters
 * (host_usb_offs / host_usb_ons):
 *   the row       KNOB 1 right 10 CH / left 2 CH, OCT+ toggles; nothing reaches USB while the menu is open
 *   reconnect     the menu closes: USB off at once (nothing streams, MIDI out dropped, the message), on again 1 s
 *                 later with the other descriptor set; the sequencer runs on throughout; MIDI in and out work again
 *                 once the host has configured the device; and back to 2 CH: usb_app.c's descriptors byte for byte
 *   CLK USB       the message says the clock pauses; playing stays on, nothing stops or crashes
 *   no switch     stepped there and back: no reconnect
 *   power-on      the saved 10 CH enumerates as 10 CH; SAFE START (SEQ held) as 2 CH, and never switches
 * Built with FELUCCA_BLE=1 too (the Bluetooth build: all of the above till Bluetooth starts; user 2026-12-10, 10 CH
 * and Bluetooth alternately, the ring being the BT heap, usb_app8.c), and then:
 *   BT ON in 10 CH   the ring writes into the heap before; BLUETOOTH ON: USB off, usb10 0, the messages, all before
 *                    the stack is started (ble_user_start); after it no ISR writes the heap; on again 1 s later as
 *                    2 CH (usb_app.c's set); usbaud kept; the menu open or not
 *   refused          10 CH chosen after that: no reconnect, POWER OFF FOR 10 CH when the menu closes, 2 CH stays
 *   AUTOSTART        due at power-on: 2 CH from the start, no reconnect when it starts Bluetooth; not due (not a
 *                    clean boot): 10 CH as saved; skipped at 5 s after all: the saved 10 CH then */
#define FELUCCA_UAC 1
#define FELUCCA_CDC 1
#include "ui_host.h"
#if FELUCCA_BLE
#include "ble_ui_stub.h"
int ble_midi_send(const uint8_t *m, uint32_t n) { (void)m; (void)n; return 0; }
uint32_t ble_midi_room(void) { return 0; }
#include "../firmware/src/bt_set.c"
#include "../firmware/src/smc.c"
#include "../firmware/src/bt_midi.c"
#include "../firmware/src/bt_fml.c"
#include "../firmware/src/bt_devs.c"
#include "../firmware/src/bt_page.c"
uint8_t ble_heap[BLE_HEAP_BYTES];                      /* (ble.c's: 10 CH's ring till Bluetooth starts) */
#endif

int ref_get_desc(uint32_t wvalue, const uint8_t **d, uint16_t *l);   /* usb8_ref.c: the frozen usb_app.c */

static int fails;
static void check(const char *what, int ok)
{
    printf("%-78s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        fails++;
}

static int same_as_frozen(void)                        /* every descriptor request as usb_app.c answers it */
{
    uint32_t t, i;
    for (t = 0; t < 0x100u; t++)
        for (i = 0; i < 24u; i++) {
            const uint8_t *a = 0, *b = 0;
            uint16_t la = 0, lb = 0;
            int ra = get_desc(t << 8 | i, &a, &la), rb = ref_get_desc(t << 8 | i, &b, &lb);
            if (ra != rb || (ra && (la != lb || memcmp(a, b, la))))
                return 0;
        }
    return 1;
}

static int product_is(const char *s)
{
    const uint8_t *d;
    uint16_t l;
    uint32_t n = (uint32_t)strlen(s), i;
    if (!get_desc(0x0302, &d, &l) || l != 2u + 2u * n)
        return 0;
    for (i = 0; i < n; i++)
        if (d[2 + 2 * i] != (uint8_t)s[i])
            return 0;
    return 1;
}

static void frames(uint32_t n, uint32_t ms_each)       /* UI frames, the clock and the audio moving on */
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        fm1_ms += ms_each;
        ui_frame();
        render_mix(0, 0, ms_each * FS / 1000u / CTL * CTL);   /* (the audio ISR meanwhile) */
    }
}

static void setup(void)
{
    ui_host_init();
    safe_start = 0;
    usbaud = 0;
    usb10 = 0;
    memset(&usbm, 0, sizeof usbm);
    host_usb_offs = host_usb_ons = 0;
    usb.up = 1;
    usb.config = 1;
    usb.detached = 0;
#if FELUCCA_BLE
    usb_bt = 0;                                         /* (power-on: Bluetooth off, the stack OFF) */
    memset(&bs, 0, sizeof bs);
    memset(&btp, 0, sizeof btp);
    btset.bt_auto = 0;
    bt_auto_done = 0;
    bt_boot_clean = 1;
    host_boot_clean = 1;
    bs_start_hook = 0;
#endif
}

static void open_row(void)
{
    ui.menu = 1;
    ui.menu_sel = MI_USBAUD;
    ui.force = 1;
}

static void close_menu(void)                           /* OCT-: the menu closes (menu_close); the next UI frame */
{
    press(B_OCTDN);
    ui_frame();
    release_all();
    frames(1, 15);
}

static void test_row(void)
{
    int ok = 1;
    setup();
    open_row();
    ok &= str_eq(MI_NAME[MI_USBAUD], "USB AUDIO") && MI_USBAUD == MI_USB + 1;
    turn(EN_K1, 1);
    ui_frame();
    ok &= usbaud == 1u;
    turn(EN_K1, -1);
    ui_frame();
    ok &= usbaud == 0u;
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    ok &= usbaud == 1u;
    turn(EN_K1, 1);                                     /* 10 CH MIX -> 10 CH FX, then stops there */
    ui_frame();
    ok &= usbaud == 2u;
    turn(EN_K1, 3);
    ui_frame();
    ok &= usbaud == 2u;
    press(B_OCTUP);                                     /* OCT+ wraps: FX -> 2 CH */
    ui_frame();
    release_all();
    ui_frame();
    ok &= usbaud == 0u;
    turn(EN_K1, -1);
    ui_frame();
    ok &= usbaud == 0u;
    turn(EN_K1, 1);                                     /* a detent a step */
    ui_frame();
    turn(EN_K1, 1);
    ui_frame();
    ok &= usbaud == 2u && str_eq(USBAUD_NAME[0], "2 CH") && str_eq(USBAUD_NAME[1], "10 CH MIX") &&
          str_eq(USBAUD_NAME[2], "10 CH FX");
    frames(200, 15);                                    /* 3 s in the menu */
    check("USB AUDIO: KNOB 1 steps 2 CH, 10 CH MIX, 10 CH FX (stops at the ends), OCT+ steps and wraps", ok);
    check("  nothing reaches USB while the menu is open (3 s)", host_usb_offs == 0 && host_usb_ons == 0 && usb10 == 0);
}

static void play_kit(void)                             /* T1 on every step, PLAY */
{
    uint32_t k;
    for (k = 0; k < NSTEP; k++)
        trk[0].step[k].on = 1;
    transport_req = 1;
    render_mix(0, 0, CTL);
}

static void test_reconnect(void)
{
    uint32_t c0, c1, c2, mo;
    int ok;
    setup();
    play_kit();
    open_row();
    turn(EN_K1, 1);
    ui_frame();
    c0 = trk[0].seq_cnt;
    close_menu();
    ok = host_usb_offs == 1 && host_usb_ons == 0 && usb.config == 0 && usb10 == 0 && str_eq(ui.msg, "USB RECONNECT: 10 CH");
    check("menu closed: USB off in the next UI frame (no host configuration), the message", ok);
    mo = mo_w;
    midi_out_event(0x00403C99u);                        /* a key's note while the cable is "out" */
    check("  MIDI out dropped while off (nothing stale for the next host)", mo_w == mo);
    frames(59, 15);                                     /* 0.9 s */
    check("  still off 0.9 s later", host_usb_ons == 0 && usb10 == 0);
    c1 = trk[0].seq_cnt;
    frames(10, 15);                                     /* past 1 s */
    check("  on again after 1 s, with the 10 CH set (usb10 1)", host_usb_ons == 1 && usb10 == 1 && host_usb_offs == 1);
    c2 = trk[0].seq_cnt;
    check("  the sequencer ran on throughout (steps played before, during and after)", c1 > c0 && c2 > c1 &&
          song.playing);
    check("  the host enumerates the other set: bcdDevice 3.83, \"FMPC3000 8ch\"",
          product_is("FMPC3000 8ch") && !same_as_frozen());
    usb.config = 1;                                     /* the host configures it */
    mo = mo_w;
    midi_out_event(0x00403C99u);
    {
        uint32_t a0 = hit_age(&trk[1]);
        midi_enqueue(0x7F269909u, 1u);                  /* note on 38, channel 10: T2 (the power-on kit) */
        render_mix(0, 0, CTL * 4);
        check("  MIDI works again once configured: out queued, a note in plays T2", mo_w == mo + 1u &&
              hit_age(&trk[1]) != a0);
    }
    frames(40, 15);
    check("  one reconnect only", host_usb_offs == 1 && host_usb_ons == 1);

    open_row();                                         /* and back */
    turn(EN_K1, -1);
    ui_frame();
    close_menu();
    frames(80, 15);
    check("back to 2 CH: off, on 1 s later; usb_app.c's descriptors byte for byte",
          host_usb_offs == 2 && host_usb_ons == 2 && usb10 == 0 && same_as_frozen() && product_is("FMPC3000"));
    transport_req = 2;
    render_mix(0, 0, CTL);
}

/* inside 10 CH, MIX <-> FX: the same descriptors, no reconnect; the routing at once (fx.c fades it) */
static void test_mix_fx(void)
{
    int ok = 1;
    setup();
    usbaud = UA_10MIX;
    usb10 = 1;
    usb_fxpair = 0;
    open_row();
    turn(EN_K1, 1);                                     /* MIX -> FX */
    ui_frame();
    ui_frame();
    ok &= usbaud == UA_10FX && usb_fxpair == 1;          /* at once, in the menu too */
    close_menu();
    frames(100, 15);
    ok &= host_usb_offs == 0 && host_usb_ons == 0 && usb10 == 1 && usb_fxpair == 1;
    open_row();
    turn(EN_K1, -1);                                    /* FX -> MIX */
    ui_frame();
    close_menu();
    frames(100, 15);
    ok &= host_usb_offs == 0 && host_usb_ons == 0 && usb10 == 1 && usb_fxpair == 0;
    check("10 CH MIX <-> 10 CH FX: no reconnect (same descriptors), the routing at once", ok);
    open_row();                                         /* FX -> 2 CH: a reconnect */
    turn(EN_K1, 1);
    ui_frame();
    turn(EN_K1, -1);
    ui_frame();
    turn(EN_K1, -1);
    ui_frame();
    close_menu();
    frames(100, 15);
    check("10 CH FX -> 2 CH: reconnects, as 10 CH MIX -> 2 CH", host_usb_offs == 1 && host_usb_ons == 1 && usb10 == 0 &&
          same_as_frozen());
    usb_fxpair = 0;
}

static void test_clock(void)
{
    uint32_t i;
    int ok = 1;
    setup();
    song.g[G_CLOCK] = 1;                                /* CLK USB */
    play_kit();
    song.playing = 1;
    open_row();
    turn(EN_K1, 1);
    ui_frame();
    close_menu();
    ok &= str_eq(ui.msg, "CLK USB PAUSED: 10 CH");
    for (i = 0; i < 100u; i++) {                        /* no clock for 1.5 s */
        fm1_ms += 15;
        ui_frame();
        ok &= song.playing == 1;
    }
    check("CLK USB: the message says so; playing stays on, the reconnect completes", ok && usb10 == 1 &&
          host_usb_ons == 1);
    for (i = 0; i < 80u; i++) {                         /* 1.2 s more (2.7 s off): inside the 2 s grace */
        fm1_ms += 15;
        ui_frame();
        ok &= song.playing == 1;
    }
    check("  the steps wait for the clock till 2 s after the reconnect", ok);
    for (i = 0; i < 100u; i++) {                        /* no clock after the grace: stopped as a pulled cable */
        fm1_ms += 15;
        ui_frame();
    }
    check("  no clock by then: stopped, as a pulled cable stops it", song.playing == 0);
    song.g[G_CLOCK] = 0;
    transport_req = 2;
    render_mix(0, 0, CTL);
}

static void test_no_switch(void)
{
    setup();
    open_row();
    turn(EN_K1, 1);
    ui_frame();
    turn(EN_K1, -1);
    ui_frame();
    close_menu();
    frames(100, 15);
    check("stepped to 10 CH and back to 2 CH, then closed: no reconnect", host_usb_offs == 0 && host_usb_ons == 0 &&
          usb10 == 0);
}

static void test_power_on(void)
{
    setup();
    usbaud = 1;                                         /* saved 10 CH */
    fm1_in.buttons = 0;
    drum_boot_init();
    check("power-on with 10 CH saved: enumerates as 10 CH", usb10 == 1 && usb_fxpair == 0 && product_is("FMPC3000 8ch"));
    setup();
    usbaud = UA_10FX;
    drum_boot_init();
    check("power-on with 10 CH FX saved: 10 CH, channels 9-10 the send effects", usb10 == 1 && usb_fxpair == 1);
    usb_fxpair = 0;
    setup();
    usbaud = 1;
    fm1_in.buttons = 1u << panel.btn[B_SEQ];            /* SEQ held: SAFE START */
    drum_boot_init();
    fm1_in.buttons = 0;
    check("SAFE START with 10 CH saved: 2 CH, usb_app.c's descriptors byte for byte", safe_start && usb10 == 0 &&
          same_as_frozen());
    ui.menu = 0;
    frames(100, 15);
    check("  SAFE START never switches (no reconnect)", host_usb_offs == 0 && host_usb_ons == 0 && usb10 == 0);
    safe_start = 0;
}

#if FELUCCA_BLE
/* ---- the Bluetooth build: 10 CH and Bluetooth alternately ---- */
static void isr_blocks(uint32_t n)                     /* audio.c's ISR as USB sees it (the render start, the block, the
                                                        * tap), and TIMER5 taking a packet: n blocks */
{
    static int32_t out[2 * CTL];
    static uint32_t pkt[UA_MAXF * UA8_W];
    while (n--) {
        if (usb10)
            uac8_render_start();
        else
            uac_render_start();
        mix_block(out, CTL);
        if (usb10)
            uac8_tap(usb8_main(out, CTL), CTL);
        else
            uac_tap(out, CTL);
        if (usb10)
            uac8_packet(pkt);
        else
            uac_packet(pkt);
    }
}
static void frames_isr(uint32_t n, uint32_t ms_each)   /* UI frames with the audio ISR's USB work between them */
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        fm1_ms += ms_each;
        ui_frame();
        isr_blocks(ms_each * FS / 1000u / CTL);
    }
}
static int heap_is(uint8_t v)
{
    uint32_t i;
    for (i = 0; i < BLE_HEAP_BYTES; i++)
        if (ble_heap[i] != v)
            return 0;
    return 1;
}
static struct { uint32_t calls, usb10, offs, state, alt, config, aud; } at_start;
static void start_seen(void)                           /* ble_user_start: the core as the stack finds it; from here
                                                        * on the heap is the stack's (filled, as it would be) */
{
    at_start.calls++;
    at_start.usb10 = usb10;
    at_start.offs = host_usb_offs;
    at_start.state = usbm.state;
    at_start.alt = uac8.alt;
    at_start.config = usb.config;
    at_start.aud = usbaud;
    memset(ble_heap, 0xA5, sizeof ble_heap);
}
static void ten_streaming(void)                        /* power-on in 10 CH MIX, the host streaming, a kit playing */
{
    setup();
    usbaud = UA_10MIX;
    drum_boot_init();
    ui.menu = 0;
    usb.up = 1;
    usb.config = 1;
    uac8_stream(1);
    uac8.flowing = 1;
    play_kit();
    memset(ble_heap, 0xA5, sizeof ble_heap);
}

static void test_bt_on(void)
{
    uint32_t offs;
    ten_streaming();
    check("BLE build, power-on with 10 CH saved (AUTOSTART off): 10 CH", usb10 == 1 && usb_bt == 0 &&
          product_is("FMPC3000 8ch"));
    isr_blocks(40);
    check("  the 10 CH ring is the BT heap: the stream writes into ble_heap", !heap_is(0xA5) && uac8.pkts > 0);
    memset(&at_start, 0, sizeof at_start);
    bs_start_hook = start_seen;
    bt_page_open();                                    /* MENU > BLUETOOTH, the cursor on BLUETOOTH: OCT+ */
    press(B_OCTUP);
    ui_frame();
    release_all();
    check("BLUETOOTH ON in 10 CH: the stack started once", bs.starts == 1 && at_start.calls == 1 && btp.on);
    check("  before ble_user_start: USB off, nothing streams, usb10 0 (no ISR reaches the ring)",
          at_start.offs == 1 && at_start.usb10 == 0 && at_start.state == 1 && at_start.alt == 0 &&
          at_start.config == 0);
    check("  the messages: USB RECONNECT: 2 CH; the page: 10 CH OFF WHILE BT ON",
          str_eq(ui.msg, "USB RECONNECT: 2 CH") && btp.msg && str_eq(btp.msg, "10 CH OFF WHILE BT ON") &&
          md_text_w(&MD_F3, 2, "10 CH OFF WHILE BT ON") <= md_text_w(&MD_F3, 2, "POWER OFF AND ON TO RETRY"));
    offs = host_usb_offs;
    frames_isr(70, 15);                                /* 1.05 s, the audio running, the menu open */
    check("  after it the ISRs never write the heap (the stack's), 1 s of audio", heap_is(0xA5));
    check("  on again after 1 s as 2 CH: usb_app.c's descriptors byte for byte, \"FMPC3000\"",
          host_usb_ons == 1 && host_usb_offs == offs && usb10 == 0 && same_as_frozen() && product_is("FMPC3000"));
    check("  the setting kept (10 CH MIX: the next power-on), this session 2 CH", usbaud == UA_10MIX && usb_bt == 2);
    usb.config = 1;                                    /* the host takes the 2 CH stream */
    uac_stream(1);
    uac.flowing = 1;
    frames_isr(40, 15);
    check("  the 2 CH stream runs; the heap still untouched", uac.pkts > 0 && heap_is(0xA5));
    bt_page_close();
    ui.menu = 0;
    frames_isr(100, 15);
    check("  the menu closed: no reconnect back to 10 CH", host_usb_offs == 1 && host_usb_ons == 1 && usb10 == 0 &&
          heap_is(0xA5));
}

static void test_refused(void)                         /* (after test_bt_on: Bluetooth started) */
{
    ui.msg_t = 0;
    open_row();
    turn(EN_K1, -1);                                   /* 10 CH MIX -> 2 CH */
    ui_frame();
    close_menu();
    frames_isr(80, 15);
    check("Bluetooth started, 2 CH chosen: nothing to do, no message", host_usb_offs == 1 && host_usb_ons == 1 &&
          usbaud == UA_2CH && usb10 == 0 && ui.msg_t == 0);
    open_row();
    turn(EN_K1, 1);                                    /* 2 CH -> 10 CH MIX */
    ui_frame();
    turn(EN_K1, 1);                                    /* -> 10 CH FX */
    ui_frame();
    frames_isr(20, 15);
    check("  10 CH FX chosen: nothing while the menu is open", host_usb_offs == 1 && usb10 == 0 && ui.msg_t == 0);
    close_menu();
    check("  the menu closed: POWER OFF FOR 10 CH (it fits), no reconnect", str_eq(ui.msg, "POWER OFF FOR 10 CH") &&
          ui.msg_t > 0 && md_text_w(&MD_F3, 2, ui.msg) + 24 <= 236 && host_usb_offs == 1);
    frames_isr(100, 15);
    check("  2 CH stays (usb10 0, usb_app.c's set), the heap untouched; the setting saved as chosen",
          host_usb_offs == 1 && host_usb_ons == 1 && usb10 == 0 && same_as_frozen() && heap_is(0xA5) &&
          usbaud == UA_10FX);
    ui.msg_t = 0;
    frames_isr(20, 15);
    check("  said once (no repeat while it stays chosen)", ui.msg_t == 0);
    transport_req = 2;
    render_mix(0, 0, CTL);
}

static void test_bt_on_menu_wait(void)                 /* a reconnect to 10 CH on its way (USB off) when BT starts */
{
    setup();
    open_row();
    turn(EN_K1, 1);
    ui_frame();
    close_menu();                                      /* 2 CH -> 10 CH: USB off, on in 1 s as 10 CH */
    memset(&at_start, 0, sizeof at_start);
    bs_start_hook = start_seen;
    bt_page_open();
    press(B_OCTUP);
    ui_frame();
    release_all();
    check("BLUETOOTH ON while a reconnect to 10 CH waits: the stack finds usb10 0", at_start.calls == 1 &&
          at_start.usb10 == 0 && host_usb_offs == 1);
    frames_isr(80, 15);
    check("  the reconnect ends as 2 CH (one off, one on), the heap untouched", host_usb_offs == 1 &&
          host_usb_ons == 1 && usb10 == 0 && same_as_frozen() && heap_is(0xA5));
    bt_page_close();
}

static void test_autostart(void)
{
    uint32_t i;
    setup();
    usbaud = UA_10MIX;
    btset.bt_auto = 1;                                 /* AUTOSTART ON, a clean boot */
    fm1_ms = 0;
    drum_boot_init();
    ui.menu = 0;
    check("AUTOSTART due at power-on, 10 CH saved: USB starts 2 CH (usb_app.c's set)", usb10 == 0 && usb_bt == 1 &&
          same_as_frozen());
    memset(&at_start, 0, sizeof at_start);
    bs_start_hook = start_seen;
    for (i = 0; i < 400u && !bs.starts; i++)
        frames_isr(1, 15);
    check("  Bluetooth started at 5 s, the stack finding 2 CH; no reconnect at all", bs.starts == 1 &&
          fm1_ms >= 5000u && at_start.usb10 == 0 && usb_bt == 2 && host_usb_offs == 0);
    frames_isr(150, 15);
    check("  and none later (2 CH this session, the heap untouched)", host_usb_offs == 0 && host_usb_ons == 0 &&
          usb10 == 0 && heap_is(0xA5));

    setup();
    usbaud = UA_10MIX;
    btset.bt_auto = 1;
    host_boot_clean = 0;                               /* not a clean boot: AUTOSTART will skip */
    bt_boot_clean = 0;
    fm1_ms = 0;
    drum_boot_init();
    ui.menu = 0;
    check("AUTOSTART not due (not a clean boot): 10 CH as saved", usb10 == 1 && usb_bt == 0 &&
          product_is("FMPC3000 8ch"));
    for (i = 0; i < 450u; i++)
        frames(1, 15);
    check("  5 s on: skipped, no start, 10 CH stays (no reconnect)", bs.starts == 0 && host_usb_offs == 0 &&
          usb10 == 1);

    setup();
    usbaud = UA_10MIX;
    btset.bt_auto = 1;
    fm1_ms = 0;
    drum_boot_init();
    ui.menu = 0;
    btp.on = 1;                                        /* (so AUTOSTART skips at 5 s: Bluetooth "on" without a
                                                        * start, as the skip finds it) */
    for (i = 0; i < 340u; i++)
        frames(1, 15);
    btp.on = 0;
    check("AUTOSTART due but skipped at 5 s: the saved 10 CH after all (one reconnect, USB RECONNECT: 10 CH)",
          bs.starts == 0 && usb_bt == 0 && host_usb_offs == 1 && str_eq(ui.msg, "USB RECONNECT: 10 CH"));
    frames(80, 15);
    check("  on again as 10 CH", host_usb_ons == 1 && usb10 == 1 && product_is("FMPC3000 8ch"));
    btset.bt_auto = 0;
}
#endif

int main(void)
{
    fx_slots_default();                              /* the user slots the power-on kit plays (tests/fixture_slots.h) */
    printf("-- MENU > USB AUDIO\n");
    test_row();
    test_reconnect();
    test_mix_fx();
    test_clock();
    test_no_switch();
    test_power_on();
#if FELUCCA_BLE
    printf("-- the Bluetooth build: 10 CH and Bluetooth alternately\n");
    test_bt_on();
    test_refused();
    test_bt_on_menu_wait();
    test_autostart();
#endif
    printf(fails ? "USBMODE TEST FAILED (%d)\n" : "usbmode: all ok\n", fails);
    return fails != 0;
}
