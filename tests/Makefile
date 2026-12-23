# Host-side tests for the portable core.
#
# Everything listed here depends on nothing but the C library, so it builds
# natively. The rest of src/ needs cc65 and a FujiNet, and is exercised through
# the emulator instead -- see tools/atari-shot.sh and tools/apple2-shot.sh.
#
# Seven binaries, because the core's fixed-width constants are overridable and
# every backend overrides them differently. hosttest is the Atari's shape,
# hosttest80 the Apple II's -- which is the only way the reflow path gets
# covered at all, since it compiles out entirely without DET_REFLOW --
# hosttest32 the CoCo's, hosttestadam the Adam's, and hosttestdos the
# MS-DOS one, the only shape where the wrap width is a runtime variable, and
# hosttestnes the NES's, and hosttesth89 the H89's, and hosttestosi24 and
# hosttestosi48 the Challenger 1P's two screens.

CC      ?= cc
CFLAGS  ?= -O1 -g -Wall -Wextra -Wno-unused-parameter

# Keep in step with CFLAGS_EXTRA_ATARI in the top-level Makefile: the
# default binary is the Atari's shape, which since the compose form pays
# its way there means 48 events, a 40-row detail buffer, and both RAM
# overlays -- so the form-scribbles-then-detail-rebuilds property and the
# picker's borrowed list both get host coverage.
CFLAGSATARI = -DMAX_EVENTS=48 -DDET_ROWS=40 \
              -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY

# Keep in step with CFLAGS_EXTRA_APPLE2ENH in the top-level Makefile.
CFLAGS80 = -DTITLE_LEN=50 -DDET_COLS=78 -DDET_ROWS=32 -DDET_LINE_CAP=512 \
           -DDET_REFLOW -DGC_KEEP_CAT -DFRM_LOC_MAX=50 -DFRM_DESC_MAX=160

# Keep in step with CFLAGS_EXTRA_COCO. This is the only shape that exercises
# MAX_EVENTS at anything but 64, which is what the truncation and agenda
# overflow assertions are actually about -- and the only one where AGD_MAX is
# derived rather than the literal 128 both the others happen to get. It is
# also one of the two that park the compose form on top of the detail buffer,
# which is how the overlay's aliasing gets host coverage at all.
CFLAGS32 = -DMAX_EVENTS=24 -DTITLE_LEN=36 -DDET_COLS=32 -DDET_ROWS=22 \
           -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY -DLINE_CAP=96

# Keep in step with CFLAGS_EXTRA_ADAM. The Adam is the only backend that pairs
# a 32-column detail with the default 64 events: the CoCo is 32 columns but
# pays for it with far fewer events and rows, so this is the one shape where
# the widest index and the narrowest wrap meet.
CFLAGSADAM = -DTITLE_LEN=40 -DDET_COLS=32 -DDET_ROWS=40 \
             -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY -DLINE_CAP=100

# Keep in step with CFLAGS_EXTRA_MSDOS. The one shape that builds the
# GC_RT_COLS hook: DET_COLS goes on sizing the 79-byte stride while
# gc_wrap_cols carries the width the text is actually wrapped to, so this is
# the only binary anywhere with a wrap narrower than its storage -- and
# therefore the only coverage the hook gets at all.
CFLAGSDOS = -DGC_RT_COLS -DTITLE_LEN=50 -DDET_COLS=78 -DDET_ROWS=48 \
            -DDET_LINE_CAP=512 -DDET_REFLOW -DGC_KEEP_CAT \
            -DFRM_LOC_MAX=50 -DFRM_DESC_MAX=160

# Keep in step with CFLAGS_EXTRA_NES. The first shape that wraps at 28
# columns, and the one whose detail buffer is sized by something other than
# reading: 45 rows so the START menu's screen save (1280 bytes) fits in it.
CFLAGSNES = -DMAX_EVENTS=48 -DTITLE_LEN=40 -DDET_COLS=28 -DDET_ROWS=45 \
            -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY -DDET_REFLOW -DDET_LINE_CAP=256

