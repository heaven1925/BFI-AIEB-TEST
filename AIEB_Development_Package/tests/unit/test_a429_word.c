/**
 * @file test_a429_word.c
 * @brief Unit tests of the ARINC 429 word helpers (src/drivers/a429/a429_word.c).
 */
#include "aieb_test_runner.h"
#include "aieb_a429_word.h"
#include "unit_suites.h"

static uint32_t popcount(uint32_t v)
{
    uint32_t n = 0u;
    while (v != 0u) { n += v & 1u; v >>= 1; }
    return n;
}

/** @test AIEB-TC-0001
 *  @verifies AIEB-SW-REQ-0131 AIEB-LLR-0010 */
static void tc_0001_reverse8(void)
{
    CU_ASSERT_EQUAL(a429_reverse8(0x01u), 0x80u);
    CU_ASSERT_EQUAL(a429_reverse8(0xC8u), 0x13u);   /* label 0310 */
    CU_ASSERT_EQUAL(a429_reverse8(0x00u), 0x00u);
    CU_ASSERT_EQUAL(a429_reverse8(0xFFu), 0xFFu);
    for (uint32_t v = 0u; v < 256u; v++) {
        CU_ASSERT_EQUAL(a429_reverse8(a429_reverse8((uint8_t)v)), v);
    }
}

/** @test AIEB-TC-0002
 *  @verifies AIEB-SW-REQ-0131 AIEB-SW-REQ-0134 */
static void tc_0002_label_fields(void)
{
    a429_word_t w = a429_set_label(0xFFFFFF00u, 0310u);

    CU_ASSERT_EQUAL(a429_label(w), 0310u);
    CU_ASSERT_EQUAL(a429_label_raw(w), 0x13u);
    CU_ASSERT_EQUAL(w & 0xFFFFFF00u, 0xFFFFFF00u);         /* other fields unchanged */
    for (uint32_t l = 0u; l < 256u; l++) {
        CU_ASSERT_EQUAL(a429_label(a429_set_label(0u, (uint8_t)l)), l);
    }
}

/** @test AIEB-TC-0003
 *  @verifies AIEB-SW-REQ-0134 */
static void tc_0003_sdi_data_ssm_fields(void)
{
    a429_word_t w = 0u;

    w = a429_set_sdi(w, 3u);
    CU_ASSERT_EQUAL(a429_sdi(w), 3u);
    CU_ASSERT_EQUAL(w, 0x00000300u);
    w = a429_set_sdi(w, 0x7u);                               /* masked to 2 bits */
    CU_ASSERT_EQUAL(a429_sdi(w), 3u);
    w = a429_set_data(0u, 0x7FFFFu);
    CU_ASSERT_EQUAL(a429_data(w), 0x7FFFFu);
    CU_ASSERT_EQUAL(w, 0x1FFFFC00u);
    w = a429_set_data(0xFFFFFFFFu, 0u);
    CU_ASSERT_EQUAL(w, 0xE00003FFu);                         /* only bits 11..29 cleared */
    w = a429_set_ssm(0u, 2u);
    CU_ASSERT_EQUAL(a429_ssm(w), 2u);
    CU_ASSERT_EQUAL(w, 0x40000000u);
}

/** @test AIEB-TC-0004
 *  @verifies AIEB-SW-REQ-0130 AIEB-LLR-0011 */
static void tc_0004_make_odd_parity(void)
{
    a429_word_t w = a429_make(0310u, 1u, 0x12345u, A429_SSM_BNR_NORMAL);

    CU_ASSERT_EQUAL(a429_label(w), 0310u);
    CU_ASSERT_EQUAL(a429_sdi(w), 1u);
    CU_ASSERT_EQUAL(a429_data(w), 0x12345u);
    CU_ASSERT_EQUAL(a429_ssm(w), 3u);
    CU_ASSERT_TRUE(a429_parity_ok(w));
    CU_ASSERT_EQUAL(popcount(w) & 1u, 1u);
    CU_ASSERT_FALSE(a429_parity_ok(w ^ 0x80000000u));
    CU_ASSERT_EQUAL(a429_set_parity(0u), 0x80000000u);
    CU_ASSERT_EQUAL(a429_set_parity(0x80000001u), 0x00000001u);
}

/** @test AIEB-TC-0005
 *  @verifies AIEB-SW-REQ-0132 */
static void tc_0005_bnr(void)
{
    a429_word_t w = a429_bnr_set(0u, 18u, -1);

    CU_ASSERT_EQUAL(a429_bnr_get(w, 18u), -1);
    w = a429_bnr_set(0u, 15u, 12345);
    CU_ASSERT_EQUAL(a429_bnr_get(w, 15u), 12345);
    w = a429_bnr_set(0u, 15u, -16384);
    CU_ASSERT_EQUAL(a429_bnr_get(w, 15u), -16384);
    CU_ASSERT_EQUAL((w >> 28) & 1u, 1u);                     /* sign at ARINC bit 29 */
    CU_ASSERT_EQUAL(a429_bnr_get(w, 0u), 0);                 /* invalid width */
    CU_ASSERT_EQUAL(a429_bnr_get(w, 19u), 0);
    CU_ASSERT_EQUAL(a429_bnr_set(0x1234u, 0u, 5), 0x1234u);  /* invalid width: unchanged */
    CU_ASSERT_EQUAL(a429_bnr_set(0x1234u, 19u, 5), 0x1234u);
}

/** @test AIEB-TC-0006
 *  @verifies AIEB-SW-REQ-0133 */
static void tc_0006_bcd(void)
{
    uint32_t v = 0u;
    a429_word_t w = a429_bcd_set(0u, 5u, 71234u);

    CU_ASSERT_TRUE(a429_bcd_get(w, 5u, &v));
    CU_ASSERT_EQUAL(v, 71234u);
    w = a429_bcd_set(0u, 3u, 799u);                          /* most significant digit: 3 bits (0..7) */
    CU_ASSERT_TRUE(a429_bcd_get(w, 3u, &v));
    CU_ASSERT_EQUAL(v, 799u);
    w = a429_bcd_set(0u, 2u, 0x0Fu);                         /* digit > 9 written raw is detected */
    w |= (0xFu << 22);                                       /* second digit = 15 */
    CU_ASSERT_FALSE(a429_bcd_get(w, 2u, &v));
    CU_ASSERT_FALSE(a429_bcd_get(w, 0u, &v));
    CU_ASSERT_FALSE(a429_bcd_get(w, 6u, &v));
    CU_ASSERT_EQUAL(a429_bcd_set(0x55u, 0u, 1u), 0x55u);
    CU_ASSERT_EQUAL(a429_bcd_set(0x55u, 6u, 1u), 0x55u);
}

static const aieb_test_case_t s_cases[] = {
    { "AIEB-TC-0001 label bit reversal", tc_0001_reverse8 },
    { "AIEB-TC-0002 label field encode/decode", tc_0002_label_fields },
    { "AIEB-TC-0003 SDI, data and SSM fields", tc_0003_sdi_data_ssm_fields },
    { "AIEB-TC-0004 word build with odd parity", tc_0004_make_odd_parity },
    { "AIEB-TC-0005 BNR encode/decode", tc_0005_bnr },
    { "AIEB-TC-0006 BCD encode/decode", tc_0006_bcd },
};

void unit_register_a429_word(void)
{
    (void)aieb_add_suite("a429_word", NULL, NULL, s_cases, AIEB_COUNT(s_cases));
}
