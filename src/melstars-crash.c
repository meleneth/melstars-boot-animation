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
static volatile sig_atomic_t shutdown_started = 0;
static volatile sig_atomic_t latest_context_phase = MELSTARS_CRASH_CONTEXT_NONE;
static volatile sig_atomic_t latest_context_frame = 0;
static volatile sig_atomic_t latest_context_view_id = 0;
static volatile sig_atomic_t latest_context_draw_count = 0;
static volatile sig_atomic_t latest_context_display_width = 0;
static volatile sig_atomic_t latest_context_display_height = 0;
static volatile sig_atomic_t latest_context_buffer_width = 0;
static volatile sig_atomic_t latest_context_buffer_height = 0;
static volatile sig_atomic_t latest_context_area_x = 0;
static volatile sig_atomic_t latest_context_area_y = 0;
static volatile sig_atomic_t latest_context_area_width = 0;
static volatile sig_atomic_t latest_context_area_height = 0;
static volatile sig_atomic_t latest_context_clip_x = 0;
static volatile sig_atomic_t latest_context_clip_y = 0;
static volatile sig_atomic_t latest_context_clip_width = 0;
static volatile sig_atomic_t latest_context_clip_height = 0;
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

static const char *
context_phase_name (sig_atomic_t phase)
{
        switch (phase) {
        case MELSTARS_CRASH_CONTEXT_VIEW_STEP: return "view-step";
        case MELSTARS_CRASH_CONTEXT_VIEW_DRAW_BEGIN: return "view-draw-begin";
        case MELSTARS_CRASH_CONTEXT_VIEW_DRAW_CLIPPED: return "view-draw-clipped";
        case MELSTARS_CRASH_CONTEXT_VIEW_DRAW_FILLED: return "view-draw-filled";
        default: return "none";
        }
}

static void
write_best_effort (int         fd,
                   const void *buffer,
                   size_t      length)
{
        ssize_t written;

        written = write (fd, buffer, length);
        (void) written;
}

static size_t
literal_length (const char *text)
{
        size_t length = 0;

        while (text[length] != '\0')
                length++;

        return length;
}

