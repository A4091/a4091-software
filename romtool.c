/* A4091 romtool
 *
 * Copyright 2023 Stefan Reinauer
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS “AS IS”
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <getopt.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <arpa/inet.h>

#include "romtoc.h"

#define ROMTOOL_VERSION "v0.6 (2026-11-29)"

#ifndef O_BINARY
#define O_BINARY 0
#endif

struct file {
	char *addr;
	size_t len;
};

/*
 * The TOC as romtool works with it. Index 0 is the device driver,
 * 1 to ROM_TOC_FS_SLOTS are the filesystem slots. See romtoc.h.
 */
struct toc {
	unsigned int slots;	/* filesystem slots in the image */
	uint32_t offset[ROM_TOC_FS_SLOTS + 1];
	uint32_t len[ROM_TOC_FS_SLOTS + 1];
	uint32_t dostype[ROM_TOC_FS_SLOTS + 1];
};

/*
 * Supported image sizes. The A4091 takes 32kB or 64kB EPROMs; the A4092
 * and A4770 map a 384kB ROM region out of their SPI flash. The TOC always
 * sits in the last bytes of the image.
 */
static const size_t rom_sizes[] = { 32 * 1024, 64 * 1024, 384 * 1024 };
#define NUM_ROM_SIZES (sizeof(rom_sizes) / sizeof(rom_sizes[0]))

static int valid_rom_size(size_t len)
{
	unsigned int i;
	for (i = 0; i < NUM_ROM_SIZES; i++)
		if (rom_sizes[i] == len)
			return 1;
	return 0;
}

/* Longword at off bytes before end */
static uint32_t get32(const struct file *rom, size_t end, unsigned int off)
{
	uint32_t v;
	memcpy(&v, rom->addr + end - off, sizeof(v));
	return ntohl(v);
}

static void put32(struct file *rom, size_t end, unsigned int off, uint32_t val)
{
	uint32_t v = htonl(val);
	memcpy(rom->addr + end - off, &v, sizeof(v));
}

static int has_signature(const struct file *rom, size_t end)
{
	return get32(rom, end, ROM_TOC_MAGIC1_OFF) == ROM_TOC_MAGIC1 &&
		get32(rom, end, ROM_TOC_MAGIC2_OFF) == ROM_TOC_MAGIC2;
}

/* Read the TOC of the image ending at end. Returns -1 if there is none. */
static int read_toc(const struct file *rom, size_t end, struct toc *t)
{
	uint32_t ext;
	unsigned int i;

	memset(t, 0, sizeof(*t));
	if (!has_signature(rom, end))
		return -1;

	t->slots = ROM_TOC_LEGACY_SLOTS;
	ext = get32(rom, end, ROM_TOC_EXT_OFF);
	if ((ext & ROM_TOC_EXT_MASK) == ROM_TOC_EXT_MAGIC) {
		t->slots = ext & ~ROM_TOC_EXT_MASK;
		if (t->slots <= ROM_TOC_LEGACY_SLOTS ||
		    t->slots > ROM_TOC_FS_SLOTS) {
			printf("Error: TOC has %u filesystem slots; romtool "
			       "supports up to %d.\n", t->slots,
			       ROM_TOC_FS_SLOTS);
			return -1;
		}
	}

	t->offset[0] = get32(rom, end, ROM_TOC_DEVICE_OFF);
	t->len[0] = get32(rom, end, ROM_TOC_DEVICE_LEN);
	for (i = 1; i <= t->slots; i++) {
		t->dostype[i] = get32(rom, end, ROM_TOC_FS_DOSTYPE(i));
		t->offset[i] = get32(rom, end, ROM_TOC_FS_OFFSET(i));
		t->len[i] = get32(rom, end, ROM_TOC_FS_LEN(i));
	}
	/* Slots the image doesn't have yet start out empty, like rom.ld */
	for (; i <= ROM_TOC_FS_SLOTS; i++)
		t->dostype[i] = 0xFFFFFFFF;
	return 0;
}

