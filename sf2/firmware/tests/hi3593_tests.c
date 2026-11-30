#include "hi3593_tests.h"
#include "io/io_time.h"

#define LB_WORDS 8u

/* ---------------------------------------------------------------- yardimcilar
 * SPI hatalari tek tek denetlenmez: io durumlari OR'lanir, sonda tek denetim yapilir. */
typedef struct {
    const hi3593_t *dev;
    io_status_t st;
} acc_t;

static uint8_t rd8(acc_t *a, uint8_t op)
{
    uint8_t v = 0xEEu;
    a->st |= hi3593_read_reg(a->dev, op, &v);
    return v;
}

static void wr8(acc_t *a, uint8_t op, uint8_t v)
{
    a->st |= hi3593_write_reg(a->dev, op, v);
}

static void cmd(acc_t *a, uint8_t op)
{
    a->st |= hi3593_command(a->dev, op);
}

static void restore_defaults(acc_t *a, uint8_t aclk_div)
{
    wr8(a, HI3593_OP_W_TCR, 0x00u);
    wr8(a, HI3593_OP_W_RX1CR, 0x00u);
    wr8(a, HI3593_OP_W_RX2CR, 0x00u);
    wr8(a, HI3593_OP_W_FLAGINT, 0x00u);
    wr8(a, HI3593_OP_W_ACLKDIV, aclk_div);
    cmd(a, HI3593_OP_SOFT_RESET);
}

/* ---------------------------------------------------------------- varlik */
void hi3593_test_presence(tk_ctx_t *t, void *arg)
{
    hi3593_fixture_t *f = (hi3593_fixture_t *)arg;
    acc_t a = { f->dev, IO_OK };
    uint8_t tsr[3];

    f->present = false;
    for (uint32_t i = 0; i < 3u; i++) {
        tsr[i] = rd8(&a, HI3593_OP_R_TSR);
    }
    tk_info(t, "TSR = %02X %02X %02X (beklenen 01)", tsr[0], tsr[1], tsr[2]);

    if (!tk_check(t, a.st == IO_OK, "SPI aktarim hatasi (%d)", (int)a.st)) {
        return;
    }
    if (tsr[0] == 0xFFu) {
        tk_check(t, false, "yanit yok: MISO hep 1. Kart bagli mi? CS_N / MISO / GND / 3V3 hatti?");
        return;
    }
    if (tsr[0] == 0x00u) {
        tk_check(t, false, "MISO 0'da: entegre beslemesi, MISO kisa devre ya da SCK yok?");
        return;
    }
    tk_check(t, tsr[0] == tsr[1] && tsr[1] == tsr[2], "okumalar tutarsiz (temas/zamanlama?)");
    tk_check(t, (tsr[0] & HI3593_TSR_ZERO_MASK) == 0u, "TSR bit 7..3 sifir olmali");
    tk_check(t, tsr[0] == HI3593_TSR_IDLE, "TX FIFO bos olmali (reset sonrasi)");
    f->present = !tk_failed(t);
}

/* ---------------------------------------------------------------- yazmaclar */
typedef struct {
    const char *name;
    uint8_t w;
    uint8_t r;
} reg_t;

static const reg_t s_regs[] = {
    { "TCR",     HI3593_OP_W_TCR,     HI3593_OP_R_TCR },
    { "RX1CR",   HI3593_OP_W_RX1CR,   HI3593_OP_R_RX1CR },
    { "RX2CR",   HI3593_OP_W_RX2CR,   HI3593_OP_R_RX2CR },
    { "FLAGINT", HI3593_OP_W_FLAGINT, HI3593_OP_R_FLAGINT },
};
static const uint8_t s_patterns[] = { 0x55u, 0xAAu, 0xFFu, 0x00u, 0x01u, 0x80u, 0x3Cu, 0xC3u };

