#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int ensure_directory(const char *path)
{
    struct stat status;

    if (mkdir(path, 0755) == 0)
        return 0;
    if (errno == EEXIST && stat(path, &status) == 0 && S_ISDIR(status.st_mode))
        return 0;

    fprintf(stderr, "sysroot: cannot create directory '%s': %s\n",
            path, strerror(errno));
    return -1;
}

static int ensure_path(const char *root, const char *relative_path)
{
    char path[4096];
    int length = snprintf(path, sizeof(path), "%s/%s", root, relative_path);

    if (length < 0 || (size_t)length >= sizeof(path)) {
        fprintf(stderr, "sysroot: path is too long: '%s/%s'\n",
                root, relative_path);
        return -1;
    }

    for (char *cursor = path + 1; *cursor; cursor++) {
        if (*cursor != '/')
            continue;

        *cursor = '\0';
        if (ensure_directory(path) != 0)
            return -1;
        *cursor = '/';
    }

    return ensure_directory(path);
}

int main(int argc, char **argv)
{
    static const char *const directories[] = {
        "bin",
        "dev",
        "etc",
        "home",
        "lib",
        "mnt",
        "opt",
        "proc",
        "root",
        "run",
        "sbin",
        "tmp",
        "usr",
        "usr/bin",
        "usr/include",
        "usr/lib",
        "usr/local/read.txt",
        "var",
        "var/log"
    };

    if (argc != 2) {
        fprintf(stderr, "Usage: %s <sysroot-directory>\n", argv[0]);
        return 2;
    }

    if (ensure_directory(argv[1]) != 0)
        return 1;

    for (size_t i = 0; i < sizeof(directories) / sizeof(directories[0]); i++) {
        if (ensure_path(argv[1], directories[i]) != 0)
            return 1;
    }

    return 0;
}