/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket X — Milestone 1 (boot + screen) — Donner Pocket X.
 * SCREEN (reverse-engineered from the stock firmware): SOFTWARE SPI on PORT B
 *   CS = PB1, D/C = PB5, CLK = PB6, DO = PB7   (PC7 is not the screen's: the button lights' enable, px_leds.h)
 * (the FM-1 used port C: that was the cause of the black screen.)
 * Init sequence + 40-line offset: taken verbatim from the Pocket X firmware.
 * Safety net: 2 failed boots -> UBOOT (re-flashable), + backup fm1-1.bin.
 */
#include <stdint.h>
#define DSP_CPU1 1         /* 1 = DSP engine on the 2nd core (automatic fallback to CPU0 on trouble) */
#if DSP_CPU1
#define FM1_CPU1 1         /* fm1_irq.h hands 2nd-core faults to fm1_cpu1.h */
#define FM1_CPU1_FALLBACK 1
#else
#undef DSP_CPU1
#define DSP_CPU1 0
#endif
#define FELUCCA_ID "FM-1_900"
#ifndef OP_IOQ
#define OP_IOQ 64          /* WP7 research: the audio I/O and DSP quantum in frames (px_audio.h): 128 = the pre-WP8 release, 64 (the default since the WP8 freeze) = a service every 1.45 ms and half the digital latency; docs/research/WP7-AUDIO-SCHEDULING.md */
#endif
#if OP_IOQ == 64
#define E3_FR 64u          /* (px_e3.h: its limits follow the block) */
#else
#define E3_FR 128u
#endif
#ifndef OP_WP4_ERB
#define OP_WP4_ERB 1       /* WP4 design B (px_audio.h, engine/px_erb_par.h): POLY OCTAVES' bank on both cores; needs the second core and the engine's PX_WP4_ERB (OP_E3 only adds its figures); default ON since the WP8 freeze (configuration 3), -DOP_WP4_ERB=0 builds the earlier cores */
#endif
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#if DSP_CPU1
#if OP_BLE
/* the Bluetooth image: CPU1 parked in RAM and paused around every flash operation, and a quiet spin (fm1_cpu1.h), as
 * Optimist's fm1_dual.h / dual.c (w0ts/optimist c49054f, GPL-3.0; stock V15's order, docs/DUAL-CORE.md section 3 step 5) */
#define FM1_CPU1_PARK 1
static void fl_c1_enter(void);
static void fl_c1_leave(void);
#define FL_OP_ENTER() fl_c1_enter()
#define FL_OP_LEAVE() fl_c1_leave()
#endif
#include "fm1_cpu1.h"
#endif
#include "font8x8.h"
#include "libc.c"           /* memset / memcpy / memcmp (felucca-bsp, MPL-2.0): also used by the JieLi I2S driver */

/* ---- GPIO port B/C (base 0x50000 + port*0x40 ; OUT +0x00, DIR +0x08 ; DIR 0=output) ---- */
#define PB_OUT (*(volatile uint32_t *)0x50040u)
#define PB_DIR (*(volatile uint32_t *)0x50048u)
#define PC_OUT (*(volatile uint32_t *)0x50080u)
#define PC_DIR (*(volatile uint32_t *)0x50088u)
#define CS  (1u << 1)   /* PB1 */
#define DC  (1u << 5)   /* PB5 */
#define CLK (1u << 6)   /* PB6 */
#define DO  (1u << 7)   /* PB7 */
#define PC7 (1u << 7)

#define PX_ROW_OFFSET 0u
#define C(c) ((uint16_t)(((c) >> 8) | ((c) << 8)))
enum { RED=0xF800, GRN=0x07E0, BLU=0x001F, WHT=0xFFFF, BLK=0x0000, CYN=0x07FF, YEL=0xFFE0, ORG=0xFD20 };

extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _rt_start[], _rt_end[], _rt_load[], _bss_hi_start[], _bss_hi_end[], _pool_tail_start[], _pool_tail_end[],
                _bss_lo_start[], _bss_lo_end[];
static volatile struct { uint32_t magic, pending, failed; } guard __attribute__((section(".noinit")));

/* Milliseconds since boot, wrapping at 2^32 like any unsigned clock. TIMER4 wraps every 178.9 s, and dividing it
 * directly gave a clock that jumped from 178956 back to 0, so 'now - t' checks fired early across the jump; this
 * accumulates tick differences instead. Main loop only (not reentrant); must run at least once per 178 s. */
static uint32_t ms_now(void)
{
    static uint32_t last, rem, ms;
    const uint32_t t = fm1_ticks(), per = FM1_TICKS_PER_US * 1000u;
    rem += t - last; last = t;
    ms += rem / per; rem %= per;
    return ms;
}

/* ---- screen link: HARDWARE SPI1 + DMA (LCD_HW 1) or software SPI (LCD_HW 0, the old code, fallback) ----
 * PB6 = SPI1_CLK(A), PB7 = SPI1_DO(A) per the AC791x datasheets in the JieLi SDK; IOMAP_CON1 bit 4 = 0 -> group A
 * (as in the SDK's SPI1_PLATFORM_DATA). PB5 (D/C) stays a GPIO, like the FM-1's D/C on the group B DI pin.
 * SPI1 registers and CON = 0x4021 setting: Felucca's screen driver (bsp/boards/fm1/fm1_lcd_hw.h). */
#ifndef LCD_HW
#define LCD_HW 1
#endif
#define LCD_BAUD 2u                     /* SPI1 clock = LSB / (BAUD + 1): 60 MHz / 3 = 20 MHz */
#if LCD_HW
#define LSPI_CON  (*(volatile uint32_t *)0x11D00u)
#define LSPI_BAUD (*(volatile uint32_t *)0x11D04u)
#define LSPI_BUF  (*(volatile uint32_t *)0x11D08u)
#define LSPI_ADR  (*(volatile uint32_t *)0x11D0Cu)
#define LSPI_CNT  (*(volatile uint32_t *)0x11D10u)
#define IOMAP_CON1 (*(volatile uint32_t *)0x51020u)
static uint32_t lcd_timeouts;
static int lspi_busy;                   /* a DMA transfer is in progress */
static void lspi_wait(void)
{
    uint32_t n;
    if (!lspi_busy) return;
    for (n = 0; n < 2000000u && !(LSPI_CON & 0x8000u); n++) ;
    if (n == 2000000u) lcd_timeouts++;
    LSPI_CON |= 0x4000u;                /* clear the done flag */
    lspi_busy = 0;
}
static void lspi_init(void)
{
    IOMAP_CON1 &= ~0x10u;               /* SPI1 on group A: PB6/PB7 */
    LSPI_CON = 0x4021u;
    LSPI_BAUD = LCD_BAUD;
    lspi_busy = 0;
}
static inline void spi_byte(uint8_t b)  /* one byte, blocking */
{
    lspi_wait();
    LSPI_CON |= 0x4000u;
    LSPI_BUF = b;
    lspi_busy = 1;
    lspi_wait();
}
static void lspi_dma(const void *p, uint32_t n)   /* start n bytes from RAM (does not wait) */
{
    lspi_wait();
    LSPI_CON |= 0x4000u;
    LSPI_ADR = (uint32_t)(uintptr_t)p;
    LSPI_CNT = n;
    lspi_busy = 1;
}
#else
static inline void spi_byte(uint8_t b)
{
    int i;
    for (i = 0; i < 8; i++) {
        if (b & 0x80u) PB_OUT |= DO; else PB_OUT &= ~DO;
        PB_OUT &= ~CLK;
        PB_OUT |= CLK;             /* rising edge */
        b = (uint8_t)(b << 1);
    }
    PB_OUT &= ~CLK;
}
#endif
static void lcd_cmd(uint8_t c, const uint8_t *data, uint32_t n)
{
    PB_OUT &= ~CS;                 /* select */
    PB_OUT &= ~DC;                 /* command */
    spi_byte(c);
    if (n) {
        uint32_t i;
        PB_OUT |= DC;              /* data */
        for (i = 0; i < n; i++) spi_byte(data[i]);
    }
    PB_OUT |= CS;                  /* deselect */
}

