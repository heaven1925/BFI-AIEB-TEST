/*
 * AIEB FPGA register map. GENERATED FILE - DO NOT EDIT.
 * Source: fpga/regmap/aieb_fpga_regmap.yaml  Generator: scripts/gen_regmap.py
 * Register map version 1.0.0.
 */
#ifndef AIEB_FPGA_MAP_H
#define AIEB_FPGA_MAP_H

#define AIEB_FPGA_REGMAP_VERSION "1.0.0"
#define AIEB_FPGA_PCLK_HZ                    100000000u   /* FIC_0 APB3 (CoreAPB3, 4 KB slots), PCLK = 100 MHz (GL0) */

/* ---- FIC_0 APB slots (byte base addresses) */
#define AIEB_FPGA_RS422_2_UART_BASE                0x50000000u   /* slot 0: CoreUARTapb */
#define AIEB_FPGA_RS422_3_UART_BASE                0x50001000u   /* slot 1: CoreUARTapb */
#define AIEB_FPGA_A429_SPI_1_BASE                  0x50002000u   /* slot 2: CORESPI */
#define AIEB_FPGA_A429_SPI_2_BASE                  0x50003000u   /* slot 3: CORESPI */
#define AIEB_FPGA_A429_SPI_3_BASE                  0x50004000u   /* slot 4: CORESPI */
#define AIEB_FPGA_A429_PL_BASE                     0x50005000u   /* slot 5: a429_apb (a429_ip_aieb wrapper) */

/* ---- Fabric interrupt lines: MSS_INT_F2M[n] -> FabricIrq<n> */
#define AIEB_FPGA_IRQ_RS422_2_UART_RX        0u
#define AIEB_FPGA_IRQ_RS422_2_UART_TX        2u
#define AIEB_FPGA_IRQ_RS422_3_UART_RX        1u
#define AIEB_FPGA_IRQ_RS422_3_UART_TX        3u
#define AIEB_FPGA_IRQ_A429_PL                4u

/* ---- ARINC 429 IP core (entity a429_apb) */
#define A429IP_ID_VALUE                      0xA4290100u
#define A429IP_WINDOW_BYTES                  4096u
#define A429IP_MAX_CH                        4u
#define A429IP_AIEB_NUM_TX                   2u   /* AIEB instance (a429_ip_aieb.vhd) */
#define A429IP_AIEB_NUM_RX                   2u

/* Global registers (byte offsets) */
#define A429IP_REG_ID                        0x000u   /* RO: Core identification */
#define A429IP_REG_CTRL                      0x004u   /* RW: Global control */
#define A429IP_REG_IRQSTAT                   0x008u   /* RO: Interrupt status (see irq_bits) */
#define A429IP_REG_IRQEN                     0x00Cu   /* RW: Interrupt enable (same layout as IRQSTAT) */
#define A429IP_REG_SCRATCH                   0x010u   /* RW: Scratch register for bus tests */
#define A429IP_REG_CFG                       0x014u   /* RO: Synthesis configuration */
#define A429IP_CTRL_LOOPBACK                 (1u << 0u)   /* 1 = TXn internally connected to RXn; line outputs held at NULL */
#define A429IP_CFG_NUM_TX_SHIFT              0u
#define A429IP_CFG_NUM_TX_MASK               0x0000000Fu   /* Number of transmitters */
#define A429IP_CFG_NUM_RX_SHIFT              4u
#define A429IP_CFG_NUM_RX_MASK               0x000000F0u   /* Number of receivers */
#define A429IP_CFG_TX_AW_SHIFT               8u
#define A429IP_CFG_TX_AW_MASK                0x00000F00u   /* TX FIFO address width (depth = 2^TX_AW) */
#define A429IP_CFG_RX_AW_SHIFT               12u
#define A429IP_CFG_RX_AW_MASK                0x0000F000u   /* RX FIFO address width (depth = 2^RX_AW) */

