/*	$NetBSD: siopvar.h,v 1.29 2022/04/07 19:33:37 andvar Exp $	*/

/*
 * Copyright (c) 1990 The Regents of the University of California.
 * All rights reserved.
 *
 * This code is derived from software contributed to Berkeley by
 * Van Jacobson of Lawrence Berkeley Laboratory.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the University nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 *
 *	@(#)siopvar.h	7.1 (Berkeley) 5/8/90
 */
#ifndef _SIOPVAR_H_
#define _SIOPVAR_H_

/*
 * The largest single request will be MAXPHYS bytes which will require
 * at most MAXPHYS/PAGE_SIZE+1 chain elements to describe, i.e. if none of
 * the buffer pages are physically contiguous (MAXPHYS/PAGE_SIZE) and the
 * buffer is not page aligned (+1).
 */
#define	DMAMAXIO	(MAXPHYS/PAGE_SIZE+1)
/*
 * XXX: This should be much smaller for AmigaOS. It's currently 128, which
 *      would be 127MB + 1 for unaligned data. Probably doesn't need to be
 *      that large. Max segment size (AMIGA_MAX_TRANSFER) can be bumped from
 *      1MB to ?32MB? in which case we would need very few segments here.
 */

/*
 * Data Structure for SCRIPTS program
 */
struct siop_ds {
	long	scsi_addr;		/* SCSI ID & sync */
	long	idlen;			/* Identify message */
	char	*idbuf;
	long	cmdlen;			/* SCSI command */
	char	*cmdbuf;
	long	stslen;			/* Status */
	char	*stsbuf;
	long	msglen;			/* Message */
	char	*msgbuf;
	long	msginlen;		/* Message in */
	char	*msginbuf;
	long	extmsglen;		/* Extended message in */
	char	*extmsgbuf;
	long	synmsglen;		/* Sync transfer request */
	char	*synmsgbuf;
	struct {
		unsigned long datalen;
		char *databuf;
	} chain[DMAMAXIO];
} __attribute__((aligned(4)));

/*
 * ACB. Holds additional information for each SCSI command Comments: We
 * need a separate scsi command block because we may need to overwrite it
 * with a request sense command.  Basically, we refrain from fiddling with
 * the scsi_xfer struct (except do the expected updating of return values).
 * We'll generally update: xs->{flags,resid,error,sense,status} and
 * occasionally xs->retries.
 */
struct siop_acb {
	TAILQ_ENTRY(siop_acb) chain;
	struct scsipi_xfer *xs;	/* SCSI xfer ctrl block from above */
	int		flags;	/* Status */
#define ACB_FREE	0x00
#define ACB_ACTIVE	0x01
#define ACB_DONE	0x04
	struct scsipi_generic cmd;  /* SCSI command block */
	struct siop_ds ds;
	void	*iob_buf;
	u_long	iob_curbuf;
	u_long	iob_len, iob_curlen;
	u_long	iob_dmaflags;	/* CachePreDMA() flags, reused for CachePostDMA() */
	u_char	msgout[6];
	u_char	msg[6];
	u_char	stat[1];
	u_char	status;
	u_char	dummy[2];
	int	 clen;
	char	*daddr;		/* Saved data pointer */
	int	 dleft;		/* Residue */
};

#ifdef PORT_AMIGA
/*
 * The NCR SCRIPTS programs use fixed byte offsets into siop_ds, and DSA
 * points directly at the embedded instance in siop_acb.
 */
_Static_assert(__alignof__(struct siop_ds) >= 4,
    "siop_ds must be longword-aligned");
_Static_assert(__builtin_offsetof(struct siop_ds, scsi_addr) == 0,
    "siop_ds device descriptor offset changed");
_Static_assert(__builtin_offsetof(struct siop_ds, idlen) == 4,
    "siop_ds message-out descriptor offset changed");
_Static_assert(__builtin_offsetof(struct siop_ds, cmdlen) == 12,
    "siop_ds command descriptor offset changed");
_Static_assert(__builtin_offsetof(struct siop_ds, stslen) == 20,
    "siop_ds status descriptor offset changed");
_Static_assert(__builtin_offsetof(struct siop_ds, msglen) == 28,
    "siop_ds message descriptor offset changed");
_Static_assert(__builtin_offsetof(struct siop_ds, msginlen) == 36,
    "siop_ds message-in descriptor offset changed");
_Static_assert(__builtin_offsetof(struct siop_ds, extmsglen) == 44,
    "siop_ds extended-message descriptor offset changed");
_Static_assert(__builtin_offsetof(struct siop_ds, synmsglen) == 52,
    "siop_ds negotiation descriptor offset changed");
_Static_assert(__builtin_offsetof(struct siop_ds, chain) == 60,
    "siop_ds data-chain offset changed");
_Static_assert(sizeof(((struct siop_ds *)0)->chain[0]) == 8,
    "siop_ds data-chain element size changed");
_Static_assert((__builtin_offsetof(struct siop_acb, ds) & 3) == 0,
    "siop_acb.ds must be longword-aligned");
_Static_assert((sizeof(struct siop_acb) & 3) == 0,
    "siop_acb array stride must preserve DSA alignment");
#endif

/*
 * Some info about each (possible) target on the SCSI bus.  This should
 * probably have been a "per target+lunit" structure, but we'll leave it at
 * this for now.  Is there a way to reliably hook it up to sc->fordriver??
 */
struct siop_tinfo {
	int	cmds;		/* #commands processed */
	int	dconns;		/* #disconnects */
	int	touts;		/* #timeouts */
	int	perrs;		/* #parity errors */
	ushort	lubusy;		/* What local units/subr. are busy? */
	u_char  flags;
	u_char  period;		/* Period suggestion */
	u_char  offset;		/* Offset suggestion */
} __attribute__((aligned(4)));

