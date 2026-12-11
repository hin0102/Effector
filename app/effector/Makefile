#
# Makefile
#

#ENABLE_RECORDER = 1

CIRCLEHOME = ../..
OBJS	= main.o kernel.o audio/audio_io.o \
	  chain/effect_chain.o effects/reverb.o effects/autowah.o \
	  controls/debouncer.o controls/button_input.o controls/led_pattern.o \
	  controls/ui_state.o controls/controls.o controls/circle_gpio.o

# ---- 機能の切り替え:使わないものは、行の頭に # を付ける ----
#
# ENABLE_LINK    : SFiサウンドへの音声転送(シリアル 3Mbps。ログはシリアルに出さない)
#                  # を付けると、今までどおりシリアル(115200)にログを出す
# ENABLE_MEASURE : 測定(処理時間と、クリック音の往復遅延)
#                  結果はログに出るので、見るときは ENABLE_LINK に # を付ける
ENABLE_LINK = 1
ENABLE_MEASURE = 1

ifeq ($(strip $(ENABLE_LINK)),1)
OBJS	+= link/sfi_protocol.o link/link.o link/circle_link_port.o
DEFINE	+= -DENABLE_LINK
endif

ifeq ($(strip $(ENABLE_MEASURE)),1)
OBJS	+= measure/measure.o measure/click.o measure/click_detector.o
DEFINE	+= -DENABLE_MEASURE
endif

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