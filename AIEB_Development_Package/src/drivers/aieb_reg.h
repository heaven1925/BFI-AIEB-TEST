/**
 * @file aieb_reg.h
 * @brief Memory-mapped register access seam (private to the drivers).
 *
 * Production builds access the registers directly through volatile pointers; the generated code
 * is identical to a plain volatile dereference. Host test builds (AIEB_HAL_HOST_TEST defined by
 * the test CMake targets only) route every access through functions provided by the test fake,
 * which models the device and records the access sequence. Production binaries never contain the
 * test hooks.
 *
 * @requirement AIEB-SW-REQ-0091
 */
#ifndef AIEB_REG_H
#define AIEB_REG_H

#include <stdint.h>

#if defined(AIEB_HAL_HOST_TEST)
uint32_t aieb_test_reg_read32(const volatile uint32_t *addr);
void aieb_test_reg_write32(volatile uint32_t *addr, uint32_t value);
#define AIEB_REG_READ32(p)      aieb_test_reg_read32(p)
#define AIEB_REG_WRITE32(p, v)  aieb_test_reg_write32((p), (v))
#else
#define AIEB_REG_READ32(p)      (*(p))
#define AIEB_REG_WRITE32(p, v)  (*(p) = (v))
#endif

#endif /* AIEB_REG_H */
