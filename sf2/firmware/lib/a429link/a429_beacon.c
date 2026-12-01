#include "a429link/a429_beacon.h"
#include "a429/a429_word.h"

void a429_beacon_init(a429_beacon_t *b, a429_tx_t *tx, const uint32_t *words, uint32_t count,
                      uint8_t counter_label, uint32_t period_ms, uint32_t now_ms)
{
    b->tx = tx;
    b->words = words;
    b->count = count;
    b->counter_label = counter_label;
    b->period_ms = (period_ms != 0u) ? period_ms : 1u;
    b->next_ms = now_ms;
    b->enabled = true;
    b->on_word = 0;
    b->user = 0;
    b->seq = 0u;
    b->skipped = 0u;
}

void a429_beacon_poll(a429_beacon_t *b, uint32_t now_ms)
{
    if (!b->enabled || (int32_t)(now_ms - b->next_ms) < 0) {
        return;
    }
    b->next_ms += b->period_ms;
    if ((int32_t)(now_ms - b->next_ms) >= 0) {
        b->next_ms = now_ms + b->period_ms;      /* catch up if far behind */
    }
    for (uint32_t i = 0; i < b->count; i++) {
        uint32_t w = b->words[i];
        if (b->counter_label != 0u && a429_label(w) == b->counter_label) {
            w = a429_set_parity(a429_set_data(w, b->seq & 0x7FFFFu));
        }
        bool sent = a429_tx_send(b->tx, w);
        if (!sent) {
            b->skipped++;
        }
        if (b->on_word != 0) {
            b->on_word(b->user, w, sent);
        }
    }
    b->seq++;
}

bool a429_beacon_has_label(const a429_beacon_t *b, uint8_t label)
{
    for (uint32_t i = 0; i < b->count; i++) {
        if (a429_label(b->words[i]) == label) {
            return true;
        }
    }
    return false;
}
