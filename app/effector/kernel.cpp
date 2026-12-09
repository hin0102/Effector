//
// kernel.cpp
//
// Circle - A C++ bare metal environment for Raspberry Pi
// Copyright (C) 2014-2023  R. Stange <rsta2@o2online.de>
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.
//
#include "kernel.h"
#include <circle/util.h>
#include <assert.h>
#include "config.hpp"
#include "link/sfi_protocol.hpp"

// UiState から、SFiサウンドに知らせる状態(STATUS の中身)を作る
static sfi::Status MakeStatus (const UiState &ui)
{
	sfi::Status s = {};
	s.mode = (uint8_t) ui.Mode ();
	s.selected = ui.Selected () < 0 ? 0xFF : (uint8_t) ui.Selected ();
	for (int e = 0; e < kNumEffects; e++)
	{
		if (ui.Enabled (e))
		{
			s.enabled |= (uint8_t) (1 << e);
		}
		s.steps[e * 2]     = (uint8_t) ui.Step (e, kParamSpecific);
		s.steps[e * 2 + 1] = (uint8_t) ui.Step (e, kParamLevel);
	}
	return s;
}

static const char FromKernel[] = "kernel";

static const uint32_t kControlsIntervalMs = 5;

// extern volatile unsigned g_nXHCIRingUnderruns;
// extern volatile unsigned g_nXHCIRingOverruns;
// extern volatile unsigned g_nFeedbackCount;
// extern volatile unsigned g_nFeedbackLast;

CKernel::CKernel (void) :
	m_Serial (&m_Interrupt),
	m_Timer (&m_Interrupt),
	m_Logger (m_Options.GetLogLevel (), &m_Timer),
	m_USBHCI (&m_Interrupt, &m_Timer, FALSE),
	m_AudioIO (),
	m_Controls (m_Chain, m_Gpio),
	m_Measure (m_Clock)
{
	m_ActLED.Blink (5);	// show we are alive
}

CKernel::~CKernel (void)
{
}

boolean CKernel::Initialize (void)
{
	boolean bOK = TRUE;

	if (bOK)
	{
		bOK = m_Interrupt.Initialize ();
	}

	if (bOK)
	{
		bOK = m_Serial.Initialize (sfi::kBaudRate);	// 3Mbps
	}

	if (bOK)
	{
		m_Serial.SetOptions (0);	// 0x0A の後に 0x0D を足させない(音の数値が壊れるため)
		m_LinkPort.Init (&m_Serial);
		m_Link.Init (&m_LinkPort);
	}

	if (bOK)
	{
		// ログはシリアルに出さない。logdev= があればそこへ、なければ捨てる
		CDevice *pTarget = m_DeviceNameService.GetDevice (m_Options.GetLogDevice (), FALSE);
		if (pTarget == 0 || pTarget == &m_Serial)
		{
			pTarget = &m_NullDevice;
		}

		bOK = m_Logger.Initialize (pTarget);
	}

	if (bOK)
	{
		bOK = m_Timer.Initialize ();
	}

	if (bOK)
	{
		bOK = m_USBHCI.Initialize ();
	}

	if (bOK)
	{
		m_Chain.Add (&m_Fuzz);
		m_Chain.Add (&m_AutoWah);
		m_Chain.Add (&m_Reverb);
		m_Chain.Prepare (SAMPLE_RATE);

		m_Gpio.Initialize ();
		m_Controls.Init ();
	}

	if (bOK)
	{
		bOK = m_AudioIO.Initialize ();
		if (!bOK)
		{
			m_Logger.Write (FromKernel, LogPanic, "Can not Initialize AudioIO");
		}
	}

	return bOK;
}

TShutdownMode CKernel::Run (void)
{
	m_Logger.Write (FromKernel, LogNotice, "Compile time: " __DATE__ " " __TIME__);
	uint32_t nLastUiMs = 0;

	for (;;)
	{
		float buffer[BLOCK_SIZE];
		float outBuffer[BLOCK_SIZE];	// 測定中にクリック音を書く、出力用の配列

		if (m_AudioIO.ReadAudioData (buffer))
		{
			UiMode Mode = m_Controls.Mode ();
			if (Mode == kModeBypass || Mode == kModeEffect)
			{
				m_Chain.Process (buffer, BLOCK_SIZE);
			}
			else
			{
				for (unsigned i = 0; i < BLOCK_SIZE; i++)
				{
					buffer[i] = 0.0f;
				}
			}

			m_AudioIO.WriteAudioData (buffer);

			m_Link.PushAudio (buffer);	// ヘッドホンに書いた後に写す(音を遅らせない)
		}

		uint32_t nNowMs = (uint32_t) (CTimer::GetClockTicks64 () / 1000);
		if (nNowMs - nLastUiMs >= kControlsIntervalMs)
		{
			nLastUiMs = nNowMs;
			m_Controls.Update (nNowMs);
			m_Link.SetState (MakeStatus (m_Controls.State ()));
		}

		m_Link.Pump (nNowMs);	// PC からの指示を読み、積んだ分を送れるだけ送る(待たない)

		m_Scheduler.Yield ();
	}

	return ShutdownHalt;
}
