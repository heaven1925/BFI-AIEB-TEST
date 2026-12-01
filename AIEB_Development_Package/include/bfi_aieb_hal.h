/**
 * @file bfi_aieb_hal.h
 * @brief BFI_AIEB_HAL: the simple application interface of the AIEB board.
 *
 * One include and a handful of functions cover every AIEB function:
 *
 *   BFI_AIEB_HAL_Init()            platform, console, HAL; opens every ARINC 429 and RS-422
 *                                  channel of the devices found on the board
 *   BFI_AIEB_HAL_A429_Send()       send label + data on an ARINC 429 transmitter
 *   BFI_AIEB_HAL_A429_Receive()    take a received ARINC 429 word, already decoded
 *   BFI_AIEB_HAL_RS422_Send()      send a text on an RS-422 channel
 *   BFI_AIEB_HAL_RS422_ReadLine()  take a complete received text line
 *   BFI_AIEB_HAL_Print...()        console output (MMUART_1, 115200 8N1)
 *   BFI_AIEB_HAL_Timer...()        periodic actions without busy waiting
 *
 * Every function returns true on success. On failure BFI_AIEB_HAL_LastError() names the reason
 * (for example "AIEB_ERR_FULL"). Hardware details (backends, receiver synchronisation, word
 * format, parity, line buffering) are handled inside the module; the full-featured API remains
 * available in aieb_hal.h for applications that need it.
 *
 * Example:
 * @code
 *   BFI_AIEB_Config cfg = BFI_AIEB_HAL_DefaultConfig();
 *   BFI_A429_Msg msg;
 *   if (!BFI_AIEB_HAL_Init(&cfg)) { BFI_AIEB_HAL_Halt("init failed"); }
 *   BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL1, 0310u, 1234u);
 *   while (BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL1, &msg)) { BFI_AIEB_HAL_A429_Print("RX", &msg); }
 * @endcode
 *
 * Threading: single application thread (the module uses the interrupt-driven HAL internally).
 */
#ifndef BFI_AIEB_HAL_H
#define BFI_AIEB_HAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** ARINC 429 transmitters (same order as AIEB_A429_TX_*). */
typedef enum {
    BFI_A429_TX_SPI1 = 0,   /**< HI-3593 #1 */
    BFI_A429_TX_SPI2 = 1,   /**< HI-3593 #2 */
    BFI_A429_TX_SPI3 = 2,   /**< HI-3593 #3 */
    BFI_A429_TX_PL1  = 3,   /**< FPGA IP core TX1 -> HI-8596 #1 */
    BFI_A429_TX_PL2  = 4,   /**< FPGA IP core TX2 -> HI-8596 #2 */
    BFI_A429_TX_COUNT
} BFI_A429_Tx;

/** ARINC 429 receivers (same order as AIEB_A429_RX_*). */
typedef enum {
    BFI_A429_RX_SPI1_1 = 0, /**< HI-3593 #1 receiver 1 */
    BFI_A429_RX_SPI1_2 = 1, /**< HI-3593 #1 receiver 2 */
    BFI_A429_RX_SPI2_1 = 2, /**< HI-3593 #2 receiver 1 */
    BFI_A429_RX_SPI2_2 = 3, /**< HI-3593 #2 receiver 2 */
    BFI_A429_RX_SPI3_1 = 4, /**< HI-3593 #3 receiver 1 */
    BFI_A429_RX_SPI3_2 = 5, /**< HI-3593 #3 receiver 2 */
    BFI_A429_RX_PL1    = 6, /**< FPGA IP core RX1 <- HI-8591 #1 */
    BFI_A429_RX_PL2    = 7, /**< FPGA IP core RX2 <- HI-8591 #2 */
    BFI_A429_RX_COUNT
} BFI_A429_Rx;

/** RS-422 channels (same order as AIEB_RS422_*). */
typedef enum {
    BFI_RS422_CH2 = 0,
    BFI_RS422_CH3 = 1,
    BFI_RS422_COUNT
} BFI_RS422;

/** Board configuration applied by BFI_AIEB_HAL_Init(). */
typedef struct {
    bool a429_high_speed;   /**< true: 100 kbit/s, false: 12.5 kbit/s (every ARINC 429 channel) */
    bool a429_loopback;     /**< true: internal loopback on every ARINC 429 device (no wiring) */
    uint32_t rs422_baud;    /**< both RS-422 channels (1200 .. 921600) */
    bool print_inventory;   /**< print the device list at the end of the initialisation */
} BFI_AIEB_Config;

/** A decoded ARINC 429 word. */
typedef struct {
    uint8_t label;          /**< octal label, e.g. 0310 */
    uint8_t sdi;            /**< 0..3 */
    uint32_t data;          /**< 19-bit data field (ARINC bits 11..29) */
    uint8_t ssm;            /**< 0..3 */
    bool parity_ok;         /**< odd parity of the received word */
    uint32_t word;          /**< raw 32-bit word (wire order) */
} BFI_A429_Msg;