static const uint8_t PX_INIT[] = {   /* EXACT sequence from the Pocket X firmware (21 commands) */
    0x01,0, 0x11,0,
    0x2A,4, 0x00,0x00,0x00,0xEF,
    0x2B,4, 0x00,0x28,0x01,0x17,
    0xB2,5, 0x0C,0x0C,0x0C,0x00,0x33,
    0x20,0,
    0xB7,1, 0x56, 0xBB,1, 0x18, 0xC0,1, 0x2C,
    0xC2,1, 0x01, 0xC3,1, 0x1F, 0xC4,1, 0x20, 0xC6,1, 0x0F,
    0xD0,2, 0xA6,0xA1,
    0xE0,14, 0xD0,0x0D,0x14,0x0B,0x0B,0x07,0x3A,0x44,0x50,0x08,0x13,0x13,0x2D,0x32,
    0xE1,14, 0xD0,0x0D,0x14,0x0B,0x0B,0x07,0x3A,0x44,0x50,0x08,0x13,0x13,0x2D,0x32,
    0x36,1, 0x00, 0x3A,1, 0x55, 0xE7,1, 0x00,
    0x51,1, 0xFF,                  /* max brightness */
    0x21,0, 0x29,0,                /* INVON, DISPON */
};
static void lcd_init(void)
{
    const uint8_t *p = PX_INIT, *end = PX_INIT + sizeof PX_INIT;
    PB_DIR &= ~(CS | DC | CLK | DO);   /* outputs */
    PC_DIR &= ~PC7;
    PB_OUT |= CS; PB_OUT &= ~CLK;      /* CS high, CLK low */
    PC_OUT |= PC7;                     /* PC7 high: the button lights off (their enable, low = on: px_leds.h) */
#if LCD_HW
    lspi_init();
#endif
    fm1_delay_ms(50);
    while (p < end) {
        uint8_t cmd = *p++, len = *p++;
        lcd_cmd(cmd, p, len);
        p += len;
        if (cmd == 0x01) fm1_delay_ms(150);
        else if (cmd == 0x11) fm1_delay_ms(120);
    }
}
/* DMA pixel buffers (2: fill one while the other is being sent) */
#define LBUF_PX 1024u
#if LCD_HW
static uint8_t lbuf[2][LBUF_PX * 2u] __attribute__((aligned(4)));
static uint32_t lb_i;
#endif
static uint32_t lb_n;
/* filled rectangle (16-bit coords + 40-line offset) */
static void lcd_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t rgb)
{
    if (w == 0u || h == 0u || x >= 240u || y >= 240u) return;   /* v23: a negative size (huge unsigned) used to */
    if (w > 240u - x) w = 240u - x;                            /* stream 4 billion pixels = black screen forever */
    if (h > 240u - y) h = 240u - y;                            /* (not x + w > 240: that sum can wrap) */
    uint8_t a[4]; uint32_t i, yo = y + PX_ROW_OFFSET, x1 = x + w - 1u, y1 = yo + h - 1u, px = w * h;
    uint16_t sw = rgb;   /* sent high byte first, no swap */
    a[0]=(uint8_t)(x>>8);  a[1]=(uint8_t)x;  a[2]=(uint8_t)(x1>>8); a[3]=(uint8_t)x1;  lcd_cmd(0x2A,a,4);
    a[0]=(uint8_t)(yo>>8); a[1]=(uint8_t)yo; a[2]=(uint8_t)(y1>>8); a[3]=(uint8_t)y1;  lcd_cmd(0x2B,a,4);
    PB_OUT &= ~CS; PB_OUT &= ~DC; spi_byte(0x2C); PB_OUT |= DC;   /* RAMWR, then data */
#if LCD_HW
    {   /* one buffer filled with the colour, resent as many times as needed (constant contents) */
        uint8_t *b = lbuf[0];
        uint32_t fill = px < LBUF_PX ? px : LBUF_PX;
        for (i = 0; i < fill; i++) { b[2u * i] = (uint8_t)(sw >> 8); b[2u * i + 1u] = (uint8_t)sw; }
        while (px) {
            uint32_t n = px < LBUF_PX ? px : LBUF_PX;
            lspi_dma(b, n * 2u);
            px -= n;
            fm1_wdt_feed();
        }
        lspi_wait();
    }
#else
    for (i = 0; i < px; i++) {
        spi_byte((uint8_t)(sw >> 8));
        spi_byte((uint8_t)sw);
        if ((i & 0x3FFu) == 0) fm1_wdt_feed();   /* feed the watchdog during large fills */
    }
#endif
    PB_OUT |= CS;
}

/* ================= OpenPocket UI (on-device sound editor) ================= */
#include "ui_palette.h"

/* write window + pixel stream (CS stays low between pixels) */
static void lcd_win(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    uint8_t a[4]; uint32_t yo=y+PX_ROW_OFFSET, x1=x+w-1u, y1=yo+h-1u;
    a[0]=(uint8_t)(x>>8);a[1]=(uint8_t)x;a[2]=(uint8_t)(x1>>8);a[3]=(uint8_t)x1; lcd_cmd(0x2A,a,4);
    a[0]=(uint8_t)(yo>>8);a[1]=(uint8_t)yo;a[2]=(uint8_t)(y1>>8);a[3]=(uint8_t)y1; lcd_cmd(0x2B,a,4);
    PB_OUT &= ~CS; PB_OUT &= ~DC; spi_byte(0x2C); PB_OUT |= DC;
    lb_n = 0;
}
#if LCD_HW
static void lb_flush(void)
{
    if (!lb_n) return;
    lspi_dma(lbuf[lb_i], lb_n * 2u);    /* waits for the previous transfer (the other buffer), then starts this one */
    lb_i ^= 1u; lb_n = 0;
}
static inline void lcd_px(uint16_t c)
{
    uint8_t *p = &lbuf[lb_i][lb_n * 2u];
    p[0] = (uint8_t)(c >> 8); p[1] = (uint8_t)c;
    if (++lb_n == LBUF_PX) lb_flush();
}
static inline void lcd_end(void){ lb_flush(); lspi_wait(); PB_OUT |= CS; }
#else
static inline void lcd_px(uint16_t c){ spi_byte((uint8_t)(c>>8)); spi_byte((uint8_t)c); }
static inline void lcd_end(void){ PB_OUT |= CS; }
#endif

#include "ui_text.h"                    /* anti-aliased text, rounded boxes */

/* one character (scale sx,sy), fg on bg */
static void lcd_char(uint32_t x, uint32_t y, char ch, uint16_t fg, uint16_t bg, uint32_t s)
{
    if (ch < 0x20 || ch > 0x7E) ch = ' ';
    const uint8_t *g = FONT8X8[ch - 0x20];
    lcd_win(x, y, 8u*s, 8u*s);
    for (uint32_t row=0; row<8u; row++)
        for (uint32_t ry=0; ry<s; ry++)
            for (uint32_t col=0; col<8u; col++) {
                uint16_t c = (g[row] & (0x80u>>col)) ? fg : bg;
                for (uint32_t rx=0; rx<s; rx++) lcd_px(c);
            }
    lcd_end();
}
static void lcd_text(uint32_t x, uint32_t y, const char *str, uint16_t fg, uint16_t bg, uint32_t s)
{
    while (*str) { lcd_char(x, y, *str++, fg, bg, s); x += 8u*s; }
}
/* ---- preset: the v2 engine's struct (engine/px_dsp.h), edited directly by the UI ---- */
#include "px_dsp.h"
#include "px_midi.h"                    /* MIDI map and settings (docs/MIDI.md) */
static px_preset_t PRESET;
static uint32_t cur_preset = 0;
static uint32_t master_vol = 80;        /* 0..100, follows the MASTER knob (ADC channel 2) */
static void st_get(uint32_t k, px_preset_t *p);   /* px_store.h: the saved preset of slot k, else the factory one */
static uint8_t preset_new;                             /* v40.3: a preset was loaded: the sound follows at once */
static uint8_t ui_fs = 0xFFu;                          /* v48: the footswitches' assignment beside PRESET (ui.h, px_store.h) */
static uint8_t st_fs_of(uint32_t k);
static void st_gs_of(uint32_t k, uint8_t *out);
static uint8_t st_mode_of(uint32_t k);                 /* v100: the preset's saved footswitch mode (px_store.h) */
static void load_preset(uint32_t i);                   /* (defined after ui.h: it loads the gestures too, ui_gs) */

void op_audio_irq(void) { }           /* internal DAC: not used by the Pocket X */
/* readable crash screen: vector, PC, return address, bus error register — then reboot */
static void hex8(char *b, uint32_t v){ static const char H[]="0123456789ABCDEF";
    for (int i=0;i<8;i++) b[i]=H[(v>>(28-4*i))&15u]; b[8]=0; }
static void fm1_fault(const fm1_crash_t *c)
{
    char h[9];
    lcd_rect(0,0,240,240,RED);
    lcd_text(8,8,"CRASH",WHT,RED,2);
    lcd_text(8,40,"VEC",WHT,RED,1); hex8(h,c->vec);  lcd_text(64,40,h,WHT,RED,1);
    lcd_text(8,56,"PC", WHT,RED,1); hex8(h,c->pc);   lcd_text(64,56,h,WHT,RED,1);
    lcd_text(8,72,"RETS",WHT,RED,1);hex8(h,c->rets); lcd_text(64,72,h,WHT,RED,1);
    lcd_text(8,88,"DBG",WHT,RED,1); hex8(h,c->dbg);  lcd_text(64,88,h,WHT,RED,1);
    lcd_text(8,104,"EMU",WHT,RED,1);hex8(h,c->emu);  lcd_text(64,104,h,WHT,RED,1);
    lcd_text(8,136,"Take a photo :)",WHT,RED,1);
    for (int i=0;i<6;i++){ fm1_wdt_feed(); fm1_delay_ms(1000); }
    fm1_reboot();
}

/* ---- Inputs: rotary encoder (PC0/PC1) + push button (PA2) ----
 * Reverse-engineered from the stock firmware (timer ISR reading PC_IN & 0x3). */
