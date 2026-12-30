# libslinga source list, for apps that build libslinga as part of their own program
#
# Usage, in the app's makefile (before including jo_engine_makefile):
#
#   include libslinga/libslinga.mk
#   SRCS += $(LIBSLINGA_SRCS)
#
# LIBSLINGA_DIR defaults to the folder this file is in, as seen from the app's
# makefile. Set it before the include to override.
#
# Every device file is listed. Devices switched off in libslinga_conf.h still
# compile, but to nothing: each device file is wrapped in its INCLUDE_* check.

LIBSLINGA_DIR ?= $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))

# core
LIBSLINGA_SRCS := \
	$(LIBSLINGA_DIR)/libslinga/libslinga.c \
	$(LIBSLINGA_DIR)/libslinga/saturn.c \
	$(LIBSLINGA_DIR)/libslinga/timestamp.c

# devices
LIBSLINGA_SRCS += \
	$(LIBSLINGA_DIR)/devices/sat/sat.c \
	$(LIBSLINGA_DIR)/devices/saturn.c \
	$(LIBSLINGA_DIR)/devices/ram.c \
	$(LIBSLINGA_DIR)/devices/action_replay.c \
	$(LIBSLINGA_DIR)/devices/cd.c \
	$(LIBSLINGA_DIR)/devices/serial.c \
	$(LIBSLINGA_DIR)/devices/modem.c \
	$(LIBSLINGA_DIR)/devices/modem_firmware.c \
	$(LIBSLINGA_DIR)/devices/vcd_card_firmware.c
