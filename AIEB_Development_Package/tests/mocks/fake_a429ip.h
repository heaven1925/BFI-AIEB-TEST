/**
 * @file fake_a429ip.h
 * @brief Behavioural model of the ARINC 429 IP core register interface (entity a429_apb) for
 *        host tests. Implements the register access hooks of src/drivers/aieb_reg.h.
 *
 * Follows the VHDL (fpga/rtl/a429_ipcore/.../a429_apb.vhd): ID/CFG, global CTRL (loopback),
 * IRQSTAT = f(FIFO and error state), IRQEN, SCRATCH; per transmitter CTRL (EN/HS/PAR/CLR/HIZ),
 * STAT (EMPTY/FULL/BUSY/OVF W1C/COUNT), DATA push, GAP; per receiver CTRL (EN/HS/PAR/CLR/LFLT),
 * STAT (EMPTY/FULL/OVF/PERR/FERR W1C/COUNT), DATA pop, LBL0..7 label filter.
 * Line activity is driven by the test: fake_a429ip_tx_line() shifts transmitter words out
 * (into the receiver in loopback), fake_a429ip_rx_line() delivers a word from the line.
 * Every register access is logged (sequence verification).
 */
#ifndef FAKE_A429IP_H
#define FAKE_A429IP_H

#include <stdbool.h>
#include <stdint.h>

#define FAKE_A429IP_LOG   4096u
#define FAKE_A429IP_LINE  256u

typedef struct {
    bool write;
    uint32_t offset;
    uint32_t value;
} fake_a429ip_access_t;

/** Resets the model: 2 TX (32-word FIFO), 2 RX (64-word FIFO), registers at reset values. */
void fake_a429ip_reset(void);
/** Base address to pass to the driver / port (start of the modelled 4 KB window). */
uintptr_t fake_a429ip_base(void);
/** Fault injection / configuration */
void fake_a429ip_set_id(uint32_t id);
void fake_a429ip_set_channels(uint32_t num_tx, uint32_t num_rx);
/** Shifts out up to max words of transmitter ch; returns the number transmitted. Each word
 *  is stored in the line log (and delivered to receiver ch when loopback is on). */
uint32_t fake_a429ip_tx_line(uint32_t ch, uint32_t max);
bool fake_a429ip_line_pop(uint32_t ch, uint32_t *word);
/** A word arrives on receiver ch from the line (ignored while loopback is on). */
void fake_a429ip_rx_line(uint32_t ch, uint32_t word);
/** Sets the sticky frame error flag of receiver ch (bad bit timing on the line). */
void fake_a429ip_rx_frame_error(uint32_t ch);
/** Current level of the interrupt output (IRQSTAT & IRQEN != 0). */
bool fake_a429ip_irq_line(void);
uint32_t fake_a429ip_tx_count(uint32_t ch);
uint32_t fake_a429ip_rx_count(uint32_t ch);

uint32_t fake_a429ip_log_count(void);
const fake_a429ip_access_t *fake_a429ip_log(uint32_t i);
void fake_a429ip_clear_log(void);

#endif /* FAKE_A429IP_H */
