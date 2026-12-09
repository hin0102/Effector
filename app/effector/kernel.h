#ifndef _kernel_h
#define _kernel_h

#include <circle/actled.h>
#include <circle/koptions.h>
#include <circle/devicenameservice.h>
#include <circle/serial.h>
#include <circle/nulldevice.h>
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
#include "controls/controls.hpp"
#include "controls/circle_gpio.hpp"
#include "link/link.hpp"
#include "link/circle_link_port.hpp"   // CLinkSerial(AvailableForWrite を公開したシリアル)

enum TShutdownMode
{
	ShutdownNone,
	ShutdownHalt,
	ShutdownReboot
};

class CKernel
{
public:
	CKernel (void);
	~CKernel (void);

	boolean Initialize (void);

	TShutdownMode Run (void);

private:
	// do not change this order
	CActLED				m_ActLED;
	CKernelOptions		m_Options;
	CDeviceNameService	m_DeviceNameService;
	CLinkSerial			m_Serial;	// SFiサウンドへの音声転送の専用(ログは流さない)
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
	EffectChain		m_Chain;
	CircleGpio		m_Gpio;
	Controls		m_Controls;

	// ---- SFiサウンドへの音声転送(PC から START が来るまで何も送らない)----
	CNullDevice		m_NullDevice;	// ログの捨て先(シリアルに混ぜないため)
	CircleLinkPort	m_LinkPort;
	Link			m_Link;
};

#endif