#include "test_support.h"

#include "io.h"
#include "texts.h"

#include <assert.h>
#include <string.h>

#if defined(__unix__) || defined(__APPLE__)

static FILE* capture_stdout(int* saved)
{
    fflush(stdout);
    *saved = dup(STDOUT_FILENO);
    assert(*saved >= 0);

    FILE* file = tmpfile();
    assert(file != NULL);
    assert(dup2(fileno(file), STDOUT_FILENO) >= 0);
    return file;
}

static void finish_stdout(FILE* file, int saved, char* buffer, size_t capacity)
{
    fflush(stdout);
    assert(dup2(saved, STDOUT_FILENO) >= 0);
    close(saved);

    assert(fseek(file, 0, SEEK_SET) == 0);
    const size_t length = fread(buffer, 1, capacity - 1, file);
    buffer[length] = '\0';
    fclose(file);
}

static FILE* provide_stdin(const char* content, int* saved)
{
    FILE* file = tmpfile();
    assert(file != NULL);
    assert(fwrite(content, 1, strlen(content), file) == strlen(content));
    assert(fflush(file) == 0);
    assert(fseek(file, 0, SEEK_SET) == 0);

    *saved = dup(STDIN_FILENO);
    assert(*saved >= 0);
    assert(dup2(fileno(file), STDIN_FILENO) >= 0);
    clearerr(stdin);
    return file;
}

static void finish_stdin(FILE* file, int saved)
{
    assert(dup2(saved, STDIN_FILENO) >= 0);
    close(saved);
    fclose(file);
    clearerr(stdin);
}

static void expect_text(const avium_text* text, const char* data)
{
    assert(text->length == strlen(data));
    assert(memcmp(text->data, data, text->length) == 0);
}

int main(void)
{
    char buffer[128];

    avium_text hello = {"Hello", 5, false};
    int saved = 0;
    FILE* capture = capture_stdout(&saved);
    avium_print(&hello, 1);
    finish_stdout(capture, saved, buffer, sizeof(buffer));
    assert(strcmp(buffer, "Hello\n") == 0);

    avium_text empty = {"", 0, false};
    capture = capture_stdout(&saved);
    avium_print(&empty, 2);
    finish_stdout(capture, saved, buffer, sizeof(buffer));
    assert(strcmp(buffer, "\n") == 0);

    capture = capture_stdout(&saved);
    avium_print_real(3.5, 3);
    finish_stdout(capture, saved, buffer, sizeof(buffer));
    assert(strcmp(buffer, "3.5\n") == 0);

    capture = capture_stdout(&saved);
    avium_print_bool(true, 4);
    finish_stdout(capture, saved, buffer, sizeof(buffer));
    assert(strcmp(buffer, "TRUE\n") == 0);

    FILE* input = provide_stdin("hello\r\n", &saved);
    avium_text line;
    avium_input(&line, 5);
    finish_stdin(input, saved);
    assert(line.owned);
    expect_text(&line, "hello");
    avium_text_destroy(&line);

    input = provide_stdin("", &saved);
    avium_input(&line, 6);
    finish_stdin(input, saved);
    assert(line.owned);
    assert(line.length == 0);
    avium_text_destroy(&line);

    char longInput[102];
    for( int index = 0; index < 100; ++index )
        longInput[index] = (char)('0' + index % 10);
    longInput[100] = '\n';
    longInput[101] = '\0';

    input = provide_stdin(longInput, &saved);
    avium_input(&line, 7);
    finish_stdin(input, saved);
    assert(line.length == 100);
    assert(line.data[0] == '0');
    assert(line.data[99] == '9');
    avium_text_destroy(&line);

    return 0;
}

#else

int main(void)
{
    return 0;
}

#endif
