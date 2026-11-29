//
// Copyright 2026 Stefan Reinauer
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//

#ifndef ROMTOC_H
#define ROMTOC_H 1

/*
 * The table of contents (TOC) at the end of every ROM image, as big
 * endian longwords. Offsets count back from the end of the image:
 *
 *   -68  Filesystem 4 DosType, offset, length
 *   -56  Filesystem 3 DosType, offset, length
 *   -44  Extension marker: "FS", 0, number of filesystem slots (4)
 *   -40  Filesystem 2 DosType, offset, length
 *   -28  Filesystem 1 DosType, offset, length
 *   -16  Device driver offset, length
 *    -8  Signature FFFF5352 2F434448
 *
 * The last 40 bytes are the original TOC with two filesystem slots, so
 * the boot code (rom.S) and older drivers and tools still find the
 * driver and the first two filesystems. Images without the marker have
 * only those two slots. Slot 3 and up grow towards lower addresses, in
 * front of the marker. rom.ld writes the same layout.
 */

#define ROM_TOC_MAGIC1          0xFFFF5352UL
#define ROM_TOC_MAGIC2          0x2F434448UL

#define ROM_TOC_EXT_MAGIC       0x46530000UL    /* "FS\0" + slot count */
#define ROM_TOC_EXT_MASK        0xFFFF0000UL

#define ROM_TOC_LEGACY_SLOTS    2   /* filesystem slots without marker */
#define ROM_TOC_FS_SLOTS        4   /* filesystem slots written by romtool */

/* Offsets from the end of the image */
#define ROM_TOC_MAGIC1_OFF      8
#define ROM_TOC_MAGIC2_OFF      4
#define ROM_TOC_DEVICE_OFF      16
#define ROM_TOC_DEVICE_LEN      12
#define ROM_TOC_EXT_OFF         44

/* Filesystem slot n, counting from 1 */
#define ROM_TOC_FS_DOSTYPE(n)   (28 + 12 * ((n) - 1) + ((n) > 2 ? 4 : 0))
#define ROM_TOC_FS_OFFSET(n)    (ROM_TOC_FS_DOSTYPE(n) - 4)
#define ROM_TOC_FS_LEN(n)       (ROM_TOC_FS_DOSTYPE(n) - 8)

/* TOC size for a given number of filesystem slots */
#define ROM_TOC_SIZE(slots) \
	(40 + ((slots) > 2 ? 4 + 12 * ((slots) - 2) : 0))

#endif
