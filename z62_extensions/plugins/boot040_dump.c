/* SPDX-License-Identifier: MIT */
#include "z62.h"

#define FW_CALL(address, result, ...) ((result (*)(__VA_ARGS__))(address))
#define BOOT_SOURCE 0x04000000u
#define BOOT_LENGTH 0x9000u

z62_u32 z62_main(const struct z62_api *api)
{
    if (!api || api->abi != Z62_ABI || api->size < sizeof(*api) || api->target != Z62_TARGET)
        return 1;

    const volatile unsigned char *source = (const volatile unsigned char *)BOOT_SOURCE;
    _Alignas(64) static unsigned char payload[BOOT_LENGTH];
    for (z62_u32 offset = 0; offset < BOOT_LENGTH; ++offset)
        payload[offset] = source[offset];

    int file = FW_CALL(0x105c1897, int, const char *, z62_u32)("B:\\BOOT040.BIN", 0);
    if (file < 0)
        file = FW_CALL(0x105c1897, int, const char *, z62_u32)("A:\\BOOT040.BIN", 0);
    if (file < 0)
        return (z62_u32)file;

    z62_u32 actual = 0;
    struct { z62_u32 kind; void *buffer; z62_u32 capacity; } request = {1, payload, sizeof(payload)};
    FW_CALL(0x1034bdad, void, void *, z62_u32)(payload, sizeof(payload));
    z62_u32 result = FW_CALL(0x105c17e5, z62_u32, int, void *, z62_u32, z62_u32 *)(
        file, &request, sizeof(payload), &actual);
    z62_u32 closed = FW_CALL(0x105c1749, z62_u32, int)(file);
    if (result)
        return result;
    if (closed)
        return closed;
    return actual != sizeof(payload);
}
