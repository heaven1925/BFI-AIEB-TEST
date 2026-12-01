/**
 * @file bfi_aieb_hal.c
 * @brief BFI_AIEB_HAL: simple application interface on top of the AIEB HAL (portable part).
 */
#include "bfi_aieb_hal_internal.h"
#include <stdarg.h>
#include <stddef.h>
#include "aieb_hal.h"
#include "console/console.h"
#include "io/io_time.h"

_Static_assert((int)BFI_A429_TX_COUNT == (int)AIEB_A429_TX_COUNT, "BFI_A429_Tx must match aieb_a429_tx_t");
_Static_assert((int)BFI_A429_RX_COUNT == (int)AIEB_A429_RX_COUNT, "BFI_A429_Rx must match aieb_a429_rx_t");
_Static_assert((int)BFI_RS422_COUNT == (int)AIEB_RS422_COUNT, "BFI_RS422 must match aieb_rs422_t");

/* Receiver synchronisation: the IP core receivers accept the first word after 1.5 bit times of
 * NULL (120 us at 12.5 kbit/s); wait a little more than 3 bit times after opening them. */
#define RX_SYNC_US          300u
#define RS422_SEND_TIMEOUT  100u

static const char *const s_tx_name[BFI_A429_TX_COUNT] = { "TX SPI1", "TX SPI2", "TX SPI3", "TX PL1", "TX PL2" };
static const char *const s_rx_name[BFI_A429_RX_COUNT] = {
    "RX SPI1_1", "RX SPI1_2", "RX SPI2_1", "RX SPI2_2", "RX SPI3_1", "RX SPI3_2", "RX PL1", "RX PL2"
};
static const char *const s_dev_name[AIEB_A429_DEV_COUNT] = {
    "HI-3593 #1 (SPI)", "HI-3593 #2 (SPI)", "HI-3593 #3 (SPI)", "ARINC 429 IP core (PL)"
};
static const char *const s_rs_name[BFI_RS422_COUNT] = { "RS422_2", "RS422_3" };

static struct {
    bool started;
    BFI_AIEB_Config cfg;
    bool tx_open[BFI_A429_TX_COUNT];
    bool rx_open[BFI_A429_RX_COUNT];
    bool rs_open[BFI_RS422_COUNT];
    char line[BFI_RS422_COUNT][BFI_AIEB_RS422_LINE_MAX];
    uint32_t line_len[BFI_RS422_COUNT];
    aieb_status_t last;
} s;

/** Records a failure and returns false; AIEB_OK returns true. */
static bool check(aieb_status_t st)
{
    if (st != AIEB_OK) {
        s.last = st;
        return false;
    }
    return true;
}

static bool started(void)
{
    return s.started ? true : check(AIEB_ERR_STATE);
}

/* ------------------------------------------------------------------ start-up */
BFI_AIEB_Config BFI_AIEB_HAL_DefaultConfig(void)
{
    const BFI_AIEB_Config cfg = { true, false, 115200u, true };
    return cfg;
}

static void open_channels(void)
{
    const aieb_a429_speed_t speed = s.cfg.a429_high_speed ? AIEB_A429_SPEED_HIGH : AIEB_A429_SPEED_LOW;
    const aieb_a429_tx_config_t tx = { speed, false, 0u };   /* words are sent as built (odd parity) */
    const aieb_a429_rx_config_t rx = { speed, false };       /* parity checked in software, all backends */
    const aieb_rs422_config_t rs = { s.cfg.rs422_baud };

    for (uint32_t d = 0u; d < (uint32_t)AIEB_A429_DEV_COUNT; d++) {
        aieb_a429_device_info_t info;
        if (aieb_hal_a429_get_device_info((aieb_a429_device_t)d, &info) == AIEB_OK && info.present &&
            s.cfg.a429_loopback) {
            (void)check(aieb_hal_a429_set_loopback((aieb_a429_device_t)d, true));
        }
    }
    for (uint32_t t = 0u; t < (uint32_t)BFI_A429_TX_COUNT; t++) {
        s.tx_open[t] = check(aieb_hal_a429_tx_open((aieb_a429_tx_t)t, &tx));
    }
    for (uint32_t r = 0u; r < (uint32_t)BFI_A429_RX_COUNT; r++) {
        s.rx_open[r] = check(aieb_hal_a429_rx_open((aieb_a429_rx_t)r, &rx));
    }
    for (uint32_t c = 0u; c < (uint32_t)BFI_RS422_COUNT; c++) {
        s.rs_open[c] = check(aieb_hal_rs422_open((aieb_rs422_t)c, &rs, NULL));
        s.line_len[c] = 0u;
    }
    io_delay_us(RX_SYNC_US);
}

