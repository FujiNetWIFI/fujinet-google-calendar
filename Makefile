PRODUCT = gcal
PLATFORMS += adam
PLATFORMS += apple2enh
PLATFORMS += atari
PLATFORMS += coco
PLATFORMS += msdos
PLATFORMS += nes
PLATFORMS += h89-cpm
PLATFORMS += zxspectrum
PLATFORMS += osic1p

# This list is the backends that exist in src/, not the platforms mekkogx can
# target. SRC_DIRS globs src/%PLATFORM% with $(wildcard), so a platform with no
# directory does not fail the glob -- it compiles the portable core alone and
# dies at the link with every plat_*/ui_* symbol unresolved. Three entries
# inherited from the template did exactly that and have been dropped:
#
#   apple2   the unenhanced machine. src/apple2enh/ is not a backend it could
#            share: screen.c drives 80STORE/HISCR and the alternate character
#            set, and the chip column is MouseText. See the README.
#   c64      PLATFORM_COMBOS expands it to src/commodore/, which does not exist
#   msxrom   likewise src/msx/
#
# Add the entry back in the same commit that adds the directory, so that
# `make` and `make release`, which build every name here, stay green.

# adam_cpm is deliberately absent. PLATFORM_COMBOS below expands it to src/adam/
# as well as src/adam_cpm/, so listing it would compile this backend's EOS and
# SmartKeys calls into a CP/M binary that links neither library. The combo stays
# because it is also what points fnlib.py at the adam archive.

# You can run 'make <platform>' to build for a specific platform,
# or 'make <platform>/<target>' for a platform-specific target.
# Example shortcuts:
#   make coco        → build for coco
#   make apple2enh/disk → build the 'disk' target for apple2enh

# SRC_DIRS may use the literal %PLATFORM% token.
# It expands to the chosen PLATFORM plus any of its combos.
SRC_DIRS = src src/%PLATFORM%

# FUJINET_LIB can be
# - a version number such as 4.7.6
# - a directory which contains the libs for each platform
# - a zip file with an archived fujinet-lib
# - a URL to a git repo
# - empty which will use whatever is the latest
# - undefined, no fujinet-lib will be used
FUJINET_LIB =

# The Adam runs at 32x24 on the TMS9918A's GRAPHICS II page, and the SmartKeys
# band owns the bottom three rows -- so the screen is 32 wide like the CoCo's
# and 21 rows tall, which is five more than the CoCo has and the most this
# program has ever had.
#
# LIST_ROWS 14 is rows 4-17; 18-19 are the panel that spells the selection out
# and 20 is the status row. MAX_EVENTS is left at the portable default of 64,
# which no other 32-column build can afford: this target links at $0000 in
# all-RAM mode and the ceiling is the boot block at $C800, so 51K of address
# space against the CoCo's 27K. The compose form's ~4.5K of code spent the
# old 3.8K of headroom and then some, so the form and picker overlays ride
# the detail buffer here too (see gcal.h), DET_ROWS comes down to 40 -- at
# 32 columns still two and a half detail pages -- and GC_RXBUF and LINE_CAP
# take the CoCo's cheap trades. Check __BSS_END_tail in r2r/adam/gcal.map
# against $C800 if you raise anything here.
#
# TITLE_LEN is 40 rather than the 23 the list column shows, for the same reason
# as on the CoCo: the panel is two rows of 32, and "09:00-10:00  " leaves 51 of
# those for the title.
CFLAGS_EXTRA_ADAM  = -DBUILD_ADAM -Os
CFLAGS_EXTRA_ADAM += -DLIST_ROWS=14 -DPICK_ROWS=12 -DDET_WIN=16
CFLAGS_EXTRA_ADAM += -DDET_COLS=32 -DDET_ROWS=40 -DTITLE_LEN=40
CFLAGS_EXTRA_ADAM += -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY
CFLAGS_EXTRA_ADAM += -DGC_RXBUF=256 -DLINE_CAP=100

# fujinet-lib has no fn_clock for this bus at all -- not clock_get_time, which
# the CoCo does have, and not clock_get_tz, which it does not. src/adam/
# clock_adam.c supplies the first by asking the Fuji device directly; there is
# no equivalent for the second, so the settings screen shows the clock's own
# reading instead. See src/clock.c and src/adam/ui.c.
CFLAGS_EXTRA_ADAM += -DGC_NO_CLOCK_TZ

CFLAGS_EXTRA_ADAM += $(ADAM_SHOT_FLAGS)

# -m keeps the map file, which is the only way to see how close the link is to
# the $C800 boot block. z88dk writes it next to the executable.
LDFLAGS_EXTRA_ADAM = -m

# The Atari build reserves the top of memory for a 1K-aligned player/missile
# graphics buffer (see src/atari/pmg.c). 1056 rather than a round 1024: the
# region runs up to MEMTOP ($BC20), so $420 of reserve puts its floor at
# exactly $B800 -- the 1K boundary the buffer needs, with the buffer ending
# $20 under MEMTOP. It used to be a lazy 2048, which guaranteed an aligned
# 1K block anywhere but wasted 992 bytes; the compose form is what made
# those bytes worth taking back. pmg.c reads APPMHI rather than assuming a
# size, so it lands on $B800 either way.
#
# __STACKSIZE__ trims cc65's default 2K C stack to 1K. The call graph here
# is shallow -- blocking screens on the call stack, small locals, statics
# for everything big -- and the deepest path (view loop -> compose ->
# save -> fujinet-lib) does not approach 1K of parameter stack.
#
# Both have to go through -Wl: cl65 forwards a bare -D to the *compiler*,
# which never runs on a link-only invocation, so the flag would be silently
# dropped and no memory would actually be reserved.
LDFLAGS_EXTRA_ATARI  = -Wl -D,__RESERVED_MEMORY__=1056
LDFLAGS_EXTRA_ATARI += -Wl -D,__STACKSIZE__=1024
LDFLAGS_EXTRA_ATARI += --mapfile r2r/atari/gcal.map

# This is the tightest build of the five -- CODE, RODATA, DATA and BSS run
# contiguously from $2000 and the whole lot has to stay under the ceiling
# the linker derives ($B400 with the reserve and stack above) -- and the
# compose form costs ~5K of 6502 code, so it pays its way from every purse
# at once:
#
#   GC_FORM_OVERLAY   the form buffer on top of gc_det -- never alive
#                     together; see gcal.h
#   GC_CALS_OVERLAY   the picker's list behind it in the same RAM -- only
#                     alive inside do_pick()
#   MAX_EVENTS=48     ~910 bytes; the agenda then asks ?count=48
#   DET_ROWS=40       ~330 bytes; very long descriptions truncate sooner
#   GC_RXBUF=256      the CoCo's receive-buffer trade: costs round trips
#
# Keep the shape knobs in step with the default hosttest shape in
# tests/Makefile, and check the BSS line in r2r/atari/gcal.map after
# moving any of them.
CFLAGS_EXTRA_ATARI  = -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY
CFLAGS_EXTRA_ATARI += -DMAX_EVENTS=48 -DDET_ROWS=40 -DGC_RXBUF=256
CFLAGS_EXTRA_ATARI += -DLINE_CAP=100

# tools/atari-shot.sh appends -DGC_FAKE_DATA / -DGC_FAKE_KEYS through here --
# this variable now carries the knobs above and a command-line assignment
# would replace the lot.
CFLAGS_EXTRA_ATARI += $(ATARI_SHOT_FLAGS)