#define PA_IN   (*(volatile uint32_t *)0x50004u)
#define PA_DIR  (*(volatile uint32_t *)0x50008u)
#define PA_DIE  (*(volatile uint32_t *)0x5000Cu)
#define PA_PU   (*(volatile uint32_t *)0x50010u)
#define PB_IN   (*(volatile uint32_t *)0x50044u)
#define PB_DIE  (*(volatile uint32_t *)0x5004Cu)
#define PB_PU   (*(volatile uint32_t *)0x50050u)
#define PC_IN   (*(volatile uint32_t *)0x50084u)
#define PC_DIE  (*(volatile uint32_t *)0x5008Cu)
#define PC_PU   (*(volatile uint32_t *)0x50090u)
#define PC_PD   (*(volatile uint32_t *)0x50094u)
/* port H (index 7): declared by Felucca and read by the stock firmware. NO port D on this chip. */
#define PH_IN   (*(volatile uint32_t *)0x501C4u)
#define PH_DIE  (*(volatile uint32_t *)0x501CCu)
#define PH_PU   (*(volatile uint32_t *)0x501D0u)
#define PH_DIR  (*(volatile uint32_t *)0x501C8u)
#define ENC_MASK 0x3u      /* PC0=A, PC1=B */
#ifndef OP_VERSION_NUM                  /* a test channel build (firmware/build.sh, OP_CHANNEL) sets its own number and tag */
#define OP_VERSION_NUM "0.27.0"  /* major.minor.patch from 0.9.0 (was v115 / build 1015): shown as v0.9.0, reported as PocketX_0.9.0 (tests/test_version_sync.mjs) */
#endif
#ifndef OP_TAG
#define OP_TAG ""
#endif
#ifndef OP_GUARD_STACK      /* hardware stack-limit guard (fm1_guard.h). build.sh turns it off for the Bluetooth test image, */
#define OP_GUARD_STACK 1    /* whose task stacks (ble_os.c) lie outside [_ustack_lo, _sstack_top]; app.ld checks this at link time */
#endif
#define OP_VERSION "v" OP_VERSION_NUM OP_TAG   /* shown at boot: changes with every released build */
#define PROBE 0            /* 1 = GPIO diagnostic: shows the pins that change at the bottom */
#define ADC_PROBE 0        /* 1 = ADC diagnostic: shows the channels that move at the bottom (C2:512) */
#define PA_PD   (*(volatile uint32_t *)0x50014u)

/* ---- Controls mapped on the real pedal (diagnostic) ----
 * "pressed" = differs from the idle state captured at boot (works whatever the polarity) */
#define PA_FX     (1u<<0)
#define PA_HOME   (1u<<1)
#define PA_FS_UP  (1u<<2)              /* right footswitch ▲ */
#define PA_FS_DN  (1u<<3)              /* left footswitch ▼ */
#define PH_PUSH   ((1u<<4)|(1u<<6))    /* PARA knob push */
#define PH_MOD    ((1u<<7)|(1u<<8))
#define PH_AMP    (1u<<9)
#define PA_KNOWN  (PA_FX|PA_HOME|PA_FS_UP|PA_FS_DN)
#define PH_KNOWN  (PH_PUSH|PH_MOD|PH_AMP)
#define PA_MASTER (1u<<10)             /* MASTER knob = analog pot on PA10 */

static uint32_t base_pa, base_ph;      /* idle state */

static void input_init(void)
{
    PC_DIR |= ENC_MASK; PC_DIE |= ENC_MASK; PC_PU |= ENC_MASK;   /* encoder */
    PA_DIR |= PA_KNOWN; PA_DIE |= PA_KNOWN; PA_PU |= PA_KNOWN;   /* confirmed buttons */
    PH_DIR |= PH_KNOWN; PH_DIE |= PH_KNOWN; PH_PU |= PH_KNOWN;
#if PROBE
    /* unknown pins: digital input + pull-up only (direction left untouched) */
    PA_DIE |= 0xFFFFu; PA_PU |= 0xFFFFu;
    PC_DIE |= 0xFF7Cu; PC_PU |= 0xFF7Cu;                       /* except PC0/1 (encoder), PC7 (screen) */
    PH_DIE |= 0xFFFFu; PH_PU |= 0xFFFFu;
    PB_DIE |= 0xFF1Du; PB_PU |= 0xFF1Du;                       /* except PB1/5/6/7 (screen) */
#endif
    PC_DIR &= ~PC7; PC_OUT |= PC7;      /* PC7, the button lights' enable: high = off until px_leds.h turns them on */
    PC_DIR |= 1u << 9; PC_DIE &= ~(1u << 9); PC_PU &= ~(1u << 9); PC_PD &= ~(1u << 9);   /* PC9: the battery divider (analog) */
}
static void input_baseline(void)
{
    fm1_delay_ms(30);                   /* let the pull-ups settle */
    base_pa = PA_IN & 0xFFFFu; base_ph = PH_IN & 0xFFFFu;
}

#if PROBE
/* 16-pins/port diagnostic: shows the NAME of the pins that change (e.g. "PA12 PH4"). "--" = none. */
static uint32_t probe_base[4], probe_prev[4], probe_t = 0;
static const uint32_t PROBE_MASK[4] = { 0xFFFFu, 0xFF1Du, 0xFF7Cu, 0xFFFFu };
static void probe_capture(void)
{
    probe_base[0]=PA_IN&0xFFFFu; probe_base[1]=PB_IN&0xFFFFu; probe_base[2]=PC_IN&0xFFFFu; probe_base[3]=PH_IN&0xFFFFu;
    for (int i=0;i<4;i++) probe_prev[i]=0xFFFFFFFFu;
}
static void probe_line(uint32_t now)
{
    uint32_t v[4] = { PA_IN&0xFFFFu, PB_IN&0xFFFFu, PC_IN&0xFFFFu, PH_IN&0xFFFFu };
    int same = 1; for (int i=0;i<4;i++) if (v[i]!=probe_prev[i]) same = 0;
    if (same && (now - probe_t) < 400u) return;
    for (int i=0;i<4;i++) probe_prev[i]=v[i];
    probe_t = now;
    char s[40]; int n = 0; static const char PN[4] = {'A','B','C','H'};
    for (int p = 0; p < 4 && n < 33; p++) {
        uint32_t d = (v[p] ^ probe_base[p]) & PROBE_MASK[p];
        for (int b = 0; b < 16 && n < 33; b++)
            if (d & (1u << b)) {
                s[n++]='P'; s[n++]=PN[p];
                if (b >= 10) { s[n++]='1'; s[n++]=(char)('0'+b-10); } else s[n++]=(char)('0'+b);
                s[n++]=' ';
            }
    }
    if (!n) { s[n++]='-'; s[n++]='-'; }
    s[n] = 0;
    lcd_rect(0,224,240,16,UI_PANEL);
    lcd_text(6,228,s,UI_ACC,UI_PANEL,1);
}
#endif

/* ---- Analog inputs (SARADC) ----
 * Felucca's driver (MPL-2.0, same chip). DO NOT call fm1_adc_init():
 * it switches PB1/PB6 to analog, and on the Pocket X those are screen pins. */
#include "fm1_adc.h"
#define ADC_CH_MASTER 2      /* MASTER knob (PA10): 0..1023 */
#define ADC_CH_KEYS   9      /* analog keypad: CAB ~617, DLY ~706, REV ~788 (measured) */
enum { KEY_NONE = 0, KEY_CAB, KEY_DLY, KEY_REV };
static int32_t keys_idle = -1;
static void adc_pins_analog(void)
{   /* PA7/PA8 (possible analog keypad), PA10 (MASTER): analog inputs, no pull */
    uint32_t m = (1u<<7) | (1u<<8) | PA_MASTER;
    PA_DIE &= ~m; PA_PU &= ~m; PA_PD &= ~m; PA_DIR |= m;
}
/* "clean" ADC read: a 1st conversion is discarded (the sampling capacitor still holds
 * the previous channel's voltage — ghosting), then the real one */
static int32_t adc_read2(uint32_t ch)
{
    (void)fm1_adc_read(ch);
    return fm1_adc_read(ch);
}

/* ---- battery (v37): as the stock firmware reads it. On the Pocket X the chip's own VBAT pin is a regulated 3.3 V (it
 * reads 3.31 V charged or not, on USB or not: v36 read it, so the gauge never moved) and its 5 V input is not the USB's.
 * The cell is on PC9 (ADC channel 8) through a 1:2 divider: PocketX_016 (f_02026f60, adc_get_value(8) = f_02025682;
 * BlackBox the same) maps raw 528 and below to 0 %, 636 and above to 100 %, (raw x 100 - 52700) / 109 between, on an
 * average of 300 readings. PC9 is an analog input (input_init). Only the ADC: nothing analog is switched (the PMU test bus
 * readings of the first v37 builds are gone). */
static int bat_mv, bat_usb_mv;         /* last readings (0: none); bat_usb_mv stays 0 (no USB sense found yet) */
static int32_t bat_raw[5] = {-1, -1, -1, -1, -1};   /* the tuner page's raw line: PC9, 0x16A10 bit 16, overruns, clips, peak */
static int bat_pct = -1;               /* the gauge (-1: no reading) */
static int32_t bat_c9q;                /* PC9 smoothed, x4 */
static void bat_read(void)
{
    int32_t c9 = 0, n = 0;
    (void)fm1_adc_read(8u);                             /* (the sampling capacitor still holds the last channel) */
    for (int k = 0; k < 8; k++) { int32_t v = fm1_adc_read(8u); if (v >= 0) { c9 += v; n++; } }
    c9 = n ? c9 / n : -1;
    bat_raw[0] = c9;
    bat_raw[1] = (int32_t)((*(volatile uint32_t *)0x16A10u >> 16) & 1u);   /* (stock reads it beside the gauge: charging?) */
    if (c9 < 100) { bat_mv = 0; bat_pct = -1; bat_c9q = 0; return; }   /* no divider there: no gauge */
    bat_c9q = bat_c9q ? (bat_c9q * 3 + c9 * 4) / 4 : c9 * 4;   /* a little smoothing */
    int r = (int)(bat_c9q / 4);
    bat_pct = r > 635 ? 100 : r < 528 ? 0 : (r * 100 - 52700) / 109;
    bat_mv = r * 6600 / 1023;                           /* the cell, roughly (3.3 V reference, 1:2): for the tuner page */
}
#define KEY_DEBUG 0          /* 1 = shows the raw value of channel 9 at the bottom right (K####) */
static const int32_t KEY_REF[3] = { 617, 706, 788 };   /* the analog keypad's readings: CAB, DLY, REV */
#define KEY_WIN      42      /* keys_decode: a button within this of its reading */
#define KEY_IDLE_WIN 45      /* keys_capture_idle: an idle reading this close to a button's is a button held at boot */
/* identifies the analog keypad button by the nearest value (±KEY_WIN window),
 * independent of the idle state */
