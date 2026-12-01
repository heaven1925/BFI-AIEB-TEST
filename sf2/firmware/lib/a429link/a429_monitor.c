#include "a429link/a429_monitor.h"
#include "a429/a429_word.h"

/* ---- queue adapters */
static bool rxq_pop_hi3593(void *q, uint32_t *w)          { return hi3593_rxq_pop((hi3593_rxq_t *)q, w); }
static uint32_t rxq_dropped_hi3593(const void *q)         { return hi3593_rxq_dropped((const hi3593_rxq_t *)q); }
static bool rxq_pop_a429ip(void *q, uint32_t *w)          { return a429ip_rxq_pop((a429ip_rxq_t *)q, w); }
static uint32_t rxq_dropped_a429ip(const void *q)         { return a429ip_rxq_dropped((const a429ip_rxq_t *)q); }

void a429_monitor_init(a429_monitor_t *m, const a429_rx_source_t *src, uint32_t n,
                       a429_word_cb_t on_word, void *user)
{
    m->n = (n > A429_MONITOR_MAX_RX) ? A429_MONITOR_MAX_RX : n;
    m->on_word = on_word;
    m->user = user;
    for (uint32_t i = 0; i < A429_MONITOR_MAX_RX; i++) {
        if (i < m->n) {
            m->src[i] = src[i];
        }
        m->words[i] = 0u;
        m->parity_errors[i] = 0u;
    }
}

void a429_monitor_init_hi3593(a429_monitor_t *m, hi3593_rxq_t *rx1, hi3593_rxq_t *rx2,
                              a429_word_cb_t on_word, void *user)
{
    const a429_rx_source_t src[2] = {
        { rxq_pop_hi3593, rxq_dropped_hi3593, rx1 },
        { rxq_pop_hi3593, rxq_dropped_hi3593, rx2 },
    };

    hi3593_rxq_clear(rx1);
    hi3593_rxq_clear(rx2);
    a429_monitor_init(m, src, 2u, on_word, user);
}

void a429_monitor_init_a429ip(a429_monitor_t *m, a429ip_rxq_t *const *queues, uint32_t n,
                              a429_word_cb_t on_word, void *user)
{
    a429_rx_source_t src[A429_MONITOR_MAX_RX];

    if (n > A429_MONITOR_MAX_RX) {
        n = A429_MONITOR_MAX_RX;
    }
    for (uint32_t i = 0; i < n; i++) {
        src[i] = (a429_rx_source_t){ rxq_pop_a429ip, rxq_dropped_a429ip, queues[i] };
        a429ip_rxq_clear(queues[i]);
    }
    a429_monitor_init(m, src, n, on_word, user);
}

void a429_monitor_poll(a429_monitor_t *m)
{
    for (uint32_t i = 0; i < m->n; i++) {
        uint32_t w;
        while (m->src[i].pop(m->src[i].q, &w)) {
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
    uint32_t d = 0u;

    for (uint32_t i = 0; i < m->n; i++) {
        d += m->src[i].dropped(m->src[i].q);
    }
    return d;
}