/** @requirement AIEB-SW-REQ-0160 @requirement AIEB-SW-REQ-0162 @requirement AIEB-SW-REQ-0163
 *  @requirement AIEB-SW-REQ-0164 @requirement AIEB-SW-REQ-0165 */
bool bfi_aieb_hal_start(const aieb_hal_port_t *port, const io_serial_t *console, const BFI_AIEB_Config *cfg)
{
    aieb_status_t st;

    if (s.started) {
        return check(AIEB_ERR_STATE);
    }
    s.last = AIEB_OK;
    s.cfg = (cfg != NULL) ? *cfg : BFI_AIEB_HAL_DefaultConfig();
    console_init(console);
    console_printf("\r\n== AIEB board (AIEB HAL %s) ==\r\n", aieb_hal_version());
    st = aieb_hal_init(port);
    if (st != AIEB_OK) {
        console_printf("ERROR: AIEB HAL initialisation: %s\r\n", aieb_status_str(st));
        return check(st);
    }
    open_channels();
    s.started = true;
    if (s.cfg.print_inventory) {
        BFI_AIEB_HAL_PrintInventory();
    }
    return true;
}

/** @requirement AIEB-SW-REQ-0176 */
bool BFI_AIEB_HAL_DeInit(void)
{
    if (!started()) {
        return false;
    }
    s.started = false;
    for (uint32_t i = 0u; i < (uint32_t)BFI_A429_TX_COUNT; i++) {
        s.tx_open[i] = false;
    }
    for (uint32_t i = 0u; i < (uint32_t)BFI_A429_RX_COUNT; i++) {
        s.rx_open[i] = false;
    }
    for (uint32_t i = 0u; i < (uint32_t)BFI_RS422_COUNT; i++) {
        s.rs_open[i] = false;
    }
    return check(aieb_hal_deinit());          /* closes every channel */
}

/* ------------------------------------------------------------------ ARINC 429 */
static bool send_word(BFI_A429_Tx tx, uint32_t word)
{
    return started() && check(aieb_hal_a429_transmit((aieb_a429_tx_t)tx, word));
}

/** @requirement AIEB-SW-REQ-0166 */
bool BFI_AIEB_HAL_A429_Send(BFI_A429_Tx tx, uint8_t label, uint32_t data)
{
    return send_word(tx, a429_make(label, 0u, data & 0x7FFFFu, A429_SSM_BNR_NORMAL));
}

/** @requirement AIEB-SW-REQ-0167 */
bool BFI_AIEB_HAL_A429_SendMsg(BFI_A429_Tx tx, const BFI_A429_Msg *msg)
{
    if (msg == NULL) {
        return check(AIEB_ERR_PARAM);
    }
    return send_word(tx, a429_make(msg->label, (uint8_t)(msg->sdi & 3u), msg->data & 0x7FFFFu,
                                   (uint8_t)(msg->ssm & 3u)));
}