# Keep in step with CFLAGS_EXTRA_H89-CPM. The 80-column detail framed in a
# box -- 76 columns, the only wrap width of its kind -- with the Apple's
# category column and both of the Adam's overlays, and the receive and reflow
# buffers halved: the shape with the least RAM to spare of the 80-column ones.
CFLAGSH89 = -DTITLE_LEN=50 -DDET_COLS=76 -DDET_ROWS=32 -DDET_LINE_CAP=256 \
            -DDET_REFLOW -DGC_KEEP_CAT -DFRM_LOC_MAX=50 -DFRM_DESC_MAX=160 \
            -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY -DGC_RXBUF=256

# Keep in step with CFLAGS_EXTRA_OSIC1P. The narrowest wrap of all (22
# columns, the 24x24 screen's detail) and the widest at 46 with the
# shortest detail buffer (16 rows, just over the picker's 720 bytes), both
# reflowed, with 32 events and the receive buffer quartered.
CFLAGSOSI = -DMAX_EVENTS=32 -DTITLE_LEN=36 -DDET_REFLOW -DDET_LINE_CAP=256 \
            -DGC_RXBUF=128 -DLINE_CAP=100 -DGC_FORM_OVERLAY -DGC_CALS_OVERLAY
CFLAGSOSI24 = $(CFLAGSOSI) -DDET_COLS=22 -DDET_ROWS=32
CFLAGSOSI48 = $(CFLAGSOSI) -DDET_COLS=46 -DDET_ROWS=16

SRC = hosttest.c \
      ../src/wrap.c \
      ../src/sanitize.c \
      ../src/detail.c \
      ../src/date.c \
      ../src/color.c \
      ../src/index.c \
      ../src/lines.c \
      ../src/agenda.c \
      ../src/alarm.c \
      ../src/form.c \
      ../src/model.c

all: hosttest hosttest80 hosttest32 hosttestadam hosttestdos hosttestnes \
     hosttesth89 hosttestosi24 hosttestosi48
	./hosttest
	./hosttest80
	./hosttest32
	./hosttestadam
	./hosttestdos
	./hosttestnes
	./hosttesth89
	./hosttestosi24
	./hosttestosi48

hosttest: $(SRC) ../src/gcal.h
	$(CC) $(CFLAGS) $(CFLAGSATARI) -o $@ $(SRC)

hosttest80: $(SRC) ../src/gcal.h
	$(CC) $(CFLAGS) $(CFLAGS80) -o $@ $(SRC)

hosttest32: $(SRC) ../src/gcal.h
	$(CC) $(CFLAGS) $(CFLAGS32) -o $@ $(SRC)

hosttestadam: $(SRC) ../src/gcal.h
	$(CC) $(CFLAGS) $(CFLAGSADAM) -o $@ $(SRC)

hosttestdos: $(SRC) ../src/gcal.h
	$(CC) $(CFLAGS) $(CFLAGSDOS) -o $@ $(SRC)

hosttestnes: $(SRC) ../src/gcal.h
	$(CC) $(CFLAGS) $(CFLAGSNES) -o $@ $(SRC)

hosttesth89: $(SRC) ../src/gcal.h
	$(CC) $(CFLAGS) $(CFLAGSH89) -o $@ $(SRC)

hosttestosi24: $(SRC) ../src/gcal.h
	$(CC) $(CFLAGS) $(CFLAGSOSI24) -o $@ $(SRC)

hosttestosi48: $(SRC) ../src/gcal.h
	$(CC) $(CFLAGS) $(CFLAGSOSI48) -o $@ $(SRC)

clean:
	rm -f hosttest hosttest80 hosttest32 hosttestadam hosttestdos hosttestnes \
	      hosttesth89 hosttestosi24 hosttestosi48

.PHONY: all clean
