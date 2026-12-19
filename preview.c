#include <stdint.h>
#include <stddef.h>
#include "soc/gpio_reg.h"
#include "soc/io_mux_reg.h"
#include "soc/usb_serial_jtag_reg.h"
#include "soc/gpio_sig_map.h"
#include "soc/system_reg.h"
#include "soc/systimer_reg.h"
#include "trainer.h"

extern void ets_delay_us(uint32_t us);
extern size_t tinfl_decompress_mem_to_mem(void *, size_t, const void *, size_t, int);
asm(".pushsection .rodata\n.balign 4\n.global deck, deck_end, complete, complete_end, lut\n"
    "deck: .incbin \"deck.bin\"\ndeck_end:\n.balign 4\n"
    "complete: .incbin \"complete.bin\"\ncomplete_end:\nlut: .incbin \"panel.raw\"\n.popsection");
extern const uint8_t deck[], deck_end[], complete[], complete_end[], lut[159];
static uint8_t frame[5000];
enum { POWER_N=6, BUSY=8, RST=9, DC=10, CS=11, CLK=12, MOSI=13 };
#define REG(x) (*(volatile uint32_t *)(x))
#define HIGH(pin) (REG(GPIO_OUT_W1TS_REG) = BIT(pin))
#define LOW(pin) (REG(GPIO_OUT_W1TC_REG) = BIT(pin))

static void status(const char *msg) {
    if (!(REG(USB_SERIAL_JTAG_EP1_CONF_REG) & USB_SERIAL_JTAG_SERIAL_IN_EP_DATA_FREE)) return;
    while (*msg) REG(USB_SERIAL_JTAG_EP1_REG) = *msg++;
    REG(USB_SERIAL_JTAG_EP1_CONF_REG) = USB_SERIAL_JTAG_WR_DONE;
}

static void send(int data, const uint8_t *bytes, unsigned count) {
    if (data) HIGH(DC); else LOW(DC);
    LOW(CS);
    for (unsigned i = 0; i < count; i++) {
        for (unsigned mask = 128; mask; mask >>= 1) {
            if (bytes[i] & mask) HIGH(MOSI); else LOW(MOSI);
            HIGH(CLK);
            LOW(CLK);
        }
    }
    HIGH(CS);
}

static void cmd(uint8_t op) { send(0, &op, 1); }
#define SET(op, ...) do { const uint8_t a[] = {__VA_ARGS__}; cmd(op); send(1,a,sizeof a); } while(0)

static int busy(void) { return REG(GPIO_IN_REG) & BIT(BUSY); }
static int idle(void) {
    for (int i = 0; i < 7000; i++) {
        ets_delay_us(1000);
        if (!busy()) return 1;
    }
    return 0;
}

static const char *display(void) {
    ets_delay_us(50000);
    LOW(RST);
    ets_delay_us(20000);
    HIGH(RST);
    ets_delay_us(50000);
    if (!idle()) return "ERROR hardware reset\n";
    cmd(0x12);
    if (!idle()) return "ERROR soft reset\n";
    SET(0x01, 199,0,1);
    SET(0x11, 1);
    SET(0x44, 0,24);
    SET(0x45, 199,0,0,0);
    SET(0x3c, 1);
    SET(0x18, 0x80);
    SET(0x22, 0xb1);
    cmd(0x20);
    if (!idle()) return "ERROR loading waveform\n";
    SET(0x4e, 0);
    SET(0x4f, 199,0);
    cmd(0x32);
    send(1,lut,153);
    if (!idle()) return "ERROR calibration\n";
    SET(0x3f, lut[153]);
    SET(0x03, lut[154]);
    SET(0x04, lut[155],lut[156],lut[157]);
    SET(0x2c, lut[158]);
    cmd(0x24);
    send(1,frame,sizeof frame);
    SET(0x22, 0xc7);
    cmd(0x20);
    for (int i = 0; i < 200 && !busy(); i++) ets_delay_us(1000);
    if (!busy()) return "ERROR no refresh acknowledgement\n";
    if (!idle()) return "ERROR refresh timeout\n";
    SET(0x10, 1);
    ets_delay_us(100000);
    return 0;
}

static const char *refresh(void) {
    const unsigned spi = BIT(CS)|BIT(DC)|BIT(RST)|BIT(CLK)|BIT(MOSI);
    REG(GPIO_ENABLE_W1TC_REG) = spi|BIT(BUSY)|BIT(POWER_N);
    REG(GPIO_OUT_W1TS_REG) = BIT(CS)|BIT(RST)|BIT(POWER_N);
    REG(GPIO_OUT_W1TC_REG) = BIT(CLK)|BIT(MOSI)|BIT(DC);
    for (unsigned p = POWER_N; p <= MOSI; p++) {
        if (p == 7) continue;
        REG(IO_MUX_GPIO0_REG + 4*p) = (PIN_FUNC_GPIO << MCU_SEL_S) | (2 << FUN_DRV_S)
                                    | (p == BUSY ? FUN_IE|FUN_PU : 0);
        if (p != BUSY) REG(GPIO_FUNC0_OUT_SEL_CFG_REG + 4*p) = SIG_GPIO_OUT_IDX | GPIO_FUNC0_OEN_SEL;
    }
    REG(GPIO_ENABLE_W1TS_REG) = BIT(POWER_N);
    ets_delay_us(50000);
    LOW(POWER_N);
    ets_delay_us(50000);
    REG(GPIO_ENABLE_W1TS_REG) = spi;
    const char *result = display();
    REG(GPIO_ENABLE_W1TC_REG) = spi;
    REG(IO_MUX_GPIO8_REG) &= ~FUN_PU;
    HIGH(POWER_N);
    return result;
}