struct	siop_softc {
	device_t sc_dev;
#ifndef PORT_AMIGA
	struct	isr sc_isr;
	void	*sc_siop_si;
#endif

	u_char	sc_istat;
	u_char	sc_dstat;
	u_char	sc_sstat0;
	u_char	sc_sstat1;
#if defined(ARCH_720) || defined(ARCH_770)
	u_short	sc_sist;
#endif
	u_long	sc_intcode;
	struct	scsipi_adapter sc_adapter;
	struct	scsipi_channel sc_channel;
	u_long	sc_scriptspa;		/* physical address of scripts */
	siop_regmap_p	sc_siopp;	/* the SIOP */
	u_long	sc_active;		/* number of active I/O's */

	/* Lists of command blocks */
	TAILQ_HEAD(acb_list, siop_acb) free_list,
				       ready_list,
				       nexus_list;

	struct siop_acb *sc_nexus;	/* current command */
#define SIOP_NACB 16
	struct siop_acb *sc_acb;	/* the real command blocks */
#if defined(ARCH_710)
#define MAX_TARGETS 8
#else
#define MAX_TARGETS 16
#endif
	struct siop_tinfo sc_tinfo[MAX_TARGETS];

	u_short	sc_clock_freq;
	u_char	sc_dcntl;
#if defined(ARCH_710)
	u_char	sc_ctest7;
#else
	u_char	sc_ctest0;
	u_char	sc_ctest3;
#endif
#if defined(ARCH_770)
#define MAX_SCF_ENTRIES 6
#else
#define MAX_SCF_ENTRIES 4
#endif
	u_short	sc_tcp[MAX_SCF_ENTRIES];
	u_char	sc_flags;
	u_char	sc_dien;
	u_char	sc_minsync;
#if defined(ARCH_710)
	u_char	sc_sien;
#else
	u_short	sc_sien;
#endif
#ifdef PORT_AMIGA
	u_char  sc_nosync;              /* no synchronous SCSI (bit / target) */
	u_char  sc_nodisconnect;        /* no disconnect SCSI (bit / target) */
#endif
	/* sync config, one for each target */
	struct syncpar {
		u_char state;
		u_char sxfer;
#if defined(ARCH_710)
		u_char sbcl;
#else
		u_char scntl3;
#endif
	} sc_sync[MAX_TARGETS];
};

/* sc_flags */
#define	SIOP_INTSOFF	0x80	/* Interrupts turned off */
#define	SIOP_INTDEFER	0x40	/* Level 6 interrupt has been deferred */
#define SIOP_FORCE_NARROW 0x20	/* board policy disables wide SCSI */
#define SIOP_FORCE_NON_ULTRA 0x10 /* board policy disables ultra timings */
#define SIOP_INTERNAL_SCRIPTS 0x02 /* 53C770 internal SCRIPTS RAM active */
#define SIOP_SCRIPTS_WINDOW 0x08 /* scripts in a 4 KB aligned block we own */
#define	SIOP_ALIVE	0x01	/* controller initialized */
#define SIOP_SELECTED	0x04	/* bus is in selected state. Needed for
				   correct abort procedure. */

/* negotiation states */
#define NEG_WIDE	0	/* Negotiate wide transfers */
#define	NEG_WAITW	1	/* Waiting for wide negotiation response */
#define NEG_SYNC	2	/* Negotiate synch transfers */
#define	NEG_WAITS	3	/* Waiting for synch negoation response */
#define NEG_DONE	4	/* Wide and/or sync negotiation done */

#define	MSG_CMD_COMPLETE	0x00
#define MSG_EXT_MESSAGE		0x01
#define	MSG_SAVE_DATA_PTR	0x02
#define	MSG_RESTORE_PTR		0x03
#define	MSG_DISCONNECT		0x04
#define	MSG_INIT_DETECT_ERROR	0x05
#define	MSG_ABORT		0x06
#define	MSG_REJECT		0x07
#define	MSG_NOOP		0x08
#define	MSG_PARITY_ERROR	0x09
#define	MSG_BUS_DEVICE_RESET	0x0C
#define	MSG_IDENTIFY		0x80
#define	MSG_IDENTIFY_DR		0xc0	/* (disconnect/reconnect allowed) */
#define	MSG_SYNC_REQ		0x01
#define	MSG_WIDE_REQ		0x03

#define	STS_CHECKCOND	0x02	/* Check Condition (ie., read sense) */
#define	STS_CONDMET	0x04	/* Condition Met (ie., search worked) */
#define	STS_BUSY	0x08
#define	STS_INTERMED	0x10	/* Intermediate status sent */
#define	STS_EXT		0x80	/* Extended status valid */

#if defined(ARCH_720) || defined(ARCH_770)
void siopng_minphys(struct buf *bp);
void siopng_scsipi_request(struct scsipi_channel *,
			scsipi_adapter_req_t, void *);
int siopnginitialize(struct siop_softc *);
void siopngintr(struct siop_softc *);
void siopng_dump_registers(struct siop_softc *);
#ifdef DEBUG
void siopng_dump(struct siop_softc *);
#endif

#else

void siop_minphys(struct buf *bp);
void siop_scsipi_request(struct scsipi_channel *,
			scsipi_adapter_req_t, void *);
int siopinitialize(struct siop_softc *);
void siopintr(struct siop_softc *);
void siop_dump_registers(struct siop_softc *);
#ifdef DEBUG
void siop_dump(struct siop_softc *);
#endif
#endif
void siopshutdown(struct scsipi_channel *chan);
void siopngshutdown(struct scsipi_channel *chan);


#endif /* _SIOPVAR_H */
