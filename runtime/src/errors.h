#ifndef AVIUM_RUNTIME_ERRORS_H
#define AVIUM_RUNTIME_ERRORS_H

#include <stdint.h>

_Noreturn void avium_runtime_error(uint32_t line, const char* message);

#endif /* AVIUM_RUNTIME_ERRORS_H */
