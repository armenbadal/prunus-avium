#include "texts.h"

#include "errors.h"

#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static avium_text empty_text(void)
{
    return (avium_text){
        .data = "",
        .length = 0,
        .owned = false,
    };
}

void avium_text_create(avium_text* result, const char* data, size_t length,
    uint32_t line)
{
    if( result == NULL )
        avium_runtime_error(line, "Տեքստի արդյունքի հասցեն դատարկ է։");
    if( length != 0 && data == NULL )
        avium_runtime_error(line, "Տեքստի տվյալների հասցեն դատարկ է։");
    if( length == SIZE_MAX )
        avium_runtime_error(line, "Տեքստը չափազանց երկար է։");

    char* copy = malloc(length + 1);
    if( copy == NULL )
        avium_runtime_error(line, "Տեքստի համար հիշողություն հատկացնել չհաջողվեց։");

    if( length != 0 )
        memcpy(copy, data, length);
    copy[length] = '\0';

    *result = (avium_text){
        .data = copy,
        .length = length,
        .owned = true,
    };
}

void avium_text_copy(avium_text* result, const avium_text* value, uint32_t line)
{
    if( value == NULL )
        avium_runtime_error(line, "Պատճենվող տեքստի հասցեն դատարկ է։");
    if( result == value )
        avium_runtime_error(line, "Պատճենման արդյունքը չի կարող համընկնել աղբյուրի հետ։");
    avium_text_create(result, value->data, value->length, line);
}

void avium_text_copy_assign(avium_text* target, const avium_text* source,
    uint32_t line)
{
    if( target == NULL )
        avium_runtime_error(line, "Տեքստի նպատակային հասցեն դատարկ է։");
    if( source == NULL )
        avium_runtime_error(line, "Պատճենվող տեքստի հասցեն դատարկ է։");
    if( target == source )
        return;

    avium_text_destroy(target);
    avium_text_copy(target, source, line);
}

void avium_text_destroy(avium_text* value)
{
    if( value == NULL )
        return;

    if( value->owned )
        free((void*)value->data);
    *value = empty_text();
}

void avium_text_move_assign(avium_text* target, avium_text* source)
{
    if( target == NULL || source == NULL || target == source )
        return;

    avium_text_destroy(target);
    *target = *source;
    *source = empty_text();
}

void avium_text_concat(avium_text* result, const avium_text* left,
    const avium_text* right, uint32_t line)
{
    if( result == NULL )
        avium_runtime_error(line, "Տեքստի արդյունքի հասցեն դատարկ է։");
    if( left == NULL || right == NULL )
        avium_runtime_error(line, "Միացվող տեքստի հասցեն դատարկ է։");
    if( result == left || result == right )
        avium_runtime_error(line, "Միացման արդյունքը չի կարող համընկնել արգումենտի հետ։");
    if( left->length > SIZE_MAX - right->length )
        avium_runtime_error(line, "Տեքստը չափազանց երկար է։");

    const size_t length = left->length + right->length;
    if( length == SIZE_MAX )
        avium_runtime_error(line, "Տեքստը չափազանց երկար է։");

    char* data = malloc(length + 1);
    if( data == NULL )
        avium_runtime_error(line, "Տեքստի համար հիշողություն հատկացնել չհաջողվեց։");

    if( left->length != 0 )
        memcpy(data, left->data, left->length);
    if( right->length != 0 )
        memcpy(data + left->length, right->data, right->length);
    data[length] = '\0';

    *result = (avium_text){
        .data = data,
        .length = length,
        .owned = true,
    };
}

int32_t avium_text_compare(const avium_text* left, const avium_text* right)
{
    const size_t common_length = left->length < right->length ? left->length : right->length;
    const int comparison = common_length == 0 ? 0 : memcmp(left->data, right->data, common_length);

    if( comparison != 0 )
        return comparison;
    if( left->length < right->length )
        return -1;
    if( left->length > right->length )
        return 1;
    return 0;
}

void avium_str(avium_text* result, double value, uint32_t line)
{
    if( result == NULL )
        avium_runtime_error(line, "Տեքստի արդյունքի հասցեն դատարկ է։");
    const int length = snprintf(NULL, 0, "%.17g", value);
    if( length < 0 )
        avium_runtime_error(line, "REAL արժեքը տեքստի փոխարկել չհաջողվեց։");

    const size_t size = (size_t)length + 1;
    char* data = malloc(size);
    if( data == NULL )
        avium_runtime_error(line, "Տեքստի համար հիշողություն հատկացնել չհաջողվեց։");

    const int written = snprintf(data, size, "%.17g", value);
    if( written != length ) {
        free(data);
        avium_runtime_error(line, "REAL արժեքը տեքստի փոխարկել չհաջողվեց։");
    }
    *result = (avium_text){
        .data = data,
        .length = (size_t)length,
        .owned = true,
    };
}

void avium_str_bool(avium_text* result, bool value, uint32_t line)
{
    const char* text = value ? "TRUE" : "FALSE";
    const size_t length = value ? 4 : 5;
    avium_text_create(result, text, length, line);
}

double avium_num(const avium_text* value, uint32_t line)
{
    if( value == NULL )
        avium_runtime_error(line, "Թվային փոխարկման տեքստի հասցեն դատարկ է։");

    avium_text copy;
    avium_text_copy(&copy, value, line);
    char* end = NULL;
    errno = 0;
    const double result = strtod(copy.data, &end);

    while( (size_t)(end - copy.data) < copy.length && isspace((unsigned char)*end) )
        ++end;

    const bool has_value = end != copy.data;
    const bool consumed = (size_t)(end - copy.data) == copy.length;
    const bool valid = errno != ERANGE && has_value && consumed;
    avium_text_destroy(&copy);

    if( !valid )
        avium_runtime_error(line, "Տեքստը REAL արժեք չի ներկայացնում։");
    return result;
}

double avium_text_length(const avium_text* value)
{
    return (double)value->length;
}
