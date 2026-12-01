/** @file unit_suites.h @brief Suite registration functions of the unit test executable. */
#ifndef UNIT_SUITES_H
#define UNIT_SUITES_H

void unit_register_a429_word(void);
void unit_register_ringbuf(void);
void unit_register_hi3593(void);
void unit_register_a429ip(void);
void unit_register_rxq(void);
void unit_register_io_console(void);

#endif /* UNIT_SUITES_H */