/** Periodic timer (see BFI_AIEB_HAL_TimerExpired()). */
typedef struct {
    uint32_t period_ms;
    uint32_t next_ms;
} BFI_AIEB_Timer;

/* ------------------------------------------------------------------ start-up */
/** 100 kbit/s, no loopback, 115200 baud, inventory printed.
 *  @requirement AIEB-SW-REQ-0161 */
BFI_AIEB_Config BFI_AIEB_HAL_DefaultConfig(void);

/**
 * @brief Initialises the platform, the console and the AIEB HAL and opens every ARINC 429 and
 *        RS-422 channel of the devices present (cfg NULL = default configuration).
 * @return false when the HAL cannot be initialised or the module is already initialised.
 * Blocking: about 10 ms. Call once at the start of main().
 * @requirement AIEB-SW-REQ-0160 @requirement AIEB-SW-REQ-0178
 */
bool BFI_AIEB_HAL_Init(const BFI_AIEB_Config *cfg);

/** Closes every channel and the HAL. @requirement AIEB-SW-REQ-0176 */
bool BFI_AIEB_HAL_DeInit(void);

/* ------------------------------------------------------------------ ARINC 429 */
/** Sends label + data with SDI 0, SSM 3 (normal) and odd parity. Non-blocking.
 *  @requirement AIEB-SW-REQ-0166 */
bool BFI_AIEB_HAL_A429_Send(BFI_A429_Tx tx, uint8_t label, uint32_t data);

/** Sends the label, SDI, data and SSM of msg with odd parity. Non-blocking.
 *  @requirement AIEB-SW-REQ-0167 */
bool BFI_AIEB_HAL_A429_SendMsg(BFI_A429_Tx tx, const BFI_A429_Msg *msg);

/** Takes the oldest received word of rx; false when nothing was received.
 *  @requirement AIEB-SW-REQ-0168 */
bool BFI_AIEB_HAL_A429_Receive(BFI_A429_Rx rx, BFI_A429_Msg *msg);

/** Prints "<tag> W=xxxxxxxx L=ooo SDI=n D=xxxxx SSM=n P=ok|BAD".
 *  @requirement AIEB-SW-REQ-0173 */
void BFI_AIEB_HAL_A429_Print(const char *tag, const BFI_A429_Msg *msg);

/* ------------------------------------------------------------------ RS-422 */
/** Sends a NUL-terminated text (waits at most 100 ms for buffer space).
 *  @requirement AIEB-SW-REQ-0170 */
bool BFI_AIEB_HAL_RS422_Send(BFI_RS422 ch, const char *text);

/** printf-like text on an RS-422 channel (same conversions as BFI_AIEB_HAL_Print, at most 127
 *  characters per call).
 *  @requirement AIEB-SW-REQ-0177 */
bool BFI_AIEB_HAL_RS422_Printf(BFI_RS422 ch, const char *fmt, ...);

/** True when a complete line (ended by CR or LF) was received; it is copied to line without the
 *  terminator (at most size - 1 characters, NUL-terminated).
 *  @requirement AIEB-SW-REQ-0171 */
bool BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422 ch, char *line, uint32_t size);

/* ------------------------------------------------------------------ console, timing, status */
/** printf-like console output (%d %u %x %X %c %s, flags 0 and -, width up to 10). */
void BFI_AIEB_HAL_Print(const char *fmt, ...);

/** Prints the devices and channels found by BFI_AIEB_HAL_Init(). @requirement AIEB-SW-REQ-0174 */
void BFI_AIEB_HAL_PrintInventory(void);

/** Prints the counters of every open channel. @requirement AIEB-SW-REQ-0175 */
void BFI_AIEB_HAL_PrintStatus(void);

/** Name of the last failure ("AIEB_OK" when none). @requirement AIEB-SW-REQ-0169 */
const char *BFI_AIEB_HAL_LastError(void);

/** Starts a periodic timer; the first BFI_AIEB_HAL_TimerExpired() call returns true. */
BFI_AIEB_Timer BFI_AIEB_HAL_TimerStart(uint32_t period_ms);

/** True once per period. @requirement AIEB-SW-REQ-0172 */
bool BFI_AIEB_HAL_TimerExpired(BFI_AIEB_Timer *timer);

/** Kit LED 0..7 on/off and toggle (SmartFusion2 kit). @requirement AIEB-SW-REQ-0180 */
void BFI_AIEB_HAL_Led(uint32_t led, bool on);
void BFI_AIEB_HAL_LedToggle(uint32_t led);

/** Prints "STOPPED: <why> (<last error>)" and stops the program. @requirement AIEB-SW-REQ-0180 */
void BFI_AIEB_HAL_Halt(const char *why);

#ifdef __cplusplus
}
#endif

#endif /* BFI_AIEB_HAL_H */
