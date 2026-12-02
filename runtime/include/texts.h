#ifndef AVIUM_RUNTIME_TEXTS_H
#define AVIUM_RUNTIME_TEXTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct _avium_text {
    const char* data;
    size_t length;
    bool owned;
} avium_text;

void avium_text_create(avium_text* result, const char* data, size_t length,
    uint32_t line);
void avium_text_copy(avium_text* result, const avium_text* value, uint32_t line);
void avium_text_copy_assign(avium_text* target, const avium_text* source,
    uint32_t line);
void avium_text_destroy(avium_text* value);
void avium_text_move_assign(avium_text* target, avium_text* source);
void avium_text_concat(avium_text* result, const avium_text* left,
    const avium_text* right, uint32_t line);
int32_t avium_text_compare(const avium_text* left, const avium_text* right);
void avium_str(avium_text* result, double value, uint32_t line);
void avium_str_bool(avium_text* result, bool value, uint32_t line);
double avium_num(const avium_text* value, uint32_t line);
double avium_text_length(const avium_text* value);

#endif /* AVIUM_RUNTIME_TEXTS_H */
