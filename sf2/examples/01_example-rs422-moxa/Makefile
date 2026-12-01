# Build entry point of example 01 (RS-422 <-> MOXA).
#
# SoftConsole invokes this file with "make all" / "make clean". The actual rules live in
# firmware/Makefile; the libraries (lib/, port/, board/, platform/) are built from there and
# only the application sources (src/) come from this folder. Output: Debug/rs422_moxa.elf
#
# From the command line (with SoftConsole's make and compiler on PATH):  make

APP            := rs422_moxa
MEM            ?= esram
SC_INSTALL_DIR ?= C:/Microchip/SoftConsole-v2021.1

# Paths relative to firmware/ (make runs with -C firmware)
FW       := ../../firmware
EX_REL   := ../examples/01_example-rs422-moxa

# SoftConsole may pass SC_INSTALL_DIR with backslashes and a trailing slash: normalise it
SC_DIR := $(patsubst %/,%,$(subst \,/,$(SC_INSTALL_DIR)))

FW_ARGS := APP=$(APP) MEM=$(MEM) APP_SRC=$(EX_REL)/src OUT=$(EX_REL)/Debug \
           SC_INSTALL_DIR=$(SC_DIR)

# The project must stay inside the repository (examples/01_example-rs422-moxa); if SoftConsole
# copied it with "Copy projects into workspace", ../../firmware cannot be found.
ifeq ($(wildcard $(FW)/Makefile),)
$(error ../../firmware not found. The project was probably COPIED into the workspace. Delete it in SoftConsole (Delete with "Delete project contents on disk" checked: only the copy is removed) and re-import examples/01_example-rs422-moxa from the repository with "Copy projects into workspace" UNCHECKED)
endif

.PHONY: all clean
all:
	$(MAKE) -C $(FW) $(FW_ARGS) all

clean:
	$(MAKE) -C $(FW) $(FW_ARGS) clean