void hi3593_test_registers(tk_ctx_t *t, void *arg)
{
    const hi3593_fixture_t *f = (const hi3593_fixture_t *)arg;
    acc_t a = { f->dev, IO_OK };
    uint32_t writes = 0u;
    uint32_t bad = 0u;

    if (!f->present) {
        tk_skip(t, "entegre yanit vermiyor (varlik testi)");
        return;
    }

    for (uint32_t r = 0; r < sizeof(s_regs) / sizeof(s_regs[0]); r++) {
        for (uint32_t p = 0; p < sizeof(s_patterns); p++) {
            wr8(&a, s_regs[r].w, s_patterns[p]);
            uint8_t v = rd8(&a, s_regs[r].r);
            writes++;
            if (v != s_patterns[p]) {
                if (bad < 4u) {
                    tk_check(t, false, "%s: yazilan %02X, okunan %02X", s_regs[r].name,
                             s_patterns[p], v);
                }
                bad++;
            }
        }
    }
    /* ACLKDIV: yalnizca gecerli bolen degerleri (bit 4..1) */
    for (uint8_t d = 0x00u; d <= 0x10u; d = (uint8_t)(d + 0x02u)) {
        wr8(&a, HI3593_OP_W_ACLKDIV, d);
        uint8_t v = rd8(&a, HI3593_OP_R_ACLKDIV);
        writes++;
        if (v != d) {
            if (bad < 4u) {
                tk_check(t, false, "ACLKDIV: yazilan %02X, okunan %02X", d, v);
            }
            bad++;
        }
    }
    restore_defaults(&a, f->aclk_div);
    tk_check(t, bad == 0u, "%u/%u yaz-oku hatali", bad, writes);
    if (bad == 0u) {
        tk_info(t, "%u yaz-oku dogru (TCR, RX1CR, RX2CR, FLAGINT, ACLKDIV)", writes);
    }

    /* CS yalitimi: bu entegrenin RX1CR'sine isaret yaz, digerlerinde gorunmemeli */
    if (f->peers != NULL && f->n_peers > 0u) {
        uint32_t leaks = 0u;
        wr8(&a, HI3593_OP_W_RX1CR, 0xA5u);
        for (uint32_t i = 0; i < f->n_peers; i++) {
            const hi3593_fixture_t *p = &f->peers[i];
            if (p->dev == f->dev || !p->present) {
                continue;
            }
            uint8_t v = 0u;
            a.st |= hi3593_read_reg(p->dev, HI3593_OP_R_RX1CR, &v);
            if (v == 0xA5u) {
                tk_check(t, false, "CS yalitimi: %s'e yazilan deger %s'te de goruldu",
                         f->name, p->name);
                leaks++;
            }
        }
        wr8(&a, HI3593_OP_W_RX1CR, 0x00u);
        if (leaks == 0u) {
            tk_info(t, "CS yalitimi: diger entegreler etkilenmedi");
        }
    }
    tk_check(t, a.st == IO_OK, "SPI aktarim hatasi (%d)", (int)a.st);
}

/* ---------------------------------------------------------------- ic loopback */
typedef struct {
    bool r1int_seen;
    bool r2int_seen;
} int_seen_t;

static void latch_int(const hi3593_fixture_t *f, int_seen_t *s)
{
    if (f->r1int != NULL && io_pin_read(f->r1int)) {
        s->r1int_seen = true;
    }
    if (f->r2int != NULL && io_pin_read(f->r2int)) {
        s->r2int_seen = true;
    }
}

/* 0x40 gonderir; TX FIFO bosalana ve ilk kelime RX1'e gelene kadar sureleri olcer, sonra son
 * kelimenin de alicilara ulasmasi icin bekler. */
static void send_and_wait(acc_t *a, const hi3593_fixture_t *f, int_seen_t *s,
                          uint32_t *first_us, uint32_t *empty_us, uint32_t timeout_us)
{
    bool got_first = false;
    bool got_empty = false;
    uint32_t t0;

    *first_us = 0u;
    *empty_us = 0u;
    cmd(a, HI3593_OP_TX_SEND);
    t0 = io_time_us();
    while ((uint32_t)(io_time_us() - t0) < timeout_us && !(got_first && got_empty)) {
        latch_int(f, s);
        if (!got_first && (rd8(a, HI3593_OP_R_RX1SR) & HI3593_SR_FIFO_EMPTY) == 0u) {
            got_first = true;
            *first_us = io_time_us() - t0;
        }
        if (!got_empty && (rd8(a, HI3593_OP_R_TSR) & HI3593_SR_FIFO_EMPTY) != 0u) {
            got_empty = true;
            *empty_us = io_time_us() - t0;
        }
    }
    /* Son kelime FIFO'dan cikinca hala seri hatta olabilir: bir kelime suresi + pay */
    uint32_t extra = (*first_us != 0u) ? (*first_us * 2u + 200u) : timeout_us;
    t0 = io_time_us();
    while ((uint32_t)(io_time_us() - t0) < extra) {
        latch_int(f, s);
    }
}

