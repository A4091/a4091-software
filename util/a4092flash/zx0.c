// SPDX-License-Identifier: GPL-2.0-only
/* This file is part of a4092flash
 *
 * Unpacks ROM images compressed with util/zx0wrap, using the same salvador
 * 68000 depacker as the ROM (unzx0.S). The wrapper header is:
 *
 *   00 "ZX0" magic
 *   03 Version byte (2)
 *   04 Decompressed size (big endian)
 *   08 Compressed size (big endian)
 *   0C CRC32 of the decompressed data (big endian)
 *   10 compressed data
 */

#include "zx0.h"

void *zx0_unpack_68k(const void *src, void *dst, const void **src_end);

static unsigned long zx0_be32(const unsigned char *p)
{
  return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) |
         ((unsigned long)p[2] << 8) | (unsigned long)p[3];
}

int zx0_has_magic(const unsigned char *data, unsigned long size)
{
  return size >= 4 && data[0] == 'Z' && data[1] == 'X' && data[2] == '0';
}

int zx0_is_wrapped(const unsigned char *data, unsigned long size)
{
  return zx0_has_magic(data, size) && data[3] == ZX0_VERSION &&
         size >= ZX0_HEADER_SIZE;
}

unsigned long zx0_unpacked_size(const unsigned char *data, unsigned long size)
{
  if (!zx0_is_wrapped(data, size))
    return 0;
  return zx0_be32(data + 4);
}

/* The zlib/gzip CRC32, table driven, so 384KB take well under a second. */
static unsigned long zx0_crc32(const unsigned char *data, unsigned long len)
{
  static unsigned long table[256];
  unsigned long crc;
  int i, j;

  if (table[1] == 0) {
    for (i = 0; i < 256; i++) {
      crc = i;
      for (j = 0; j < 8; j++)
        crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320UL : 0);
      table[i] = crc;
    }
  }

  crc = 0xFFFFFFFFUL;
  while (len--)
    crc = table[(crc ^ *data++) & 0xFF] ^ (crc >> 8);
  return crc ^ 0xFFFFFFFFUL;
}

int zx0_unpack(const unsigned char *data, unsigned long size,
               unsigned char *out, unsigned long out_size)
{
  const unsigned char *in;
  const void *in_end;
  unsigned char *out_end;
  unsigned long packed;

  if (!zx0_is_wrapped(data, size) || zx0_be32(data + 4) != out_size)
    return ZX0_CORRUPT;
  packed = zx0_be32(data + 8);
  if (packed > size - ZX0_HEADER_SIZE)
    return ZX0_CORRUPT;
  in = data + ZX0_HEADER_SIZE;

  /*
   * The depacker trusts its input. A damaged stream mostly shows up as the
   * wrong amount of input or output; the CRC catches the rest.
   */
  out_end = zx0_unpack_68k(in, out, &in_end);
  if (out_end != out + out_size || (const unsigned char *)in_end != in + packed)
    return ZX0_CORRUPT;

  if (zx0_crc32(out, out_size) != zx0_be32(data + 12))
    return ZX0_BAD_CRC;

  return ZX0_OK;
}
