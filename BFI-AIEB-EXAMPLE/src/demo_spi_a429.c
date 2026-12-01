/**
 * @file demo_spi_a429.c
 * @brief Demo of the three HI-3593 ARINC 429 devices (SPI).
 *
 * Every second each device sends its own label with a counter as data:
 *   HI-3593 #1 -> label 301,  HI-3593 #2 -> label 302,  HI-3593 #3 -> label 303
 * With the internal loopback (SELFTEST, default of this application) receiver 1 of the same
 * device receives the word and receiver 2 receives its complement (label 301 -> 076).
 * With external wiring the receivers show whatever arrives on their lines.
 */
#include "bfi_aieb_hal.h"
#include "demos.h"

typedef struct {
    const char *name;
    BFI_A429_Tx tx;
    BFI_A429_Rx rx1;
    BFI_A429_Rx rx2;
    uint8_t label;           /* sent and received on RX1 */
    uint8_t label_rx2;       /* complement received on RX2 in loopback */
} SpiDevice;

static const SpiDevice s_dev[3] = {
    { "HI-3593 #1", BFI_A429_TX_SPI1, BFI_A429_RX_SPI1_1, BFI_A429_RX_SPI1_2, 0301u, 0076u },
    { "HI-3593 #2", BFI_A429_TX_SPI2, BFI_A429_RX_SPI2_1, BFI_A429_RX_SPI2_2, 0302u, 0075u },
    { "HI-3593 #3", BFI_A429_TX_SPI3, BFI_A429_RX_SPI3_1, BFI_A429_RX_SPI3_2, 0303u, 0074u },
};

typedef struct {
    uint32_t sent;
    uint32_t send_failures;
    const char *last_error;
    uint32_t rx1_ok;
    uint32_t rx2_ok;
    uint32_t unexpected;     /* wrong label or parity */
} SpiCounters;

static SpiCounters s_count[3];
static BFI_AIEB_Timer s_send_timer = { 1000u, 0u };    /* every second, first time at once */
static uint32_t s_data;

void Demo_SpiA429_Poll(void)
{
    BFI_A429_Msg msg;

    if (BFI_AIEB_HAL_TimerExpired(&s_send_timer)) {
        for (uint32_t d = 0u; d < 3u; d++) {
            if (BFI_AIEB_HAL_A429_Send(s_dev[d].tx, s_dev[d].label, s_data)) {
                s_count[d].sent++;
            } else {
                s_count[d].send_failures++;
                s_count[d].last_error = BFI_AIEB_HAL_LastError();
            }
        }
        s_data++;
    }

    for (uint32_t d = 0u; d < 3u; d++) {
        if (BFI_AIEB_HAL_A429_Receive(s_dev[d].rx1, &msg)) {      /* the word itself */
            BFI_AIEB_HAL_Print("%s ", s_dev[d].name);
            BFI_AIEB_HAL_A429_Print("RX1", &msg);
            if (msg.label == s_dev[d].label && msg.parity_ok) {
                s_count[d].rx1_ok++;
            } else {
                s_count[d].unexpected++;
            }
        }
        if (BFI_AIEB_HAL_A429_Receive(s_dev[d].rx2, &msg)) {      /* its complement */
            BFI_AIEB_HAL_Print("%s ", s_dev[d].name);
            BFI_AIEB_HAL_A429_Print("RX2", &msg);
            if (msg.label == s_dev[d].label_rx2 && msg.parity_ok) {
                s_count[d].rx2_ok++;
            } else {
                s_count[d].unexpected++;
            }
        }
    }
}

void Demo_SpiA429_Report(void)
{
    for (uint32_t d = 0u; d < 3u; d++) {
        const SpiCounters *c = &s_count[d];
        BFI_AIEB_HAL_Print("SUMMARY %s: sent %u, RX1 ok %u, RX2 ok %u, unexpected %u, send failures %u%s%s\r\n",
                           s_dev[d].name, c->sent, c->rx1_ok, c->rx2_ok, c->unexpected, c->send_failures,
                           (c->send_failures != 0u) ? " - " : "",
                           (c->send_failures != 0u) ? c->last_error : "");
    }
}
