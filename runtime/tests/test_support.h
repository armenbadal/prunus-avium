#ifndef AVIUM_RUNTIME_TEST_SUPPORT_H
#define AVIUM_RUNTIME_TEST_SUPPORT_H

#if !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdlib.h>

#if defined(__unix__) || defined(__APPLE__)

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static inline int avium_test_expect_failure(void (*function)(void))
{
    fflush(NULL);
    const pid_t pid = fork();
    if( pid < 0 )
        return 0;

    if( pid == 0 ) {
        (void)freopen("/dev/null", "w", stderr);
        function();
        _exit(EXIT_SUCCESS);
    }

    int status = 0;
    if( waitpid(pid, &status, 0) != pid )
        return 0;

    return WIFEXITED(status) && WEXITSTATUS(status) == EXIT_FAILURE;
}

#else

static inline int avium_test_expect_failure(void (*function)(void))
{
    (void)function;
    return 1;
}

#endif

#endif /* AVIUM_RUNTIME_TEST_SUPPORT_H */
