# a4092flash

A flash programming utility for the A4092 SCSI controller.

## Features

- Read/write A4092 flash ROM
- Erase flash memory
- Probe flash contents
- NVRAM configuration (settings, DIP switches)

## Usage

```
a4092flash [-Y] { -R <file> | -W <file> | -E [--force] | -P | -F <nvram_cmd> }
```

### Options

| Option | Description |
|--------|-------------|
| `-Y` | Assume YES to all prompts |
| `-R <file>` | Read the ROM region to file |
| `-W <file>` | Write a ROM image to flash (plain or ZX0 compressed) |
| `-E` | Erase the ROM region |
| `-E --force` | Erase the whole flash, including OEM, NVRAM and manufacturing data |
| `-P` | Probe flash (show info) |
| `-B` | Reboot after operation |
| `-F <cmd>` | NVRAM operations |

## NVRAM Operations

The `-F` option supports semicolon-separated commands for managing NVRAM settings.

### Commands

| Command | Description |
|---------|-------------|
| `init` | Initialize NVRAM partition |
| `osflags` | Read OS flags |
| `switchflags` | Read switch flags |
| `osflags=<hex>` | Write OS flags (hex value) |
| `switchflags=<hex>` | Write switch flags (hex value) |

### Examples

```bash
# Initialize NVRAM partition
a4092flash -F init

# Read all settings
a4092flash -F osflags;switchflags

# Write OS flags
a4092flash -F osflags=0f

# Initialize and write settings in one command
a4092flash -F init;osflags=0f;switchflags=00
```

## Flash Operations

The 512KB flash holds the ROM region (`0x00000`-`0x5FFFF`, 384KB), followed
by the OEM boot image, NVRAM and the manufacturing data
(`0x60000`-`0x7FFFF`), which must survive updates. `-W` and `-E` erase the
ROM region and nothing else; `-W` then writes the image to its start and
refuses images larger than the ROM region. Only `-E --force` erases the
whole flash. a4092flash cannot restore the manufacturing data afterwards, so
save it first (`mfgtool read 0 512K <file>`).

ROM images may be 32KB, 64KB or 384KB. A file that starts with a
`util/zx0wrap` header is unpacked while loading. The header carries a
CRC32 of the unpacked image, and a4092flash refuses an image that fails it.

### Update Firmware

```bash
a4092flash -W a4092_cdfs.rom.zx0
a4092flash -W a4092.rom
```

### Backup Current Firmware

```bash
a4092flash -R backup.rom
```

This saves the 384KB ROM region, which `-W` can write back. To dump the
whole flash, use `mfgtool read 0 512K <file>`.

### Check Installed Version

```bash
a4092flash -P
```

### Erase the ROM Region

```bash
a4092flash -E
```

This leaves the board without a ROM driver until the next `-W`. The OEM
image, NVRAM and manufacturing data are kept.

## Building

The utility is built as part of the main A4091/A4092 driver build:

```bash
make DEVICE=A4092
```

The resulting binary is `a4092flash` in the build output.
