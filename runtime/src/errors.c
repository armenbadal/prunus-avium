#include "errors.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

_Noreturn void avium_runtime_error(uint32_t line, const char* message)
{
    fprintf(stderr, "%" PRIu32 ": %s\n", line, message);
    exit(EXIT_FAILURE);
}
