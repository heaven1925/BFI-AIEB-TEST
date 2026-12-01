/**
 * @file aieb_hal_rs422.c
 * @brief RS-422 module (AIEB_HAL_RS422) on top of the io_serial_t ports of the platform.
 */
#include "aieb_hal_internal.h"
#include "io/io_time.h"

typedef struct {
    bool open;
    uint32_t baud_requested;
    uint32_t baud_actual;
    uint32_t tx_bytes;
    uint32_t rx_bytes;
} rs422_state_t;

static rs422_state_t s_ch[AIEB_HAL_RS422_CHANNELS];

_Static_assert((uint32_t)AIEB_RS422_COUNT == AIEB_HAL_RS422_CHANNELS,
               "aieb_rs422_t must match AIEB_HAL_RS422_CHANNELS");

/* The io_serial error bits and the AIEB_RS422_ERR_* bits have the same meaning. */
static uint32_t map_errors(uint32_t e)
{
    uint32_t r = 0u;

    if ((e & IO_SERIAL_ERR_PARITY) != 0u)  { r |= AIEB_RS422_ERR_PARITY; }
    if ((e & IO_SERIAL_ERR_OVERRUN) != 0u) { r |= AIEB_RS422_ERR_OVERRUN; }
    if ((e & IO_SERIAL_ERR_FRAMING) != 0u) { r |= AIEB_RS422_ERR_FRAMING; }
    if ((e & IO_SERIAL_ERR_OTHER) != 0u)   { r |= AIEB_RS422_ERR_OTHER; }
    return r;
}

/** Validates the channel and the HAL state; on AIEB_OK *port is the channel's serial port.
 *  @requirement AIEB-SW-REQ-0101
 *  @requirement AIEB-SW-REQ-0113 */
static aieb_status_t check(aieb_rs422_t ch, bool must_be_open, const io_serial_t **port)
{
    if ((uint32_t)ch >= (uint32_t)AIEB_RS422_COUNT) {
        return AIEB_ERR_PARAM;
    }
    if (!aieb_hal_is_initialized()) {
        return AIEB_ERR_STATE;
    }
    if (must_be_open && !s_ch[ch].open) {
        return AIEB_ERR_STATE;
    }
    *port = aieb_hal_port()->rs422[ch];
    return AIEB_OK;
}

void aieb_hal_rs422_init(void)
{
    for (uint32_t i = 0u; i < AIEB_HAL_RS422_CHANNELS; i++) {
        s_ch[i] = (rs422_state_t){ false, 0u, 0u, 0u, 0u };
    }
}

void aieb_hal_rs422_deinit(void)
{
    for (uint32_t i = 0u; i < AIEB_HAL_RS422_CHANNELS; i++) {
        if (s_ch[i].open) {
            (void)aieb_hal_rs422_close((aieb_rs422_t)i);
        }
    }
}

/**
 * @requirement AIEB-SW-REQ-0102
 * @requirement AIEB-SW-REQ-0103
 * @requirement AIEB-SW-REQ-0104
 * @requirement AIEB-SW-REQ-0105
 * @requirement AIEB-SW-REQ-0106
 * @requirement AIEB-SW-REQ-0116
 */
aieb_status_t aieb_hal_rs422_open(aieb_rs422_t ch, const aieb_rs422_config_t *cfg,
                                  uint32_t *actual_baud)
{
    const io_serial_t *port = NULL;
    aieb_status_t st = check(ch, false, &port);
    uint32_t actual;

    if (st != AIEB_OK) {
        return st;
    }
    if (cfg == NULL || cfg->baud < AIEB_HAL_RS422_BAUD_MIN || cfg->baud > AIEB_HAL_RS422_BAUD_MAX) {
        return AIEB_ERR_PARAM;
    }
    if (s_ch[ch].open) {
        return AIEB_ERR_STATE;
    }
    if (port == NULL) {
        return AIEB_ERR_DEVICE;
    }
    actual = aieb_hal_port()->rs422_set_baud((uint32_t)ch, cfg->baud);
    if (actual == 0u) {
        return AIEB_ERR_DEVICE;
    }
    io_serial_flush_rx(port);
    s_ch[ch] = (rs422_state_t){ true, cfg->baud, actual, 0u, 0u };
    if (actual_baud != NULL) {
        *actual_baud = actual;
    }
    return AIEB_OK;
}

