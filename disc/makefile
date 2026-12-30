# Mega rally disc build (Megadev). Built by tools/build.sh in a WSL copy (the repo path has a space).
PROJECT_ID:=megarally
TARGET:=MEGACD
PROJECT_NAME:="MEGA RALLY"
HEADER_SOFTWARE_ID="GM 00-0000-00"
REGION?=EU
# the disc's region letter has to agree with its security code, in case a flash cartridge picks its BIOS by the letter
HEADER_REGION=$(if $(filter US,$(REGION)),"U","E")
VIDEO?=PAL
SRC_PATH:=src
RES_PATH:=res
BUILD_PATH:=build
DISC_PATH:=disc_root
CC_FLAGS?=-O2 -fomit-frame-pointer
AS_FLAGS?=
LD_FLAGS?=
MEGADEV_PATH?=$(HOME)/src/megadev

$(shell mkdir -p $(RES_PATH) $(BUILD_PATH) $(DISC_PATH))

include $(MEGADEV_PATH)/megadev.make

.PHONY: all clean
all: $(PROJECT_ID).iso

clean:
	@rm -rf $(PROJECT_ID).iso $(BUILD_PATH) $(DISC_PATH)
