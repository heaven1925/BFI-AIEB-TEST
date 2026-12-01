/**
 * @file demo_rs422.c
 * @brief Demo of the two RS-422 channels (115200 8N1).
 *
 * Every second each channel sends a numbered text line; every complete line received on a
 * channel is printed. Wiring: an RS-422 partner (for example a USB-RS422 adapter) or a
 * CH2 <-> CH3 cross cable (then each channel receives the lines of the other one).
 */
#include "bfi_aieb_hal.h"
#include "demos.h"

typedef struct {
    const char *name;
    BFI_RS422 ch;
} Rs422Channel;

static const Rs422Channel s_ch[2] = {
    { "RS422_2", BFI_RS422_CH2 },
    { "RS422_3", BFI_RS422_CH3 },
};

typedef struct {
    uint32_t sent;
    uint32_t send_failures;
    const char *last_error;
    uint32_t received;
} Rs422Counters;

static Rs422Counters s_count[2];
static BFI_AIEB_Timer s_send_timer = { 1000u, 0u };    /* every second, first time at once */
static uint32_t s_line_no;

void Demo_Rs422_Poll(void)
{
    char line[64];

    if (BFI_AIEB_HAL_TimerExpired(&s_send_timer)) {
        for (uint32_t c = 0u; c < 2u; c++) {
            if (BFI_AIEB_HAL_RS422_Printf(s_ch[c].ch, "hello from %s, line %u\r\n", s_ch[c].name, s_line_no)) {
                s_count[c].sent++;
            } else {
                s_count[c].send_failures++;
                s_count[c].last_error = BFI_AIEB_HAL_LastError();
            }
        }
        s_line_no++;
    }

    for (uint32_t c = 0u; c < 2u; c++) {
        while (BFI_AIEB_HAL_RS422_ReadLine(s_ch[c].ch, line, sizeof(line))) {
            BFI_AIEB_HAL_Print("%s RX: %s\r\n", s_ch[c].name, line);
            s_count[c].received++;
        }
    }
}

void Demo_Rs422_Report(void)
{
    for (uint32_t c = 0u; c < 2u; c++) {
        const Rs422Counters *n = &s_count[c];
        BFI_AIEB_HAL_Print("SUMMARY %s: sent %u lines, received %u lines, send failures %u%s%s\r\n",
                           s_ch[c].name, n->sent, n->received, n->send_failures,
                           (n->send_failures != 0u) ? " - " : "",
                           (n->send_failures != 0u) ? n->last_error : "");
    }
}
