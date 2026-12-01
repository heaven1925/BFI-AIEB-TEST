/** @file integration_suites.h @brief Suite registration of the integration test executable. */
#ifndef INTEGRATION_SUITES_H
#define INTEGRATION_SUITES_H

void integration_register_core(void);
void integration_register_spi(void);
void integration_register_pl(void);
void integration_register_rs422(void);
void integration_register_bfi(void);

#endif /* INTEGRATION_SUITES_H */
