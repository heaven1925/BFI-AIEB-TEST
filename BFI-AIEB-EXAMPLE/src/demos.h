/**
 * @file demos.h
 * @brief One demo per AIEB board function. Each demo uses only the simple interface
 *        BFI_AIEB_HAL (bfi_aieb_hal.h).
 *
 *   Demo_..._Poll()    called continuously from the main loop: sends once per second and prints
 *                      everything that was received
 *   Demo_..._Report()  prints one SUMMARY line per device / channel
 */
#ifndef DEMOS_H
#define DEMOS_H

/** HI-3593 #1..#3 (ARINC 429 over SPI): 1 transmitter and 2 receivers each. */
void Demo_SpiA429_Poll(void);
void Demo_SpiA429_Report(void);

/** ARINC 429 IP core in the FPGA (HI-8596 line drivers, HI-8591 line receivers): 2 TX, 2 RX. */
void Demo_PlA429_Poll(void);
void Demo_PlA429_Report(void);

/** RS-422 channels 2 and 3 (115200 8N1). */
void Demo_Rs422_Poll(void);
void Demo_Rs422_Report(void);

#endif /* DEMOS_H */