static int keys_decode(int32_t v)
{
    if (v < 0) return KEY_NONE;
    int best = -1; int32_t bd = 100000;
    for (int i = 0; i < 3; i++) { int32_t e = v - KEY_REF[i]; if (e < 0) e = -e; if (e < bd) { bd = e; best = i; } }
    return (bd <= KEY_WIN) ? best + 1 : KEY_NONE;
}
static void keys_capture_idle(void)
{
    fm1_delay_ms(20);
    keys_idle = fm1_adc_read(ADC_CH_KEYS);
    /* if a button was held at boot (value close to a button's), assume idle is 1023 */
    for (int i = 0; i < 3 && keys_idle >= 0; i++) {
        int32_t e = keys_idle - KEY_REF[i]; if (e < 0) e = -e;
        if (e <= KEY_IDLE_WIN) { keys_idle = 1023; break; }
    }
}
#if ADC_PROBE
#define ADC_NCH 16
static int32_t adc_base[ADC_NCH];
static uint32_t adc_t = 0;
static char adc_last[40];
static int adc_skip(uint32_t ch) { return ch == 3u || ch == 4u; }   /* PB1/PB6 = screen */
static void adc_capture(void)
{
    fm1_delay_ms(20);
    for (uint32_t ch = 0; ch < ADC_NCH; ch++) adc_base[ch] = adc_skip(ch) ? -1 : fm1_adc_read(ch);
    adc_last[0] = 0;
}
static void adc_line(uint32_t now)
{
    if (now - adc_t < 150u) return;
    adc_t = now;
    char s[40]; int n = 0;
    for (uint32_t ch = 0; ch < ADC_NCH && n <= 20; ch++) {
        if (adc_skip(ch) || adc_base[ch] < 0) continue;
        int32_t v = fm1_adc_read(ch);
        if (v < 0) continue;
        int32_t d = v - adc_base[ch]; if (d < 0) d = -d;
        if (d > 60) {
            s[n++]='C';
            if (ch >= 10u) { s[n++]='1'; s[n++]=(char)('0'+ch-10u); } else s[n++]=(char)('0'+ch);
            s[n++]=':';
            s[n++]=(char)('0'+(v/1000)%10); s[n++]=(char)('0'+(v/100)%10);
            s[n++]=(char)('0'+(v/10)%10);   s[n++]=(char)('0'+v%10);
            s[n++]=' ';
        }
    }
    if (!n) { s[n++]='-'; s[n++]='-'; }
    s[n] = 0;
    static uint32_t drawn_t = 0;
    int same = 1; for (int i = 0; i <= n; i++) if (s[i] != adc_last[i]) { same = 0; break; }
    if (same && (now - drawn_t) < 1000u) return;   /* redraw on change, or every second */
    drawn_t = now;
    for (int i = 0; i <= n; i++) adc_last[i] = s[i];
    lcd_rect(0,224,240,16,UI_PANEL);
    lcd_text(6,228,s,UI_ACC,UI_PANEL,1);
}
#endif

/* generic debounce: returns 1 on the press edge */
typedef struct { uint8_t stab, last, cnt; } dbn_t;
static int dbn_press(dbn_t *d, int raw)
{
    if (raw == d->last) { if (d->cnt < 5u) d->cnt++; }
    else { d->cnt = 0; d->last = (uint8_t)raw; }
    if (d->cnt >= 3u && raw != d->stab) { d->stab = (uint8_t)raw; return raw; }
    return 0;
}
/* ===== boot diagnostics (v23b) : survive a reset in .noinit, shown at the next boot =====
 * stage = last boot step reached; blocks/load/peak/nans/c1/loops = audio state seen by the main loop. */
#define OPD_MAGIC 0x4F504442u
enum { ST_NONE, ST_INPUTS, ST_PRESET, ST_ENG_INIT, ST_ENG_SET, ST_I2S, ST_UI, ST_RUN, ST_OK, ST_N };
static const char *const ST_NAME[ST_N] = {"?", "INPUTS", "PRESET", "ENGINE INIT", "ENGINE SET", "I2S START",
                                          "UI DRAW", "FIRST 6 S", "OK"};
volatile struct { uint32_t magic, stage, blocks, load, peak, nans, c1, loops, crash_seen, safe; } op_diag
    __attribute__((section(".noinit")));
#if OP_BLE
/* The stock M-VAVE application's supply start-up, ported from Optimist's hal/fm1_supply.h fm1_supply_stock / fm1_lvr_stock
 * (w0ts/optimist c49054f, GPL-3.0-only; after Melodee's hal/fm1_power.h): the 1.4 V rail from the LDO to the DC-DC, the
 * BT DC-DC's bias (CON7 0xA5, CON8 0x96), VDDIO 3.2 V, VDC14 7, the keep bits, SYSVDD 15 last; then the 2.6 V detector.
 * IRQs off, CPU1 not started. -> 0 when it reads back right; else bits: 1 a P33 timeout, 2 the regulator, 4 a level, 8 the LVR */
static uint8_t op_sup;
static void op_p33_rmw(uint32_t reg, uint8_t clr, uint8_t set)
{
    fm1_p33_write(reg, (uint8_t)((fm1_p33_read(reg) & ~clr) | set));
}
static uint32_t op_supply_stock(void)
{
    static const struct { uint8_t reg, clr, set, wait; } STEP[] = {
        {0x00u, 0x00u, 0x04u, 1u}, {0x00u, 0x00u, 0x08u, 1u}, {0x00u, 0x04u, 0x00u, 1u},   /* LDO13 on, DCDC13 on, LDO13 off */
        {0x01u, 0xFFu, 0x20u, 0u}, {0x05u, 0xFFu, 0x74u, 0u}, {0x06u, 0x18u, 0x08u, 0u},
        {0x07u, 0xFFu, 0xA5u, 0u}, {0x08u, 0xFFu, 0x96u, 0u}, {0x09u, 0x00u, 0x10u, 0u},
    };
    static const struct { uint8_t reg, clr, set; } LATE[] = {
        {0x00u, 0x00u, 0x80u}, {0x16u, 0x3Fu, 0x00u}, {0x02u, 0x00u, 0x40u}, {0x17u, 0x20u, 0x00u},
    };
    uint32_t i, r, t0 = fm1_p33_timeouts, err = 0;
    for (i = 0; i < sizeof STEP / sizeof STEP[0]; i++) {
        op_p33_rmw(STEP[i].reg, STEP[i].clr, STEP[i].set);
        if (STEP[i].wait)
            fm1_delay_us(100);
        if (fm1_p33_timeouts != t0)
            return 1u;
    }
    fm1_vdc14_raise(7u);
    for (i = 0; i < sizeof LATE / sizeof LATE[0] && fm1_p33_timeouts == t0; i++)
        op_p33_rmw(LATE[i].reg, LATE[i].clr, LATE[i].set);
    if (fm1_p33_timeouts != t0)
        return 1u;
    fm1_sysvdd_raise(15u);
    fm1_delay_us(1000);
    r = fm1_p33_read(0x00u) | (uint32_t)fm1_p33_read(0x05u) << 8 | (uint32_t)fm1_vdc14() << 16 | (uint32_t)fm1_sysvdd() << 24;
    if ((r & 0x0Cu) != 0x08u)
        err |= 2u;
    if (((r >> 8) & 7u) != 4u || ((r >> 16) & 7u) != 7u || ((r >> 24) & 15u) != 15u)
        err |= 4u;
    if (fm1_p33_timeouts != t0)
        err |= 1u;
    return err;
}
static uint32_t op_lvr_stock(void)
{
    fm1_p33_write(0x11u, 0x78u);
    op_p33_rmw(0x11u, 0x00u, 0x01u);
    return (fm1_p33_read(0x11u) & 0x39u) == 0x39u ? 0u : 8u;
}
#endif
static struct { uint8_t vdc0, vdc1, sys0, sys1, rst, pinr; } op_pwr;   /* supplies, reset source, pin reset (fm1_cstart) */
/* CLOCK SPEED (px_clock.h) */
#include "fm1_clock.h"
#include "px_clock.h"
static clk_rec_t clk_rec __attribute__((section(".noinit")));
static uint8_t clk_retired;                            /* it came down because the second core failed: saved when the output is muted */
static int st_clock_want(void);                        /* px_store.h: the saved setting, read before anything else runs */
static void clk_boot(uint32_t rst)                     /* fm1_cstart: interrupts off, one core, no screen, no radio */
{
    int want = st_clock_want();
    __asm__ volatile("cli" ::: "memory");              /* (the flash reads turn the interrupts on) */
    if (!fm1_clock_is_stock() && fm1_clock_set_mult(CLK_STOCK_MULT) != 1)   /* still at 396 after a reset: moved down, the PLL kept running */
        (void)fm1_clock_stock();                       /* another boot loader's clock */
#if !OP_BLE
    want = 0;                                          /* (a build that leaves the boot loader's supply levels) */
#endif
    if (clk_decide(&clk_rec, want, fm1_vdc14() == 7u && fm1_sysvdd() == 15u, guard.failed != 0u, fm1_crash.magic == FM1_CRASH_MAGIC ? fm1_crash.count : 0u, rst))
        clk_rec.fast = clk_fast = fm1_clock_set_mult(CLK_FAST_MULT) == 1;
    if (clk_rec.bad) fm1_cpu1_bar.barred = 0;          /* the second core gets another chance at 360 */
}
/* back to 360 while it runs: before the flash is written by an update, for the rescue mode, and when the second core failed. About half a millisecond
 * without interrupts, the second core parked (irq_save) */
