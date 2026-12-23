# The OSI Challenger 1P with the FujiNet card: cc65's osic1p target. The
# program is a raw binary (.bin) at its start address; the project's own
# rules put it on a .65d disk with a boot track (the Makefile's osic1p-dist).

EXEC_SUFFIX = .bin
LIBRARY = $(R2R_PD)/$(PRODUCT_BASE).$(PLATFORM).lib

MWD := $(realpath $(dir $(lastword $(MAKEFILE_LIST)))..)
include $(MWD)/common.mk
include $(MWD)/toolchains/cc65.mk

r2r:: $(BUILD_EXEC) $(BUILD_LIB) $(R2R_EXTRA_DEPS)
	make -f $(PLATFORM_MK) $(PLATFORM)/r2r-post
