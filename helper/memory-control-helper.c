/*
 * memory-control-helper: the only privileged part of Memory Control.
 *
 * It is never installed setuid. The GUI runs it through pkexec, so polkit
 * decides whether the caller may use it (see the .policy file). The helper
 * accepts a tiny, fixed command vocabulary, takes no paths or free-form
 * input, ignores its environment and touches nothing but two kernel knobs:
 *
 *   free-memory <1|3>       sync, then write the level to /proc/sys/vm/drop_caches
 *                           and request memory compaction where the kernel has it.
 *   auto-free-memory <1|3>  the same, for the scheduled automatic cleanup. It is a
 *                           separate polkit action (matched on argv[1]) so admins
 *                           can allow it without a password prompt every time.
 *
 * Created by Eli Linares for https://deepinenespañol.org/ - https://realact.net
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 Eli Linares
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

/* Kept in the binary on purpose, so the credit travels with it. */
__attribute__((used)) static const char credits[] =
    "Memory Control helper. Created by Eli Linares for https://deepinenespa\xc3\xb1ol.org/ - https://realact.net";

enum {
    EXIT_OK = 0,
    EXIT_USAGE = 2,
    EXIT_NOT_ROOT = 3,
    EXIT_WRITE_FAILED = 4,
};

static void close_extra_fds(void)
{
#ifdef SYS_close_range
    if (syscall(SYS_close_range, 3U, ~0U, 0U) == 0)
        return;
#endif
    struct rlimit rl;
    long max = 1024;
    if (getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur != RLIM_INFINITY && rl.rlim_cur < 65536)
        max = (long)rl.rlim_cur;
    for (long fd = 3; fd < max; ++fd)
        close((int)fd);
}

/* Write a short constant string to a /proc/sys file. */
static int write_knob(const char *path, const char *value)
{
    int fd = open(path, O_WRONLY | O_CLOEXEC | O_NOFOLLOW | O_NOCTTY);
    if (fd < 0)
        return -errno;
    size_t len = strlen(value);
    ssize_t n;
    do {
        n = write(fd, value, len);
    } while (n < 0 && errno == EINTR);
    int err = (n == (ssize_t)len) ? 0 : (n < 0 ? -errno : -EIO);
    if (close(fd) != 0 && err == 0)
        err = -errno;
    return err;
}

static int usage(void)
{
    fputs("usage: memory-control-helper free-memory|auto-free-memory <1|3>\n", stderr);
    return EXIT_USAGE;
}

int main(int argc, char **argv)
{
    /* Start from a known-clean process state before looking at anything. */
    clearenv();
    umask(077);
    close_extra_fds();

    if (argc != 3 || (strcmp(argv[1], "free-memory") != 0 && strcmp(argv[1], "auto-free-memory") != 0))
        return usage();

    const char *level;
    if (strcmp(argv[2], "1") == 0)
        level = "1\n"; /* page cache only */
    else if (strcmp(argv[2], "3") == 0)
        level = "3\n"; /* page cache + reclaimable slab (dentries, inodes) */
    else
        return usage();

    if (geteuid() != 0 || getuid() != 0) {
        fputs("memory-control-helper: must be run through pkexec\n", stderr);
        return EXIT_NOT_ROOT;
    }

    /* Flush dirty pages first so dropping caches cannot lose or stall on them. */
    sync();

    int err = write_knob("/proc/sys/vm/drop_caches", level);
    if (err != 0) {
        fprintf(stderr, "memory-control-helper: drop_caches: %s\n", strerror(-err));
        return EXIT_WRITE_FAILED;
    }

    /* Optional: not every kernel is built with CONFIG_COMPACTION. */
    err = write_knob("/proc/sys/vm/compact_memory", "1\n");
    if (err != 0 && err != -ENOENT)
        fprintf(stderr, "memory-control-helper: compact_memory: %s (ignored)\n", strerror(-err));

    puts("ok");
    return EXIT_OK;
}
