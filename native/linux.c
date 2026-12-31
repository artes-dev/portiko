// Keep Qt out of headless Blood workers. Load the view only in the desktop process.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <limits.h>
#include <linux/fs.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>

int bf_rename(int fd, const char *from, const char *to) {
    return renameat2(fd, from, fd, to, RENAME_NOREPLACE);
}

int bf_desktop(const char *folder) {
    char file[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", file, sizeof(file) - 1);
    if (len < 1)
        return 1;
    file[len] = 0;
    const char *lib = "/libbloodfile-qt.so";
    char *tail = strrchr(file, '/');
    if (!tail || (size_t)(tail - file) + strlen(lib) >= sizeof(file))
        return 1;
    strcpy(tail, lib);
    void *handle = dlopen(file, RTLD_NOW | RTLD_GLOBAL);
    int (*run)(const char *) = handle ? dlsym(handle, "bf_run") : NULL;
    if (!run) {
        fprintf(stderr, "Bloodfile: %s\n", dlerror());
        return 1;
    }
    return run(folder);
}