static void clk_drop(void)
{
    if (!clk_fast) return;
    const uint32_t f = irq_save();
    (void)fm1_clock_set_mult(CLK_STOCK_MULT);
    irq_restore(f);
    clk_rec.fast = clk_fast = 0;
}
static void op_stage(uint32_t s)
{
    op_diag.stage = s;
    fm1_wdt_feed();
}

/* standard quadrature table: index = (old<<2)|new -> -1/0/+1 */
static const int8_t QDEC[16] = {0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0};
#include "px_cacheram.h"     /* v37: data-cache ways as RAM (melodee's routine): the tuner's buffers (app.ld .cram) */
#include "px_audio.h"
#ifndef OP_HWFFT
#define OP_HWFFT PX_PA     /* (only the PA output's cabinet uses it: 13.5 KB of RAM) */
/* 1: 0.11.0: the cab IR on the chip's FFT + vector unit (px_hwfft.h), after a start-up check; falls back to C */
#endif
#if OP_HWFFT
#include "px_hwfft.h"
#endif
#if DSP_CPU1 && OP_BLE
/* every flash operation (fm1_flash.h irq_save / irq_restore, IRQs off): CPU1 back in its RAM loop (the block in progress
 * collected: it may run engine code from XIP, which the operation turns off), then parked and paused as stock V15 does
 * (Optimist dual.c dual_flash_enter / _leave, mode 2: the park asked, its ack awaited 200 us, the pause, bit 4 200 us) */
static uint8_t fl_c1_paused;
static uint32_t fl_c1_n, fl_c1_noack, fl_c1_nostop;
static void fl_c1_enter(void)
{
    uint32_t t0;
    if (fl_c1_paused || !fm1_cpu1_on)
        return;
    a_collect();
    if (!fm1_cpu1_on)
        return;
    fm1_cpu1_mb.park = 1u;
    FM1_CPU1_SYNC();
    t0 = fm1_ticks();
    while (!fm1_cpu1_mb.parked && fm1_ticks() - t0 < 200u * FM1_TICKS_PER_US)
        ;
    fl_c1_noack += !fm1_cpu1_mb.parked;
    fm1_cpu1_pause(1);
    t0 = fm1_ticks();
    while (!(FM1_C1_CON & 0x10u) && fm1_ticks() - t0 < 200u * FM1_TICKS_PER_US)
        ;
    fl_c1_nostop += !(FM1_C1_CON & 0x10u);
    fl_c1_n++;
    fl_c1_paused = 1;
}
static void fl_c1_leave(void)
{
    if (!fl_c1_paused)
        return;
    fl_c1_paused = 0;
    if (fm1_cpu1_on)
        fm1_cpu1_pause(0);
    fm1_cpu1_mb.park = 0;
    FM1_CPU1_SYNC();
}
#endif
static void ui_restore_shed(void) { a_unshed = 1; }

#define ST_HI __attribute__((section(".bss.hi.st")))   /* the store's fourth scenes: the free end of the RAM code window (app.ld); the 96 KB RAM is full */
#include "ui.h"
static void load_preset(uint32_t i)
{
    px_scene_record scene;
    st_get(i, &PRESET);
    ui_fs = st_fs_of(i);
    st_gs_of(i, ui_gs);
    st_fx_of(i, ui_fx);
    st_scene_of(i, &scene);
    ui_scene_load(&scene);
    ui_fs_mode_load(st_mode_of(i));      /* v100: the footswitch mode it was saved in */
    preset_new = 1;
}
#include "px_lights.h"      /* the button lights follow the blocks (issue #8; px_leds.h drives them) */
#define PX_LIGHTS_OFF() lights_off()
#include "px_usb.h"         /* USB-MIDI + update entry (web installer) */
#define ST_BOOT_ALSO() do { nm_scan(); if (px_flash_ok) (void)ir_replay(); ir_scan(); } while (0)
static void nm_scan(void);
static int ir_replay(void);
static void ir_scan(void);
#define CLK_MODEL_OFF (OP_PRODUCT[11] == 'P' ? ST_CLK_OFF : 0u)   /* "OP-PRODUCT:PocketX_...": 360 MHz as delivered (px_store.h) */
#include "px_store.h"       /* the user's presets in flash */
/* px_usb.h's flash write ranges (FL_RANGE_OK) hold the store's regions exactly */
typedef char px_fl_store_check[(ST_A == PX_FL_STORE_LO && ST_B - ST_A == 0x2000u && ST_B + 0x2000u == PX_FL_STORE_HI &&
                                ST_SCENE_A == PX_FL_SCENE_LO && ST_SCENE_B - ST_SCENE_A == ST_SCENE_SECS * 0x1000u &&
                                ST_SCENE_B + ST_SCENE_SECS * 0x1000u == PX_FL_SCENE_HI &&
                                ST_SCENE_D_A == PX_FL_SCENE_D_LO && ST_SCENE_D_B - ST_SCENE_D_A == ST_D_SECS * 0x1000u &&
                                ST_SCENE_D_B + ST_D_SECS * 0x1000u == PX_FL_SCENE_D_HI) ? 1 : -1];
#define NM_RAM __attribute__((section(".pool.tail.nm_cache")))
#include "px_models.h"      /* the user's NAM captures in flash */
typedef char px_fl_nam_check[(NM_AT(0u) == PX_FL_NAM_LO && NM_AT(NM_NEAR - 1u) + NM_SLOT == PX_FL_NAM_HI && NM_AT(NM_NEAR) == PX_FL_NAM2_LO && NM_AT(PX_NAM_NUSER - 1u) + NM_SLOT == PX_FL_NAM2_HI) ? 1 : -1];
#include "px_irs.h"         /* the user's cabinet impulse responses in flash */
typedef char px_fl_ir_check[(IR_SEC_AT(0u) == PX_FL_IR1_LO && IR_SEC_AT(2u) + 0x1000u == PX_FL_IR1_HI && IR_SEC_AT(3u) == PX_FL_IR2_LO &&
                             IR_SEC_AT(IR_NSEC - 1u) + 0x1000u == PX_FL_IR2_HI && IR_SCRATCH >= FL_OTA_LO && IR_SCRATCH + 0x1000u <= FL_OTA_HI) ? 1 : -1];
static void fz_changed(uint32_t id) { if (g_eng.nam_idx == (int)(PX_FRZ_AT + id)) g_eng.nam_idx = -1; }   /* that id has other numbers now: loaded again when a patch plays it (none that plays does: fz_used) */
#include "px_frozen.h"      /* the frozen amps' numbers in flash */
typedef char px_fl_frz_check[(FZ_BASE == PX_FL_FRZ_LO && FZ_END == PX_FL_FRZ_HI) ? 1 : -1];
#include "px_level.h"
#include "ui_global.h"
static void ir_changed(uint32_t s)                     /* an IR was written or erased: the engine loads it again if it plays it */
{
    if (!g_eng.ir_w || g_eng.ir_slot != (int)s) return;
    g_eng.ir_slot = -1;
    a_full = 1;
    audio_apply();
}
static void nm_changed(uint32_t s)                     /* a capture was written or erased: the engine loads it again if it plays it */
{
    if (px_nam_at(g_eng.nam_idx) != -1 - (int)s) return;
    g_eng.nam_idx = -1;
    a_full = 1;                                        /* (the same knobs, another network: a full apply) */
    audio_apply();
}
static uint32_t ed_load(void) { return a_bypass ? a_peak : a_load; }   /* PING: the DSP load, as at the bottom right */
static uint32_t ed_flags(void) { return (a_bypass ? 1u : 0u) | (a_c1 ? 2u : 0u) | (a_shed ? 4u : 0u) | (clk_fast ? 8u : 0u); }   /* v75: bit 2: a block is switched off for the load; bit 3: at 396 MHz (px_clock.h) */
/* RANKED-UPDATES 11: one raw estimate serves the pedal's tuner page and the editor's stage view when both ask within TN_SHARE_MS: each keeps its own
 * smoothing (tn_smooth), reference A and open state; only the expensive pitch estimate is shared. Older than that, or never made: a new one. */