/* Write the TOC at the end of the image, always with all slots. */
static void write_toc(struct file *rom, struct toc *t)
{
	unsigned int i;

	t->slots = ROM_TOC_FS_SLOTS;
	for (i = 1; i <= ROM_TOC_FS_SLOTS; i++) {
		put32(rom, rom->len, ROM_TOC_FS_DOSTYPE(i), t->dostype[i]);
		put32(rom, rom->len, ROM_TOC_FS_OFFSET(i), t->offset[i]);
		put32(rom, rom->len, ROM_TOC_FS_LEN(i), t->len[i]);
	}
	put32(rom, rom->len, ROM_TOC_EXT_OFF,
	      ROM_TOC_EXT_MAGIC | ROM_TOC_FS_SLOTS);
	put32(rom, rom->len, ROM_TOC_DEVICE_OFF, t->offset[0]);
	put32(rom, rom->len, ROM_TOC_DEVICE_LEN, t->len[0]);
	put32(rom, rom->len, ROM_TOC_MAGIC1_OFF, ROM_TOC_MAGIC1);
	put32(rom, rom->len, ROM_TOC_MAGIC2_OFF, ROM_TOC_MAGIC2);
}

/* End of the last file in the image (the boot code if there is none) */
static uint32_t used_end(const struct toc *t)
{
	uint32_t end = t->offset[0] + t->len[0];
	unsigned int i;
	for (i = 1; i <= t->slots; i++)
		if (t->len[i] && t->offset[i] + t->len[i] > end)
			end = t->offset[i] + t->len[i];
	return end;
}

/*
 * romtool writes the TOC with all slots. An image with the old TOC must
 * have room for the larger one before the files.
 */
static int check_toc_room(const struct toc *t, size_t len)
{
	uint32_t used = used_end(t);
	if (used > len - ROM_TOC_SIZE(ROM_TOC_FS_SLOTS)) {
		printf("Not enough free space for the TOC. Missing %zu bytes.\n",
		       used - (len - ROM_TOC_SIZE(ROM_TOC_FS_SLOTS)));
		return -1;
	}
	return 0;
}

/*
 * The boot code and the driver look for the TOC at the end of each
 * supported size, smallest first. A larger image must therefore not
 * carry a signature at the end of a smaller size, or that one wins.
 */
static int check_shadow_signature(struct file *rom)
{
	unsigned int i;
	for (i = 0; i < NUM_ROM_SIZES && rom_sizes[i] < rom->len; i++) {
		if (has_signature(rom, rom_sizes[i])) {
			printf("Error: %zukB image has a ROM signature at the "
			       "end of its first %zukB.\n"
			       "The boot code would use that one instead.\n",
			       rom->len / 1024, rom_sizes[i] / 1024);
			return -1;
		}
	}
	return 0;
}


static int check_insertable(const char *filename, struct file *f)
{
	const unsigned char *b = (const unsigned char *)f->addr;
	if (f->len >= 4 && b[0] == 'Z' && b[1] == 'X' && b[2] == '0' &&
	    b[3] != 2) {
		printf("Error: %s has a version %d ZX0 header; the ROM code "
		       "only reads version 2.\nCompress it again with "
		       "util/zx0wrap.\n", filename, b[3]);
		return -1;
	}
	return 0;
}

int is_compressed(char *image)
{
	uint32_t *file = (uint32_t *)image;
	if (ntohl(file[0]) == 0x524e4301)
		printf("rnc compressed (%x uncompressed)", ntohl(file[1]));
	if (ntohl(file[0]) == 0x5a583001)
		printf("zx0 compressed (%x uncompressed)", ntohl(file[1]));
	if (ntohl(file[0]) == 0x5a583002)
		printf("zx0 compressed (%x uncompressed, crc32 %08x)",
		       ntohl(file[1]), ntohl(file[3]));
	return (ntohl(file[0]) == 0x524e4301 || ntohl(file[0]) == 0x5a583001 ||
		ntohl(file[0]) == 0x5a583002);
}