/** @requirement AIEB-SW-REQ-0168 */
bool BFI_AIEB_HAL_A429_Receive(BFI_A429_Rx rx, BFI_A429_Msg *msg)
{
    uint32_t w = 0u;
    aieb_status_t st;

    if (msg == NULL) {
        return check(AIEB_ERR_PARAM);
    }
    if (!started()) {
        return false;
    }
    st = aieb_hal_a429_receive((aieb_a429_rx_t)rx, &w);
    if (st == AIEB_ERR_EMPTY) {
        return false;                         /* nothing received: not an error */
    }
    if (!check(st)) {
        return false;
    }
    msg->word = w;
    msg->label = a429_label(w);
    msg->sdi = a429_sdi(w);
    msg->data = a429_data(w);
    msg->ssm = a429_ssm(w);
    msg->parity_ok = a429_parity_ok(w);
    return true;
}

/** @requirement AIEB-SW-REQ-0173 */
void BFI_AIEB_HAL_A429_Print(const char *tag, const BFI_A429_Msg *msg)
{
    char oct[4];

    if (tag == NULL || msg == NULL) {
        return;
    }
    oct[0] = (char)('0' + ((msg->label >> 6) & 3u));        /* the console has no %o */
    oct[1] = (char)('0' + ((msg->label >> 3) & 7u));
    oct[2] = (char)('0' + (msg->label & 7u));
    oct[3] = '\0';
    console_printf("%s W=%08X L=%s SDI=%u D=%05X SSM=%u P=%s\r\n", tag, msg->word, oct,
                   (uint32_t)msg->sdi, msg->data, (uint32_t)msg->ssm, msg->parity_ok ? "ok" : "BAD");
}

/* ------------------------------------------------------------------ RS-422 */
/** @requirement AIEB-SW-REQ-0170 */
bool BFI_AIEB_HAL_RS422_Send(BFI_RS422 ch, const char *text)
{
    size_t n = 0u;

    if (text == NULL) {
        return check(AIEB_ERR_PARAM);
    }
    while (text[n] != '\0') {
        n++;
    }
    return started() &&
           check(aieb_hal_rs422_write_all((aieb_rs422_t)ch, (const uint8_t *)text, n, RS422_SEND_TIMEOUT));
}

/** @requirement AIEB-SW-REQ-0177 */
bool BFI_AIEB_HAL_RS422_Printf(BFI_RS422 ch, const char *fmt, ...)
{
    char text[BFI_AIEB_RS422_LINE_MAX];
    va_list ap;

    if (fmt == NULL) {
        return check(AIEB_ERR_PARAM);
    }
    va_start(ap, fmt);
    (void)console_vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    return BFI_AIEB_HAL_RS422_Send(ch, text);
}

/** @requirement AIEB-SW-REQ-0171 */
bool BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422 ch, char *line, uint32_t size)
{
    uint8_t b = 0u;
    size_t got = 0u;

    if (line == NULL || size == 0u || (uint32_t)ch >= (uint32_t)BFI_RS422_COUNT) {
        return check(AIEB_ERR_PARAM);
    }
    if (!started()) {
        return false;
    }
    for (;;) {
        aieb_status_t st = aieb_hal_rs422_read((aieb_rs422_t)ch, &b, 1u, &got);
        if (st == AIEB_ERR_EMPTY) {
            return false;                     /* line not complete yet */
        }
        if (!check(st)) {
            return false;
        }
        if (b == (uint8_t)'\r' || b == (uint8_t)'\n') {
            uint32_t n = s.line_len[ch];
            if (n == 0u) {
                continue;                     /* empty line or the LF of a CR LF pair */
            }
            if (n > size - 1u) {
                n = size - 1u;
            }
            for (uint32_t i = 0u; i < n; i++) {
                line[i] = s.line[ch][i];
            }
            line[n] = '\0';
            s.line_len[ch] = 0u;
            return true;
        }
        if (s.line_len[ch] < BFI_AIEB_RS422_LINE_MAX - 1u) {
            s.line[ch][s.line_len[ch]++] = (char)b;   /* longer lines are truncated */
        }
    }
}

/* ------------------------------------------------------------------ console, timing, status */
void BFI_AIEB_HAL_Print(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    console_vprintf(fmt, ap);
    va_end(ap);
}