/** @requirement AIEB-SW-REQ-0115 */
aieb_status_t aieb_hal_rs422_close(aieb_rs422_t ch)
{
    const io_serial_t *port = NULL;
    aieb_status_t st = check(ch, true, &port);

    if (st != AIEB_OK) {
        return st;
    }
    io_serial_flush_rx(port);
    s_ch[ch].open = false;
    return AIEB_OK;
}

/**
 * @requirement AIEB-SW-REQ-0107
 * @requirement AIEB-SW-REQ-0111
 */
aieb_status_t aieb_hal_rs422_write(aieb_rs422_t ch, const uint8_t *data, size_t len,
                                   size_t *written)
{
    const io_serial_t *port = NULL;
    aieb_status_t st;
    size_t n = 0u;

    if ((data == NULL && len > 0u) || written == NULL) {
        return AIEB_ERR_PARAM;
    }
    st = check(ch, true, &port);
    if (st != AIEB_OK) {
        return st;
    }
    if (len > 0u) {
        n = io_serial_write(port, data, len);
    }
    s_ch[ch].tx_bytes += (uint32_t)n;
    *written = n;
    return AIEB_OK;
}

/** @requirement AIEB-SW-REQ-0108 */
aieb_status_t aieb_hal_rs422_write_all(aieb_rs422_t ch, const uint8_t *data, size_t len,
                                       uint32_t timeout_ms)
{
    const io_serial_t *port = NULL;
    aieb_status_t st;
    size_t done = 0u;
    uint32_t t0;

    if (data == NULL && len > 0u) {
        return AIEB_ERR_PARAM;
    }
    st = check(ch, true, &port);
    if (st != AIEB_OK) {
        return st;
    }
    t0 = io_time_ms();
    while (done < len) {
        size_t n = io_serial_write(port, &data[done], len - done);
        done += n;
        s_ch[ch].tx_bytes += (uint32_t)n;
        if (done < len && (uint32_t)(io_time_ms() - t0) >= timeout_ms) {
            return AIEB_ERR_TIMEOUT;
        }
    }
    return AIEB_OK;
}

/**
 * @requirement AIEB-SW-REQ-0109
 * @requirement AIEB-SW-REQ-0111
 */
aieb_status_t aieb_hal_rs422_read(aieb_rs422_t ch, uint8_t *buf, size_t len, size_t *nread)
{
    const io_serial_t *port = NULL;
    aieb_status_t st;
    size_t n;

    if (buf == NULL || len == 0u || nread == NULL) {
        return AIEB_ERR_PARAM;
    }
    st = check(ch, true, &port);
    if (st != AIEB_OK) {
        return st;
    }
    n = io_serial_read(port, buf, len);
    *nread = n;
    s_ch[ch].rx_bytes += (uint32_t)n;
    return (n > 0u) ? AIEB_OK : AIEB_ERR_EMPTY;
}

/** @requirement AIEB-SW-REQ-0110 */
aieb_status_t aieb_hal_rs422_get_errors(aieb_rs422_t ch, uint32_t *errors)
{
    const io_serial_t *port = NULL;
    aieb_status_t st;

    if (errors == NULL) {
        return AIEB_ERR_PARAM;
    }
    st = check(ch, true, &port);
    if (st != AIEB_OK) {
        return st;
    }
    *errors = map_errors(io_serial_take_errors(port));
    return AIEB_OK;
}

/** @requirement AIEB-SW-REQ-0105 */
aieb_status_t aieb_hal_rs422_flush_rx(aieb_rs422_t ch)
{
    const io_serial_t *port = NULL;
    aieb_status_t st = check(ch, true, &port);

    if (st != AIEB_OK) {
        return st;
    }
    io_serial_flush_rx(port);
    return AIEB_OK;
}

/** @requirement AIEB-SW-REQ-0114 */
aieb_status_t aieb_hal_rs422_get_status(aieb_rs422_t ch, aieb_rs422_status_t *st)
{
    const io_serial_t *port = NULL;
    aieb_status_t rc;

    if (st == NULL) {
        return AIEB_ERR_PARAM;
    }
    rc = check(ch, false, &port);
    if (rc != AIEB_OK) {
        return rc;
    }
    st->open = s_ch[ch].open;
    st->baud_requested = s_ch[ch].baud_requested;
    st->baud_actual = s_ch[ch].baud_actual;
    st->tx_bytes = s_ch[ch].tx_bytes;
    st->rx_bytes = s_ch[ch].rx_bytes;
    return AIEB_OK;
}