/* TX channel n: base + n * stride (byte offsets) */
#define A429IP_TX_BASE                       0x100u
#define A429IP_TX_STRIDE                     0x040u
#define A429IP_TX_CTRL                          0x00u   /* RW: Transmitter control */
#define A429IP_TX_STAT                          0x04u   /* RO: Transmitter status */
#define A429IP_TX_DATA                          0x08u   /* WO: Write: queue one wire-order word */
#define A429IP_TX_GAP                           0x0Cu   /* RW: Inter-word gap in bit times */
#define A429IP_TX_CTRL_EN                    (1u << 0u)   /* 1 = transmitter enabled */
#define A429IP_TX_CTRL_HS                    (1u << 1u)   /* 1 = 100 kbit/s, 0 = 12.5 kbit/s; drives the HI-8596 SLP pin */
#define A429IP_TX_CTRL_PAR                   (1u << 2u)   /* 1 = core replaces bit 32 with odd parity */
#define A429IP_TX_CTRL_CLR                   (1u << 3u)   /* 1 = empty the TX FIFO (reads back 0) */
#define A429IP_TX_CTRL_HIZ                   (1u << 4u)   /* 1 = Hi-Z when idle (not used on the AIEB) */
#define A429IP_TX_STAT_EMPTY                 (1u << 0u)   /* TX FIFO empty */
#define A429IP_TX_STAT_FULL                  (1u << 1u)   /* TX FIFO full */
#define A429IP_TX_STAT_BUSY                  (1u << 2u)   /* Word being shifted out */
#define A429IP_TX_STAT_OVF                   (1u << 8u)   /* Sticky: DATA written while FIFO full */
#define A429IP_TX_STAT_COUNT_SHIFT           16u
#define A429IP_TX_STAT_COUNT_MASK            0xFFFF0000u   /* Words in the TX FIFO */
#define A429IP_TX_GAP_GAP_SHIFT              0u
#define A429IP_TX_GAP_GAP_MASK               0x000000FFu   /* Gap in bit times (driver minimum 4) */

/* RX channel n: base + n * stride (byte offsets) */
#define A429IP_RX_BASE                       0x200u
#define A429IP_RX_STRIDE                     0x040u
#define A429IP_RX_CTRL                          0x00u   /* RW: Receiver control */
#define A429IP_RX_STAT                          0x04u   /* RO: Receiver status */
#define A429IP_RX_DATA                          0x08u   /* RC: Read: pop one wire-order word */
#define A429IP_RX_LBL0                          0x10u   /* RW: Label filter bits 0..31 (index = wire-order low byte) */
#define A429IP_RX_LBL7                          0x2Cu   /* RW: Label filter bits 224..255 (LBL1..LBL6 at +0x14..+0x28) */
#define A429IP_RX_CTRL_EN                    (1u << 0u)   /* 1 = receiver enabled */
#define A429IP_RX_CTRL_HS                    (1u << 1u)   /* 1 = 100 kbit/s, 0 = 12.5 kbit/s */
#define A429IP_RX_CTRL_PAR                   (1u << 2u)   /* 1 = drop words with even parity and set STAT.PERR */
#define A429IP_RX_CTRL_CLR                   (1u << 3u)   /* 1 = empty the RX FIFO (reads back 0) */
#define A429IP_RX_CTRL_LFLT                  (1u << 4u)   /* 1 = label filter enabled (LBL0..7) */
#define A429IP_RX_STAT_EMPTY                 (1u << 0u)   /* RX FIFO empty */
#define A429IP_RX_STAT_FULL                  (1u << 1u)   /* RX FIFO full */
#define A429IP_RX_STAT_OVF                   (1u << 8u)   /* Sticky: word lost, FIFO full */
#define A429IP_RX_STAT_PERR                  (1u << 9u)   /* Sticky: parity error (PAR = 1) */
#define A429IP_RX_STAT_FERR                  (1u << 10u)   /* Sticky: frame error (bit timing / length) */
#define A429IP_RX_STAT_COUNT_SHIFT           16u
#define A429IP_RX_STAT_COUNT_MASK            0xFFFF0000u   /* Words in the RX FIFO */
#define A429IP_RX_LBL_COUNT                  8u

/* IRQSTAT / IRQEN bits for channel n */
#define A429IP_IRQ_RX_DATA(n)               (1u << (0u + (n)))   /* RX n FIFO not empty (level) */
#define A429IP_IRQ_RX_ERR(n)                (1u << (8u + (n)))   /* RX n OVF | PERR | FERR */
#define A429IP_IRQ_TX_IDLE(n)               (1u << (16u + (n)))   /* TX n FIFO empty and not busy */
#define A429IP_IRQ_TX_OVF(n)                (1u << (24u + (n)))   /* TX n overflow */

#endif /* AIEB_FPGA_MAP_H */