/** @requirement AIEB-SW-REQ-0174 */
void BFI_AIEB_HAL_PrintInventory(void)
{
    if (!started()) {
        return;
    }
    console_printf("Devices:\r\n");
    for (uint32_t d = 0u; d < (uint32_t)AIEB_A429_DEV_COUNT; d++) {
        aieb_a429_device_info_t info;
        if (aieb_hal_a429_get_device_info((aieb_a429_device_t)d, &info) == AIEB_OK && info.present) {
            console_printf("  %s: present, %u TX / %u RX%s\r\n", s_dev_name[d], info.tx_channels,
                           info.rx_channels, s.cfg.a429_loopback ? ", internal loopback" : "");
        } else {
            console_printf("  %s: NOT DETECTED\r\n", s_dev_name[d]);
        }
    }
    for (uint32_t c = 0u; c < (uint32_t)BFI_RS422_COUNT; c++) {
        aieb_rs422_status_t rs;
        if (s.rs_open[c] && aieb_hal_rs422_get_status((aieb_rs422_t)c, &rs) == AIEB_OK) {
            console_printf("  %s: open, %u baud (actual %u), 8N1\r\n", s_rs_name[c], rs.baud_requested, rs.baud_actual);
        } else {
            console_printf("  %s: NOT AVAILABLE\r\n", s_rs_name[c]);
        }
    }
    console_printf("ARINC 429: %s\r\n", s.cfg.a429_high_speed ? "100 kbit/s" : "12.5 kbit/s");
}

/** @requirement AIEB-SW-REQ-0175 */
void BFI_AIEB_HAL_PrintStatus(void)
{
    if (!started()) {
        return;
    }
    for (uint32_t t = 0u; t < (uint32_t)BFI_A429_TX_COUNT; t++) {
        aieb_a429_tx_status_t st;
        if (s.tx_open[t] && aieb_hal_a429_tx_get_status((aieb_a429_tx_t)t, &st) == AIEB_OK) {
            console_printf("  %s: sent %u, fifo full %u, bus errors %u\r\n", s_tx_name[t], st.sent,
                           st.fifo_full, st.bus_errors);
        }
    }
    for (uint32_t r = 0u; r < (uint32_t)BFI_A429_RX_COUNT; r++) {
        aieb_a429_rx_status_t st;
        if (s.rx_open[r] && aieb_hal_a429_rx_get_status((aieb_a429_rx_t)r, &st) == AIEB_OK) {
            console_printf("  %s: received %u, lost %u, parity %u, frame %u, overflow %u, bus %u\r\n",
                           s_rx_name[r], st.received, st.dropped, st.parity_errors, st.frame_errors,
                           st.hw_overflow, st.bus_errors);
        }
    }
    for (uint32_t c = 0u; c < (uint32_t)BFI_RS422_COUNT; c++) {
        aieb_rs422_status_t st;
        if (s.rs_open[c] && aieb_hal_rs422_get_status((aieb_rs422_t)c, &st) == AIEB_OK) {
            console_printf("  %s: sent %u bytes, received %u bytes\r\n", s_rs_name[c], st.tx_bytes, st.rx_bytes);
        }
    }
}

/** @requirement AIEB-SW-REQ-0169 */
const char *BFI_AIEB_HAL_LastError(void)
{
    return aieb_status_str(s.last);
}

BFI_AIEB_Timer BFI_AIEB_HAL_TimerStart(uint32_t period_ms)
{
    BFI_AIEB_Timer t;

    t.period_ms = period_ms;
    t.next_ms = io_time_ms();
    return t;
}

/** @requirement AIEB-SW-REQ-0172 */
bool BFI_AIEB_HAL_TimerExpired(BFI_AIEB_Timer *timer)
{
    uint32_t now;

    if (timer == NULL) {
        return false;
    }
    now = io_time_ms();
    if ((int32_t)(now - timer->next_ms) < 0) {
        return false;
    }
    timer->next_ms = now + timer->period_ms;
    return true;
}