/* RX FIFO'yu bosaltir, expected[] ile karsilastirir. Gelen kelime sayisini dondurur. */
static uint32_t drain(acc_t *a, hi3593_rx_t rx, const uint32_t *expected, uint32_t n,
                      uint32_t *match, uint32_t *bad_exp, uint32_t *bad_got)
{
    uint32_t count = 0u;

    *match = 0u;
    for (uint32_t guard = 0u; guard < 32u; guard++) {
        uint32_t w = 0u;
        bool got = false;
        a->st |= hi3593_rx_read(a->dev, rx, &w, &got);
        if (!got) {
            break;
        }
        if (count < n && w == expected[count]) {
            (*match)++;
        } else if (bad_exp != NULL && *bad_exp == 0u && *bad_got == 0u) {
            *bad_exp = (count < n) ? expected[count] : 0xFFFFFFFFu;
            *bad_got = w;
        }
        count++;
    }
    return count;
}

static void complement(const uint32_t *in, uint32_t *out, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        out[i] = ~in[i];
    }
}

void hi3593_test_selftest(tk_ctx_t *t, void *arg)
{
    static const uint32_t pat[LB_WORDS] = {
        0x12345678u, 0xA5A5A5A5u, 0x5A5A5A5Au, 0xFFFFFFFFu,
        0x00000001u, 0x80000000u, 0x0F0F0F0Fu, 0xDEADBE00u,
    };
    const hi3593_fixture_t *f = (const hi3593_fixture_t *)arg;
    acc_t a = { f->dev, IO_OK };
    int_seen_t ints = { false, false };
    uint32_t inv[LB_WORDS];
    uint32_t fus;
    uint32_t eus;
    uint32_t m1;
    uint32_t m2;
    uint32_t c1;
    uint32_t c2;
    uint32_t bad_exp = 0u;
    uint32_t bad_got = 0u;

    if (!f->present) {
        tk_skip(t, "entegre yanit vermiyor (varlik testi)");
        return;
    }

    /* --- Hazirlik */
    wr8(&a, HI3593_OP_W_ACLKDIV, f->aclk_div);
    cmd(&a, HI3593_OP_SOFT_RESET);
    wr8(&a, HI3593_OP_W_RX1CR, 0x00u);           /* tum etiketler, parite yok, yuksek hiz */
    wr8(&a, HI3593_OP_W_RX2CR, 0x00u);
    wr8(&a, HI3593_OP_W_FLAGINT, 0x00u);         /* RxINT: gecerli kelimede darbe */
    wr8(&a, HI3593_OP_W_TCR, HI3593_TCR_SELFTEST);  /* TMODE = 0: 0x40 bekler */
    tk_check(t, rd8(&a, HI3593_OP_R_TCR) == HI3593_TCR_SELFTEST, "TCR geri okumasi");

    /* --- Yuksek hiz, 8 kelime */
    for (uint32_t i = 0; i < LB_WORDS; i++) {
        a.st |= hi3593_tx_load(f->dev, pat[i]);
    }
    tk_check(t, rd8(&a, HI3593_OP_R_TSR) == 0x00u, "TX FIFO doldu, TSR 0x00 olmali");

    io_delay_ms(3u);   /* TMODE = 0 iken 0x40 gelmeden hicbir sey gonderilmemeli */
    tk_check(t, (rd8(&a, HI3593_OP_R_RX1SR) & HI3593_SR_FIFO_EMPTY) != 0u &&
                (rd8(&a, HI3593_OP_R_RX2SR) & HI3593_SR_FIFO_EMPTY) != 0u,
             "0x40 gonderilmeden alicilara kelime geldi (TMODE kapisi)");

    send_and_wait(&a, f, &ints, &fus, &eus, 50000u);
    tk_check(t, rd8(&a, HI3593_OP_R_TSR) == HI3593_TSR_IDLE, "gonderim sonrasi TX FIFO bos degil");

    complement(pat, inv, LB_WORDS);
    c1 = drain(&a, HI3593_RX1, pat, LB_WORDS, &m1, &bad_exp, &bad_got);
    c2 = drain(&a, HI3593_RX2, inv, LB_WORDS, &m2, &bad_exp, &bad_got);
    tk_check(t, c1 == LB_WORDS && m1 == LB_WORDS, "RX1: %u kelime geldi, %u dogru (beklenen %u)",
             c1, m1, LB_WORDS);
    tk_check(t, c2 == LB_WORDS && m2 == LB_WORDS, "RX2 (ters): %u kelime geldi, %u dogru", c2, m2);
    if (bad_exp != 0u || bad_got != 0u) {
        tk_info(t, "ilk hatali kelime: beklenen %08X gelen %08X", bad_exp, bad_got);
    }
    tk_check(t, rd8(&a, HI3593_OP_R_RX1SR) == HI3593_SR_FIFO_EMPTY &&
                rd8(&a, HI3593_OP_R_RX2SR) == HI3593_SR_FIFO_EMPTY,
             "okumadan sonra RX FIFO'lar bos olmali");

    /* Ic ARINC saati: TFEMPTY son kelime kaydiriciya alininca kalkar -> 7 x 360 darbe */
    uint32_t khz = (eus != 0u) ? ((LB_WORDS - 1u) * HI3593_WORD_CLOCKS * 1000u) / eus : 0u;
    tk_info(t, "yuksek hiz: %u/%u + %u/%u kelime, ilk kelime %u us, ic saat ~%u kHz",
            m1, LB_WORDS, m2, LB_WORDS, fus, khz);
    tk_check(t, khz >= 900u && khz <= 1100u,
             "ic ARINC saati ~1000 kHz olmali (ACLKDIV=%02X kart osilatoruyle uyusmuyor?)",
             f->aclk_div);

    /* --- Parite: verici bit 32'yi parite yapar; alici PARITY=1 iken tek parite tutarsa
     * bit 32 = 0, tutmazsa 1 (DS3593 s.10). Tumleyen ayni parite sinifinda kalir. */
    {
        const uint32_t w = 0x7234ABCDu;
        const uint32_t ok1[1] = { w & 0x7FFFFFFFu };
        const uint32_t ok2[1] = { (~w) & 0x7FFFFFFFu };
        const uint32_t bad1[1] = { w | 0x80000000u };
        const uint32_t bad2[1] = { (~w) | 0x80000000u };

        wr8(&a, HI3593_OP_W_RX1CR, HI3593_RCR_PARITY);
        wr8(&a, HI3593_OP_W_RX2CR, HI3593_RCR_PARITY);

        wr8(&a, HI3593_OP_W_TCR, HI3593_TCR_SELFTEST | HI3593_TCR_TPARITY);   /* tek parite */
        a.st |= hi3593_tx_load(f->dev, w);
        send_and_wait(&a, f, &ints, &fus, &eus, 20000u);
        (void)drain(&a, HI3593_RX1, ok1, 1u, &m1, NULL, NULL);
        (void)drain(&a, HI3593_RX2, ok2, 1u, &m2, NULL, NULL);
        tk_check(t, m1 == 1u && m2 == 1u, "tek parite: alicilar dogru kabul etmeli (bit32=0)");

        wr8(&a, HI3593_OP_W_TCR, HI3593_TCR_SELFTEST | HI3593_TCR_TPARITY | HI3593_TCR_ODDEVEN);
        a.st |= hi3593_tx_load(f->dev, w);
        send_and_wait(&a, f, &ints, &fus, &eus, 20000u);
        (void)drain(&a, HI3593_RX1, bad1, 1u, &m1, NULL, NULL);
        (void)drain(&a, HI3593_RX2, bad2, 1u, &m2, NULL, NULL);
        tk_check(t, m1 == 1u && m2 == 1u, "cift parite: alicilar hatayi isaretlemeli (bit32=1)");
    }

    /* --- Dusuk hiz (12.5 kbps), 2 kelime */
    {
        static const uint32_t ls[2] = { 0x3C3C3C3Cu, 0x12C3C3C3u };
        uint32_t ls_inv[2];

        complement(ls, ls_inv, 2u);
        wr8(&a, HI3593_OP_W_RX1CR, HI3593_RCR_RATE);
        wr8(&a, HI3593_OP_W_RX2CR, HI3593_RCR_RATE);
        wr8(&a, HI3593_OP_W_TCR, HI3593_TCR_SELFTEST | HI3593_TCR_RATE);
        a.st |= hi3593_tx_load(f->dev, ls[0]);
        a.st |= hi3593_tx_load(f->dev, ls[1]);
        send_and_wait(&a, f, &ints, &fus, &eus, 100000u);
        (void)drain(&a, HI3593_RX1, ls, 2u, &m1, NULL, NULL);
        (void)drain(&a, HI3593_RX2, ls_inv, 2u, &m2, NULL, NULL);
        tk_check(t, m1 == 2u && m2 == 2u, "dusuk hiz: RX1 %u/2, RX2 %u/2 dogru", m1, m2);
        tk_info(t, "dusuk hiz: ilk kelime %u us", fus);
    }

    /* --- Kesme pinleri (yalnizca bagliysa bilgi amacli) */
    if (f->r1int != NULL || f->r2int != NULL) {
        tk_info(t, "R1INT darbesi %s, R2INT darbesi %s",
                ints.r1int_seen ? "goruldu" : "GORULMEDI", ints.r2int_seen ? "goruldu" : "GORULMEDI");
    }

    restore_defaults(&a, f->aclk_div);
    tk_check(t, a.st == IO_OK, "SPI aktarim hatasi (%d)", (int)a.st);
}

