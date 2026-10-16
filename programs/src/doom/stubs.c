#include <sys/stat.h>
#include <stddef.h>

// Need to create a stub as it's required by `m_misc.c`
__attribute__((weak)) int mkdir(const char *path, mode_t mode)
{
    (void)path;
    (void)mode;
    return -1;
}