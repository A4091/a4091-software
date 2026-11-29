#ifndef HARDWARE_H
#define HARDWARE_H

#include <proto/expansion.h>

#include "main.h"
#include "mfg_flash.h"
#include "oem_flash.h"

/*
 * ROM region of the A4092/A4770 flash: everything below the OEM image,
 * NVRAM and manufacturing data. ROM images up to this size can be flashed.
 */
#define ROM_REGION_SIZE OEM_FLASH_OFFSET

enum boardType {
  BOARD_NONE = 0,
  BOARD_A4091,
  BOARD_A4092,
  BOARD_A4770
};

struct romInfo {
  enum boardType type;
  BOOL validImage;
  BOOL erased;
  ULONG imageSize;
  char version[128];
  char summary[160];
};

struct boardInfo {
  struct scsiBoard board;
  enum boardType type;
  BOOL present;
  BOOL flashAvailable;
  UBYTE manufId;
  UBYTE devId;
  ULONG flashSize;
  ULONG sectorSize;
};

void setup_a4092_board(struct scsiBoard *board);
const char *board_type_name(enum boardType type);
const char *board_type_display_name(enum boardType type);
enum boardType board_type_from_configdev(const struct ConfigDev *cd);
void summarize_rom_buffer(UBYTE *buffer, ULONG size, struct romInfo *info);
BOOL inspect_flash_contents(ULONG flashSize, struct romInfo *info);
BOOL detect_rom_size_in_flash(ULONG flashSize, ULONG *image_size);
ULONG rom_region_size(ULONG flashSize);
BOOL load_rom_file(const char *filename, UBYTE **buffer, ULONG *size);
BOOL read_mfg_data(struct mfg_data *mfg, BOOL *checksum_ok);

#endif