/* ---------------------------------------------------------------- kesmeli alim */
void hi3593_test_irq_rx(tk_ctx_t *t, void *arg)
{
    static const uint32_t pat[LB_WORDS] = {
        0x01234567u, 0x89ABCDEFu, 0x55AA55AAu, 0xAA55AA55u,
        0x00FF00FFu, 0xFF00FF00u, 0x13579BDFu, 0x2468ACE0u,
    };
    const hi3593_irq_fixture_t *x = (const hi3593_irq_fixture_t *)arg;
    const hi3593_fixture_t *f = x->base;
    acc_t a = { f->dev, IO_OK };
    uint32_t got[2] = { 0u, 0u };
    uint32_t match[2] = { 0u, 0u };
    uint32_t t0;

    if (!f->present) {
        tk_skip(t, "entegre yanit vermiyor (varlik testi)");
        return;
    }

    /* Hazirlik: SELFTEST, yuksek hiz, RxINT gecerli kelimede darbe (FLAGINT = 0) */
    wr8(&a, HI3593_OP_W_ACLKDIV, f->aclk_div);
    cmd(&a, HI3593_OP_SOFT_RESET);
    wr8(&a, HI3593_OP_W_RX1CR, 0x00u);
    wr8(&a, HI3593_OP_W_RX2CR, 0x00u);
    wr8(&a, HI3593_OP_W_FLAGINT, 0x00u);
    wr8(&a, HI3593_OP_W_TCR, HI3593_TCR_SELFTEST);
    hi3593_rxq_clear(x->rxq[0]);
    hi3593_rxq_clear(x->rxq[1]);
    x->irq_ctl(x->idx, true);

    for (uint32_t i = 0; i < LB_WORDS; i++) {
        a.st |= hi3593_tx_load(f->dev, pat[i]);
    }
    cmd(&a, HI3593_OP_TX_SEND);

    /* Yalnizca kuyruklara bakilir; SPI'a ana donguden dokunulmaz. 8 kelime ~3 ms surer. */
    t0 = io_time_ms();
    while ((uint32_t)(io_time_ms() - t0) < 50u &&
           (hi3593_rxq_count(x->rxq[0]) < LB_WORDS || hi3593_rxq_count(x->rxq[1]) < LB_WORDS)) {
    }
    x->irq_ctl(x->idx, false);

    for (uint32_t r = 0; r < 2u; r++) {
        uint32_t w;
        while (hi3593_rxq_pop(x->rxq[r], &w)) {
            uint32_t exp = (r == 0u) ? pat[got[r] % LB_WORDS] : ~pat[got[r] % LB_WORDS];
            if (got[r] < LB_WORDS && w == exp) {
                match[r]++;
            }
            got[r]++;
        }
    }
    tk_info(t, "RX1: %u kelime (%u dogru), %u kesme   RX2: %u kelime (%u dogru), %u kesme",
            got[0], match[0], x->rxq[0]->services, got[1], match[1], x->rxq[1]->services);
    tk_check(t, x->rxq[0]->services > 0u && x->rxq[1]->services > 0u,
             "RxINT kesmesi gelmedi (R1INT/R2INT hatti, FPGA GPIO kesmesi?)");
    tk_check(t, got[0] == LB_WORDS && match[0] == LB_WORDS, "RX1 kuyrugu: %u/%u dogru", match[0], LB_WORDS);
    tk_check(t, got[1] == LB_WORDS && match[1] == LB_WORDS, "RX2 kuyrugu (ters): %u/%u dogru", match[1], LB_WORDS);
    tk_check(t, hi3593_rxq_dropped(x->rxq[0]) == 0u && hi3593_rxq_dropped(x->rxq[1]) == 0u,
             "kuyruk tasmasi");
    tk_check(t, x->rxq[0]->spi_errors == 0u && x->rxq[1]->spi_errors == 0u, "kesmede SPI hatasi");

    restore_defaults(&a, f->aclk_div);
    tk_check(t, a.st == IO_OK, "SPI aktarim hatasi (%d)", (int)a.st);
}
