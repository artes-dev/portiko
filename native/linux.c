// Keep Qt out of headless Blood workers. Load the view only in the desktop process.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <limits.h>
#include <linux/fs.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>
#include <pthread.h>
#include <sys/inotify.h>

// Only an indexed search receives an inotify instance on stdin. Watch
// the exact directory descriptor the worker is about to enumerate.
int bf_watch_search(int fd) {
    char path[64];
    snprintf(path, sizeof(path), "/proc/self/fd/%d", fd);
    return inotify_add_watch(STDIN_FILENO, path, IN_ONLYDIR | IN_CREATE | IN_DELETE | IN_ATTRIB |
                             IN_MOVED_FROM | IN_MOVED_TO | IN_MOVE_SELF | IN_DELETE_SELF);
}

int bf_rename(int fd, const char *from, const char *to) {
    return renameat2(fd, from, fd, to, RENAME_NOREPLACE);
}

// Qt's Linux font database and the platform plugin can initialize in
// parallel. Use the already loaded Fontconfig, with no new CLI dependency.
static void *prepare_fonts(void *init) {
    ((int (*)(void))init)();
    return NULL;
}

int bf_desktop(const char *folder) {
    const char *lib = "/libbloodfile-qt.so";
    char file[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", file, sizeof(file) - 1);
    if (len < 1)
        return 1;
    file[len] = 0;
    char *tail = strrchr(file, '/');
    if (!tail || (size_t)(tail - file) + strlen(lib) >= sizeof(file))
        return 1;
    strcpy(tail, lib);
    void *handle = dlopen(file, RTLD_NOW | RTLD_GLOBAL);
    int (*run)(const char *) = handle ? dlsym(handle, "bf_run") : NULL;
    if (!run) {
        fprintf(stderr, "Portiko: %s\n", dlerror());
        return 1;
    }
    void *init = dlsym(handle, "FcInit");
    pthread_t fonts;
    int started = init && pthread_create(&fonts, NULL, prepare_fonts, init) == 0;
    int result = run(folder);
    if (started)
        pthread_join(fonts, NULL);
    return result;
}
