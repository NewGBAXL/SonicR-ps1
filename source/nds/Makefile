# Sonic R Nintendo DS build. BlocksDS (wonderful toolchain) is preferred: the owner's DS-Temp template builds and runs
# with it. Without it, the devkitPro layout (devkitARM + libnds 2.x) is used.
#
#   BlocksDS:  export BLOCKSDS=/opt/wonderful/thirdparty/blocksds/core ; make -C source/nds
#   devkitPro: export DEVKITARM=/opt/devkitpro/devkitARM ; make -C source/nds NDS_TOOLCHAIN=devkitpro
#   host-only symbol check (no toolchain): make -C source/nds host-check

.DEFAULT_GOAL := all

BLOCKSDS ?= $(firstword $(wildcard /opt/wonderful/thirdparty/blocksds/core /opt/blocksds/core))
NDS_TOOLCHAIN ?= $(if $(and $(BLOCKSDS),$(wildcard $(BLOCKSDS)/sys/crts/ds_arm9.specs)),blocksds,devkitpro)

ifeq ($(NDS_TOOLCHAIN),blocksds)
include Makefile.blocksds
else
include Makefile.devkitpro
endif
