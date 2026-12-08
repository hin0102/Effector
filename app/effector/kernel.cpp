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
#include "log/log.hpp"

static CSerialDevice *s_pLogSerial = 0;

static void WriteLogLine (const char *pText, int nLength)
{
	if (s_pLogSerial != 0)
	{
		s_pLogSerial->Write (pText, nLength);
	}
}

static const char FromKernel[] = "kernel";

static const uint32_t kControlsIntervalMs = 5;

static const char *const kModeNames[] = { "Bypass", "Effect", "Measure", "Error" };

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
	m_Controls (m_Chain, m_Gpio)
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
		bOK = m_Serial.Initialize (115200);
	}

	if (bOK)
	{
		s_pLogSerial = &m_Serial;
		Log::Init (WriteLogLine);
	}

	if (bOK)
	{
		CDevice *pTarget = m_DeviceNameService.GetDevice (m_Options.GetLogDevice (), FALSE);
		if (pTarget == 0)
		{
			pTarget = &m_Serial;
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
		Log::Push (bOK ?
		 LogKind::AudioFound : LogKind::AudioNotFound);
	}

	if (bOK)
	{
		Log::Push (LogKind::BootDone);
	}
	else
	{
		m_Logger.Write (FromKernel, LogPanic, "Can not Initialize AudioIO");
	}

	Log::Flush (16);

	return bOK;
}

TShutdownMode CKernel::Run (void)
{
	m_Logger.Write (FromKernel, LogNotice, "Compile time: " __DATE__ " " __TIME__);
	unsigned nTotal = 0;
	unsigned nReadOK = 0;
	unsigned nWriteNG = 0;
	unsigned nLastTicks = m_Timer.GetTicks ();
	uint32_t nLastUiMs = 0;
	unsigned nLastActions = 0;
	const UiState &ui = m_Controls.State ();
	int nPrevMode = ui.Mode ();
	bool bPrevOn[kNumEffects];
	int  nPrevStep[kNumEffects][kNumParams];

	for (int s = 0; s < kNumEffects; s++)
	{
		bPrevOn[s] = ui.Enabled (s);
		for (int p = 0; p < kNumParams; p++)
		{
			nPrevStep[s][p] = ui.Step (s, (ParamId) p);
		}
	}

	for (unsigned nCount = 0; 1; nCount++)
	{
		float buffer[BLOCK_SIZE];

		if (m_AudioIO.ReadAudioData (buffer))
		{
			nReadOK++;
			nTotal++;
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

	if (!m_AudioIO.WriteAudioData (buffer))
	{
		nWriteNG++;
	}
		}
		uint32_t nNowMs = (uint32_t) (CTimer::GetClockTicks64 () / 1000);
		if (nNowMs - nLastUiMs >= kControlsIntervalMs)
		{
			nLastUiMs = nNowMs;
			m_Controls.Update (nNowMs);

			if (m_Serial.AvailableForWrite () >= 96)
			{
				Log::Flush (1);
			}

			if (m_Controls.ActionCount () != nLastActions)
			{
				// nLastActions = m_Controls.ActionCount ();
				// const UiState &ui = m_Controls.State ();
				// int nSel = ui.Selected ();
				// m_Logger.Write (FromKernel, LogNotice, "ui: mode %s, selected %d, on %d%d%d, step %d/%d",
				// 		kModeNames[ui.Mode ()], nSel,
				// 		ui.Enabled (kFuzz), ui.Enabled (kAutoWah), ui.Enabled (kReverb),
				// 		ui.Step (nSel, kParamSpecific), ui.Step (nSel, kParamLevel));

				if (m_Controls.ActionCount () != nLastActions)
				{
					nLastActions = m_Controls.ActionCount ();

					if (ui.Mode () != nPrevMode)
					{
						nPrevMode = ui.Mode ();
						Log::Push (LogKind::Mode, nPrevMode);
					}

					for (int s = 0; s < kNumEffects; s++)
					{
						if (ui.Enabled (s) != bPrevOn[s])
						{
							bPrevOn[s] = ui.Enabled (s);
							Log::Push (LogKind::EffectOnOff, s, bPrevOn[s]);
						}

						int nParam = ui.Step (s, kParamSpecific);

						if (nParam != nPrevStep[s][kParamSpecific])
						{
							nPrevStep[s][kParamSpecific] = nParam;
							Log::Push (LogKind::Param, s, nParam);
						}

						int nLevel = ui.Step (s, kParamLevel);
						
						if (nLevel != nPrevStep[s][kParamLevel])
						{
							nPrevStep[s][kParamLevel] = nLevel;
							Log::Push (LogKind::Volume, s, nLevel);
						}
					}
				}
			}
		}
		if (m_Timer.GetTicks () - nLastTicks >= HZ)
		{
			if (nWriteNG > 0)
			{
				Log::Push (LogKind::Dropout, nWriteNG);
			}
			// m_Logger.Write (FromKernel, LogNotice, "read %u, write NG %u, total %u, inq %u, outq %u, drop %u, ins %u, outmin %u", nReadOK, nWriteNG, nTotal, m_AudioIO.GetInputQueued(), m_AudioIO.GetOutputQueued(), m_AudioIO.GetDroppedFrames(), m_AudioIO.GetInsertedFrames(), m_AudioIO.GetOutputQueuedMin());
			// // unsigned nPk, nFr, nErr, nMin, nMax;
			// m_AudioIO.GetTXStats (&nPk, &nFr, &nErr, &nMin, &nMax);
			// m_Logger.Write (FromKernel, LogNotice, "tx pkt %u, frames %u, err %u, chunk %u-%u, urun %u, orun %u", nPk, nFr, nErr, nMin, nMax, g_nXHCIRingUnderruns, g_nXHCIRingOverruns);
			// 			m_Logger.Write (FromKernel, LogNotice, "fb count %u, value 0x%08X", g_nFeedbackCount, g_nFeedbackLast);
			// g_nFeedbackCount = 0;
			nWriteNG = 0;
			nReadOK = 0;
			nLastTicks += HZ;
					
		}

		m_Scheduler.Yield ();
	}

	return ShutdownHalt;
}