static void fail(const char *reason) {
    for (;;) {
        status(reason);
        ets_delay_us(1000000);
    }
}

static void decode(unsigned index) {
    const uint8_t *src = complete;
    size_t len = complete_end - complete;
    if (index < COUNT) {
        const uint32_t *offset = (const uint32_t *)deck;
        const uint8_t *start = deck + (COUNT+1)*sizeof(uint32_t);
        if (offset[index+1] <= offset[index] || offset[index+1] > (size_t)(deck_end-start))
            fail("ERROR invalid deck offset\n");
        src = start + offset[index];
        len = offset[index+1] - offset[index];
    }
    if (tinfl_decompress_mem_to_mem(frame, sizeof frame, src, len, 1) != sizeof frame)
        fail("ERROR reading card\n");
}

static void show(const Trainer *t) {
    decode(t->current);
    if (t->marked) {
        for (int y=3; y<15; y++) {
            int inset = y>11 ? y-11 : 0;
            for (int x=3; x<=10; x++) {
                if (x<7-inset || x>=7+inset) frame[y*25+x/8] &= ~(0x80u >> (x%8));
            }
        }
    }
    const char *error = refresh();
    if (error) fail(error);
    status(t->marked ? "DIFFICULT: bookmarked\n" : "CARD: refresh complete\n");
}

// 40 MHz crystal / 2.5 = 16 MHz. The 52-bit counter continues through panel refreshes.
static uint64_t ticks(void) {
    REG(SYSTIMER_UNIT0_OP_REG) = SYSTIMER_TIMER_UNIT0_UPDATE;
    for (int i=0; i<10000; i++) {
        if (REG(SYSTIMER_UNIT0_OP_REG) & SYSTIMER_TIMER_UNIT0_VALUE_VALID) {
            uint32_t lo = REG(SYSTIMER_UNIT0_VALUE_LO_REG);
            return ((uint64_t)REG(SYSTIMER_UNIT0_VALUE_HI_REG)<<32) | lo;
        }
    }
    fail("ERROR timer stopped\n");
    return 0;
}

void preview(void) {
    REG(SYSTEM_PERIP_CLK_EN0_REG) |= SYSTEM_SYSTIMER_CLK_EN;
    REG(SYSTEM_PERIP_RST_EN0_REG) &= ~SYSTEM_SYSTIMER_RST;
    REG(SYSTIMER_CONF_REG) |= SYSTIMER_CLK_EN | SYSTIMER_TIMER_UNIT0_WORK_EN;
    REG(SYSTIMER_CONF_REG) &= ~(SYSTIMER_TIMER_UNIT0_CORE0_STALL_EN|SYSTIMER_TIMER_UNIT0_CORE1_STALL_EN);
    uint64_t start = ticks();
    ets_delay_us(20000);
    uint64_t elapsed = ticks()-start;
    if (elapsed < 300000 || elapsed > 340000) fail("ERROR timer rate\n");
    REG(GPIO_ENABLE_W1TC_REG) = BIT(0);
    REG(IO_MUX_GPIO0_REG) = (PIN_FUNC_GPIO<<MCU_SEL_S) | FUN_IE | FUN_PU;
    for (unsigned i=0; i<=COUNT; i++) decode(i);
    Trainer t = {0};
    Button button = {0};
    schedule(&t);
    show(&t);
    uint64_t morning = FIRST_MORNING * 16000000ULL;
    uint64_t last_report = 0;
    unsigned reports = 0;
    bool armed = false;
    for (;;) {
        uint64_t now = ticks()-start;
        bool pressed = !(REG(GPIO_IN_REG) & BIT(0));
        if (!pressed && !armed) armed = true;
        Action action = armed ? poll_button(&button, pressed, (uint32_t)(now / 16000ULL)) : NONE;
        if (action==NONE && now>=morning && !pressed && !button.down) {
            morning += 86400ULL*16000000;
            action = MORNING;
        }
        if (apply(&t,action)) show(&t);
        if (reports<10 && now-last_report>=8000000ULL) {
            status(armed ? "READY: 50 decoded, timer OK, BOOT armed\n" : "WAIT: release BOOT\n");
            last_report = now;
            reports++;
        }
        ets_delay_us(5000);
    }
}