void inventory(char *filename, struct file *rom)
{
	struct toc t;
	unsigned int i;
	int freebytes;

	if (read_toc(rom, rom->len, &t)) {
		printf("%s: %zukB SCSI ROM image. Signature: %08x%08x (INVALID)\n\n",
			filename, rom->len / 1024,
			get32(rom, rom->len, ROM_TOC_MAGIC1_OFF),
			get32(rom, rom->len, ROM_TOC_MAGIC2_OFF));
		return;
	}
	printf("%s: %zukB SCSI ROM image. Signature: OK\n\n",
			filename, rom->len / 1024);

	printf(" ROM header:   offset = 0x000000 length = 0x%06x\n",
			t.offset[0]);
	printf(" Driver:       offset = 0x%06x length = 0x%06x ",
			t.offset[0], t.len[0]);
	is_compressed(rom->addr + t.offset[0]);

	for (i = 1; i <= t.slots; i++) {
		if (t.len[i]) {
			printf("\n FileSystem %u: offset = 0x%06x length = 0x%06x ",
				i, t.offset[i], t.len[i]);
			is_compressed(rom->addr + t.offset[i]);
			printf("\n               DosType = 0x%08x", t.dostype[i]);
		} else
			printf("\n FileSystem %u: <empty>", i);
	}
	if (t.slots < ROM_TOC_FS_SLOTS)
		printf("\n (old TOC with %u filesystem slots)", t.slots);
	printf("\n\n");

	freebytes = rom->len - ROM_TOC_SIZE(t.slots) - t.offset[0];
	for (i = 0; i <= t.slots; i++)
		freebytes -= t.len[i];

	printf(" %d bytes free (%2.2f%%)\n\n", freebytes, (float)freebytes/(float)rom->len * 100 );
}


char *file_backup(char *addr, size_t len)
{
	char *backup;
	if (len == 0)
		return NULL;
	backup = malloc(len);
	if (!backup) {
		printf("Out of memory.\n");
		exit(EXIT_FAILURE);
	}
	memcpy(backup, addr, len);
	return backup;
}

int resize(struct file *rom, struct toc *t, int newsize)
{
	size_t newlen = (size_t)newsize * 1024;

	if (newlen == rom->len) {
		printf("Skip resize, ROM is already %dkB\n", newsize);
		return 0;
	}

	uint32_t used = used_end(t);

	if (check_toc_room(t, newlen))
		return -1;

	char *new_addr = malloc(newlen);
	if (!new_addr) {
		printf("Out of memory.\n");
		exit(EXIT_FAILURE);
	}

	/* Keep the files, drop the old TOC, fill the rest with 0xff */
	memset(new_addr, 0xff, newlen);
	memcpy(new_addr, rom->addr, used);
	free(rom->addr);
	rom->addr = new_addr;
	rom->len = newlen;

	write_toc(rom, t);

	return 0;
}


struct file memorize_file(char *filename)
{
	struct file ret;

	int fd = open(filename, O_RDONLY | O_BINARY);
	if (fd == -1) {
		perror("Could not open file");
		exit(EXIT_FAILURE);
	}
	struct stat buf;
	if (fstat(fd, &buf) == -1) {
		perror("Could not stat file");
		exit(EXIT_FAILURE);
	}
	int size = buf.st_size;
	int aligned_size = (size + 15) & 0xfffffff0;

	char *image = malloc(aligned_size);
	if (!image) {
		printf("Out of memory.\n");
		exit(EXIT_FAILURE);
	}
	memset(image, 0, aligned_size);

	if (read(fd, image, size) != size) {
		perror("Could not read file");
		free(image);
		exit(EXIT_FAILURE);
	}

	close(fd);

	ret.addr = image;
	ret.len = aligned_size;

	return ret;
}

int write_file(char *filename, struct file rom)
{
	int fd = open(filename, O_CREAT | O_WRONLY | O_TRUNC | O_BINARY,
			S_IRUSR|S_IWUSR|S_IRGRP|S_IROTH);
	if (fd == -1) {
		fprintf(stderr, "%s: ",filename);
		perror("Could not open file");
		exit(EXIT_FAILURE);
	}

	if (write(fd, rom.addr, rom.len) != rom.len) {
		perror("Could not write file");
		exit(EXIT_FAILURE);
	}

	close(fd);

	return 0;
}

/*
 * Put file_to_insert into slot (0 is the device driver, 1 and up the
 * filesystems) and pack all files again right after the boot code, in
 * slot order.
 */
int replace_file(struct file *rom, struct toc *t, unsigned int slot,
		 struct file *file_to_insert, uint32_t dostype)
{
	struct file content[ROM_TOC_FS_SLOTS + 1];
	size_t new_space = t->offset[0] + ROM_TOC_SIZE(ROM_TOC_FS_SLOTS);
	uint32_t current_offset;
	unsigned int i;
	int ret = 0;

