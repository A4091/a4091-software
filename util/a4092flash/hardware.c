// SPDX-License-Identifier: GPL-2.0-only

#include <string.h>
#include <stdio.h>

#include <proto/exec.h>

#include "../../a4091.h"
#include "flash.h"
#include "hardware.h"
#include "zx0.h"

#define A4091_ROM_MAGIC1 0xFFFF5352
#define A4091_ROM_MAGIC2 0x2F434448
#define MAX_ROM_INSPECT_SIZE (64 * 1024)
#define VERSION_SEARCH_SIZE 4096
#define MIN_ROM_FILE_SIZE (32 * 1024)
#define MAX_ROM_FILE_SIZE (2048 * 1024)

void setup_a4092_board(struct scsiBoard *board)
{
  board->flashbase = (volatile UBYTE *)board->cd->cd_BoardAddr;
}

const char *board_type_name(enum boardType type)
{
  switch (type) {
    case BOARD_A4091:
      return "A4091";
    case BOARD_A4092:
      return "A4092";
    case BOARD_A4770:
      return "A4770";
    default:
      return "None";
  }
}

const char *board_type_display_name(enum boardType type)
{
  switch (type) {
    case BOARD_A4091:
      return "A4091 SCSI-2 Host Controller";
    case BOARD_A4092:
      return "A4092 SCSI-2 Host Controller";
    case BOARD_A4770:
      return "A4770 Ultra-Wide SCSI Host Controller";
    default:
      return "No supported board detected";
  }
}

enum boardType board_type_from_configdev(const struct ConfigDev *cd)
{
  if (ZORRO_IS_A4092_ID(cd->cd_Rom.er_Manufacturer, cd->cd_Rom.er_Product))
    return BOARD_A4092;

  if (ZORRO_IS_A4770_ID(cd->cd_Rom.er_Manufacturer, cd->cd_Rom.er_Product))
    return BOARD_A4770;

  if (ZORRO_IS_LEGACY_A409X_ID(cd->cd_Rom.er_Manufacturer, cd->cd_Rom.er_Product))
    return BOARD_A4091;

  return BOARD_NONE;
}

static void copy_version_text(const UBYTE *buffer, ULONG size, ULONG offset,
                              char *version_out, ULONG version_max)
{
  size_t j = 0;

  if (!version_out || version_max == 0)
    return;

  while (j < (version_max - 1) && (offset + j) < size) {
    char c = buffer[offset + j];
    if (c == '\0' || c == '\n' || c == '\r')
      break;
    version_out[j++] = c;
  }

  version_out[j] = '\0';
}

static BOOL detect_version_in_buffer(UBYTE *buffer, ULONG size,
                                     enum boardType *type_out,
                                     char *version_out, ULONG version_max)
{
  static const struct {
    const char *needle;
    enum boardType type;
  } patterns[] = {
    { "A4770 scsidisk", BOARD_A4770 },
    { "A4092 scsidisk", BOARD_A4092 },
    { "A4091 scsidisk", BOARD_A4091 },
  };
  ULONG search_size = (size < VERSION_SEARCH_SIZE) ? size : VERSION_SEARCH_SIZE;

  for (ULONG p = 0; p < (sizeof(patterns) / sizeof(patterns[0])); p++) {
    size_t needle_len = strlen(patterns[p].needle);

    if (needle_len > search_size)
      continue;

    for (ULONG i = 0; i <= (search_size - needle_len); i++) {
      if (memcmp(buffer + i, patterns[p].needle, needle_len) == 0) {
        if (type_out)
          *type_out = patterns[p].type;
        copy_version_text(buffer, size, i, version_out, version_max);
        return TRUE;
      }
    }
  }

  return FALSE;
}

/*
 * The ROM TOC ends in an eight byte signature at the end of the image.
 * The A4091 takes 32kB or 64kB EPROMs; the A4092 and A4770 map a 384kB ROM
 * region out of their flash. Check the smallest size first, in the same
 * order as the boot code, so we report the image the board will use.
 */