# The Apple II runs at 80 columns, so it overrides the core's fixed widths:
# more title in the list column, a wider and correspondingly shorter detail
# buffer, and paragraph reflow, without which a description the adapter wrapped
# at 38 arrives as a ragged column down the left half of the screen.
# DET_LINE_CAP is the reflow accumulator -- it holds a rejoined paragraph now,
# not one wire line. Keep these in step with CFLAGS80 in tests/Makefile.
CFLAGS_EXTRA_APPLE2ENH  = -DTITLE_LEN=50 -DDET_COLS=78 -DDET_ROWS=32
CFLAGS_EXTRA_APPLE2ENH += -DDET_LINE_CAP=512 -DDET_REFLOW -DLIST_ROWS=18

# The picker window. It used to be 14 in src/apple2enh/ui.c and 12 in main.c,
# which is a scroll that advances a row early -- latent only because CAL_MAX is
# 10. PICK_ROWS now lives in gcal.h so there is one number, not two.
CFLAGS_EXTRA_APPLE2ENH += -DPICK_ROWS=14

# The category column off the wire, which needs somewhere to be shown and
# 960 bytes to be kept. The Atari has neither.
CFLAGS_EXTRA_APPLE2ENH += -DGC_KEEP_CAT

# The compose form's field capacities, widened because the 62-column field
# windows can show what they store and the map says the RAM is there.
CFLAGS_EXTRA_APPLE2ENH += -DFRM_LOC_MAX=50 -DFRM_DESC_MAX=160

# The enhanced //e is a 65C02 and cc65 generates smaller code for one, but
# cc65.mk appends its own --cpu 6502 *after* CFLAGS_EXTRA and the last --cpu
# wins, so asking for 65c02 here would be a flag that quietly does nothing.
# Making it work means a change to the shared mekkogx template, and the map
# file says there is no need: 6K spare with the ceiling below.

# apple2enh.cfg presumes RAM ends at $9600, which leaves room for ProDOS file
# buffers this client never opens -- fujinet-lib talks SmartPort directly, and
# nothing here touches the filesystem. $BF00 is the ProDOS global page, so
# that is the real ceiling, and the 10.5K between the two is what the wider
# screen's buffers are paid for out of.
LDFLAGS_EXTRA_APPLE2ENH  = -Wl -D,__HIMEM__=0xBF00
LDFLAGS_EXTRA_APPLE2ENH += --mapfile r2r/apple2enh/gcal.map

# The CoCo 1/2 runs at 32x16 on the VDG's semigraphics page, which is the
# narrowest and shortest screen this client has -- and one of the few that can
# show an event's real Google color. The CoCo 3 build is a second binary from
# the same source at 80x24 on the GIME, where the color is an attribute rather
# than a semigraphics cell; its knobs are in the MAKE_COCO3 branch below.
#
# LIST_ROWS 11 is rows 2-12; rows 13-14 are the panel that spells the selection
# out, which earns its keep harder here than on the Atari because the list's
# title column is 23 columns rather than 30.
#
# The RAM knobs below all came down a notch when the compose form arrived --
# it costs ~4K of 6809 code and this is a 28K machine that was down to its
# last kilobyte and a half. Check r2r/coco/gcal.map against the $7F00
# ceiling if you move any of them. MAX_EVENTS 24 is still two DAY screens
# and what ?count= asks the adapter for; DET_ROWS 22 is just under two
# detail pages, and cannot go below 22 -- the picker's list is overlaid on
# the buffer it sizes (see GC_CALS_OVERLAY in gcal.h) and needs 720 of its
# bytes. TITLE_LEN 36 shows 35 title characters in the two-row panel where
# 40 showed 39 ("09:00-10:00  " takes 13 of the panel's 64). GC_RXBUF 128
# only costs round trips -- every reader drains through split_lines(),
# which is indifferent to chunk boundaries.
#
# The CoCo 3 is a second binary rather than a runtime branch inside this one.
# The two machines never share a screen -- a 1/2 is always the VDG's 32x16 and a
# 3 is always the GIME's 80x24 -- so a combined image would carry two backends,
# two marks and two layouts through a ceiling the 1/2 has no room in.
#
# The 80-column layout is the MS-DOS backend's, not this one widened:
# src/coco/views3.c and ui3.c are that backend's painters, which name attribute
# roles rather than an inverse flag. The knobs below are its 80-column arm.
#
# They do not come down the way the 1/2's did for the compose form, because the
# objects that scale with the width are not in the 6809's 64K at all: the
# wrapped detail text and the event titles live in the second bank, see
# src/coco/far.c. The overlays below are still set, but they borrow gc_scratch
# rather than the gc_det this build does not have -- see the note in src/gcal.h.
#
ifeq ($(MAKE_COCO3),COCO3)

CFLAGS_EXTRA_COCO  = -DCOCO3
CFLAGS_EXTRA_COCO += -DLIST_ROWS=18 -DPICK_ROWS=14 -DDET_WIN=20
CFLAGS_EXTRA_COCO += -DDET_COLS=78 -DDET_ROWS=32
CFLAGS_EXTRA_COCO += -DMAX_EVENTS=24 -DTITLE_LEN=40
CFLAGS_EXTRA_COCO += -DGC_RXBUF=96 -DLINE_CAP=96
CFLAGS_EXTRA_COCO += -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY

# The compose form is GCALED3.BIN, a second program -- see src/coco/chain.c.
# GC_CHAIN_EDIT builds the client that hands over to it; MAKE_EDITOR builds the
# editor from the same tree, which is why the two defines are exclusive: the
# editor wants the real form and its own main(), the client wants neither.
ifeq ($(MAKE_EDITOR),1)
CFLAGS_EXTRA_COCO += -DGC_EDITOR
else
CFLAGS_EXTRA_COCO += -DGC_CHAIN_EDIT
endif

else

CFLAGS_EXTRA_COCO  = -DLIST_ROWS=11 -DPICK_ROWS=10 -DDET_WIN=12
CFLAGS_EXTRA_COCO += -DDET_COLS=32 -DDET_ROWS=22
CFLAGS_EXTRA_COCO += -DMAX_EVENTS=24 -DTITLE_LEN=36
CFLAGS_EXTRA_COCO += -DGC_RXBUF=96

# The compose form's buffer and the picker's list both ride on top of the
# detail rows (see gcal.h) -- the 27K ceiling had no room for the form's
# code, let alone more statics, so every borrowable buffer is borrowed and
# LINE_CAP comes down to what a width-80 line can actually need. Keep in
# step with CFLAGS32 in tests/Makefile.
CFLAGS_EXTRA_COCO += -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY -DLINE_CAP=96

endif

# fujinet-lib declares clock_get_tz for every platform but only builds it for
# some: the CoCo archive carries fn_clock/clock_get_time.o and nothing else, so
# calling it is an undefined symbol at link. See src/clock.c and src/coco/ui.c.
CFLAGS_EXTRA_COCO += -DGC_NO_CLOCK_TZ

CFLAGS_EXTRA_COCO += -fomit-frame-pointer

# CMOC declares the string and memory functions in <cmoc.h> and ships no
# <string.h> at all. src/coco/include/ holds a shim so the portable half can go
# on including it the way ordinary C89 does; the directory has no .c files, so
# the source glob steps over it.
CFLAGS_EXTRA_COCO += -Isrc/coco/include

