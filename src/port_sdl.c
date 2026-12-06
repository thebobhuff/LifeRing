#include "port.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool lr_port_is_emulator(void)
{
    return true;
}

const char *lr_port_device_name(void)
{
    return "Emulator";
}

bool lr_port_persist_read(void *dst, size_t n)
{
    FILE *f = fopen("lifering-state.bin", "rb");
    if (!f) return false;
    size_t got = fread(dst, 1, n, f);
    fclose(f);
    return got == n;
}

void lr_port_persist_write(const void *src, size_t n)
{
    if (getenv("LIFERING_NO_SAVE")) return;
    FILE *f = fopen("lifering-state.bin", "wb");
    if (!f) return;
    fwrite(src, 1, n, f);
    fclose(f);
}
