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
    "complete: .incbin \"complete.bin\"\ncomplete_end:\nlut: .incbin \"../shared/panel.raw\"\n.popsection");
extern const uint8_t deck[], deck_end[], complete[], complete_end[], lut[159];
#include "panel.h"

static void status(const char *msg) {
    if (!(REG(USB_SERIAL_JTAG_EP1_CONF_REG) & USB_SERIAL_JTAG_SERIAL_IN_EP_DATA_FREE)) return;
    while (*msg) REG(USB_SERIAL_JTAG_EP1_REG) = *msg++;
    REG(USB_SERIAL_JTAG_EP1_CONF_REG) = USB_SERIAL_JTAG_WR_DONE;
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
    if (t->marked) bookmark();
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
    Trainer t = {.count = COUNT};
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
