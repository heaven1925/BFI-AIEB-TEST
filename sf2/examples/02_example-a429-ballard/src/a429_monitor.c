#include "a429_monitor.h"
#include "a429/a429_word.h"

void a429_monitor_init(a429_monitor_t *m, hi3593_rxq_t *rx1, hi3593_rxq_t *rx2,
                       a429_word_cb_t on_word, void *user)
{
    m->rxq[0] = rx1;
    m->rxq[1] = rx2;
    m->on_word = on_word;
    m->user = user;
    for (uint32_t i = 0; i < 2u; i++) {
        m->words[i] = 0u;
        m->parity_errors[i] = 0u;
        hi3593_rxq_clear(m->rxq[i]);
    }
}

void a429_monitor_poll(a429_monitor_t *m)
{
    for (uint32_t i = 0; i < 2u; i++) {
        uint32_t w;
        while (hi3593_rxq_pop(m->rxq[i], &w)) {
            bool ok = a429_parity_ok(w);
            m->words[i]++;
            if (!ok) {
                m->parity_errors[i]++;
            }
            if (m->on_word != 0) {
                m->on_word(m->user, i, w, ok);
            }
        }
    }
}

uint32_t a429_monitor_dropped(const a429_monitor_t *m)
{
    return hi3593_rxq_dropped(m->rxq[0]) + hi3593_rxq_dropped(m->rxq[1]);
}
