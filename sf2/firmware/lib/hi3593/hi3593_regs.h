/*
 * Holt HI-3593 (3.3 V ARINC 429, 1 transmitter + 2 receivers, SPI) op-codes and register bits.
 * Source: DS3593 Rev. E (10/2015), Table 1 (SPI Instructions) and register definitions.
 * Values verified on hardware in the STM32 project (BFI-AIEB-TEST).
 *
 * SPI: mode 0, MSB first, 8 bit. Every transaction starts with an op-code byte; op-code bit 7
 * set means read, clear means write.
 */
#ifndef HI3593_REGS_H
#define HI3593_REGS_H

/* ---- Commands (no data) */
#define HI3593_OP_MASTER_RESET   0x04u  /* software master reset (like the MR pin) */
#define HI3593_OP_SOFT_RESET     0x44u  /* clears the FIFOs and priority label registers */
#define HI3593_OP_TX_SEND        0x40u  /* send the TX FIFO (when TCR.TMODE = 0) */
#define HI3593_OP_RX1_LABELS_ALL 0x48u  /* set all RX1 label memory bits */
#define HI3593_OP_RX2_LABELS_ALL 0x4Cu  /* set all RX2 label memory bits */

/* ---- Write (1 byte; TX FIFO 4 bytes) */
#define HI3593_OP_W_TCR          0x08u  /* Transmit Control */
#define HI3593_OP_W_TX_FIFO      0x0Cu  /* one ARINC word into the TX FIFO (4 bytes) */
#define HI3593_OP_W_RX1CR        0x10u  /* Receiver 1 Control */
#define HI3593_OP_W_RX2CR        0x24u  /* Receiver 2 Control */
#define HI3593_OP_W_FLAGINT      0x34u  /* Flag / Interrupt Assignment */
#define HI3593_OP_W_ACLKDIV      0x38u  /* ACLK Division */

/* ---- Read (1 byte; RX FIFO 4 bytes) */
#define HI3593_OP_R_TSR          0x80u  /* Transmit Status */
#define HI3593_OP_R_TCR          0x84u
#define HI3593_OP_R_RX1SR        0x90u  /* Receiver 1 Status */
#define HI3593_OP_R_RX1CR        0x94u
#define HI3593_OP_R_RX1_FIFO     0xA0u  /* one word from the RX1 FIFO (4 bytes) */
#define HI3593_OP_R_RX2SR        0xB0u
#define HI3593_OP_R_RX2CR        0xB4u
#define HI3593_OP_R_RX2_FIFO     0xC0u
#define HI3593_OP_R_FLAGINT      0xD0u
#define HI3593_OP_R_ACLKDIV      0xD4u

/* ---- TCR (Transmit Control) */
#define HI3593_TCR_HIZ           (1u << 7)  /* line driver high impedance */
#define HI3593_TCR_TFLIP         (1u << 6)  /* reverse the label bit order */
#define HI3593_TCR_TMODE         (1u << 5)  /* 1: words written to the FIFO go out at once; 0: wait for 0x40 */
#define HI3593_TCR_SELFTEST      (1u << 4)  /* internal loopback: TX -> RX1 (true), RX2 (complemented) */
#define HI3593_TCR_ODDEVEN       (1u << 3)  /* 1: even parity */
#define HI3593_TCR_TPARITY       (1u << 2)  /* bit 32 is filled with parity */
#define HI3593_TCR_RATE          (1u << 0)  /* 1: low speed (12.5 kbps) */

/* ---- RxCR (Receiver Control) */
#define HI3593_RCR_RFLIP         (1u << 7)
#define HI3593_RCR_SD9           (1u << 6)
#define HI3593_RCR_SD10          (1u << 5)
#define HI3593_RCR_SDON          (1u << 4)
#define HI3593_RCR_PARITY        (1u << 3)  /* odd parity check: bit 32 = 1 on error */
#define HI3593_RCR_LABREC        (1u << 2)
#define HI3593_RCR_PLON          (1u << 1)
#define HI3593_RCR_RATE          (1u << 0)  /* 1: low speed */

/* ---- TSR / RxSR */
#define HI3593_SR_FIFO_EMPTY     (1u << 0)
#define HI3593_SR_FIFO_HALF      (1u << 1)
#define HI3593_SR_FIFO_FULL      (1u << 2)

/* An idle device reads TSR = 0x01 (TX FIFO empty; bits 7..3 always 0). */
#define HI3593_TSR_IDLE          0x01u
#define HI3593_TSR_ZERO_MASK     0xF8u

/* One high-speed word in SELFTEST mode: 32 bits x 10 + 40 gap = 360 internal clock pulses
 * (360 us with a 1 MHz internal clock). Eight times longer at low speed. */
#define HI3593_WORD_CLOCKS       360u

#endif /* HI3593_REGS_H */