static void
write_literal (int         fd,
               const char *text)
{
        size_t length = literal_length (text);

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
write_unsigned_raw (int                 fd,
                    unsigned long long  value)
{
        char buffer[32];
        size_t length = 0;

        if (value == 0) {
                write_literal (fd, "0");
                return;
        }

        while (value > 0 && length < sizeof(buffer)) {
                buffer[length] = (char) ('0' + value % 10);
                value /= 10;
                length++;
        }

        while (length > 0) {
                length--;
                write_best_effort (fd, &buffer[length], 1);
        }
}

static void
write_signed_raw (int        fd,
                  long long  value)
{
        if (value < 0) {
                write_literal (fd, "-");
                write_unsigned_raw (fd, (unsigned long long) (-(value + 1)) + 1);
                return;
        }

        write_unsigned_raw (fd, (unsigned long long) value);
}

static void
write_hex_raw (int                 fd,
               unsigned long long  value)
{
        static const char digits[] = "0123456789abcdef";
        char buffer[16];
        size_t length = 0;

        write_literal (fd, "0x");
        if (value == 0) {
                write_literal (fd, "0");
                return;
        }

        while (value > 0 && length < sizeof(buffer)) {
                buffer[length] = digits[value & 0xf];
                value >>= 4;
                length++;
        }

        while (length > 0) {
                length--;
                write_best_effort (fd, &buffer[length], 1);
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

        write_best_effort (fd, buffer, (size_t) length);
}

static int
open_first_crash_file_raw (void)
{
        const char *override = getenv ("MELSTARS_CRASH_DUMP");
        const char *candidates[] = {
                "/var/log/melstars-plymouth-crash.log",
                "/run/melstars-plymouth-crash.log",
                "/tmp/melstars-plymouth-crash.log",
                NULL
        };
        int i;

        if (override != NULL && override[0] != '\0') {
                int fd = open (override,
                               O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC,
                               S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH);
                if (fd >= 0)
                        return fd;
        }

        for (i = 0; candidates[i] != NULL; i++) {
                int fd = open (candidates[i],
                               O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC,
                               S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH);
                if (fd >= 0)
                        return fd;
        }

        return STDERR_FILENO;
}

static int
open_dump_file (char   *path,
                size_t  path_size)
{
        const char *override = getenv ("MELSTARS_CRASH_DUMP");
        const char *candidates[] = {
                "/var/log/melstars-plymouth-crash.log",
                "/run/melstars-plymouth-crash.log",
                "/tmp/melstars-plymouth-crash.log",
                NULL
        };

        if (override != NULL && override[0] != '\0') {
                int fd;

                fd = open (override,
                           O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC,
                           S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH);
                if (fd >= 0) {
                        snprintf (path, path_size, "%s", override);
                        return fd;
                }
        }

        for (int i = 0; candidates[i] != NULL; i++) {
                int fd = open (candidates[i],
                               O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC,
                               S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH);
                if (fd >= 0) {
                        snprintf (path, path_size, "%s", candidates[i]);
                        return fd;
                }
        }

        snprintf (path, path_size, "stderr");
        return STDERR_FILENO;
}

static void
write_crash_prelude_raw (int        fd,
                         int        signal_number,
                         siginfo_t *info)
{
        time_t now = time (NULL);

        write_literal (fd, "\n--- melstars crash started ---\n");
        write_literal (fd, "time: ");
        write_signed_raw (fd, (long long) now);
        write_literal (fd, "\ncomponent: ");
        write_literal (fd, installed_component);
        write_literal (fd, "\npid: ");
        write_signed_raw (fd, (long long) getpid ());
        write_literal (fd, "\nsignal: ");
        write_signed_raw (fd, signal_number);
        write_literal (fd, " (");
        write_literal (fd, signal_name (signal_number));
        write_literal (fd, ")\n");
        if (info != NULL) {
                write_literal (fd, "fault-address: ");
                write_hex_raw (fd, (unsigned long long) (uintptr_t) info->si_addr);
                write_literal (fd, "\n");
        }
        write_literal (fd, "shutdown-started: ");
        write_signed_raw (fd, shutdown_started != 0);
        write_literal (fd, "\n");
        write_literal (fd, "latest-render-context: phase=");
        write_literal (fd, context_phase_name (latest_context_phase));
        write_literal (fd, " frame=");
        write_signed_raw (fd, latest_context_frame);
        write_literal (fd, " view=");
        write_signed_raw (fd, latest_context_view_id);
        write_literal (fd, " draw=");
        write_signed_raw (fd, latest_context_draw_count);
        write_literal (fd, " display=");
        write_signed_raw (fd, latest_context_display_width);
        write_literal (fd, "x");
        write_signed_raw (fd, latest_context_display_height);
        write_literal (fd, " pixel-buffer=");
        write_signed_raw (fd, latest_context_buffer_width);
        write_literal (fd, "x");
        write_signed_raw (fd, latest_context_buffer_height);
        write_literal (fd, " request=");
        write_signed_raw (fd, latest_context_area_x);
        write_literal (fd, ",");
        write_signed_raw (fd, latest_context_area_y);
        write_literal (fd, " ");
        write_signed_raw (fd, latest_context_area_width);
        write_literal (fd, "x");
        write_signed_raw (fd, latest_context_area_height);
        write_literal (fd, " clip=");
        write_signed_raw (fd, latest_context_clip_x);
        write_literal (fd, ",");
        write_signed_raw (fd, latest_context_clip_y);
        write_literal (fd, " ");
        write_signed_raw (fd, latest_context_clip_width);
        write_literal (fd, "x");
        write_signed_raw (fd, latest_context_clip_height);
        write_literal (fd, "\n");
}

static void
write_kernel_crash_prelude_raw (int        signal_number,
                                siginfo_t *info)
{
        int fd = open ("/dev/kmsg", O_WRONLY | O_CLOEXEC);

        if (fd < 0)
                return;

        write_format (fd,
                      "melstars: crash-start component=%s signal=%d fault=%p\n",
                      installed_component,
                      signal_number,
                      info == NULL ? NULL : info->si_addr);
        close (fd);
}

static void
write_kernel_log_line (const char *prefix,
                       const char *message)
{
        int fd;

        fd = open ("/dev/kmsg", O_WRONLY | O_CLOEXEC);
        if (fd < 0)
                return;

        write_format (fd,
                      "melstars: %s%s\n",
                      prefix == NULL ? "" : prefix,
                      message == NULL ? "" : message);
        close (fd);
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

                write_best_effort (fd, buffer, (size_t) count);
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

static bool
should_write_full_dump (int signal_number)
{
        const char *full_dump = getenv ("MELSTARS_CRASH_FULL_DUMP");

        if (full_dump == NULL || full_dump[0] == '\0')
                return signal_number == SIGABRT;

        if (strcmp (full_dump, "0") == 0 ||
            strcmp (full_dump, "false") == 0 ||
            strcmp (full_dump, "no") == 0)
                return false;

        return true;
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

        write_kernel_crash_prelude_raw (signal_number, info);
        fd = open_first_crash_file_raw ();
        write_crash_prelude_raw (fd, signal_number, info);
        if (fd != STDERR_FILENO)
                close (fd);

        if (!should_write_full_dump (signal_number)) {
                if (previous != NULL)
                        chain_or_reraise (signal_number, info, context, previous);

                signal (signal_number, SIG_DFL);
                raise (signal_number);
        }

        fd = open_dump_file (path, sizeof(path));
        now = time (NULL);

        write_literal (fd, "\n--- melstars crash dump ---\n");
        write_format (fd, "time: %lld\n", (long long) now);
        write_format (fd, "dump-path: %s\n", path);
        write_format (fd, "component: %s\n", installed_component);
        write_format (fd, "shutdown-started: %d\n", shutdown_started != 0);
        write_format (fd,
                      "latest-render-context: phase=%s frame=%d view=%d draw=%d display=%dx%d pixel-buffer=%dx%d request=%d,%d %dx%d clip=%d,%d %dx%d\n",
                      context_phase_name (latest_context_phase),
                      latest_context_frame,
                      latest_context_view_id,
                      latest_context_draw_count,
                      latest_context_display_width,
                      latest_context_display_height,
                      latest_context_buffer_width,
                      latest_context_buffer_height,
                      latest_context_area_x,
                      latest_context_area_y,
                      latest_context_area_width,
                      latest_context_area_height,
                      latest_context_clip_x,
                      latest_context_clip_y,
                      latest_context_clip_width,
                      latest_context_clip_height);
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

        write_kernel_log_line ("crash: ", installed_component);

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

static sig_atomic_t
clamp_context_value (long long value)
{
        if (value > 2147483647LL)
                return 2147483647;
        if (value < -2147483647LL - 1LL)
                return (sig_atomic_t) (-2147483647 - 1);
        return (sig_atomic_t) value;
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

void
melstars_crash_record_render_context (melstars_crash_context_phase_t phase,
                                      unsigned long                  frame,
                                      unsigned long                  view_id,
                                      unsigned long                  draw_count,
                                      unsigned long                  display_width,
                                      unsigned long                  display_height,
                                      unsigned long                  buffer_width,
                                      unsigned long                  buffer_height,
                                      int                            area_x,
                                      int                            area_y,
                                      int                            area_width,
                                      int                            area_height,
                                      unsigned long                  clip_x,
                                      unsigned long                  clip_y,
                                      unsigned long                  clip_width,
                                      unsigned long                  clip_height)
{
        latest_context_frame = clamp_context_value ((long long) frame);
        latest_context_view_id = clamp_context_value ((long long) view_id);
        latest_context_draw_count = clamp_context_value ((long long) draw_count);
        latest_context_display_width = clamp_context_value ((long long) display_width);
        latest_context_display_height = clamp_context_value ((long long) display_height);
        latest_context_buffer_width = clamp_context_value ((long long) buffer_width);
        latest_context_buffer_height = clamp_context_value ((long long) buffer_height);
        latest_context_area_x = clamp_context_value ((long long) area_x);
        latest_context_area_y = clamp_context_value ((long long) area_y);
        latest_context_area_width = clamp_context_value ((long long) area_width);
        latest_context_area_height = clamp_context_value ((long long) area_height);
        latest_context_clip_x = clamp_context_value ((long long) clip_x);
        latest_context_clip_y = clamp_context_value ((long long) clip_y);
        latest_context_clip_width = clamp_context_value ((long long) clip_width);
        latest_context_clip_height = clamp_context_value ((long long) clip_height);
        latest_context_phase = phase;
}

void
melstars_crash_mark_shutdown (const char *component)
{
        if (component != NULL && component[0] != '\0')
                snprintf (installed_component, sizeof(installed_component), "%s", component);

        shutdown_started = 1;
}
