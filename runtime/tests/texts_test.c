#include "test_support.h"

#include "texts.h"

#include <assert.h>
#include <math.h>
#include <string.h>

static avium_text borrowed(const char* data)
{
    return (avium_text){data, strlen(data), false};
}

static void expect_text(const avium_text* text, const char* data)
{
    assert(text->length == strlen(data));
    assert(memcmp(text->data, data, text->length) == 0);
}

int main(void)
{
    avium_text hello;
    avium_text_create(&hello, "hello", 5, 1);
    assert(hello.owned);
    expect_text(&hello, "hello");

    avium_text copy;
    avium_text_copy(&copy, &hello, 2);
    assert(copy.owned);
    assert(copy.data != hello.data);
    expect_text(&copy, "hello");

    avium_text target;
    avium_text_create(&target, "old", 3, 3);
    avium_text source;
    avium_text_create(&source, "new value", 9, 4);
    avium_text_copy_assign(&target, &source, 5);
    assert(target.owned);
    expect_text(&target, "new value");
    assert(source.owned);
    expect_text(&source, "new value");

    const char* const selfData = target.data;
    avium_text_copy_assign(&target, &target, 6);
    assert(target.data == selfData);
    expect_text(&target, "new value");

    const avium_text borrowedSource = borrowed("borrowed");
    avium_text_copy_assign(&target, &borrowedSource, 7);
    assert(target.owned);
    expect_text(&target, "borrowed");

    avium_text empty;
    avium_text_create(&empty, "", 0, 8);
    assert(empty.owned);
    assert(empty.length == 0);
    avium_text_copy_assign(&target, &empty, 9);
    assert(target.length == 0);

    avium_text moved = borrowed("");
    avium_text_move_assign(&moved, &hello);
    assert(moved.owned);
    expect_text(&moved, "hello");
    assert(hello.length == 0);
    assert(!hello.owned);

    const avium_text left = borrowed("Hello");
    const avium_text right = borrowed("!");
    avium_text greeting;
    avium_text_concat(&greeting, &left, &right, 10);
    assert(greeting.owned);
    expect_text(&greeting, "Hello!");
    assert(avium_text_length(&greeting) == 6.0);

    assert(avium_text_compare(&left, &left) == 0);
    assert(avium_text_compare(&left, &greeting) < 0);
    assert(avium_text_compare(&greeting, &left) > 0);

    avium_text numberText;
    avium_str(&numberText, 3.5, 11);
    assert(numberText.owned);
    expect_text(&numberText, "3.5");
    assert(avium_num(&numberText, 12) == 3.5);

    avium_text booleanText;
    avium_str_bool(&booleanText, true, 13);
    expect_text(&booleanText, "TRUE");
    avium_text_destroy(&booleanText);
    avium_str_bool(&booleanText, false, 14);
    expect_text(&booleanText, "FALSE");

    const avium_text spaced = borrowed("  42  ");
    assert(avium_num(&spaced, 15) == 42.0);

    const avium_text infinity = borrowed("inf");
    assert(isinf(avium_num(&infinity, 16)));

    const avium_text nan = borrowed("nan");
    assert(isnan(avium_num(&nan, 17)));

    avium_text_destroy(&booleanText);
    avium_text_destroy(&numberText);
    avium_text_destroy(&greeting);
    avium_text_destroy(&moved);
    avium_text_destroy(&empty);
    avium_text_destroy(&target);
    avium_text_destroy(&source);
    avium_text_destroy(&copy);
    avium_text_destroy(&hello);
    return 0;
}