	for (i = 0; i <= ROM_TOC_FS_SLOTS; i++) {
		if (i == slot) {
			content[i] = *file_to_insert;
		} else {
			content[i].len = t->len[i];
			content[i].addr = file_backup(rom->addr + t->offset[i],
						      t->len[i]);
		}
		new_space += content[i].len;
	}

	if (new_space > rom->len) {
		printf("File can not fit into %zukB image (%zu bytes too big)\n",
				rom->len / 1024, new_space - rom->len);
		ret = -1;
		goto out;
	}

	if (slot > 0)
		t->dostype[slot] = dostype;

	/* Clear everything after the boot code, then write the files back */
	memset(rom->addr + t->offset[0], 0xff, rom->len - t->offset[0]);
	current_offset = t->offset[0];
	for (i = 0; i <= ROM_TOC_FS_SLOTS; i++) {
		if (content[i].len == 0) {
			/* The device driver keeps its offset: the boot code ends there */
			if (i > 0)
				t->offset[i] = 0;
			t->len[i] = 0;
			continue;
		}
		t->offset[i] = current_offset;
		t->len[i] = content[i].len;
		memcpy(rom->addr + current_offset, content[i].addr,
		       content[i].len);
		current_offset += content[i].len;
	}
	write_toc(rom, t);

out:
	for (i = 0; i <= ROM_TOC_FS_SLOTS; i++)
		if (i != slot)
			free(content[i].addr);
	return ret;
}


static void print_version(void)
{
	printf("romtool %s -- ", ROMTOOL_VERSION);
	printf("Copyright (C) 2023 Stefan Reinauer.\n\n");
}

static void print_usage(const char *name)
{
	printf("Usage: %s [-vh?] <filename>\n", name);
	printf("\n"
	       "   -o | --output <filename>              output filename\n"
	       "   -D | --device <filename>              path to driver image\n"
	       "   -F | --filesystem <filename>          path to a filesystem, goes into the\n"
	       "                                         next slot (1 to %d)\n"
	       "   -T | --dostype <val>                  DosType (eg. 0x43443031), required with -F\n"
	       "   -S | --slot <n>                       put the next filesystem into slot n\n"
	       "   -s | --skip                           skip a filesystem slot\n"
	       "   -r | --resize [32|64|384]             resize rom image to 32kB, 64kB or 384kB\n"
	       "   -v | --version:                       print the version\n"
	       "   -h | --help:                          print this help\n\n",
	       ROM_TOC_FS_SLOTS);
}

