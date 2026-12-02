#include "test_support.h"

#include "arrays.h"
#include "io.h"
#include "numbers.h"
#include "texts.h"

#include <assert.h>
#include <stdint.h>

static void error_text_create_result(void)
{
    avium_text_create(NULL, "x", 1, 1);
}

static void error_text_create_data(void)
{
    avium_text result;
    avium_text_create(&result, NULL, 1, 1);
}

static void error_text_copy_value(void)
{
    avium_text result;
    avium_text_copy(&result, NULL, 1);
}

static void error_text_copy_alias(void)
{
    avium_text value = {"x", 1, false};
    avium_text_copy(&value, &value, 1);
}

static void error_text_copy_assign_target(void)
{
    const avium_text source = {"x", 1, false};
    avium_text_copy_assign(NULL, &source, 1);
}

static void error_text_copy_assign_source(void)
{
    avium_text target = {"", 0, false};
    avium_text_copy_assign(&target, NULL, 1);
}

static void error_text_concat_overflow(void)
{
    avium_text result;
    const avium_text left = {"", SIZE_MAX, false};
    const avium_text right = {"x", 1, false};
    avium_text_concat(&result, &left, &right, 1);
}

static void error_text_concat_null(void)
{
    avium_text result;
    const avium_text right = {"x", 1, false};
    avium_text_concat(&result, NULL, &right, 1);
}

static void error_text_concat_alias(void)
{
    avium_text value = {"x", 1, false};
    avium_text_concat(&value, &value, &value, 1);
}

static void error_text_num_null(void)
{
    (void)avium_num(NULL, 1);
}

static void error_text_num_invalid(void)
{
    const avium_text value = {"not a number", 12, false};
    (void)avium_num(&value, 1);
}

static void error_array_zero(void)
{
    (void)avium_array_create(AVIUM_ARRAY_REAL, 0.0, 1);
}

static void error_array_negative(void)
{
    (void)avium_array_create(AVIUM_ARRAY_REAL, -1.0, 1);
}

static void error_array_truncates_to_zero(void)
{
    (void)avium_array_create(AVIUM_ARRAY_REAL, 0.5, 1);
}

static void error_array_too_large(void)
{
    (void)avium_array_create(AVIUM_ARRAY_REAL, 1e300, 1);
}

static void error_array_length_null(void)
{
    (void)avium_array_length(NULL, 1);
}

static void error_array_at_null(void)
{
    (void)avium_real_array_at(NULL, 0.0, 1);
}

static void error_array_at_type(void)
{
    avium_array* array = avium_array_create(AVIUM_ARRAY_REAL, 2, 1);
    (void)avium_text_array_at(array, 0.0, 2);
}

static void error_array_at_bounds(void)
{
    avium_array* array = avium_array_create(AVIUM_ARRAY_REAL, 2, 1);
    (void)avium_real_array_at(array, 2.0, 2);
}

static void error_array_at_fraction(void)
{
    avium_array* array = avium_array_create(AVIUM_ARRAY_REAL, 2, 1);
    (void)avium_real_array_at(array, 0.5, 2);
}

static void error_sqr_negative(void)
{
    (void)avium_sqr(-1.0, 1);
}

static void error_print_null(void)
{
    avium_print(NULL, 1);
}

static void error_input_null(void)
{
    avium_input(NULL, 1);
}

int main(void)
{
    assert(avium_test_expect_failure(error_text_create_result));
    assert(avium_test_expect_failure(error_text_create_data));
    assert(avium_test_expect_failure(error_text_copy_value));
    assert(avium_test_expect_failure(error_text_copy_alias));
    assert(avium_test_expect_failure(error_text_copy_assign_target));
    assert(avium_test_expect_failure(error_text_copy_assign_source));
    assert(avium_test_expect_failure(error_text_concat_overflow));
    assert(avium_test_expect_failure(error_text_concat_null));
    assert(avium_test_expect_failure(error_text_concat_alias));
    assert(avium_test_expect_failure(error_text_num_null));
    assert(avium_test_expect_failure(error_text_num_invalid));
    assert(avium_test_expect_failure(error_array_zero));
    assert(avium_test_expect_failure(error_array_negative));
    assert(avium_test_expect_failure(error_array_truncates_to_zero));
    assert(avium_test_expect_failure(error_array_too_large));
    assert(avium_test_expect_failure(error_array_length_null));
    assert(avium_test_expect_failure(error_array_at_null));
    assert(avium_test_expect_failure(error_array_at_type));
    assert(avium_test_expect_failure(error_array_at_bounds));
    assert(avium_test_expect_failure(error_array_at_fraction));
    assert(avium_test_expect_failure(error_sqr_negative));
    assert(avium_test_expect_failure(error_print_null));
    assert(avium_test_expect_failure(error_input_null));
    return 0;
}