#define TN_SHARE_MS 60u
static float tuner_estimate_shared(void)
{
    static float raw; static uint32_t at; static uint8_t have;
    const uint32_t t = ms_now();
    if (!have || t - at >= TN_SHARE_MS) { raw = tuner_estimate(); at = t; have = 1; }
    return raw;
}
static float ed_tuner_hz(void) { static tn_sm_t sm; return tn_smooth(&sm, tuner_estimate_shared()); }   /* v75 TUNER: what the stage view shows */
static uint32_t ed_shed_mask(void) { return a_shed; }
static uint32_t ed_shed_count(void) { return a_sh.total; }
static int ed_gate(uint32_t *level, uint32_t *open)    /* LEVEL: what the gate hears (px_gate_meter.h); 0: no gate runs */
{
    const float l = a_gm;
    const uint8_t o = a_gmo;
    a_gm = 0.0f;
    *level = px_gate_units(g_eng.cur.type[PX_B_GATE], l); *open = o == 1u;
    return o != 2u;
}
/* v40.1: the stacks' deepest use since boot. fm1_cstart paints them; the bytes at the bottom never written since are free */
#define OP_PAINT 0x5AA5C33Cu
extern char _ustack_top[];
static uint32_t stack_free(const char *lo, const char *hi)
{
    const uint32_t *p = (const uint32_t *)(const void *)lo;
    while ((const char *)p < hi && *p == OP_PAINT) p++;
    return (uint32_t)((const char *)p - lo);
}
static uint32_t ed_stat(uint32_t k)                    /* PING, after the flags */
{
    return k == 0u ? a_peak : k == 1u ? a_peak_all : k == 2u ? a_xrun : k == 3u ? a_clip
         : k == 4u ? stack_free(_ustack_lo, _ustack_top) : k == 5u ? stack_free(_sstack_lo, _sstack_top)
         : 0u;
}
/* PING's profile (14 bits each): each block's share of an audio block's time over the last second (%, a_pf) */
/* WP2 research records after the blocks' shares (research flags, off in the release): E3's timing record (px_e3.h), then E7's
 * diagnostics (px_e7.h): each one page a PING (a page id, then 12 words as 3 figures each). The editor asks each figure twice
 * (low byte, high byte): a page is copied at its first call (e3_ping_start / e7_ping_start). */
#define E3_PROF 0u
#define C2P_PROF 0u
#define E7_PROF 0u
#define K6_PROF 0u
#ifdef OPT_PROF
#define ED_PROF_X 10u
#elif defined(HWC_PROF)
#define ED_PROF_X 7u                                /* the cabinet pipeline's six stages and its longest block (px_hwfft.h HWC_PROF), in tenths of a microsecond */
#else
#define ED_PROF_X 0u
#endif
#define ED_PROF ((uint32_t)PX_PF_N + 4u + ED_PROF_X)            /* 0.11.0: + the output and input stages, the I/O; 0.18.0: + the DSP block's p50, p99, p99.9 and largest time (px_timing.h), in tenths of a % */
static uint32_t ed_prof(uint32_t k)
{
    if (k < (uint32_t)PX_PF_N) return a_pf[k];
    const uint32_t j = k - (uint32_t)PX_PF_N;
#ifdef OPT_PROF
    if (j >= 4u) { const uint32_t v = opt_ema[j - 4u]; const uint32_t x = j >= 12u ? v : v * 10u / FM1_TICKS_PER_US; return x > 16383u ? 16383u : x; }
#endif
#ifdef HWC_PROF
    if (j >= 4u) { const uint32_t v = j < 10u ? (hwc_pn ? hwc_pt[j - 4u] / hwc_pn : 0u) : hwc_pmax; const uint32_t x = v * 10u / FM1_TICKS_PER_US; return x > 16383u ? 16383u : x; }
#endif
    return 10u * (j == 0u ? pt_pctl(500u) : j == 1u ? pt_pctl(990u) : j == 2u ? pt_pctl(999u) : pt_max);
}
#ifdef HWC_PROF
#define ED_PROF_RESET() do { pt_reset(); hwc_prof_reset(); } while (0)
#else
#define ED_PROF_RESET() pt_reset()
#endif                  /* PING with the argument 1 starts a new measurement */
#include "px_editor.h"      /* the web editor (docs/EDITOR-PROTOCOL.md) */
#if OP_BLE
#include "px_ble.h"          /* Bluetooth LE MIDI in: Bluetooth MIDI alpha (docs/research/BLUETOOTH-ROUTES.md) */
#endif
#include "px_midi_io.h"     /* musical MIDI over USB (docs/MIDI.md) */

/* P3_RST_SRC as read at boot: why the chip last reset (fm1_sys.h) */
static void rst_names(char *l, uint32_t r)
{
    static const char *const N[7] = {"POWER-ON", "VDDIO LOW", "WATCHDOG", "VCM", "LONG PRESS", "1.2V", "SOFT"};
    int any = 0;
    for (int i = 0; i < 7; i++)
        if (r & (1u << i)) { if (any) b_str(l, "+"); b_str(l, N[i]); any = 1; }
    if (!any) b_str(l, "NONE");
}


#define OP_CPU1_BUILD 405u   /* fm1_cpu1_bar_build's build id: a new value gives a 2nd core barred by an earlier build another chance */
#define OP_DSP_HOLD_MS 1500u /* the DSP held off (a_hold) this long after boot */
#define OP_BOOT_OK_MS 6000u  /* the boot counts as good (the boot guard cleared) after this: 4.5 s of DSP first */
#define MASTER_ADC_LO 12     /* the MASTER knob's reading at its ends (volume 0 at or below, 100 at or above) */
#define MASTER_ADC_HI 1010
/* the report of the previous boot, if it did not finish (or crashed): returns 1 for safe mode (this boot: DSP bypassed) */
static int boot_report(void)
{
    int safe = 0;
    uint32_t cc = (fm1_crash.magic == FM1_CRASH_MAGIC) ? fm1_crash.count : 0u;
    if (op_diag.magic != OPD_MAGIC) {
        op_diag.magic = OPD_MAGIC; op_diag.stage = ST_OK; op_diag.crash_seen = 0; op_diag.safe = 0;   /* a crash left by an older build is shown once */
    }
    int crashed = cc != op_diag.crash_seen;
    uint32_t st = op_diag.stage < ST_N ? op_diag.stage : 0u;
    if ((st != ST_OK || crashed) && !op_diag.safe) {
        char l[48], h[9];
        safe = 1;                    /* this boot: DSP bypassed, so the pedal stays usable */
        lcd_rect(0, 0, 240, 240, UI_BG);   /* v42: what happened and what to do first, the numbers for a bug report below */
        ft_box(0, 6, 240, "LAST START FAILED", &FT_MD, UI_BAD, UI_BG, 1);
        ft_box(0, 34, 240, "THE EFFECTS ARE OFF FOR THIS START", &FT_SM, UI_TXT, UI_BG, 1);
        ft_box(0, 52, 240, clk_rec.bad ? "CLOCK SET TO 360 MHZ. SWITCH OFF AND ON" : "SWITCH OFF AND ON TO TRY AGAIN", &FT_SM, UI_TXT, UI_BG, 1);
        l[0] = 0; b_str(l, "STOPPED AT: "); b_str(l, ST_NAME[st]);
        ft_box(0, 78, 240, l, &FT_SM, UI_DIM, UI_BG, 1);
        if (!crashed) {
            l[0] = 0; b_str(l, "RESET BY: "); rst_names(l, op_pwr.rst);
            ft_box(0, 96, 240, l, &FT_SM, UI_DIM, UI_BG, 1);
        }
        if (crashed) {
            l[0] = 0; b_str(l, "CRASH  PC "); hex8(h, fm1_crash.pc); b_str(l, h);
            ft_box(0, 96, 240, l, &FT_SM, UI_DIM, UI_BG, 1);
            l[0] = 0; b_str(l, "RETS "); hex8(h, fm1_crash.rets); b_str(l, h); b_str(l, "  VEC "); b_num(l, fm1_crash.vec);
            ft_box(0, 114, 240, l, &FT_SM, UI_DIM, UI_BG, 1);
#if OP_BLE
            l[0] = 0; b_str(l, "EMU "); hex8(h, fm1_crash.emu); b_str(l, h); b_str(l, " SP "); hex8(h, fm1_crash.sp); b_str(l, h);
#else
            l[0] = 0; b_str(l, "DSP CODE AT "); hex8(h, (uint32_t)(uintptr_t)px_block_label); b_str(l, h);
#endif
            ft_box(0, 132, 240, l, &FT_SM, UI_DIM, UI_BG, 1);
            l[0] = 0; b_str(l, "UP "); b_num(l, fm1_crash.uptime_ms); b_str(l, " MS  DBG "); hex8(h, fm1_crash.dbg); b_str(l, h);
            ft_box(0, 150, 240, l, &FT_SM, UI_DIM, UI_BG, 1);
        }
        l[0] = 0; b_str(l, "BLOCKS "); b_num(l, op_diag.blocks); b_str(l, " LOAD "); b_num(l, op_diag.load);
        b_str(l, "/"); b_num(l, op_diag.peak); b_str(l, "%");
        ft_box(0, 168, 240, l, &FT_SM, UI_DIM, UI_BG, 1);
        l[0] = 0; b_str(l, "NAN "); b_num(l, op_diag.nans); b_str(l, " CPU1 "); b_num(l, op_diag.c1);
        b_str(l, " LOOPS "); b_num(l, op_diag.loops);
        ft_box(0, 186, 240, l, &FT_SM, UI_DIM, UI_BG, 1);
        ft_box(0, 212, 240, "PHOTO THIS FOR A BUG REPORT", &FT_SM, UI_ACC, UI_BG, 1);
        for (int i = 0; i < 120; i++) { fm1_wdt_feed(); fm1_delay_ms(100); }   /* 12 s */
        lcd_rect(0, 0, 240, 240, UI_BG);
        ft_box(0, 98, 240, "YAFX", &FT_MD, UI_ACC, UI_BG, 1);
        ft_box(0, 126, 240, OP_VERSION " SAFE MODE", &FT_SM, UI_DIM, UI_BG, 1);
    }
    op_diag.crash_seen = cc; op_diag.safe = (uint32_t)safe;
    op_diag.blocks = op_diag.load = op_diag.peak = op_diag.nans = op_diag.c1 = op_diag.loops = 0;
    return safe;
}
enum { B_PUSH, B_FSUP, B_FSDN, B_FX, B_MOD, B_AMP, B_CAB, B_DLY, B_REV, NBTN };   /* app_main's debounced buttons */
static uint32_t btn_mask(const dbn_t *btn, const dbn_t *bhome)   /* what is held, for ui_buttons (UB_* bits) */
{
    return (uint32_t)(btn[B_FSUP].stab != 0) << UB_FSUP | (uint32_t)(btn[B_FSDN].stab != 0) << UB_FSDN |
           (uint32_t)(btn[B_PUSH].stab != 0) << UB_PUSH | (uint32_t)(bhome->stab != 0) << UB_HOME |
           (uint32_t)(btn[B_FX].stab != 0) << UB_FX | (uint32_t)(btn[B_MOD].stab != 0) << UB_MOD |
           (uint32_t)(btn[B_AMP].stab != 0) << UB_AMP | (uint32_t)(btn[B_CAB].stab != 0) << UB_CAB |
           (uint32_t)(btn[B_DLY].stab != 0) << UB_DLY | (uint32_t)(btn[B_REV].stab != 0) << UB_REV;
}
static void master_read(int32_t mv, int32_t *master_raw)   /* the MASTER knob's reading -> master_vol */
{
    /* smoothing (x16 moving average, ~160 ms) then hysteresis of 2 on the 0..100 volume */
    *master_raw = (*master_raw < 0) ? mv * 16 : *master_raw + mv - *master_raw / 16;
    int32_t avg = *master_raw / 16;
    uint32_t nv;
    if (avg <= MASTER_ADC_LO) nv = 0u;
    else if (avg >= MASTER_ADC_HI) nv = 100u;
    else nv = (uint32_t)(avg - MASTER_ADC_LO) * 100u / (uint32_t)(MASTER_ADC_HI - MASTER_ADC_LO);
    int32_t dv = (int32_t)nv - (int32_t)master_vol; if (dv < 0) dv = -dv;
    if (dv >= 2 || (nv == 0u && master_vol != 0u) || (nv == 100u && master_vol != 100u)) master_vol = nv;
}
/* the DSP load in the status corner: "DSP 42%", "PEAK 150%" (bypassed), "SAFE 42%"; the diagnostics page's figures */
static void status_corner(uint32_t now, int safe)
{
    static uint32_t t_cpu;
    if (now - t_cpu >= 500u) {
        t_cpu = now;
        mid_c1_off = a_c1 ? 0u : (fm1_cpu1_gave_up ? fm1_cpu1_gave_up : 0xFFu);   /* v41: why the 2nd core stopped (MIDI page) */
        char c[16];
        int late = a_xrun && a_blocks - a_xrun_at < 700u * A_QX;   /* a block ran late in the last 2 s: "DSP 88%!" in red */
        uint32_t ld = a_bypass ? a_peak : a_load;
        ui_dg.load = ld; ui_dg.peak = a_peak; ui_dg.cl[0] = ui_dg.cl[1] = 0u;   /* (v42: the diagnostics page) */
        ui_dg.cores = (uint8_t)(a_c1 ? 1u : 0u);
        ui_dg.split = 0u; ui_dg.guard = (uint8_t)A_LOAD_LIMIT;   /* (px_audio.h's dsp_load limit) */
        ui_dg.late = (uint8_t)late; ui_dg.bypass = a_bypass;
        ui_shed = a_shed;                              /* v75: SHED while a block is off for the load */
        ui_load_text(c, ld, safe, a_bypass, late);
        int kind = ui_load_kind(ld, safe, a_bypass, late);   /* v42: amber when high */
        bat_raw[2] = (int32_t)a_xrun; bat_raw[3] = (int32_t)a_clip; bat_raw[4] = (int32_t)a_peak_all;   /* diagnostics page */
        ui_status(c, kind);
    }
}
/* the main loop: the second core failed at 396: 360 at once, one core until the next start; and the setting saved: after a crash once this start has proved
 * good, after the second core's failure when the tuner mutes the output (or with any other save) */