# tools/coco-shot.sh appends -DGC_FAKE_DATA / -DGC_FAKE_KEYS through here. It
# cannot set CFLAGS_EXTRA_COCO on the command line the way tools/atari-shot.sh
# does, because on this platform that variable carries every screen-shape knob
# above and a command-line assignment would replace the lot.
CFLAGS_EXTRA_COCO += $(COCO_SHOT_FLAGS)

# With Disk BASIC present a BASIC program lives at $0E00, so the one thing the
# org must not do is collide with the AUTOEXEC that is running LOADM. $0E80
# leaves that program 128 bytes -- it is one line, about 25 tokenised bytes,
# with no variables. The org was $1000 until the compose form needed the
# difference.
#
# Other CoCo clients in this family (fujinet-news, fujinet-config) org at $0E00
# and pay for it with a second-stage loader that pokes BASIC's direct-mode
# buffer and jumps into RUNM. That trick is ROM-version sensitive -- it gives
# ?UL ERROR on stock Disk BASIC 1.1 -- and 256 bytes is a cheaper price than a
# whole extra binary with its own file-type trap.
#
# The stack is placed explicitly rather than inherited from BASIC. LOADM
# leaves S wherever CLEAR put it, which moves if anyone edits the AUTOEXEC;
# ours does not. It lives at $0D00, growing down toward the text screen at
# $0400-$05FF -- 1.7K of headroom for a program whose call depth never
# nears it. That region is Disk BASIC's buffer/graphics-page space, which
# only matters while LOADM itself is running: by the time EXEC hands over
# and the start code loads S, the disk is done, FujiNet I/O is the
# bit-banger, and BASIC's own 60Hz IRQ pushes wherever S points. Moving
# the stack down is what let --limit rise to $7F00: the whole 768-byte gap
# the stack used to need at the top now holds program instead, and $7F00
# still leaves BASIC a page to come back to after EXEC returns.
#
# --limit is what turns "silently corrupts the top of memory" into a build
# failure, so it goes in from the first link rather than after the first
# mystery. -i keeps the .map, which tools/coco-shot.sh reads its
# breakpoint symbol out of.
LDFLAGS_EXTRA_COCO  = --org=0E80 --limit=7F00 --initial-s=0D00
LDFLAGS_EXTRA_COCO += --no-relocate -i

# `make coco` puts GCAL.BIN on a disk by itself, started by hand with
#
#   LOADM"GCAL":EXEC
#
# `make coco-dist` builds the combined CoCo 1/2 + CoCo 3 disk instead, which
# carries an AUTOEXEC.BAS, a loader as GCAL.BIN, and the two clients as
# GCAL1.BIN and GCAL3.BIN. See the recipe at the foot of this file.
#
# That AUTOEXEC is RUNM"GCAL" -- an HDB-DOS command -- and it has to be RUNM
# rather than LOADM. decb's -t tokenizer does not know LOADM: it matches LOAD
# greedily and leaves the M as text, so the line comes back as LOAD M"GCAL" and
# RUN answers ?SN ERROR. Storing it as ASCII with -a -l does not help either --
# BASIC tokenizes that correctly on the way in and then ?SN ERRORs anyway,
# because Disk BASIC runs an ASCII program out of the disk buffer that LOADM
# itself needs. Disk I/O from an ASCII-loaded program does not work.
#
# The loader itself is the second stage fujinet-news and fujinet-config use --
# poke BASIC's direct-mode buffer and jump into RUNM -- which is what lets one
# disk carry both models. support/coco/loader.c is it.

# The MS-DOS build (Open Watcom wcc, 8086, small model) is the one target
# that does not know its own width until it is running: a PC inherits
# whatever text mode it booted in, 40 columns in modes 0/1, 80 in 2/3, and
# the MDA's mode 7. So the width knobs here size *storage* for the widest
# case and GC_RT_COLS makes the wrap width a runtime variable -- gc_det
# stays 48 rows of 79-byte stride while gc_wrap_cols wraps at 38 or 78.
# Wrapping narrower than the stride is safe; the reverse would be an
# overrun, which is why DET_STRIDE itself stays derived. Rows are still
# compile-time -- every mode this backend runs in is 25 of them, one more
# than the Apple, spent on a two-row detail panel (LIST_ROWS 18 + panel
# rows 22-23), a taller detail window and a month summary with a blank
# above it. Keep the shape knobs in step with CFLAGSDOS in tests/Makefile.
#
# DET_ROWS is 48 rather than the Apple's 32 because the same description
# needs roughly twice the rows when the runtime wrap is 38 -- 48x38 is the
# Atari's capacity, 48x78 is three-plus pages at 80. DET_REFLOW is on
# because it is required at 78 and harmless at 38. GC_KEEP_CAT is stored
# unconditionally (960 bytes, cheap here) and *rendered* only at 80
# columns, where ui_geom() gives it a column. GC_RXBUF is 1024 because
# every network_read is a whole INT F5 / RS-232 round trip.
#
# -os because wcc's default is NO optimisation at all. And wcc cannot carry
# a comma through -D -- everything after one parses as another source file
# (E1139) -- which is why tools/msdos-shot.sh sends scripted keys as
# GC_FAKE_KEYS_STR, a string with no commas in it.
#
# The budget is DGROUP -- one 64K group for all statics plus the stack --
# not address space. The arithmetic: gc_index 64 x 80 = 5,120 with the
# category kept, gc_det 48 x 79 = 3,792, rxbuf 1,024, gc_cals 720, agenda
# and assorted buffers ~1,000; call it 12K of ours plus the Watcom RTL and
# fujinet-lib statics and the 4K stack, comfortably under 20K of the 64K.
# Check DGROUP in r2r/msdos/gcal.map before raising MAX_EVENTS or DET_ROWS,
# and check the -DGC_FAKE_DATA build too -- it links the canned wire data
# alongside the real transport and runs out first.
CFLAGS_EXTRA_MSDOS  = -os -DGC_RT_COLS
CFLAGS_EXTRA_MSDOS += -DTITLE_LEN=50 -DDET_COLS=78 -DDET_ROWS=48
CFLAGS_EXTRA_MSDOS += -DDET_LINE_CAP=512 -DDET_REFLOW -DGC_KEEP_CAT
CFLAGS_EXTRA_MSDOS += -DLIST_ROWS=18 -DPICK_ROWS=14 -DDET_WIN=20
CFLAGS_EXTRA_MSDOS += -DGC_RXBUF=1024

# The compose form's field capacities, widened like the Apple's -- DGROUP
# has the room and the 80-column layout has the columns.
CFLAGS_EXTRA_MSDOS += -DFRM_LOC_MAX=50 -DFRM_DESC_MAX=160

# tools/msdos-shot.sh appends -DGC_FAKE_DATA / -DGC_SHOT / -DGC_FAKE_KEYS_STR
# through here -- this variable carries every screen-shape knob above and a
# command-line assignment would replace the lot.
CFLAGS_EXTRA_MSDOS += $(MSDOS_SHOT_FLAGS)

LDFLAGS_EXTRA_MSDOS  = OPTION map=r2r/msdos/gcal.map
LDFLAGS_EXTRA_MSDOS += OPTION stack=4096

