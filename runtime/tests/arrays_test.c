#include "test_support.h"

#include "arrays.h"
#include "texts.h"

#include <assert.h>
#include <string.h>

static avium_text borrowed(const char* data)
{
    return (avium_text){data, strlen(data), false};
}

int main(void)
{
    avium_array* reals = avium_array_create(AVIUM_ARRAY_REAL, 3, 1);
    assert(reals != NULL);
    assert(avium_array_length(reals, 2) == 3.0);

    for( int index = 0; index < 3; ++index ) {
        double* value = avium_real_array_at(reals, index, 3);
        assert(*value == 0.0);
        *value = index + 0.5;
    }
    assert(*avium_real_array_at(reals, 0, 4) == 0.5);
    assert(*avium_real_array_at(reals, 2, 5) == 2.5);
    avium_array_destroy(reals);

    avium_array* truncated = avium_array_create(AVIUM_ARRAY_REAL, 2.5, 6);
    assert(truncated != NULL);
    assert(avium_array_length(truncated, 7) == 2.0);
    assert(*avium_real_array_at(truncated, 1, 8) == 0.0);
    avium_array_destroy(truncated);

    avium_array* flags = avium_array_create(AVIUM_ARRAY_BOOL, 2, 6);
    assert(flags != NULL);
    for( int index = 0; index < 2; ++index )
        assert(!*avium_bool_array_at(flags, index, 7));
    *avium_bool_array_at(flags, 1, 8) = true;
    assert(*avium_bool_array_at(flags, 1, 9));
    avium_array_destroy(flags);

    avium_array* texts = avium_array_create(AVIUM_ARRAY_TEXT, 2, 10);
    assert(texts != NULL);
    avium_text* first = avium_text_array_at(texts, 0, 11);
    assert(first->length == 0);
    assert(!first->owned);

    avium_text value;
    avium_text_create(&value, "hello", 5, 12);
    avium_text_move_assign(first, &value);
    assert(first->length == 5);
    assert(memcmp(first->data, "hello", 5) == 0);
    assert(value.length == 0);

    avium_text copy;
    avium_text_create(&copy, "copy", 4, 13);
    avium_text_copy_assign(first, &copy, 14);
    assert(first->length == 4);
    assert(memcmp(first->data, "copy", 4) == 0);
    assert(copy.length == 4);

    const avium_text borrowedValue = borrowed("borrowed");
    avium_text_copy_assign(avium_text_array_at(texts, 1, 15), &borrowedValue, 16);
    assert(avium_text_array_at(texts, 1, 17)->length == 8);

    avium_text_destroy(&copy);
    avium_array_destroy(texts);
    return 0;
}
