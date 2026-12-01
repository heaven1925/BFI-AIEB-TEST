/**
 * @file demo_pl_a429.c
 * @brief Demo of the ARINC 429 IP core in the FPGA (PL): 2 transmitters (HI-8596 line drivers)
 *        and 2 receivers (HI-8591 line receivers).
 *
 * Every second each transmitter sends a complete message (label, SDI, data, SSM):
 *   TX1 -> label 201, SDI 1        TX2 -> label 221, SDI 2
 * With the internal loopback (default of this application) TX1 arrives on RX1 and TX2 on RX2.
 * With external wiring the receivers show whatever arrives on their lines.
 */
#include "bfi_aieb_hal.h"
#include "demos.h"

#define SSM_NORMAL 3u   /* sign/status matrix: normal operation */

typedef struct {
    const char *name;
    BFI_A429_Tx tx;
    BFI_A429_Rx rx;
    uint8_t label;
    uint8_t sdi;
} PlChannel;

static const PlChannel s_ch[2] = {
    { "IP core CH1", BFI_A429_TX_PL1, BFI_A429_RX_PL1, 0201u, 1u },
    { "IP core CH2", BFI_A429_TX_PL2, BFI_A429_RX_PL2, 0221u, 2u },
};

typedef struct {
    uint32_t sent;
    uint32_t send_failures;
    const char *last_error;
    uint32_t received_ok;
    uint32_t unexpected;     /* other label / SDI or parity error */
} PlCounters;

static PlCounters s_count[2];
static BFI_AIEB_Timer s_send_timer = { 1000u, 0u };    /* every second, first time at once */
static uint32_t s_data;

void Demo_PlA429_Poll(void)
{
    BFI_A429_Msg msg;

    if (BFI_AIEB_HAL_TimerExpired(&s_send_timer)) {
        for (uint32_t c = 0u; c < 2u; c++) {
            const BFI_A429_Msg out = { .label = s_ch[c].label, .sdi = s_ch[c].sdi, .data = s_data, .ssm = SSM_NORMAL };

            if (BFI_AIEB_HAL_A429_SendMsg(s_ch[c].tx, &out)) {
                s_count[c].sent++;
            } else {
                s_count[c].send_failures++;
                s_count[c].last_error = BFI_AIEB_HAL_LastError();
            }
        }
        s_data++;
    }

    for (uint32_t c = 0u; c < 2u; c++) {
        while (BFI_AIEB_HAL_A429_Receive(s_ch[c].rx, &msg)) {
            BFI_AIEB_HAL_Print("%s ", s_ch[c].name);
            BFI_AIEB_HAL_A429_Print("RX", &msg);
            if (msg.label == s_ch[c].label && msg.sdi == s_ch[c].sdi && msg.parity_ok) {
                s_count[c].received_ok++;
            } else {
                s_count[c].unexpected++;
            }
        }
    }
}

void Demo_PlA429_Report(void)
{
    for (uint32_t c = 0u; c < 2u; c++) {
        const PlCounters *n = &s_count[c];
        BFI_AIEB_HAL_Print("SUMMARY %s: sent %u, RX ok %u, unexpected %u, send failures %u%s%s\r\n",
                           s_ch[c].name, n->sent, n->received_ok, n->unexpected, n->send_failures,
                           (n->send_failures != 0u) ? " - " : "",
                           (n->send_failures != 0u) ? n->last_error : "");
    }
}