int main(int argc, char *argv[])
{
	char *output_filename = NULL,
	     *device_filename = NULL,
	     *fs_filename[ROM_TOC_FS_SLOTS + 1] = { NULL };
	uint32_t fs_dostype[ROM_TOC_FS_SLOTS + 1] = { 0 };

	/* next_slot is the slot the next -F fills, last_slot the last one filled */
	unsigned int next_slot = 1, last_slot = 0, i;
	int changed = 0;
	unsigned long n;
	uint32_t newsize = 0;
	struct toc toc;
	struct file rom = {NULL,0},
		    device = {NULL,0},
		    filesystem[ROM_TOC_FS_SLOTS + 1] = { {NULL,0} };

	int opt, option_index = 0;
	static const struct option long_options[] = {
		{"output", 1, NULL, 'o'},
		{"device", 1, NULL, 'D'},
		{"filesystem", 1, NULL, 'F'},
		{"dostype", 1, NULL, 'T'},
		{"slot", 1, NULL, 'S'},
		{"skip", 0, NULL, 's'},
		{"resize", 1, NULL, 'r'},
		{"version", 0, NULL, 'v'},
		{"help", 0, NULL, 'h'},
		{0, 0, 0, 0}
	};

	while ((opt = getopt_long(argc, argv, "o:D:F:T:S:sr:vh?",
					long_options, &option_index)) != EOF) {
		switch (opt) {
		case 'o':
			output_filename = strdup(optarg);
			break;
		case 'D':
			device_filename = strdup(optarg);
			break;
		case 'F':
			if (next_slot > ROM_TOC_FS_SLOTS) {
				printf("Only %d filesystems supported\n",
				       ROM_TOC_FS_SLOTS);
				exit(EXIT_FAILURE);
			}
			if (fs_filename[next_slot]) {
				printf("Filesystem slot %u given twice\n",
				       next_slot);
				exit(EXIT_FAILURE);
			}
			fs_filename[next_slot] = strdup(optarg);
			last_slot = next_slot++;
			break;
		case 'T':
			if (last_slot == 0) {
				printf("Specify filesystem before DosType.\n");
				exit(EXIT_FAILURE);
			}
			fs_dostype[last_slot] = strtoul(optarg, NULL, 16);
			break;
		case 'S':
			n = strtoul(optarg, NULL, 0);
			if (n < 1 || n > ROM_TOC_FS_SLOTS) {
				printf("Option --slot takes 1 to %d.\n",
				       ROM_TOC_FS_SLOTS);
				exit(EXIT_FAILURE);
			}
			next_slot = n;
			break;
		case 's':
			if (++next_slot > ROM_TOC_FS_SLOTS) {
				printf("Only %d filesystems supported\n",
				       ROM_TOC_FS_SLOTS);
				exit(EXIT_FAILURE);
			}
			break;
		case 'r':
			newsize = strtoul(optarg, NULL, 0);
			if (!valid_rom_size((size_t)newsize * 1024)) {
				printf("Option --resize only supports 32, 64 and 384.\n");
				exit(EXIT_FAILURE);
			}
			break;
		case 'v':
			print_version();
			exit(EXIT_SUCCESS);
			break;
		case 'h':
		case '?':
		default:
			print_usage(argv[0]);
			exit(EXIT_SUCCESS);
			break;

		}
	}

	if (optind + 1 != argc) {
		fprintf(stderr, "You need to specify a file.\n\n");
		fprintf(stderr, "run '%s -h' for usage\n", argv[0]);
		exit(EXIT_FAILURE);
	}

	for (i = 1; i <= ROM_TOC_FS_SLOTS; i++) {
		if (fs_filename[i] && fs_dostype[i] == 0) {
			fprintf(stderr, "Error: no DosType (-T) given for %s.\n"
				"The driver loads filesystems on demand, keyed by"
				" DosType; a slot\nwithout one would never be"
				" loaded.\n", fs_filename[i]);
			exit(EXIT_FAILURE);
		}
	}

	char *filename = argv[optind];
	if (!output_filename)
		output_filename = filename;

	rom = memorize_file(filename);

	if (!valid_rom_size(rom.len)) {
		printf("ROM file needs to be 32k, 64k or 384k in size\n");
		exit(EXIT_FAILURE);
	}

	if (newsize || device_filename || last_slot) {
		if (read_toc(&rom, rom.len, &toc)) {
			printf("%s has no valid ROM TOC.\n", filename);
			exit(EXIT_FAILURE);
		}
	}

	if (newsize) {
		size_t oldlen = rom.len;
		if (resize(&rom, &toc, newsize))
			exit(EXIT_FAILURE);
		if (rom.len != oldlen)
			changed = 1;
	}

	// TODO implement file removal

	if (device_filename) {
		device = memorize_file(device_filename);
		if (check_insertable(device_filename, &device))
			exit(EXIT_FAILURE);
		if (replace_file(&rom, &toc, 0, &device, 0))
			exit(EXIT_FAILURE);
		changed = 1;
	}

	for (i = 1; i <= ROM_TOC_FS_SLOTS; i++) {
		if (!fs_filename[i])
			continue;
		filesystem[i] = memorize_file(fs_filename[i]);
		if (check_insertable(fs_filename[i], &filesystem[i]))
			exit(EXIT_FAILURE);
		if (replace_file(&rom, &toc, i, &filesystem[i], fs_dostype[i]))
			exit(EXIT_FAILURE);
		changed = 1;
	}

	inventory(output_filename, &rom);

	if (changed) {
		if (check_shadow_signature(&rom))
			exit(EXIT_FAILURE);
		write_file(output_filename, rom);
	}

	for (i = 1; i <= ROM_TOC_FS_SLOTS; i++)
		free(filesystem[i].addr);
	free(device.addr);
	free(rom.addr);

	return 0;
}