static void clk_service(uint32_t boots_ok)
{
    static uint8_t tried;
    if (clk_fast && fm1_cpu1_gave_up && fm1_cpu1_gave_up != FM1_CPU1_BARRED) {
        clk_drop();
        st_cfg.lights |= ST_CLK_OFF; clk_rec.bad = clk_retired = clk_fell = 1;
    }
    if (!clk_rec.bad) return;
    if (!(st_cfg.lights & ST_CLK_OFF)) { clk_rec.bad = 0; return; }   /* switched on again by hand */
    if (boots_ok && !tried && (!clk_retired || ui_mode == M_TUNER)) { tried = 1; if (!st_commit()) clk_rec.bad = 0; }
}
static void app_main(void)
{
    uint32_t boots_ok = 0;
    int32_t accum = 0;
    uint8_t enc_last;
    dbn_t btn[NBTN] = {{0,0,0}};
    dbn_t bhome = {0,0,0};
    uint32_t adc_tick = 0, t_knob = 0, t_tuner = 0;
    int32_t master_raw = -100;
    {   /* before the second core starts: the data-cache ways as RAM (through a pointer: it is RAM code) */
        void (*volatile f)(void) = pxc_init;
        f();
    }
#if DSP_CPU1
    fm1_cpu1_bar_build(OP_CPU1_BUILD);   /* a new build gives the 2nd core another chance (v40.4: its job and the blocks' loops changed) */
    fm1_cpu1_start();                    /* at boot, before audio and interrupts (Felucca) */
#endif
    lcd_init();
    /* boot screen with the version: shows which image is running */
    lcd_rect(0, 0, 240, 240, UI_ACC);
    ft_box(12, 70, 228, "YAFX", &FT_HG, UI_BG, UI_ACC, 0);
    ft_box(12, 128, 228, OP_VERSION, &FT_MD, UI_BG, UI_ACC, 0);
    {   /* the supplies as found (fm1_cstart) and why the chip last reset */
        char l[32]; l[0] = 0;
#if OP_BLE
        b_str(l, "PWR "); b_num(l, op_pwr.vdc0); b_str(l, " "); b_num(l, op_pwr.sys0);
        b_str(l, " NOW "); b_num(l, fm1_vdc14()); b_str(l, " "); b_num(l, fm1_sysvdd()); b_str(l, " SUP "); b_num(l, op_sup);
#else
        b_str(l, "PWR "); b_num(l, op_pwr.vdc0); b_str(l, " "); b_num(l, op_pwr.sys0); b_str(l, " (BOOT LEVELS)");
#endif
        ft_box(12, 196, 228, l, &FT_SM, UI_BG, UI_ACC, 0);
        char h[9]; l[0] = 0;
        b_str(l, "PINR "); hex8(h, op_pwr.pinr); b_str(l, h + 6); b_str(l, " RST "); rst_names(l, op_pwr.rst);   /* (the names last: several are cut at the edge) */
        ft_box(12, 214, 228, l, &FT_SM, UI_BG, UI_ACC, 0);
    }
    for (int i = 0; i < 6; i++) { fm1_wdt_feed(); fm1_delay_ms(100); }
    /* --- report of the previous boot, if it did not finish (or crashed) --- */
    const int safe = boot_report();
    op_stage(ST_INPUTS);
    input_init();
    adc_pins_analog();
    input_baseline();
    keys_capture_idle();
    op_stage(ST_PRESET);
    load_preset(cur_preset);
    a_hold = 1;                          /* DSP bypassed until the UI is up and 1.5 s have passed */
    px_flash_boot();                     /* the flash's size; a staging area an update left */
    px_store_boot();                     /* the saved presets and the settings; start on the last one saved */
    if (clk_rec.bad) { st_cfg.lights |= ST_CLK_OFF; clk_fell = 1; }   /* unstable at 396: 360 from now on (clk_service saves it) */
    if (st_mode_of(cur_preset) > 2u) {   /* v100: a preset saved with its mode has it already (load_preset) */
        ui_scene_mode = ui_scene_start && (st_ui & 2u);
        ui_stomp = !ui_scene_mode && (st_ui & 1u);
    }
#if OP_BLE
    /* the radio after the boot's flash reads, as Optimist does (settings first): started before them, the preset store's
     * raw reads (px_store_boot) crashed the next flash-resident code (st_mode_of, 1074 ms, twice) */
    px_ble_boot(guard.failed);
    ft_box(12, 172, 228, px_ble_text(), &FT_SM, UI_BG, UI_ACC, 0);
#if DSP_CPU1 && OP_BLE_ONE_CORE
    /* TEST (2026-12-14): the radio with core 2 retired. With both, crashes in fm1_cpu1_wait at 1.6-3.3 s (EMU 0,
     * DBG 0, SP near the top): does the radio clash with the second core? */
    if (bt_state == BT_ON) fm1_cpu1_retire(3u);
#endif
#endif
    px_usb_start();                      /* USB-MIDI device + update entry (web installer); v42: USB audio when set */
    px_rig_boot(safe);                   /* the network's routines checked and timed, before the engine starts */
    audio_start();                       /* guitar -> DSP engine -> output, amp enabled */
#if OP_BLE
    px_ble_go();                         /* the radio's interrupts, now that the boot's flash reads are done */
#endif
    leds_init();                         /* the button lights: all off loaded, then on (PC7 low), as stock */
    op_stage(ST_UI);
    lcd_rect(0, 0, 240, 240, UI_BG);
    ui_invalidate();
    ui_render();
    op_stage(ST_RUN);
    enc_last = (uint8_t)(PC_IN & ENC_MASK);
    for (;;) {
        uint32_t now = ms_now();
        fm1_wdt_feed();
        px_usb_service(now);             /* web installer: handshake, update, UBOOT soft key */
        px_midi_service();               /* USB-MIDI: Program / Control Change in, the pedal's own changes out */
        lt_style = st_cfg.lights & 3u; lt_off = (st_cfg.lights >> 2) & 1u; lt_c = ui_tn_c; lt_have = ui_tn_have;   /* v75 */
        lights_update(ui_fx_view(), ui_mode == M_TUNER, ui_byp, now);   /* the button lights follow the blocks */
        if (ui_mode != M_TUNER) status_corner(now, safe);   /* DSP load in the status corner */
        if (ui_tn_dirty) {                               /* v75: the knob moved the tuner's A: kept with the next save */
            ui_tn_dirty = 0;
            const int hz = (int)(ui_tn_ref + 0.5f);
            st_cfg.tn = hz == 440 ? 0u : (uint8_t)(hz - 414);
        }
        if ((ui_mode == M_TUNER || ui_mode == M_DIAG) && now - t_tuner >= 100u) {
            t_tuner = now;
            if (ui_mode == M_TUNER) {
                static tn_sm_t tn_sm;
                if (ui_tn_fresh) { memset(&tn_sm, 0, sizeof tn_sm); ui_tn_fresh = 0; }
                tuner_draw(tn_smooth(&tn_sm, tuner_estimate_shared()));
            } else diag_draw();
        }
#if OP_HWFFT
        if (boots_ok && !hwf_state) hwfft_check();   /* once, with the audio running (the boot is too early for the unit) */
#endif
        if (!boots_ok && now > OP_BOOT_OK_MS) {   /* 4.5 s of DSP first: a pedal that resets under load is caught */ boots_ok = 1; guard.pending = 0; guard.failed = 0; op_diag.stage = ST_OK; }
#if OP_BLE
        /* (DUAL-CORE.md section 3, step 4: the second core's jobs 400 ms after the radio runs; the hold covers them) */
        if (a_hold && !safe && now > OP_DSP_HOLD_MS && (bt_state != BT_ON || now - bt_go_ms > 400u)) a_hold = 0;
#else
        if (a_hold && !safe && now > OP_DSP_HOLD_MS) a_hold = 0;   /* DSP on */
#endif
        {
            static uint32_t t_diag;
            op_diag.loops++;
            if (now - t_diag >= 100u) {
                t_diag = now;
                op_diag.blocks = a_blocks; op_diag.load = a_load; op_diag.peak = a_peak;
                op_diag.nans = a_nan_count; op_diag.c1 = a_c1;
            }
        }

        /* --- encoder (direction inverted: subtract); fast rotation = steps of 5 --- */
        uint8_t s = (uint8_t)(PC_IN & ENC_MASK);
        if (s != enc_last) {
            accum -= QDEC[(enc_last << 2) | s];
            enc_last = s;
            int dd = 0;
            if (accum >= 4) { accum -= 4; dd = 1; } else if (accum <= -4) { accum += 4; dd = -1; }
            if (dd) {
                int fast = (now - t_knob) < 45u; t_knob = now;
                ui_turn(dd, fast);
            }
        }
        /* --- buttons (pressed = differs from the idle state) --- */
        uint32_t pa = (PA_IN & 0xFFFFu) ^ base_pa, ph = (PH_IN & 0xFFFFu) ^ base_ph;
        /* debounced: what is held. ui_buttons (ui.h) times the gestures: PUSH, HOME and FX act at a short release or after a
         * hold, the others at the press */
        dbn_press(&btn[B_PUSH], (ph & PH_PUSH) != 0);
        dbn_press(&btn[B_FSUP], (pa & PA_FS_UP) != 0);
        dbn_press(&btn[B_FSDN], (pa & PA_FS_DN) != 0);
        dbn_press(&btn[B_FX], (pa & PA_FX) != 0);
        dbn_press(&btn[B_MOD], (ph & PH_MOD) != 0);
        dbn_press(&btn[B_AMP], (ph & PH_AMP) != 0);
        dbn_press(&bhome, (pa & PA_HOME) != 0);

        int32_t mv = -1;
        if (now - adc_tick >= 10u) {     /* analog keypad CAB/DLY/REV + MASTER knob, every 10 ms */
            adc_tick = now;
            {   /* battery: every 2 s (v36) */
                static uint32_t t_bat;
                if (!t_bat || now - t_bat >= 2000u) { t_bat = now ? now : 1u; bat_read(); }
            }
            int k = keys_decode(adc_read2(ADC_CH_KEYS));
            dbn_press(&btn[B_CAB], k == KEY_CAB);
            dbn_press(&btn[B_DLY], k == KEY_DLY);
            dbn_press(&btn[B_REV], k == KEY_REV);
            mv = adc_read2(ADC_CH_MASTER);
        }
        clk_service(boots_ok);
        ui_buttons(now, btn_mask(btn, &bhome));
        a_upm = ui_pmute;
        a_ubyp = ui_byp;                 /* v48: BYPASS on a footswitch: the dry guitar */
        st_ui = (uint8_t)((st_ui & ~3u) | ui_stomp | (uint32_t)ui_scene_mode << 1);   /* v48: STOMP mode goes into the store with the next save */
        if (mv >= 0) master_read(mv, &master_raw);
        audio_poll(now, preset_new || ui_scene_recall);     /* the sound follows the UI (preset, settings, volume), before the screen redraws */
        preset_new = ui_scene_recall = 0;
        ui_render();                     /* redraws only what changed */
    }
}

