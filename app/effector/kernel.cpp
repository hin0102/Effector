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

#ifdef ENABLE_LINK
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
#endif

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
	m_Controls (m_Chain, m_Gpio)
#ifdef ENABLE_MEASURE
	, m_Measure (m_Clock)
#endif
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

#ifdef ENABLE_LINK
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
#else
	// 音声転送なし:今までどおり、シリアル(115200)にログを出す
	if (bOK)
	{
		bOK = m_Serial.Initialize (115200);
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
#endif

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
#ifdef ENABLE_MEASURE
	unsigned nLastTicks = m_Timer.GetTicks ();
	UiMode LastMode = m_Controls.Mode ();	// 前回の状態(測定の開始・終了を見つけるため)
	bool bResultLogged = false;		// 測定の結果をログに出したか
#endif

	for (;;)
	{
		float buffer[BLOCK_SIZE];
#ifdef ENABLE_MEASURE
		float outBuffer[BLOCK_SIZE];	// 測定中にクリック音を書く、出力用の配列
#endif

		if (m_AudioIO.ReadAudioData (buffer))
		{
			UiMode Mode = m_Controls.Mode ();
			const float *pOut = buffer;		// 出力する配列(普段は buffer を書き換えて出す)
			if (Mode == kModeBypass || Mode == kModeEffect)
			{
#ifdef ENABLE_MEASURE
				uint64_t nStartUs = m_Measure.beginBlock ();
				m_Chain.Process (buffer, BLOCK_SIZE);	// OFF のエフェクトは素通り
				m_Measure.endBlock (nStartUs);		// 処理にかかった時間を記録する
#else
				m_Chain.Process (buffer, BLOCK_SIZE);	// OFF のエフェクトは素通り
#endif
			}
#ifdef ENABLE_MEASURE
			else if (Mode == kModeMeasure)
			{
				// クリック音を出し、戻ってきた音を探す(入力をそのまま出力には流さない)
				m_Measure.process (buffer, outBuffer, BLOCK_SIZE);
				pOut = outBuffer;
			}
#endif
			else
			{
				// 異常のとき(測定なしのビルドでは測定中も)は音を出さない
				for (unsigned i = 0; i < BLOCK_SIZE; i++)
				{
					buffer[i] = 0.0f;
				}
			}

			m_AudioIO.WriteAudioData (pOut);

#ifdef ENABLE_LINK
			m_Link.PushAudio (pOut);	// ヘッドホンに書いた後に写す(音を遅らせない)
#endif
		}

		uint32_t nNowMs = (uint32_t) (CTimer::GetClockTicks64 () / 1000);
		if (nNowMs - nLastUiMs >= kControlsIntervalMs)
		{
			nLastUiMs = nNowMs;
			m_Controls.Update (nNowMs);
#ifdef ENABLE_LINK
			m_Link.SetState (MakeStatus (m_Controls.State ()));
#endif

#ifdef ENABLE_MEASURE
			// 測定が終わったら、結果を1回だけログに出す。全部タイムアウトなら普段に戻す
			if (m_Controls.Mode () == kModeMeasure && m_Measure.done () && !bResultLogged)
			{
				bResultLogged = true;
				const LatencyResult &r = m_Measure.result ();
				if (m_Measure.failed ())
				{
					m_Logger.Write (FromKernel, LogWarning, "measure: failed (timeout %u). Check the return cable",
							r.timeoutCount);
					m_Controls.MeasureFailed ();
				}
				else
				{
					m_Logger.Write (FromKernel, LogNotice, "measure: count %u, timeout %u, min %.0f us, max %.0f us, avg %.0f us, jitter %.0f us",
							r.count, r.timeoutCount, r.minUs, r.maxUs, r.avgUs, r.jitterUs);
					m_Logger.Write (FromKernel, LogNotice, "measure: peak %.3f, noise %.3f (threshold %.3f)",
							r.peak, r.noisePeak, kClickDetectThreshold);
				}
			}

			// 状態が「測定」に入った・出た瞬間に、測定を始める・止める
			UiMode NewMode = m_Controls.Mode ();
			if (NewMode != LastMode)
			{
				if (NewMode == kModeMeasure)
				{
					m_Measure.start ();
					bResultLogged = false;
					m_Logger.Write (FromKernel, LogNotice, "measure: start");
				}
				else if (LastMode == kModeMeasure)
				{
					m_Measure.stop ();
					m_Logger.Write (FromKernel, LogNotice, "measure: stop");
				}
				LastMode = NewMode;
			}
#endif
		}

#ifdef ENABLE_MEASURE
		if (m_Timer.GetTicks () - nLastTicks >= HZ)
		{
			nLastTicks += HZ;

			// 1ブロックの処理時間(起動してからの最大と平均、制限時間を超えた回数)
			const ProcessStats &s = m_Measure.stats ();
			m_Logger.Write (FromKernel, LogNotice, "proc: last %u us, max %u us, avg %u us, over %u (limit 2666 us)",
					s.lastUs, s.maxUs, s.avgUs, s.overrunCount);
		}
#endif

#ifdef ENABLE_LINK
		m_Link.Pump (nNowMs);	// PC からの指示を読み、積んだ分を送れるだけ送る(待たない)
#endif

		m_Scheduler.Yield ();
	}

	return ShutdownHalt;
}
