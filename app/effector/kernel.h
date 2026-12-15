#ifndef _kernel_h
#define _kernel_h

#include <circle/actled.h>
#include <circle/koptions.h>
#include <circle/devicenameservice.h>
#include <circle/serial.h>
#include <circle/exceptionhandler.h>
#include <circle/interrupt.h>
#include <circle/timer.h>
#include <circle/logger.h>
#include <circle/usb/usbhcidevice.h>
#include <circle/types.h>
#include <circle/sched/scheduler.h>
#include "audio/audio_io.hpp"
#include "effects/reverb.hpp"
#include "effects/autowah.hpp"
#include "effects/fuzz.hpp"
#include "chain/effect_chain.hpp"
#include "chain/dual_effect.hpp"
#include "controls/controls.hpp"
#include "controls/circle_gpio.hpp"
#include "controls/mode_switch.hpp"
#include "measure/measure.hpp"
#include "measure/circle_clock.hpp"

enum TShutdownMode
{
	ShutdownNone,
	ShutdownHalt,
	ShutdownReboot
};
class CLogSerial : public CSerialDevice
{
	public:
		using CSerialDevice::CSerialDevice;
		using CSerialDevice::AvailableForWrite;
};

class CKernel
{
public:
	CKernel (void);
	~CKernel (void);

	boolean Initialize (void);

	TShutdownMode Run (void);

private:
	void SetMicMode (bool bMic);	// 楽器 / マイクを切り替える(エフェクトを差し替えて、全部 OFF に戻す)

	// do not change this order
	CActLED				m_ActLED;
	CKernelOptions		m_Options;
	CDeviceNameService	m_DeviceNameService;
	CLogSerial			m_Serial;
	CExceptionHandler	m_ExceptionHandler;
	CInterruptSystem	m_Interrupt;
	CTimer				m_Timer;
	CLogger				m_Logger;
	CScheduler 			m_Scheduler;
	CUSBHCIDevice		m_USBHCI;

	CAudioIO		m_AudioIO;
	Reverb			m_Reverb;
	
	// ---- エフェクトと controls(この順番を変えない: m_Controls は m_Chain と m_Gpio を使う)----
	Fuzz			m_Fuzz;
	AutoWah			m_AutoWah;
	DualEffect		m_Slot0;	// Fuzz    / Harmony
	DualEffect		m_Slot1;	// AutoWah / Vocoder
	DualEffect		m_Slot2;	// Reverb  / Reverb
	EffectChain		m_Chain;
	CircleGpio		m_Gpio;
	Controls		m_Controls;
	ModeSwitch		m_ModeSwitch;	// m_Gpio を使う
	bool			m_bMicMode;
	float			m_fFade;	// モードを切り替えた直後に、音を 0 から戻すための倍率
	
	// ---- 測定(m_Measure は m_Clock を使うので、この順番を変えない)----
	CircleClock		m_Clock;
	Measure			m_Measure;
};

#endif