# Build with `defoogi make msdos`: wcc lives only in the defoogi container.
# Leave FUJINET_LIB empty (the default above) rather than pointing it at a
# host checkout -- the container mounts the project directory and nothing
# else, so an absolute host path is invisible inside it, and the empty
# variable makes fnlib.py download the msdos release archive into the
# project's own _cache/ instead.

# ---- NES -------------------------------------------------------------------
# An MMC3 cartridge image (.nes) for the FujiNet NES cartridge, which the NES
# CONFIG boots: 128K PRG, 16K CHR-RAM, 8K WRAM (src/nes/gcal-nes.cfg). The
# screen is 32x30 tiles of text, Google's eleven event colours are sprites,
# and the program is bigger than the 24K the NES can see without switching:
# the fixed 16K and R7's 8K hold everything every screen calls, and each
# screen family and the network take turns in the 8K window at $8000. See
# src/nes/tramp.c for how the core gets there untouched, and the README's
# NES section for how to build and run it.
#
# The shape: 30 usable columns, LIST_ROWS 14 under a two-row header, the tabs
# and a rule, with the two-row panel below. DET_COLS 28 is the body between
# the colour bar and the scroll bar. MAX_EVENTS 48 and the two overlays are the
# Atari's RAM trades -- the whole of the program's data lives in the cart's
# 8K of WRAM -- and DET_ROWS 45 is not a reading length but the START menu's
# save area: the screen it puts back afterwards (scr_save, 1280 bytes) lives
# in the detail buffer, which nothing on a view screen is using. Check
# r2r/nes/gcal.map's BSS against $8000 after raising anything here
# (tools/nes/budget.py does, on every link). Keep in step with CFLAGSNES in
# tests/Makefile.
CFLAGS_EXTRA_NES  = -Os
CFLAGS_EXTRA_NES += -DLIST_ROWS=14 -DPICK_ROWS=14 -DDET_WIN=14
CFLAGS_EXTRA_NES += -DDET_COLS=28 -DDET_ROWS=45 -DTITLE_LEN=40
CFLAGS_EXTRA_NES += -DMAX_EVENTS=48 -DGC_RXBUF=512
CFLAGS_EXTRA_NES += -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY

# The adapter wraps a description at 38 columns and this screen's body is 28,
# so without reflow every second line of prose is a stub. DET_LINE_CAP is the
# paragraph accumulator; 256 rejoins most paragraphs whole, and one longer
# than that only ends a row early.
CFLAGS_EXTRA_NES += -DDET_REFLOW -DDET_LINE_CAP=256

# tools/nes-shot.sh appends -DGC_FAKE_DATA / -DGC_FAKE_KEYS through here.
CFLAGS_EXTRA_NES += $(NES_SHOT_FLAGS)

# fujinet-lib for the NES is fujinet-lib-experimental's add-nes branch, which
# fnlib.py cannot fetch: there is no release archive of it. `make nes-fnlib`
# copies a checkout (FNLIB_EXP, by default the one beside this repo) into
# _cache/, where the defoogi container can see it, and the library itself is
# built from that copy by the same cc65 that links the program.
FNLIB_EXP ?= $(HOME)/Workspace/fujinet-lib-experimental
FNLIB_NES_SRC = $(CACHE_DIR)/fujinet-lib-experimental
FNLIB_NES = build/fnlib-nes

ifeq ($(PLATFORM),nes)
  FUJINET_LIB := __UNDEFINED__
  LIBS += $(FNLIB_NES)/fujinet-nes.lib
endif
EXTRA_INCLUDE_NES += $(FNLIB_NES)/include
LDFLAGS_EXTRA_NES += -C src/nes/gcal-nes.cfg -m r2r/nes/gcal.map
EXECUTABLE_EXTRA_DEPS_NES += src/nes/gcal-nes.cfg $(FNLIB_NES)/fujinet-nes.lib