static const ULONG rom_image_sizes[] = { 0x8000, 0x10000, ROM_REGION_SIZE };
#define NUM_ROM_IMAGE_SIZES (sizeof(rom_image_sizes) / sizeof(rom_image_sizes[0]))

static BOOL is_rom_signature(const UBYTE *sig)
{
  ULONG magic1, magic2;

  memcpy(&magic1, sig, 4);
  memcpy(&magic2, sig + 4, 4);
  return magic1 == A4091_ROM_MAGIC1 && magic2 == A4091_ROM_MAGIC2;
}

static BOOL detect_rom_size_from_buffer(UBYTE *buffer, ULONG size, ULONG *image_size)
{
  for (ULONG i = 0; i < NUM_ROM_IMAGE_SIZES; i++) {
    ULONG end = rom_image_sizes[i];

    if (size >= end && is_rom_signature(buffer + end - 8)) {
      if (image_size)
        *image_size = end;
      return TRUE;
    }
  }

  if (image_size)
    *image_size = 0;
  return FALSE;
}

BOOL detect_rom_size_in_flash(ULONG flashSize, ULONG *image_size)
{
  UBYTE sig[8];

  for (ULONG i = 0; i < NUM_ROM_IMAGE_SIZES; i++) {
    ULONG end = rom_image_sizes[i];

    if (flashSize >= end && flash_readBuf(end - 8, sig, sizeof(sig)) &&
        is_rom_signature(sig)) {
      if (image_size)
        *image_size = end;
      return TRUE;
    }
  }

  if (image_size)
    *image_size = 0;
  return FALSE;
}

ULONG rom_region_size(ULONG flashSize)
{
  return (flashSize > ROM_REGION_SIZE) ? ROM_REGION_SIZE : flashSize;
}

static BOOL buffer_is_erased(UBYTE *buffer, ULONG size)
{
  for (ULONG i = 0; i < size; i++) {
    if (buffer[i] != 0xFF)
      return FALSE;
  }

  return TRUE;
}

static void summarize_rom(UBYTE *buffer, ULONG size, struct romInfo *info,
                          ULONG flashSize)
{
  enum boardType version_type = BOARD_NONE;

  memset(info, 0, sizeof(*info));

  if (!buffer || size == 0) {
    strcpy(info->summary, "Empty");
    return;
  }

  info->erased = buffer_is_erased(buffer, size);
  if (info->erased) {
    strcpy(info->summary, "Flash is empty");
    return;
  }

  /* Flash: the TOC of a large image lies beyond the inspected buffer. */
  if (flashSize)
    info->validImage = detect_rom_size_in_flash(flashSize, &info->imageSize);
  else
    info->validImage = detect_rom_size_from_buffer(buffer, size, &info->imageSize);
  if (detect_version_in_buffer(buffer, size, &version_type, info->version,
                               sizeof(info->version))) {
    info->type = version_type;
    strncpy(info->summary, info->version, sizeof(info->summary) - 1);
    info->summary[sizeof(info->summary) - 1] = '\0';
    return;
  }

  if (info->validImage) {
    snprintf(info->summary, sizeof(info->summary), "Unknown %luKB ROM image",
             (unsigned long)(info->imageSize / 1024));
  } else {
    strcpy(info->summary, "Unrecognized data");
  }
}

void summarize_rom_buffer(UBYTE *buffer, ULONG size, struct romInfo *info)
{
  summarize_rom(buffer, size, info, 0);
}

BOOL inspect_flash_contents(ULONG flashSize, struct romInfo *info)
{
  ULONG inspectSize;
  UBYTE *buffer;
  BOOL ok = FALSE;

  if (!flashSize) {
    memset(info, 0, sizeof(*info));
    strcpy(info->summary, "No flash detected");
    return FALSE;
  }

  inspectSize = (flashSize < MAX_ROM_INSPECT_SIZE) ? flashSize : MAX_ROM_INSPECT_SIZE;
  buffer = AllocMem(inspectSize, MEMF_ANY);
  if (!buffer) {
    memset(info, 0, sizeof(*info));
    strcpy(info->summary, "Out of memory");
    return FALSE;
  }

  if (flash_readBuf(0, buffer, inspectSize)) {
    summarize_rom(buffer, inspectSize, info, flashSize);
    ok = TRUE;
  } else {
    memset(info, 0, sizeof(*info));
    strcpy(info->summary, "Failed to read flash");
  }

  FreeMem(buffer, inspectSize);
  return ok;
}

