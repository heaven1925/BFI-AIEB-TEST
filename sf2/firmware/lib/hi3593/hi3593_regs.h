/*
 * Holt HI-3593 (3.3 V ARINC 429, 1 verici + 2 alici, SPI) op-code ve yazmac bitleri.
 * Kaynak: DS3593 Rev. E (10/2015), Tablo 1 (SPI Instruction) ve yazmac tanimlari.
 * STM32 projesinde (BFI-AIEB-TEST) donanim uzerinde dogrulanmis degerlerdir.
 *
 * SPI: mod 0, MSB once, 8 bit. Her islem bir op-code baytiyla baslar; op-code'un bit 7'si 1
 * ise okuma, 0 ise yazmadir.
 */
#ifndef HI3593_REGS_H
#define HI3593_REGS_H

/* ---- Komutlar (veri yok) */
#define HI3593_OP_MASTER_RESET   0x04u  /* yazilimla ana reset (MR pini gibi) */
#define HI3593_OP_SOFT_RESET     0x44u  /* FIFO'lar ve oncelikli etiket yazmaclari temizlenir */
#define HI3593_OP_TX_SEND        0x40u  /* TX FIFO'yu gonder (TCR.TMODE = 0 iken) */
#define HI3593_OP_RX1_LABELS_ALL 0x48u  /* RX1 etiket bellegini 1'le */
#define HI3593_OP_RX2_LABELS_ALL 0x4Cu  /* RX2 etiket bellegini 1'le */

/* ---- Yazma (1 bayt, TX FIFO 4 bayt) */
#define HI3593_OP_W_TCR          0x08u  /* Transmit Control */
#define HI3593_OP_W_TX_FIFO      0x0Cu  /* TX FIFO'ya bir ARINC kelimesi (4 bayt) */
#define HI3593_OP_W_RX1CR        0x10u  /* Receiver 1 Control */
#define HI3593_OP_W_RX2CR        0x24u  /* Receiver 2 Control */
#define HI3593_OP_W_FLAGINT      0x34u  /* Flag / Interrupt Assignment */
#define HI3593_OP_W_ACLKDIV      0x38u  /* ACLK Division */

/* ---- Okuma (1 bayt, RX FIFO 4 bayt) */
#define HI3593_OP_R_TSR          0x80u  /* Transmit Status */
#define HI3593_OP_R_TCR          0x84u
#define HI3593_OP_R_RX1SR        0x90u  /* Receiver 1 Status */
#define HI3593_OP_R_RX1CR        0x94u
#define HI3593_OP_R_RX1_FIFO     0xA0u  /* RX1 FIFO'dan bir kelime (4 bayt) */
#define HI3593_OP_R_RX2SR        0xB0u
#define HI3593_OP_R_RX2CR        0xB4u
#define HI3593_OP_R_RX2_FIFO     0xC0u
#define HI3593_OP_R_FLAGINT      0xD0u
#define HI3593_OP_R_ACLKDIV      0xD4u

/* ---- TCR (Transmit Control) */
#define HI3593_TCR_HIZ           (1u << 7)  /* hat surucusu yuksek empedans */
#define HI3593_TCR_TFLIP         (1u << 6)  /* etiket bit sirasini ters cevir */
#define HI3593_TCR_TMODE         (1u << 5)  /* 1: FIFO'ya yazilan hemen gider; 0: 0x40 bekler */
#define HI3593_TCR_SELFTEST      (1u << 4)  /* dahili loopback: TX -> RX1 (duz), RX2 (ters) */
#define HI3593_TCR_ODDEVEN       (1u << 3)  /* 1: cift parite */
#define HI3593_TCR_TPARITY       (1u << 2)  /* bit 32 parite olarak doldurulur */
#define HI3593_TCR_RATE          (1u << 0)  /* 1: dusuk hiz (12.5 kbps) */

/* ---- RxCR (Receiver Control) */
#define HI3593_RCR_RFLIP         (1u << 7)
#define HI3593_RCR_SD9           (1u << 6)
#define HI3593_RCR_SD10          (1u << 5)
#define HI3593_RCR_SDON          (1u << 4)
#define HI3593_RCR_PARITY        (1u << 3)  /* tek parite denetimi: hatada bit 32 = 1 */
#define HI3593_RCR_LABREC        (1u << 2)
#define HI3593_RCR_PLON          (1u << 1)
#define HI3593_RCR_RATE          (1u << 0)  /* 1: dusuk hiz */

/* ---- TSR / RxSR */
#define HI3593_SR_FIFO_EMPTY     (1u << 0)
#define HI3593_SR_FIFO_HALF      (1u << 1)
#define HI3593_SR_FIFO_FULL      (1u << 2)

/* Bosta bir entegrede TSR = 0x01 (TX FIFO bos; bit 7..3 daima 0). */
#define HI3593_TSR_IDLE          0x01u
#define HI3593_TSR_ZERO_MASK     0xF8u

/* SELFTEST modunda yuksek hizda bir kelime: 32 bit x 10 + 40 bosluk = 360 ic saat darbesi
 * (ic saat 1 MHz iken 360 us). Dusuk hizda 8 kati. */
#define HI3593_WORD_CLOCKS       360u

#endif /* HI3593_REGS_H */
