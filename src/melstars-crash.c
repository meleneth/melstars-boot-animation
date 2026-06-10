#define _GNU_SOURCE

#include "melstars/crash.h"

#include <errno.h>
#include <execinfo.h>
#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

#define MELSTARS_CRASH_MAX_FRAMES 64

static char installed_component[64] = "melstars";
static struct sigaction previous_sigabrt;
static struct sigaction previous_sigbus;
static struct sigaction previous_sigfpe;
static struct sigaction previous_sigill;
static struct sigaction previous_sigsegv;
static bool installed = false;
static volatile sig_atomic_t handling_crash = 0;

static const char *
signal_name (int signal_number)
{
        switch (signal_number) {
        case SIGABRT: return "SIGABRT";
        case SIGBUS: return "SIGBUS";
        case SIGFPE: return "SIGFPE";
        case SIGILL: return "SIGILL";
        case SIGSEGV: return "SIGSEGV";
        default: return "UNKNOWN";
        }
}

static void
write_literal (int         fd,
               const char *text)
{
        size_t length = strlen (text);

        while (length > 0) {
                ssize_t written = write (fd, text, length);

                if (written < 0) {
                        if (errno == EINTR)
                                continue;
                        return;
                }

                text += written;
                length -= (size_t) written;
        }
}

static void
write_format (int         fd,
              const char *format,
              ...)
{
        char buffer[512];
        va_list args;
        int length;

        va_start (args, format);
        length = vsnprintf (buffer, sizeof(buffer), format, args);
        va_end (args);

        if (length < 0)
                return;

        if ((size_t) length >= sizeof(buffer))
                length = (int) sizeof(buffer) - 1;

        write (fd, buffer, (size_t) length);
}

static int
open_dump_file (char   *path,
                size_t  path_size)
{
        const char *override = getenv ("MELSTARS_CRASH_DUMP");
        const char *candidates[] = {
                override,
                "/var/log/melstars-plymouth-crash.log",
                "/run/melstars-plymouth-crash.log",
                "/tmp/melstars-plymouth-crash.log",
                NULL
        };
        int i;

        for (i = 0; candidates[i] != NULL; i++) {
                int fd;

                if (candidates[i][0] == '\0')
                        continue;

                fd = open (candidates[i],
                           O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC,
                           S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH);
                if (fd >= 0) {
                        snprintf (path, path_size, "%s", candidates[i]);
                        return fd;
                }
        }

        snprintf (path, path_size, "stderr");
        return STDERR_FILENO;
}

static void
write_proc_link (int         fd,
                 const char *label,
                 const char *path)
{
        char target[512];
        ssize_t length;

        length = readlink (path, target, sizeof(target) - 1);
        if (length < 0)
                return;

        target[length] = '\0';
        write_format (fd, "%s%s\n", label, target);
}

static void
write_file_excerpt (int         fd,
                    const char *label,
                    const char *path,
                    size_t      limit)
{
        char buffer[512];
        int input;
        size_t remaining = limit;

        input = open (path, O_RDONLY | O_CLOEXEC);
        if (input < 0)
                return;

        write_literal (fd, label);
        while (remaining > 0) {
                ssize_t wanted = (ssize_t) sizeof(buffer);
                ssize_t count;

                if ((size_t) wanted > remaining)
                        wanted = (ssize_t) remaining;

                count = read (input, buffer, (size_t) wanted);
                if (count < 0) {
                        if (errno == EINTR)
                                continue;
                        break;
                }
                if (count == 0)
                        break;

                for (ssize_t i = 0; i < count; i++) {
                        if (buffer[i] == '\0')
                                buffer[i] = ' ';
                }

                write (fd, buffer, (size_t) count);
                remaining -= (size_t) count;
        }
        write_literal (fd, "\n");
        close (input);
}

static void
write_registers (int     fd,
                 void   *context)
{
#if defined(__linux__) && defined(__x86_64__)
        ucontext_t *ucontext = context;

        if (ucontext == NULL)
                return;

        write_format (fd,
                      "registers: rip=0x%llx rsp=0x%llx rbp=0x%llx rax=0x%llx rbx=0x%llx rcx=0x%llx rdx=0x%llx\n",
                      (unsigned long long) ucontext->uc_mcontext.gregs[REG_RIP],
                      (unsigned long long) ucontext->uc_mcontext.gregs[REG_RSP],
                      (unsigned long long) ucontext->uc_mcontext.gregs[REG_RBP],
                      (unsigned long long) ucontext->uc_mcontext.gregs[REG_RAX],
                      (unsigned long long) ucontext->uc_mcontext.gregs[REG_RBX],
                      (unsigned long long) ucontext->uc_mcontext.gregs[REG_RCX],
                      (unsigned long long) ucontext->uc_mcontext.gregs[REG_RDX]);
#else
        (void) fd;
        (void) context;
#endif
}

