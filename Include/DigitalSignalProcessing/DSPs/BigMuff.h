#pragma once
#ifndef BIG_MUFF_H
#define BIG_MUFF_H

#include "IDSP.h"
#include "DigitalSignalProcessing/Math.h"
#include "DigitalSignalProcessing/Filters/UpSamplerFilter.h"
#include "DigitalSignalProcessing/Filters/ResistorCapacitorFilter.h"
#include "DigitalSignalProcessing/Filters/GainStageFilter.h"
#include "DigitalSignalProcessing/Filters/DiodeClipperFilter.h"
#include "DigitalSignalProcessing/Filters/ToneStackFilter.h"

struct BigMuffSettings
{
public:
	Frequency InputHighPassFrequency = Frequency(30);

	dBGain MinDrive = dBGain(20);
	dBGain MaxDrive = dBGain(40);
	dBGain SecondStageGain = dBGain(30);

	Frequency InterStageHighPassFrequency = Frequency(100);

	cc_ratio_t ClipperAsymmetry = 0;

	Frequency PostLowPassFrequency = Frequency(8 KHz);

	Frequency ToneLowPassFrequency = Frequency(300);
	Frequency ToneHighPassFrequency = Frequency(1.5 KHz);

	pfloat OutputCompensation = 1;

	Frequency OutputHighPassFrequency = Frequency(5);
};

template <typename T, uint32_t SampleRate, typename Clipper>
class BigMuff : public IDSP<T, SampleRate>
{
public:
	BigMuff(const BigMuffSettings& Settings) :
		m_Settings(Settings)
	{
		m_InputFilter.SetCutoffFrequency(m_Settings.InputHighPassFrequency);
		m_InterStageFilter.SetCutoffFrequency(m_Settings.InterStageHighPassFrequency);
		m_PostLowPass.SetCutoffFrequency(m_Settings.PostLowPassFrequency);
		m_ToneStackFilter.SetLowPassFrequency(m_Settings.ToneLowPassFrequency);
		m_ToneStackFilter.SetHighPassFrequency(m_Settings.ToneHighPassFrequency);
		m_OutputFilter.SetCutoffFrequency(m_Settings.OutputHighPassFrequency);

		m_FirstStage.GetClipper().SetAsymmetry(m_Settings.ClipperAsymmetry);
		m_SecondStage.GetClipper().SetAsymmetry(m_Settings.ClipperAsymmetry);
		m_SecondStage.SetInputGain(m_Settings.SecondStageGain);

		SetDrive(0.5);
		SetTone(0.5);
		SetGain(NORMAL_GAIN);
	}
	BigMuff(const BigMuffSettings&&) = delete;

	void SetDrive(cc_ratio_t Value)
	{
		m_Drive = Value;

		m_FirstStage.SetInputGain(dBGain::Interpolate(m_Settings.MinDrive, m_Settings.MaxDrive, m_Drive, true));
	}
	float GetDrive(void) const
	{
		return m_Drive;
	}

	void SetTone(cc_ratio_t Value)
	{
		m_ToneStackFilter.SetTone(Value);
	}
	float GetTone(void) const
	{
		return m_ToneStackFilter.GetTone();
	}

	void SetGain(dBGain_12 Value)
	{
		m_Gain = Value;

		m_OutputGain = m_Gain;
		m_OutputGain = LinearGain(m_OutputGain * m_Settings.OutputCompensation);
	}
	dBGain GetGain(void) const
	{
		return m_Gain;
	}

	void Process(T* Buffer, uint8_t Count) override
	{
		m_InputFilter.Process(Buffer, Count);

		T* upBuffer = m_UpSampler.Process(Buffer);
		{
			const uint8_t upCount = m_UpSampler.GetCount();

			m_FirstStage.Process(upBuffer, upCount);
			m_InterStageFilter.Process(upBuffer, upCount);
			m_SecondStage.Process(upBuffer, upCount);

			m_UpSampler.DownSample(Buffer);
		}

		m_PostLowPass.Process(Buffer, Count);

		m_ToneStackFilter.Process(Buffer, Count);

		for (uint8_t i = 0; i < Count; ++i)
			Buffer[i] *= m_OutputGain;

		m_OutputFilter.Process(Buffer, Count);
	}

private:
	const BigMuffSettings& m_Settings;

	HighPassResistorCapacitorFilter<T, SampleRate> m_InputFilter;
	UpSamplerFilter<T, SampleRate, FrameLength, UP_SAMPLE_FACTOR, true> m_UpSampler;
	GainStageFilter<T, UpSampleSampleRate, Clipper> m_FirstStage;
	HighPassResistorCapacitorFilter<T, UpSampleSampleRate> m_InterStageFilter;
	GainStageFilter<T, UpSampleSampleRate, Clipper> m_SecondStage;
	LowPassResistorCapacitorFilter<T, SampleRate> m_PostLowPass;
	ToneStackFilter<T, SampleRate> m_ToneStackFilter;
	HighPassResistorCapacitorFilter<T, SampleRate> m_OutputFilter;

	float m_Drive;
	dBGain m_Gain;
	LinearGain m_OutputGain;
};

template<typename T, uint32_t SampleRate>
using DefaultBigMuff = BigMuff<T, SampleRate, SiliconDiodeClipperFilter<T, SampleRate>>;

#endif