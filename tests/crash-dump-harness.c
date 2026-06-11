#define _GNU_SOURCE

#include "melstars/crash.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int
file_contains (const char *path,
               const char *needle)
{
        char buffer[16384];
        FILE *file;
        size_t length;
        int found;

        file = fopen (path, "r");
        if (file == NULL)
                return 0;

        length = fread (buffer, 1, sizeof(buffer) - 1, file);
        fclose (file);

        buffer[length] = '\0';
        found = strstr (buffer, needle) != NULL;

        return found;
}

int
main (void)
{
        const char *path = "/tmp/melstars-crash-dump-harness.log";
        pid_t child;
        int status;

        unlink (path);

        child = fork ();
        if (child < 0)
                return 2;

        if (child == 0) {
                setenv ("MELSTARS_CRASH_DUMP", path, 1);
                unsetenv ("MELSTARS_CRASH_FULL_DUMP");
                melstars_crash_install ("crash-dump-harness");
                raise (SIGABRT);
                _exit (3);
        }

        if (waitpid (child, &status, 0) < 0)
                return 4;

        if (!WIFSIGNALED (status) || WTERMSIG (status) != SIGABRT)
                return 5;

        if (!file_contains (path, "--- melstars crash started ---"))
                return 6;

        if (!file_contains (path, "--- melstars crash dump ---"))
                return 7;

        if (!file_contains (path, "signal: 6 (SIGABRT)"))
                return 8;

        if (!file_contains (path, "backtrace:"))
                return 9;

        unlink (path);

        return 0;
}
