#
# Makefile
#

#ENABLE_RECORDER = 1

CIRCLEHOME = ../..
OBJS	= main.o kernel.o audio/audio_io.o \
	  chain/effect_chain.o effects/reverb.o effects/autowah.o \
	  effects/mic_input.o effects/harmony.o effects/vocoder.o \
	  controls/debouncer.o controls/button_input.o controls/led_pattern.o \
	  controls/ui_state.o controls/controls.o controls/circle_gpio.o \
	  measure/measure.o measure/click.o measure/click_detector.o \
	  log/log.o

LIBS	+= $(CIRCLEHOME)/lib/sched/libsched.a \
	   $(CIRCLEHOME)/lib/sound/libsound.a \
	   $(CIRCLEHOME)/lib/usb/libusb.a \
	   $(CIRCLEHOME)/lib/input/libinput.a \
	   $(CIRCLEHOME)/lib/fs/libfs.a \
	   $(CIRCLEHOME)/lib/libcircle.a

include ../Rules.mk

-include $(DEPS)