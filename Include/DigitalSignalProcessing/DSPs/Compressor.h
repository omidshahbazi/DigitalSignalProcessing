#pragma once
#ifndef COMPRESSOR_H
#define COMPRESSOR_H

#include "IDSP.h"
#include "DigitalSignalProcessing/Debug.h"
#include "DigitalSignalProcessing/Math.h"
#include "DigitalSignalProcessing/Filters/EnvelopeFollowerFilter.h"

template <typename T, uint32_t SampleRate>
class Compressor : public IDSP<T, SampleRate>
{
public:
	Compressor(void)
	{
		SetAttackTime(10 ms);
		SetReleaseTime(100 ms);
		SetRatio(1);
		SetThreshold(dBGain(-18));
		SetMakeupGain(NORMAL_GAIN);
	}

	void SetAttackTime(cc_time_ns<100 us_to_ns, 500 ms_to_ns> Value)
	{
		m_EnvelopeFollowerFilter.SetAttackTime(Value);
	}
	float GetAttackTime(void) const
	{
		return m_EnvelopeFollowerFilter.GetAttackTime();
	}

	void SetReleaseTime(cc_time_ns<10 ms_to_ns, 2 s_to_ns> Value)
	{
		m_EnvelopeFollowerFilter.SetReleaseTime(Value);
	}
	float GetReleaseTime(void) const
	{
		return m_EnvelopeFollowerFilter.GetReleaseTime();
	}

	void SetRatio(cc_ratio_t Value)
	{
		m_Ratio = Value;

		m_ReductionPower = (1 / Math::Lerp(1, 10, m_Ratio)) - 1;
	}
	float GetRatio(void) const
	{
		return m_Ratio;
	}

	void SetThreshold(cc_dBGain<MIN_GAIN_VALUE, NORMAL_GAIN_VALUE> Value)
	{
		m_Threshold = Value;
		m_LinearThreshold = m_Threshold;
	}
	dBGain GetThreshold(void) const
	{
		return m_Threshold;
	}

	void SetMakeupGain(cc_dBGain<NORMAL_GAIN_VALUE, 24> Value)
	{
		m_MakeupGain = Value;
		m_LinearMakeupGain = m_MakeupGain;
	}
	dBGain GetMakeupGain(void) const
	{
		return m_MakeupGain;
	}

	void Process(T* Buffer, uint8_t Count) override
	{
		for (uint8_t i = 0; i < Count; ++i)
		{
			const float envelope = m_EnvelopeFollowerFilter.Process(Buffer[i]);

			float gain = m_LinearMakeupGain;
			if (envelope > m_LinearThreshold)
				gain *= Math::Power(envelope / m_LinearThreshold, m_ReductionPower);

			Buffer[i] *= gain;
		}
	}

private:
	EnvelopeFollowerFilter<T, SampleRate> m_EnvelopeFollowerFilter;
	float m_Ratio;
	float m_ReductionPower;
	dBGain m_Threshold;
	LinearGain m_LinearThreshold;
	dBGain m_MakeupGain;
	LinearGain m_LinearMakeupGain;
};

#endif