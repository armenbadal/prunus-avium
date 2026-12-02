#ifndef AVIUM_RUNTIME_IO_H
#define AVIUM_RUNTIME_IO_H

#include "texts.h"

#include <stdbool.h>
#include <stdint.h>

void avium_print_bool(bool value, uint32_t line);
void avium_print_real(double value, uint32_t line);
void avium_print(const avium_text* value, uint32_t line);
void avium_input(avium_text* result, uint32_t line);

#endif /* AVIUM_RUNTIME_IO_H */