BOOL read_mfg_data(struct mfg_data *mfg, BOOL *checksum_ok)
{
  const UBYTE *bytes;
  uint32_t xor = 0;

  if (!mfg)
    return FALSE;

  if (!flash_readBuf(MFG_FLASH_OFFSET, (UBYTE *)mfg, sizeof(*mfg)))
    return FALSE;

  if (mfg->magic != MFG_MAGIC)
    return FALSE;

  bytes = (const UBYTE *)mfg;
  for (ULONG i = 0; i < sizeof(*mfg); i += 4) {
    uint32_t word = ((uint32_t)bytes[i] << 24) |
                    ((uint32_t)bytes[i + 1] << 16) |
                    ((uint32_t)bytes[i + 2] << 8) |
                    ((uint32_t)bytes[i + 3]);
    xor ^= word;
  }

  if (checksum_ok)
    *checksum_ok = (xor == 0);
  return TRUE;
}

/*
 * Read a ROM image into a newly allocated buffer, unpacking it if it was
 * compressed with util/zx0wrap. The caller frees *buffer with FreeMem()
 * using *size.
 */
BOOL load_rom_file(const char *filename, UBYTE **buffer, ULONG *size)
{
  ULONG fileSize, imageSize;
  UBYTE *file, *image;

  *buffer = NULL;
  *size = 0;

  fileSize = getFileSize((char *)filename);
  if (fileSize == 0)
    return FALSE;

  if (fileSize > MAX_ROM_FILE_SIZE) {
    flash_printf("ROM file too large.\n");
    return FALSE;
  }

  file = AllocMem(fileSize, MEMF_ANY);
  if (!file) {
    flash_printf("Couldn't allocate memory.\n");
    return FALSE;
  }

  if (!readFileToBuf((char *)filename, file)) {
    FreeMem(file, fileSize);
    return FALSE;
  }

  if (zx0_has_magic(file, fileSize) && !zx0_is_wrapped(file, fileSize)) {
    flash_printf("Compressed ROM image has an unsupported header (version %d).\n"
                 "Compress it again with util/zx0wrap.\n", file[3]);
    FreeMem(file, fileSize);
    return FALSE;
  }

  if (!zx0_is_wrapped(file, fileSize)) {
    if (fileSize < MIN_ROM_FILE_SIZE) {
      flash_printf("ROM file too small.\n");
      FreeMem(file, fileSize);
      return FALSE;
    }
    *buffer = file;
    *size = fileSize;
    return TRUE;
  }

  imageSize = zx0_unpacked_size(file, fileSize);
  if (imageSize < MIN_ROM_FILE_SIZE || imageSize > MAX_ROM_FILE_SIZE) {
    flash_printf("Compressed ROM image has a bad size (%lu bytes).\n",
                 (unsigned long)imageSize);
    FreeMem(file, fileSize);
    return FALSE;
  }

  image = AllocMem(imageSize, MEMF_ANY);
  if (!image) {
    flash_printf("Couldn't allocate memory.\n");
    FreeMem(file, fileSize);
    return FALSE;
  }

  switch (zx0_unpack(file, fileSize, image, imageSize)) {
    case ZX0_OK:
      break;
    case ZX0_BAD_CRC:
      flash_printf("Compressed ROM image fails its CRC check.\n");
      FreeMem(image, imageSize);
      FreeMem(file, fileSize);
      return FALSE;
    default:
      flash_printf("Compressed ROM image is corrupt.\n");
      FreeMem(image, imageSize);
      FreeMem(file, fileSize);
      return FALSE;
  }

  FreeMem(file, fileSize);
  *buffer = image;
  *size = imageSize;
  return TRUE;
}
