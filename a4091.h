//
// Copyright 2022-2025 Stefan Reinauer & Chris Hooper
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

#ifndef __A4091_H
#define __A4091_H

#define A4091_OFFSET_AUTOCONFIG 0x00000000
#define A4091_OFFSET_ROM        0x00000000
#define A4091_OFFSET_REGISTERS  0x00800000
#define A4091_OFFSET_QUICKINT   0x00880003
#define A4091_OFFSET_SWITCHES   0x008c0003

#define A4000T_SCSI_BASE        0x00dd0000
#define A4000T_OFFSET_REGISTERS 0x00000040
#define A4000T_OFFSET_SWITCHES  0x00003000

#define A4000T770_SCSI_BASE        0x00dd0000
#define A4000T770_OFFSET_REGISTERS 0x00000000
#define A4000T770_OFFSET_SWITCHES  0x00003000

#define ZORRO_MFG_COMMODORE 0x0202
#define ZORRO_PROD_A4091    0x0054

#define ZORRO_MFG_A409X     0xC0DE
#define ZORRO_MFG_A4092     ZORRO_MFG_A409X
#define ZORRO_MFG_A4770     ZORRO_MFG_A409X
#define ZORRO_PROD_A4092    0x0001
#define ZORRO_PROD_A4770    0x0002

#define ZORRO_IS_LEGACY_A409X_ID(mfg, prod) \
    (((mfg) == ZORRO_MFG_COMMODORE) && ((prod) == ZORRO_PROD_A4091))

#define ZORRO_IS_A4092_ID(mfg, prod) \
    (((mfg) == ZORRO_MFG_A4092) && ((prod) == ZORRO_PROD_A4092))

#define ZORRO_IS_A4770_ID(mfg, prod) \
    (((mfg) == ZORRO_MFG_A4770) && ((prod) == ZORRO_PROD_A4770))

#if defined(DRIVER_A4092)
# define ZORRO_MFG_ID  ZORRO_MFG_A4092
# define ZORRO_PROD_ID ZORRO_PROD_A4092
#elif defined(DRIVER_A4770)
# define ZORRO_MFG_ID  ZORRO_MFG_A4770
# define ZORRO_PROD_ID ZORRO_PROD_A4770
#else
# define ZORRO_MFG_ID  ZORRO_MFG_COMMODORE
# define ZORRO_PROD_ID ZORRO_PROD_A4091
#endif

#define A4091_INTPRI 30
#define A4091_IRQ    3

/* A4770 53C770 SCLK input in MHz, before any doubling */
#ifndef A4770_SCLK_MHZ
# define A4770_SCLK_MHZ 40
#endif

#if defined(DRIVER_A4091) || defined(DRIVER_A4092) || defined(DRIVER_A4770)
# define HW_OFFSET_REGISTERS     A4091_OFFSET_REGISTERS
# define HW_OFFSET_SWITCHES      A4091_OFFSET_SWITCHES
# if defined(DRIVER_A4770)
#  define HW_SCLK_CLOCK_FREQ     A4770_SCLK_MHZ
# else
#  define HW_SCLK_CLOCK_FREQ     50     /* SCSI clock input = 50 MHz */
# endif
# define HW_IS_ZORRO3            1
#elif defined(DRIVER_A4000T)
# define HW_SCSI_BASE            A4000T_SCSI_BASE
# define HW_OFFSET_REGISTERS     A4000T_OFFSET_REGISTERS
# define HW_OFFSET_SWITCHES      A4000T_OFFSET_SWITCHES
# define HW_SCLK_CLOCK_FREQ      50     /* SCSI clock input = 50 MHz */
# define HW_IS_ZORRO3            0
#elif defined(DRIVER_A4000T770)
# define HW_SCSI_BASE            A4000T770_SCSI_BASE
# define HW_OFFSET_REGISTERS     A4000T770_OFFSET_REGISTERS
# define HW_OFFSET_SWITCHES      A4000T770_OFFSET_SWITCHES
# define HW_SCLK_CLOCK_FREQ      40     /* 53C770 SCLK input before doubling */
# define HW_IS_ZORRO3            0
/*
 * 53C770 SCRIPTS placement. The SCRIPTS run from the chip's internal RAM
 * unless NCR53C770_NO_SCRIPTS_RAM is defined; SCRIPTS_IN_MAINBOARD_RAM puts
 * the host copy into A3000/A4000 mainboard Fast RAM (experimental).
 */
//# define NCR53C770_NO_SCRIPTS_RAM 1
//# define SCRIPTS_IN_MAINBOARD_RAM 1
#endif

#endif /* __A4091_H */
