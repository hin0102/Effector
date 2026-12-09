#
# Makefile
#

#ENABLE_RECORDER = 1

CIRCLEHOME = ../..
OBJS	= main.o kernel.o audio/audio_io.o \
	  chain/effect_chain.o effects/reverb.o effects/autowah.o \
	  controls/debouncer.o controls/button_input.o controls/led_pattern.o \
	  controls/ui_state.o controls/controls.o controls/circle_gpio.o \
	  link/sfi_protocol.o link/link.o link/circle_link_port.o

# 楽器なしで通信を試すときだけ、次の行の # を外す(1kHz の試験音を送る)
#DEFINE += -DLINK_TEST_TONE

LIBS	+= $(CIRCLEHOME)/lib/sched/libsched.a \
	   $(CIRCLEHOME)/lib/sound/libsound.a \
	   $(CIRCLEHOME)/lib/usb/libusb.a \
	   $(CIRCLEHOME)/lib/input/libinput.a \
	   $(CIRCLEHOME)/lib/fs/libfs.a \
	   $(CIRCLEHOME)/lib/libcircle.a

include ../Rules.mk

-include $(DEPS)