# Every object includes the library's headers, so the library comes first.
ifeq ($(PLATFORM),nes)
$(patsubst %.c,build/$(PRODUCT)/nes/%.o,$(wildcard src/*.c src/nes/*.c)): | $(FNLIB_NES)/fujinet-nes.lib
endif

$(FNLIB_NES)/fujinet-nes.lib:
	@[ -d $(FNLIB_NES_SRC)/bus/nes ] || { echo "No $(FNLIB_NES_SRC): run 'make nes-fnlib' on the host first" >&2; exit 1; }
	sh tools/nes/mkfnlib.sh $(FNLIB_NES_SRC) $(FNLIB_NES)

.PHONY: nes-fnlib
nes-fnlib:
	rm -rf $(FNLIB_NES_SRC) $(FNLIB_NES)
	mkdir -p $(FNLIB_NES_SRC)
	cp -r $(FNLIB_EXP)/include $(FNLIB_EXP)/common $(FNLIB_EXP)/bus $(FNLIB_NES_SRC)/
	(cd $(FNLIB_EXP) && git rev-parse --short HEAD && git status --porcelain bus/nes common include) > $(FNLIB_NES_SRC)/VERSION

# Where each object lives (gcal-nes.cfg). The core files in an overlay are
# compiled with their entry points renamed, and src/nes/tramp.c defines the
# real names as the doors into the bank -- so not one line of the portable
# core knows it is banked. Everything not named here is CODE/RODATA in the
# fixed bank.
NSOBJ = build/$(PRODUCT)/nes/src
NES_NET_RENAMES = -Dgc_fetch_index=bk_gc_fetch_index -Dgc_fetch_detail=bk_gc_fetch_detail \
                  -Dgc_fetch_cals=bk_gc_fetch_cals -Dgc_save_begin=bk_gc_save_begin \
                  -Dgc_save_end=bk_gc_save_end -Dform_put=bk_form_put
NES_FORM_RENAMES = -Dcompose_new=bk_compose_new -Dcompose_edit=bk_compose_edit

$(NSOBJ)/net.o:                       CFLAGS += --code-name OVL_NET --rodata-name OVL_NET $(NES_NET_RENAMES)
$(NSOBJ)/index.o $(NSOBJ)/detail.o \
  $(NSOBJ)/lines.o $(NSOBJ)/agenda.o: CFLAGS += --code-name OVL_NET --rodata-name OVL_NET
$(NSOBJ)/nes/views.o:                 CFLAGS += --code-name OVL_VIEWS --rodata-name OVL_VIEWS
$(NSOBJ)/nes/grid.o:                  CFLAGS += --code-name OVL_GRID --rodata-name OVL_GRID
$(NSOBJ)/nes/detail_ui.o:             CFLAGS += --code-name OVL_DETAIL --rodata-name OVL_DETAIL
$(NSOBJ)/compose.o:                   CFLAGS += --code-name OVL_FORM --rodata-name OVL_FORM $(NES_FORM_RENAMES)
$(NSOBJ)/form.o $(NSOBJ)/nes/form_ui.o: CFLAGS += --code-name OVL_FORM --rodata-name OVL_FORM
$(NSOBJ)/nes/pickers.o:               CFLAGS += --code-name OVL_PICK --rodata-name OVL_PICK
$(NSOBJ)/nes/screens.o:               CFLAGS += --code-name OVL_BOOT --rodata-name OVL_BOOT
# R7's bank: the rest of the core, and this backend's settings. (The chrome
# every screen paints with is in the fixed bank with the screen layer: R7 has
# no room for it.)
$(NSOBJ)/main.o $(NSOBJ)/date.o $(NSOBJ)/wrap.o $(NSOBJ)/color.o \
  $(NSOBJ)/clock.o $(NSOBJ)/alarm.o $(NSOBJ)/settings.o \
  $(NSOBJ)/sanitize.o $(NSOBJ)/nes/prefs.o: CFLAGS += --code-name CODE2 --rodata-name CODE2

# The claim, the vectors, no read-modify-write of the mailbox, no call across
# banks that does not go through a trampoline, and the RAM and bank budgets.
nes/executable-post::
	python3 tools/nes/checkrom.py r2r/nes/gcal.map $(EXECUTABLE)
	python3 tools/nes/xbank.py r2r/nes/gcal.map build/$(PRODUCT)/nes
	python3 tools/nes/budget.py r2r/nes/gcal.map

# The Heathkit H89 runs CP/M (h89-cpm) or HDOS (h89-hdos), and both builds
# share src/h89/ through PLATFORM_COMBOS -- the backend draws on the H19
# terminal, which is the same under either. Only CP/M is in PLATFORMS so far;
# HDOS goes in once it fits its smaller memory with FN: loaded.
#
# The screen is the Apple //e's 80x24 plus the H19's 25th line, so the knobs
# start as the Apple's. DET_COLS is 76 because the description sits inside a
# frame, and DET_WIN is 17 because the frame's borders take two rows the
# Apple spends on text. Both overlays are on, as on the Adam: the form and the
# calendar list ride the detail buffer, 1.2K for nothing.
#
# Memory is the constraint here, not speed. z88dk links from 0100H and sets
# the stack at the BDOS, overwriting the CCP. The smallest CP/M it runs on is
# the one on an SEBHC CF card, whose bigger BIOS puts the BDOS at CD06H --
# 2.75K under the 62K system FNDISK needs -- so tools/h89/budget.py fails the
# link if the end of BSS is past CB06H (H89_STACK, below), and on anything
# smaller still src/h89/tpa.asm says so at startup rather than crash on it.
#
# What fits it under there, against the Apple's knobs: MAX_EVENTS 48, as on
# the Atari and the NES (a busy week says "more" sooner; the agenda asks
# ?count=48), and DET_ROWS 24, which is 1.8K of description at 76 columns --
# seven rows of scrolling past the window -- for 600 bytes.
CFLAGS_EXTRA_H89-CPM  = -DBUILD_H89 -O3
CFLAGS_EXTRA_H89-CPM += -DTITLE_LEN=50 -DDET_COLS=76 -DDET_ROWS=24 -DMAX_EVENTS=48
CFLAGS_EXTRA_H89-CPM += -DDET_LINE_CAP=256 -DDET_REFLOW -DGC_KEEP_CAT
CFLAGS_EXTRA_H89-CPM += -DLIST_ROWS=$(H89_LIST_ROWS) -DPICK_ROWS=14
CFLAGS_EXTRA_H89-CPM += -DDET_WIN=$(H89_DET_WIN)
CFLAGS_EXTRA_H89-CPM += -DFRM_LOC_MAX=50 -DFRM_DESC_MAX=160
CFLAGS_EXTRA_H89-CPM += -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY

# Half the Apple's receive buffer and reflow accumulator, as the Adam and
# the NES have: 512 bytes that pay for headroom under the ceiling, for the
# cost of a few more bus calls a fetch and a long paragraph rejoined in two.
CFLAGS_EXTRA_H89-CPM += -DGC_RXBUF=256

# tools/h89-shot.sh appends -DGC_FAKE_DATA through here, and SMALL=1 there
# sets the two windows to three rows, so the canned lists scroll. (zcc will
# not let a later -D redefine an earlier one, -U or no -U.)
CFLAGS_EXTRA_H89-CPM += $(H89_SHOT_FLAGS)
H89_LIST_ROWS ?= 18
H89_DET_WIN ?= 17

# Nothing here opens a file, reads argv or touches stdio, so the CP/M crt
# need not set up any of them.
LDFLAGS_EXTRA_H89-CPM  = -m -pragma-define:CLIB_OPEN_MAX=0
LDFLAGS_EXTRA_H89-CPM += -pragma-define:CRT_ENABLE_STDIO=0
LDFLAGS_EXTRA_H89-CPM += -pragma-define:CRT_ENABLE_COMMANDLINE=0

# The startup does not clear BSS: src/h89/tpa.asm does, once it has checked
# that the BDOS is above it with H89_STACK to spare. Cleared regardless, as
# the startup would, on a CP/M with a smaller TPA than this program needs
# (a CF card's BIOS is bigger than Heath's), it takes the BDOS and its own
# return address with it and lands in a warm boot without a word.
#
# The stack was measured at 232 bytes deep (paint the memory under it, run
# every view, the detail, the form and a fetch, see what was overwritten),
# so 512 is twice that, and every byte of it is TPA the check does not ask
# a smaller system for.
H89_STACK ?= 512
LDFLAGS_EXTRA_H89-CPM += -pragma-define:CRT_INITIALIZE_BSS=0
ASFLAGS_EXTRA_H89-CPM  = -DH89_CPM -DH89_STACK=$(H89_STACK)

# HDOS loads programs from 2280H; z88dk's startup links them at 4480H (a
# misreading of Heath's split octal 042.200). Link at 2A80H with the stack
# in the 2K under the program, as fujinet-config does.
CFLAGS_EXTRA_H89-HDOS  = $(CFLAGS_EXTRA_H89-CPM)
LDFLAGS_EXTRA_H89-HDOS = -m -pragma-define:CRT_ORG_CODE=0x2A80 -pragma-define:REGISTER_SP=0x2A80

# fujinet-lib for the H89 is the fork's h89-setup-after-reset branch: it has no
# release archive, and it carries fn_default_timeout / fn_device_error, which
# net.c needs and upstream 5.x dropped. fnlib.py clones it into _cache/ and
# builds <platform>/r2r there, inside the defoogi container, so `make clean`
# (which removes _cache/) needs no step on the host. To use a local checkout,
# copy it under _cache/ and pass FUJINET_LIB=_cache/<dir> on the command line.
ifneq ($(filter h89-cpm h89-hdos,$(PLATFORM)),)
  FUJINET_LIB := https://github.com/tschak909/fujinet-lib\#h89-setup-after-reset

# z80asm writes no dependency file for tpa.asm, and the build's -include of
# one would otherwise fall through to the top level's catch-all and complain.
build/$(PRODUCT)/$(PLATFORM)/src/h89/tpa.d: ;
endif

# The memory budget (see above), and the .COM cut where BSS starts: z88dk
# writes BSS into it as zeros, which made it too long for the 62K CCP to
# load. The map is written beside the program.
h89-cpm/executable-post::
	python3 tools/h89/budget.py r2r/h89-cpm/gcal.map --stack $(H89_STACK) --trim $(wildcard r2r/h89-cpm/gcal.com r2r/h89-cpm/GCAL.COM)

# The ZX Spectrum 128 (128, +2, +2A, +3) with the FujiNet card runs a tape:
# a BASIC loader, the program at 6000h, and four more blocks the crt's
# loader reads into RAM pages. The program is half again the size of a 48K
# Spectrum's free RAM, so it is banked, the NES port's way:
#
#   6000h-BFFFh   always there: the crt, fujinet-lib, the shared half of
#                 the core (dates, colours), the screen and keyboard, and
#                 every variable; the stack under C000h
#   C000h-FFFFh   one of four RAM pages at a time, each module's code in
#                 its page's CODE_<n> section:
#
#     page 0  VIEWS  the four views and the event detail
#     page 1  MAIN   main.c's loop, the clock, the alarm, settings, the
#                    other screens
#     page 3  NET    fetch, parse, wrapping, the draft channel
#     page 4  FORM   the compose / edit form
#
# Only code (and the backend's own strings) moves; data stays in the fixed
# part where every page can read it. A banked module's entry points are
# compiled as bk_<name> and src/zxspectrum/tramp.asm defines the real names
# as doors that page the module in -- so the portable core never knows.
# After the link tools/zx/xbank.py fails the build on any reference into a
# page that doesn't come through a door, and tools/zx/budget.py on a page
# or the fixed part that has outgrown its room.
#
# A 48K Spectrum loads it too and is told it needs a 128K (plat.c).
#
# fujinet-lib's zxspectrum target is on its main branch and in no release
# yet. `make zx-fnlib` copies FNLIB_ZX_REV of a fujinet-lib checkout into
# _cache/, where defoogi can see it, and the platform pass builds it there
# with the z88dk that links the program (zcc is only in the container):
#
#   make zx-fnlib
#   defoogi make zxspectrum
FNLIB_ZX ?= $(HOME)/Workspace/fujinet-lib
FNLIB_ZX_REV ?= 8dd5d3c
FNLIB_ZX_SRC = _cache/fujinet-lib-zx

ifeq ($(PLATFORM),zxspectrum)
  FUJINET_LIB := __UNDEFINED__
  FNLIB_ZX_LIB = $(FNLIB_ZX_SRC)/r2r/zxspectrum/fujinet.zxspectrum.lib
  EXTRA_INCLUDE += $(FNLIB_ZX_SRC)/include
  LIBS += -L$(FNLIB_ZX_SRC)/r2r/zxspectrum -lfujinet.zxspectrum.lib
  EXECUTABLE_EXTRA_DEPS += $(FNLIB_ZX_LIB)

$(patsubst %.c,build/$(PRODUCT)/zxspectrum/%.o,$(wildcard src/*.c src/zxspectrum/*.c)): | $(FNLIB_ZX_LIB)

$(FNLIB_ZX_LIB):
	@[ -d $(FNLIB_ZX_SRC)/bus/zxspectrum ] || { echo "No $(FNLIB_ZX_SRC): run 'make zx-fnlib' on the host first" >&2; exit 1; }
	MAKEFLAGS= $(MAKE) -C $(FNLIB_ZX_SRC) zxspectrum/r2r
endif

# The screen: rows 0-2 the header, 3 the column heads, 4-20 seventeen rows of
# list, 21 the status, 22-23 the key hints. Descriptions wrap at 62 of the
# 64 columns, reflowed (the adapter wraps at 38 or 80). The form and the
# calendar list ride the detail buffer, as on the Adam and the H89.
CFLAGS_EXTRA_ZXSPECTRUM  = -O3 -DLIST_ROWS=17 -DDET_WIN=17 -DPICK_ROWS=14
CFLAGS_EXTRA_ZXSPECTRUM += -DDET_COLS=62 -DDET_ROWS=32 -DDET_REFLOW -DDET_LINE_CAP=256
CFLAGS_EXTRA_ZXSPECTRUM += -DFRM_LOC_MAX=48 -DFRM_DESC_MAX=160
CFLAGS_EXTRA_ZXSPECTRUM += -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY

# tools/zx-shot.sh appends -DGC_FAKE_DATA through here.
CFLAGS_EXTRA_ZXSPECTRUM += $(ZX_SHOT_FLAGS)

# No stdio or files: the program draws and reads the keyboard itself, so
# the console the crt links regardless is pointed at a RET (blit.asm). The
# crt clears BSS as it starts, so the tape leaves it out (CRT_TRIM_BSS).
# -m leaves the map beside the tape for budget.py and the rig.
LDFLAGS_EXTRA_ZXSPECTRUM  = -m -pragma-define:CRT_ORG_CODE=0x6000
LDFLAGS_EXTRA_ZXSPECTRUM += -pragma-define:REGISTER_SP=0xC000
LDFLAGS_EXTRA_ZXSPECTRUM += -pragma-define:CRT_TRIM_BSS=1
LDFLAGS_EXTRA_ZXSPECTRUM += -pragma-define:CRT_ENABLE_STDIO=0
LDFLAGS_EXTRA_ZXSPECTRUM += -pragma-redirect:fputc_cons=no_console
LDFLAGS_EXTRA_ZXSPECTRUM += -pragma-define:CLIB_FOPEN_MAX=0
LDFLAGS_EXTRA_ZXSPECTRUM += -pragma-define:CLIB_OPEN_MAX=0

# The pages (see above), and the entry points each one's doors stand for.
ZXOBJ = build/$(PRODUCT)/zxspectrum/src
ZX_BANK_VIEWS = $(ZXOBJ)/zxspectrum/views.o
ZX_BANK_MAIN  = $(ZXOBJ)/main.o $(ZXOBJ)/alarm.o $(ZXOBJ)/settings.o $(ZXOBJ)/clock.o \
                $(ZXOBJ)/zxspectrum/ui.o
ZX_BANK_NET   = $(ZXOBJ)/net.o $(ZXOBJ)/index.o $(ZXOBJ)/detail.o $(ZXOBJ)/lines.o $(ZXOBJ)/agenda.o \
                $(ZXOBJ)/wrap.o
ZX_BANK_FORM  = $(ZXOBJ)/compose.o $(ZXOBJ)/form.o $(ZXOBJ)/zxspectrum/formui.o

$(ZX_BANK_VIEWS): CFLAGS += --codeseg=CODE_0 --constseg=RODATA_0
$(ZX_BANK_MAIN):  CFLAGS += --codeseg=CODE_1
$(ZXOBJ)/zxspectrum/ui.o: CFLAGS += --constseg=RODATA_1
$(ZX_BANK_NET):   CFLAGS += --codeseg=CODE_3
$(ZX_BANK_FORM):  CFLAGS += --codeseg=CODE_4
$(ZXOBJ)/zxspectrum/formui.o: CFLAGS += --constseg=RODATA_4

$(ZXOBJ)/main.o: CFLAGS += -Dmain=bk_main
$(ZXOBJ)/zxspectrum/ui.o: CFLAGS += -Dui_busy=bk_ui_busy -Dui_error=bk_ui_error \
  -Dui_notfound=bk_ui_notfound -Dui_hints=bk_ui_hints -Dui_alarm=bk_ui_alarm
$(ZXOBJ)/zxspectrum/views.o: CFLAGS += -Dui_view=bk_ui_view -Dui_view_sel=bk_ui_view_sel \
  -Dui_detail=bk_ui_detail
$(ZXOBJ)/net.o: CFLAGS += -Dgc_fetch_index=bk_gc_fetch_index -Dgc_fetch_detail=bk_gc_fetch_detail \
  -Dgc_fetch_cals=bk_gc_fetch_cals -Dgc_save_begin=bk_gc_save_begin \
  -Dgc_save_end=bk_gc_save_end -Dform_put=bk_form_put
$(ZXOBJ)/compose.o: CFLAGS += -Dcompose_new=bk_compose_new -Dcompose_edit=bk_compose_edit
$(ZXOBJ)/clock.o: CFLAGS += -Dclk_is_today=bk_clk_is_today
$(ZXOBJ)/wrap.o: CFLAGS += -Dwrap_text=bk_wrap_text
$(ZXOBJ)/zxspectrum/formui.o: CFLAGS += -Dui_caps=bk_ui_caps

# No reference into a page but through a door, and every page and the
# fixed part inside their room.
zxspectrum/executable-post::
	python3 tools/zx/xbank.py $(ZXOBJ)
	python3 tools/zx/budget.py r2r/zxspectrum/gcal.map

# The ZX Spectrum's fujinet-lib, copied where defoogi can see it (see above).
.PHONY: zx-fnlib
zx-fnlib:
	rm -rf $(FNLIB_ZX_SRC)
	mkdir -p $(FNLIB_ZX_SRC)
	git -C $(FNLIB_ZX) archive $(FNLIB_ZX_REV) | tar -x -C $(FNLIB_ZX_SRC)
	git -C $(FNLIB_ZX) rev-parse --short $(FNLIB_ZX_REV) > $(FNLIB_ZX_SRC)/VERSION

# ---- OSI Challenger 1P ------------------------------------------------------
# The Challenger 1P (Superboard II) with the FujiNet card: cc65, 0.98 MHz, a
# 24x24 or 48x12 screen of the character ROM's glyphs (CONFIG's choice), the
# 630 board's colour when there is one. One source, two programs: OSI_LAYOUT
# is the screen a build draws for, and `make osic1p-dist` builds both and
# puts them on one .65d disk with a boot track that loads CONFIG's
# (tools/osi/). RAM is the C1P's 8K and the card's 24K: the program loads
# at $1000 and its variables go below it, $0200-$0FFF (src/osic1p/gcal.cfg).
#
# fujinet-lib's osic1p target is on the fork's osic1p-dev branch and in no
# release. `make osi-fnlib` copies FNLIB_OSI_REV of a fujinet-lib checkout
# into _cache/, where defoogi can see it, and the platform pass builds it
# there with the cc65 that links the program, as the ZX Spectrum's does:
#
#   make osi-fnlib
#   defoogi make osic1p-dist
FNLIB_OSI ?= $(HOME)/Workspace/fujinet-lib
FNLIB_OSI_REV ?= 31ccfb9
FNLIB_OSI_SRC = _cache/fujinet-lib-osi
OSI_LAYOUT ?= 24

ifeq ($(PLATFORM),osic1p)
  FUJINET_LIB := __UNDEFINED__
  FNLIB_OSI_LIB = $(FNLIB_OSI_SRC)/r2r/osic1p/fujinet.osic1p.lib
  EXTRA_INCLUDE += $(FNLIB_OSI_SRC)/include
  LIBS += $(FNLIB_OSI_LIB)
  EXECUTABLE_EXTRA_DEPS += $(FNLIB_OSI_LIB) src/osic1p/gcal.cfg

$(patsubst %.c,build/$(PRODUCT)/osic1p/%.o,$(wildcard src/*.c src/osic1p/*.c)): | $(FNLIB_OSI_LIB)

$(FNLIB_OSI_LIB):
	@[ -d $(FNLIB_OSI_SRC)/bus/osic1p ] || { echo "No $(FNLIB_OSI_SRC): run 'make osi-fnlib' on the host first" >&2; exit 1; }
	MAKEFLAGS= $(MAKE) -C $(FNLIB_OSI_SRC) osic1p/r2r
endif

CFLAGS_EXTRA_OSIC1P  = -Os -DOSI_LAYOUT=$(OSI_LAYOUT)
CFLAGS_EXTRA_OSIC1P += -DMAX_EVENTS=32 -DTITLE_LEN=36 -DDET_REFLOW -DDET_LINE_CAP=256
CFLAGS_EXTRA_OSIC1P += -DGC_RXBUF=128 -DLINE_CAP=100
CFLAGS_EXTRA_OSIC1P += -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY
ifeq ($(OSI_LAYOUT),48)
CFLAGS_EXTRA_OSIC1P += -DLIST_ROWS=8 -DPICK_ROWS=8 -DDET_WIN=7 -DDET_COLS=46 -DDET_ROWS=16
else
CFLAGS_EXTRA_OSIC1P += -DLIST_ROWS=16 -DPICK_ROWS=16 -DDET_WIN=17 -DDET_COLS=22 -DDET_ROWS=32
endif

# tools/osi-shot.sh appends -DGC_FAKE_DATA / -DGC_SHOT through here.
CFLAGS_EXTRA_OSIC1P += $(OSI_SHOT_FLAGS)

ASFLAGS_EXTRA_OSIC1P = --asm-define OSI_LAYOUT=$(OSI_LAYOUT)
LDFLAGS_EXTRA_OSIC1P = -C src/osic1p/gcal.cfg --start-addr 0x1000 -m r2r/osic1p/gcal-$(OSI_LAYOUT).map $(OSI_LDX)

# The variables below the program (LOWBSS, $0200-$0FFF).
OSIOBJ = build/$(PRODUCT)/osic1p/src
$(OSIOBJ)/model.o $(OSIOBJ)/detail.o $(OSIOBJ)/net.o $(OSIOBJ)/main.o \
  $(OSIOBJ)/osic1p/views.o $(OSIOBJ)/osic1p/grid.o: CFLAGS += --bss-name LOWBSS

# The three overlays, which take turns in one region at the top of memory
# (src/osic1p/gcal.cfg) and are read off the disk when wanted: OVL1 (LISTS)
# DAY, SCHEDULE and the event detail, OVL2 (FORM) the form, settings and
# the calendar picker, OVL3 (GRID) WEEK and MONTH. A core file in one is
# compiled with its entry points renamed and src/osic1p/ovl.c defines the
# real names as doors that read it in, so the portable core never knows
# (the NES and ZX ports' way). After the link tools/osi/xovl.py fails the
# build on any reference into an overlay that doesn't come through a door,
# and tools/osi/budget.py on a part that has outgrown its room.
OSI_OVL1 = $(OSIOBJ)/detail.o $(OSIOBJ)/wrap.o $(OSIOBJ)/osic1p/views.o
OSI_OVL2 = $(OSIOBJ)/compose.o $(OSIOBJ)/form.o $(OSIOBJ)/osic1p/formui.o
OSI_OVL3 = $(OSIOBJ)/osic1p/grid.o
$(OSI_OVL1): CFLAGS += --code-name LISTS --rodata-name LISTS
$(OSI_OVL2): CFLAGS += --code-name FORM --rodata-name FORM
$(OSI_OVL3): CFLAGS += --code-name GRID --rodata-name GRID
$(OSIOBJ)/detail.o: CFLAGS += -Ddetail_reset=bk_detail_reset -Ddetail_ingest=bk_detail_ingest \
  -Ddetail_finish=bk_detail_finish
$(OSIOBJ)/compose.o: CFLAGS += -Dcompose_new=bk_compose_new -Dcompose_edit=bk_compose_edit

# A listing's lines are parsed as each network read brings them, with no
# look at the keyboard between: a whole read's worth was ~90 ms, longer than a
# tap. src/osic1p/plat.c's idx_line scans the keyboard, then parses the line.
$(OSIOBJ)/index.o: CFLAGS += -Didx_line=core_idx_line

# No reference into an overlay but through a door, and every part inside its
# room (both print what they found).
osic1p/executable-post::
	python3 tools/osi/xovl.py $(OSIOBJ) r2r/osic1p/gcal-$(OSI_LAYOUT).map
	python3 tools/osi/budget.py r2r/osic1p/gcal-$(OSI_LAYOUT).map

# Both layouts, each with its overlays, and the boot track on one disk:
# r2r/osic1p/gcal.65d. Each layout is built from nothing (the objects don't
# know OSI_LAYOUT) and kept in build/osic1p/24 or 48 with its map.
OSI_DIST = build/osic1p
.PHONY: osic1p-dist
osic1p-dist:
	for layout in 24 48; do \
	  rm -rf build/$(PRODUCT)/osic1p r2r/osic1p/gcal.bin*; \
	  $(MAKE) osic1p OSI_LAYOUT=$$layout || exit 1; \
	  rm -rf $(OSI_DIST)/$$layout; mkdir -p $(OSI_DIST)/$$layout; \
	  cp r2r/osic1p/gcal.bin r2r/osic1p/gcal.bin.1 r2r/osic1p/gcal.bin.2 \
	     r2r/osic1p/gcal.bin.3 r2r/osic1p/gcal-$$layout.map $(OSI_DIST)/$$layout/; \
	done
	ca65 -o $(OSI_DIST)/boot.o tools/osi/boot.s
	ld65 -C tools/osi/boot.cfg -S 0x0E00 -o $(OSI_DIST)/boot.bin $(OSI_DIST)/boot.o
	python3 tools/osi/mkdisk.py $(OSI_DIST)/boot.bin $(OSI_DIST)/24 $(OSI_DIST)/48 \
	  r2r/osic1p/gcal.65d

# The Challenger 1P's fujinet-lib, copied where defoogi can see it (see above).
.PHONY: osi-fnlib
osi-fnlib:
	rm -rf $(FNLIB_OSI_SRC)
	mkdir -p $(FNLIB_OSI_SRC)
	git -C $(FNLIB_OSI) archive $(FNLIB_OSI_REV) | tar -x -C $(FNLIB_OSI_SRC)
	git -C $(FNLIB_OSI) rev-parse --short $(FNLIB_OSI_REV) > $(FNLIB_OSI_SRC)/VERSION

# HIRESTXT_LIB can be
# - a version number such as 0.5.0.2
# - a directory which contains the built library
# - a URL to a git repo
# - empty which will use whatever is the latest
# - undefined, no hirestxt-mod will be used
# Only used for coco/dragon builds.
#HIRESTXT_LIB =

# Define extra dirs ("combos") that expand with a platform.
# Format: platform+=combo1,combo2
PLATFORM_COMBOS = \
  c64+=commodore \
  atarixe+=atari \
  msxrom+=msx \
  msxdos+=msx \
  adam_cpm+=adam \
  h89-cpm+=h89 \
  h89-hdos+=h89

include mekkogx/toplevel-rules.mk

# If you need to add extra platform-specific steps, do it below:
#   coco/r2r:: coco/custom-step1
#   coco/r2r:: coco/custom-step2
# or
#   apple2enh/disk: apple2enh/custom-step1 apple2enh/custom-step2

#################################################################
## COCO 1/2 + COCO 3 COMBINED DISK                             ##
#################################################################

COCO_R2R  = r2r/coco/$(PRODUCT)
COCO_DISK = $(COCO_R2R).dsk

# The CoCo 3 variant, through the same rules as the 1/2.
coco3:
	$(MAKE) coco MAKE_COCO3=COCO3

# The CoCo 3's compose form, built from the same tree with its own main().
coco-edit:
	$(MAKE) coco MAKE_COCO3=COCO3 MAKE_EDITOR=1

#
# One disk that runs on either machine: GCAL1.BIN for the VDG, GCAL3.BIN for
# the GIME, and GCAL.BIN a loader that reads the model and RUNMs the right one
# -- fujinet-fujirkle's pattern, and support/coco/loader.c is its loader.
# AUTOEXEC.BAS starts the loader, so the disk boots straight into the client.
#
# The object tree has to go between the two builds: make keys off timestamps
# rather than flags, so without this the second variant would silently relink
# the first one's objects.
#
coco-dist:
	$(MAKE) clean
	rm -rf build
	$(MAKE) coco
	mv $(COCO_R2R).bin $(COCO_R2R)1.bin

	rm -rf build
	$(MAKE) coco3
	mv $(COCO_R2R).bin $(COCO_R2R)3.bin

	rm -rf build
	$(MAKE) coco-edit
	mv $(COCO_R2R).bin $(COCO_R2R)e3.bin

	cmoc -o $(COCO_R2R).bin support/coco/loader.c

	$(RM) $(COCO_DISK)
	decb dskini $(COCO_DISK)
	mkdir -p build/coco
	echo RUNM\"GCAL\" > build/coco/autoexec.bas
	decb copy -t -0 build/coco/autoexec.bas $(COCO_DISK),AUTOEXEC.BAS
	decb copy -b -2 $(COCO_R2R).bin  $(COCO_DISK),GCAL.BIN
	decb copy -b -2 $(COCO_R2R)1.bin $(COCO_DISK),GCAL1.BIN
	decb copy -b -2 $(COCO_R2R)3.bin $(COCO_DISK),GCAL3.BIN
	decb copy -b -2 $(COCO_R2R)e3.bin $(COCO_DISK),GCALED3.BIN
	decb dir $(COCO_DISK)

# The MS-DOS disk is a bootless 360K FAT image (mformat lays no system
# tracks -- SYS A: it from a DOS disk) carrying GCAL.EXE and the FujiNet
# driver set. The drivers are built from the fujinet-msdos repo as named
# parts rather than through that repo's own `disk` target, because fmall
# and freset grew nasm dependencies and defoogi ships wasm, not nasm. The
# clone and sub-make run inside the same defoogi invocation as the build --
# the container has both the toolchain and the network.
#
# CONFIG.SYS is this project's own (src/msdos/CONFIG.SYS) rather than the
# clone's verbatim copy the gmail disk uses, for one line: FUJI_PORT=2. See
# the comment in that file. mcopy -t converts the two text files to CRLF;
# AUTOEXEC.BAT goes last so nothing shadows starting GCAL.
FUJINET_MSDOS_REPO = https://github.com/FujiNetWIFI/fujinet-msdos.git
FUJINET_MSDOS_CACHE = $(CACHE_DIR)/fujinet-msdos
FN_MSDOS_PARTS = sys/fujinet.sys printer/fujiprn.sys fconfig/fconfig.com

msdos/disk-post::
	@if [ ! -d $(FUJINET_MSDOS_CACHE) ]; then \
	  git clone $(FUJINET_MSDOS_REPO) $(FUJINET_MSDOS_CACHE); \
	fi
	$(MAKE) -C $(FUJINET_MSDOS_CACHE) $(FN_MSDOS_PARTS)
	mcopy -o -i $(DISK) $(addprefix $(FUJINET_MSDOS_CACHE)/,$(FN_MSDOS_PARTS)) '::/'
	mcopy -t -o -i $(DISK) src/msdos/CONFIG.SYS '::/CONFIG.SYS'
	mcopy -t -o -i $(DISK) src/msdos/AUTOEXEC.BAT '::/AUTOEXEC.BAT'
