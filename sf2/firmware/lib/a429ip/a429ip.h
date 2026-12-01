/*
 * Driver of the ARINC 429 IP core (libero/external/a429_ipcore, entity a429_apb).
 *
 * The core is memory mapped (APB3 slave, 4 KB window) and has up to 4 transmitters and
 * 4 receivers. On the AIEB: 2 transmitters drive the HI-8596 line drivers, 2 receivers listen
 * to the HI-8591 line receivers. Portable: only needs the base address of the window.
 *
 * Words are wire-order lib/a429 words (uint32 bit n-1 = ARINC bit n; bit 0 is the first bit on
 * the line), i.e. exactly the format of a429_make() / a429_label(); no conversion is needed.
 *
 * Register map (offsets from the base):
 *   0x000 ID (0xA4290100)  0x004 CTRL (bit 0 = internal loopback)  0x008 IRQSTAT  0x00C IRQEN
 *   0x010 SCRATCH          0x014 CFG (NUM_TX, NUM_RX, TX_AW, RX_AW)
 *   TX n: 0x100 + n * 0x40: +0 CTRL  +4 STAT  +8 DATA (write)  +C GAP
 *   RX n: 0x200 + n * 0x40: +0 CTRL  +4 STAT  +8 DATA (read pops)  +10..+2C label filter
 *
 * Internal loopback: TX n -> RX n inside the core; the line outputs stay at NULL.
 * Receiver synchronisation: after a429ip_rx_enable() (and after a frame error) a receiver waits
 * for a gap of at least 1.5 bit times of NULL before it accepts a word; a word already on the
 * line at that moment is ignored. Allow ~3 bit times (30 us / 240 us) before the first word.
 * Reading RX DATA removes the word from the FIFO (also when a debugger reads it).
 */
#ifndef A429IP_H
#define A429IP_H

#include <stdbool.h>
#include <stdint.h>

#define A429IP_ID_VALUE        0xA4290100u
#define A429IP_MAX_CH          4u

/* IRQSTAT / IRQEN bits */
#define A429IP_IRQ_RX_DATA(n)  (1u << (n))           /* RX n FIFO not empty (level) */
#define A429IP_IRQ_RX_ERR(n)   (1u << (8u + (n)))    /* RX n overflow / parity / frame error */
#define A429IP_IRQ_TX_IDLE(n)  (1u << (16u + (n)))   /* TX n FIFO empty and transmitter idle */
#define A429IP_IRQ_TX_OVF(n)   (1u << (24u + (n)))   /* TX n write while full */

/* TX STAT bits */
#define A429IP_TXS_EMPTY       (1u << 0)
#define A429IP_TXS_FULL        (1u << 1)
#define A429IP_TXS_BUSY        (1u << 2)
#define A429IP_TXS_OVF         (1u << 8)

/* RX STAT bits (errors are sticky; cleared by writing 1) */
#define A429IP_RXS_EMPTY       (1u << 0)
#define A429IP_RXS_FULL        (1u << 1)
#define A429IP_RXS_OVF         (1u << 8)             /* word lost: FIFO full */
#define A429IP_RXS_PERR        (1u << 9)             /* parity error (only with parity_check) */
#define A429IP_RXS_FERR        (1u << 10)            /* frame error: bad bit timing / length */
#define A429IP_RXS_ERRORS      (A429IP_RXS_OVF | A429IP_RXS_PERR | A429IP_RXS_FERR)
#define A429IP_STAT_COUNT(s)   ((s) >> 16)           /* words in the FIFO */

typedef struct {
    volatile uint32_t *regs;     /* base address of the APB window */
} a429ip_t;

typedef struct {
    bool high_speed;             /* true: 100 kbit/s (also drives the HI-8596 SLP pin), false: 12.5 */
    bool parity_gen;             /* true: the core sets bit 32 (odd parity); false: word as given */
    uint8_t gap_bits;            /* gap between words in bit times (minimum and default 4) */
} a429ip_tx_config_t;

typedef struct {
    bool high_speed;             /* true: 100 kbit/s, false: 12.5 kbit/s */
    bool parity_check;           /* true: words with even parity are dropped (RXS_PERR set) */
} a429ip_rx_config_t;

void a429ip_init(a429ip_t *d, uintptr_t base);

/* Identification: ID register, number of channels and FIFO depths */
uint32_t a429ip_id(const a429ip_t *d);
bool a429ip_probe(const a429ip_t *d);                       /* ID matches */
uint32_t a429ip_num_tx(const a429ip_t *d);
uint32_t a429ip_num_rx(const a429ip_t *d);
uint32_t a429ip_tx_fifo_depth(const a429ip_t *d);
uint32_t a429ip_rx_fifo_depth(const a429ip_t *d);
void a429ip_scratch_write(const a429ip_t *d, uint32_t v);
uint32_t a429ip_scratch_read(const a429ip_t *d);

/* All channels disabled, FIFOs and error flags cleared, loopback and interrupts off,
 * label filters open. Transmitters drive NULL. */
void a429ip_reset(const a429ip_t *d);

void a429ip_set_loopback(const a429ip_t *d, bool on);
bool a429ip_loopback(const a429ip_t *d);

/* ---- Transmitters */
/* Enables the channel with the given settings and clears its FIFO. */
void a429ip_tx_enable(const a429ip_t *d, uint32_t ch, const a429ip_tx_config_t *cfg);
void a429ip_tx_disable(const a429ip_t *d, uint32_t ch);
/* Queues one word; false (and nothing written) if the FIFO is full. */
bool a429ip_tx_write(const a429ip_t *d, uint32_t ch, uint32_t word);
uint32_t a429ip_tx_status(const a429ip_t *d, uint32_t ch);
bool a429ip_tx_idle(const a429ip_t *d, uint32_t ch);        /* FIFO empty and not busy */

/* ---- Receivers */
void a429ip_rx_enable(const a429ip_t *d, uint32_t ch, const a429ip_rx_config_t *cfg);
void a429ip_rx_disable(const a429ip_t *d, uint32_t ch);
uint32_t a429ip_rx_status(const a429ip_t *d, uint32_t ch);
/* Reads one word; false if the FIFO is empty. */
bool a429ip_rx_read(const a429ip_t *d, uint32_t ch, uint32_t *word);
/* Clears the sticky error flags given in mask (A429IP_RXS_OVF / PERR / FERR). */
void a429ip_rx_clear_errors(const a429ip_t *d, uint32_t ch, uint32_t mask);
/* Label filter: allow[k] bit b = 1 accepts the word whose wire-order low byte is 32 * k + b.
 * The low byte holds the label in reversed bit order: use a429ip_label_filter_add(). */
void a429ip_rx_set_label_filter(const a429ip_t *d, uint32_t ch, const uint32_t allow[8], bool on);
void a429ip_label_filter_clear(uint32_t allow[8]);
void a429ip_label_filter_add(uint32_t allow[8], uint8_t label_octal);

/* ---- Interrupt (one level output: IRQSTAT & IRQEN) */
void a429ip_irq_enable(const a429ip_t *d, uint32_t mask);
uint32_t a429ip_irq_status(const a429ip_t *d);

#endif /* A429IP_H */
