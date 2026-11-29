// SPDX-License-Identifier: GPL-2.0-only
#ifndef ZX0_H
#define ZX0_H

#define ZX0_HEADER_SIZE 16
#define ZX0_VERSION     2

/* Results of zx0_unpack() */
#define ZX0_OK       0
#define ZX0_CORRUPT  1
#define ZX0_BAD_CRC  2

/* Nonzero if data starts with "ZX0", whatever the header version. */
int zx0_has_magic(const unsigned char *data, unsigned long size);

/* Nonzero if data starts with a util/zx0wrap header we can read. */
int zx0_is_wrapped(const unsigned char *data, unsigned long size);

/* Decompressed size from the header, 0 if there is no header. */
unsigned long zx0_unpacked_size(const unsigned char *data, unsigned long size);

/*
 * Unpack a wrapped image into out, which must be exactly the size the
 * header gives, and check it against the CRC32 in the header.
 */
int zx0_unpack(const unsigned char *data, unsigned long size,
               unsigned char *out, unsigned long out_size);

#endif
