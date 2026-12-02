#ifndef AVIUM_RUNTIME_ARRAY_H
#define AVIUM_RUNTIME_ARRAY_H

#include "texts.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    AVIUM_ARRAY_TEXT,
    AVIUM_ARRAY_REAL,
    AVIUM_ARRAY_BOOL
} avium_element_type;

typedef struct _avium_array avium_array;

avium_array* avium_array_create(avium_element_type type, double length, uint32_t line);
void avium_array_destroy(avium_array* array);
double avium_array_length(const avium_array* array, uint32_t line);
avium_text* avium_text_array_at(avium_array* array, double index, uint32_t line);
double* avium_real_array_at(avium_array* array, double index, uint32_t line);
bool* avium_bool_array_at(avium_array* array, double index, uint32_t line);

#endif /* AVIUM_RUNTIME_ARRAY_H */
