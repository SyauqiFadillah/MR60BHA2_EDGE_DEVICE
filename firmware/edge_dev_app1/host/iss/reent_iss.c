// newlib di toolchain ESP mengharapkan __getreent dari ESP-IDF; untuk ISS cukup satu struct global.
#include <reent.h>
#include <string.h>
static struct _reent g_r;
static int g_init;
struct _reent *__getreent(void) {
    if (!g_init) { _REENT_INIT_PTR(&g_r); g_init = 1; }
    return &g_r;
}