static void
write_backtrace (int fd)
{
        void *frames[MELSTARS_CRASH_MAX_FRAMES];
        int count;

        count = backtrace (frames, MELSTARS_CRASH_MAX_FRAMES);
        if (count <= 0)
                return;

        write_literal (fd, "backtrace:\n");
        backtrace_symbols_fd (frames, count, fd);
}

static void
chain_or_reraise (int                     signal_number,
                  siginfo_t              *info,
                  void                   *context,
                  const struct sigaction *previous)
{
        if (previous->sa_flags & SA_SIGINFO) {
                void (*previous_sigaction) (int, siginfo_t *, void *) = previous->sa_sigaction;

                if (previous->sa_sigaction != NULL &&
                    previous_sigaction != (void (*) (int, siginfo_t *, void *)) SIG_IGN &&
                    previous_sigaction != (void (*) (int, siginfo_t *, void *)) SIG_DFL) {
                        previous->sa_sigaction (signal_number, info, context);
                        return;
                }
        } else if (previous->sa_handler != NULL &&
                   previous->sa_handler != SIG_IGN &&
                   previous->sa_handler != SIG_DFL) {
                previous->sa_handler (signal_number);
                return;
        }

        signal (signal_number, SIG_DFL);
        raise (signal_number);
}

static const struct sigaction *
previous_action_for_signal (int signal_number)
{
        switch (signal_number) {
        case SIGABRT: return &previous_sigabrt;
        case SIGBUS: return &previous_sigbus;
        case SIGFPE: return &previous_sigfpe;
        case SIGILL: return &previous_sigill;
        case SIGSEGV: return &previous_sigsegv;
        default: return NULL;
        }
}

static void
crash_handler (int        signal_number,
               siginfo_t *info,
               void      *context)
{
        const struct sigaction *previous = previous_action_for_signal (signal_number);
        char path[256];
        time_t now;
        int fd;

        if (handling_crash) {
                signal (signal_number, SIG_DFL);
                raise (signal_number);
        }
        handling_crash = 1;

        fd = open_dump_file (path, sizeof(path));
        now = time (NULL);

        write_literal (fd, "\n--- melstars crash dump ---\n");
        write_format (fd, "time: %lld\n", (long long) now);
        write_format (fd, "dump-path: %s\n", path);
        write_format (fd, "component: %s\n", installed_component);
        write_format (fd, "pid: %ld\n", (long) getpid ());
        write_format (fd, "signal: %d (%s)\n", signal_number, signal_name (signal_number));
        if (info != NULL)
                write_format (fd, "fault-address: %p\n", info->si_addr);
        write_proc_link (fd, "exe: ", "/proc/self/exe");
        write_file_excerpt (fd, "cmdline: ", "/proc/self/cmdline", 4096);
        write_registers (fd, context);
        write_file_excerpt (fd, "maps:\n", "/proc/self/maps", 65536);
        write_backtrace (fd);
        write_literal (fd, "--- end melstars crash dump ---\n");

        if (fd != STDERR_FILENO)
                close (fd);

        if (previous != NULL)
                chain_or_reraise (signal_number, info, context, previous);

        signal (signal_number, SIG_DFL);
        raise (signal_number);
}

static void
install_for_signal (int               signal_number,
                    struct sigaction *previous)
{
        struct sigaction action;

        memset (&action, 0, sizeof(action));
        sigemptyset (&action.sa_mask);
        action.sa_sigaction = crash_handler;
        action.sa_flags = SA_SIGINFO | SA_RESETHAND;

        sigaction (signal_number, &action, previous);
}

void
melstars_crash_install (const char *component)
{
        if (component != NULL && component[0] != '\0') {
                snprintf (installed_component, sizeof(installed_component), "%s", component);
        }

        if (installed)
                return;

        install_for_signal (SIGABRT, &previous_sigabrt);
        install_for_signal (SIGBUS, &previous_sigbus);
        install_for_signal (SIGFPE, &previous_sigfpe);
        install_for_signal (SIGILL, &previous_sigill);
        install_for_signal (SIGSEGV, &previous_sigsegv);
        installed = true;
}
