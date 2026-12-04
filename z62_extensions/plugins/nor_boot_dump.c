/* SPDX-License-Identifier: MIT */
#include "z62.h"

#define FW_CALL(address, result, ...) ((result (*)(__VA_ARGS__))(address))

#define NOR_SOURCE 0x10000000u
#define NOR_LENGTH 0x00020000u
#define CHUNK 0x00010000u
#define CHUNKS (NOR_LENGTH / CHUNK)
#define HEADER_BYTES 20u

static z62_u32 copy_nor(unsigned char *destination)
{
    const volatile unsigned char *source = (const volatile unsigned char *)NOR_SOURCE;
    for (z62_u32 offset = 0; offset < NOR_LENGTH; ++offset)
        destination[offset] = source[offset];
    return NOR_LENGTH;
}

static z62_u32 write_chunk(int file, unsigned char *chunk, z62_u32 length)
{
    z62_u32 actual = 0;
    struct { z62_u32 kind; void *buffer; z62_u32 capacity; } request = {1, chunk, length};
    FW_CALL(0x1034bdad, void, void *, z62_u32)(chunk, length);
    z62_u32 result = FW_CALL(0x105c17e5, z62_u32, int, void *, z62_u32, z62_u32 *)(
        file, &request, length, &actual);
    if (result)
        return result;
    return actual != length;
}

static z62_u32 write_dump(const char *path, unsigned char *payload)
{
    int file = FW_CALL(0x105c1897, int, const char *, z62_u32)(path, 0);
    if (file < 0)
        return (z62_u32)file;

    _Alignas(64) unsigned char header[64];
    for (z62_u32 i = 0; i < sizeof(header); ++i)
        header[i] = 0;
    header[0] = 'N'; header[1] = 'B'; header[2] = 'O'; header[3] = 'O'; header[4] = 'T';
    header[5] = 1;
    header[8] = 0x00; header[9] = 0x00; header[10] = 0x00; header[11] = 0x10;
    header[12] = 0x00; header[13] = 0x00; header[14] = 0x02; header[15] = 0x00;
    header[16] = (unsigned char)CHUNKS;

    z62_u32 result = write_chunk(file, header, HEADER_BYTES);
    for (z62_u32 chunk = 0; !result && chunk < CHUNKS; ++chunk)
        result = write_chunk(file, payload + chunk * CHUNK, CHUNK);

    z62_u32 closed = FW_CALL(0x105c1749, z62_u32, int)(file);
    if (result)
        return result;
    return closed;
}

z62_u32 z62_main(const struct z62_api *api)
{
    if (!api || api->abi != Z62_ABI || api->size < sizeof(*api) || api->target != Z62_TARGET)
        return 1;

    _Alignas(64) static unsigned char payload[NOR_LENGTH];
    copy_nor(payload);

    z62_u32 result = write_dump("B:\\NORBOOT.BIN", payload);
    if (result)
        result = write_dump("A:\\NORBOOT.BIN", payload);
    return result;
}