void fm1_cstart(void)
{
    uint32_t *s, *d;
    uint32_t vdc0, sys0, rst0, pinr0;
    {   /* v40.1: paint the stacks (interrupts are still off), for their deepest use (ed_stat) */
        volatile uint32_t here;
        for (d = (uint32_t *)(void *)_ustack_lo; (char *)d < (char *)&here - 256; d++) *d = OP_PAINT;
        for (d = (uint32_t *)(void *)_sstack_lo; (char *)d < _sstack_top - 256; d++) *d = OP_PAINT;
    }
    fm1_time_init();
    /* v31, issue #1: the stock firmware's first act is P3_PINR_CON = 0, the long-press reset off (BlackBox_020
     * f_0200698a). Left on, a pin held at its active level resets the chip every 4 s (the SDK offers 4 or 8 s):
     * Megal's BlackBox reset every 4.3 s after a power cycle, never after an install (the always-on P33 kept the
     * stock firmware's 0 across the warm reset). Read first, so the boot screen can show it. */
    rst0 = fm1_p33_read(FM1_P3_RST_SRC);
    pinr0 = fm1_p33_read(0x94u);
    fm1_p33_write(0x94u, 0);
    fm1_wdt_arm(0x0D);
    /* v33: the supplies stay as the boot loader leaves them (VDC14 3, SYSVDD 11, LDO), as up to v29. v30 set them as
     * the stock firmware does (VDC14 7, SYSVDD 15, the 1.3 V supply on the DC-DC): it was not what fixed issue #1
     * (the long-press reset was), and with it a Pocket X ran its DSP ~25 % slower (DOOM SLUDGE 61 % -> 77 %) and
     * crackled. Only read, for the boot screen. */
    vdc0 = fm1_vdc14();
    sys0 = fm1_sysvdd();
#if OP_BLE
    /* the Bluetooth image: M-VAVE's rails before the second core starts (Optimist docs/DUAL-CORE.md section 3, step 1,
     * stock V15's order: at the boot loader's, "CPU1 merely spinning crashed CPU0"). Here, not with the radio: the store
     * is not read yet, so whatever the BLUETOOTH setting (with it off the DSP may run slower than a release's) */
    op_sup = op_supply_stock() | op_lvr_stock();
#endif
    fm1_wdt_feed();
    if (guard.magic != 0x48575431u || guard.pending > 1u || guard.failed > 1u) {
        guard.magic = 0x48575431u; guard.failed = 0; guard.pending = 0;
    }
    if (guard.pending) guard.failed++;
    guard.pending = 1;
    if (guard.failed >= 2u) { guard.failed = 0; guard.pending = 0; fm1_enter_uboot(); }
    fm1_irq_init();
    for (d = _bss_start; d < _bss_end; d++) *d = 0;
    for (d = _bss_hi_start; d < _bss_hi_end; d++) *d = 0;
    for (d = _pool_tail_start; d < _pool_tail_end; d++) *d = 0;
    for (d = _bss_lo_start; d < _bss_lo_end; d++) *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++) *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++) *d = *s;
    op_pwr.vdc0 = (uint8_t)vdc0; op_pwr.vdc1 = (uint8_t)fm1_vdc14();
    op_pwr.sys0 = (uint8_t)sys0; op_pwr.sys1 = (uint8_t)fm1_sysvdd();
    op_pwr.rst = (uint8_t)rst0; op_pwr.pinr = (uint8_t)pinr0;
    clk_boot(rst0);                      /* before the second core, the screen and the radio */
    fm1_guard_enable((OP_GUARD_STACK ? FM1_GUARD_STACK : 0) | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    app_main();
    for (;;) ;
}
