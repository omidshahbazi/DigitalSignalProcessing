#pragma once
#ifndef REVERB_H
#define REVERB_H

#include "IDSP.h"
#include "DigitalSignalProcessing/Filters/BufferFilter.h"

template <typename T, uint32_t SampleRate, uint16_t MaxDelayTime>
class Reverb : public IDSP<T, SampleRate>
{
public:
	Reverb(void)
		: m_WetRate(0)
	{
		m_Buffer.SetOutputMixRate(1);
		SetDelayTime(500 ms);
		SetFeedback(dBGain(-6.02));
	}

	void SetDelayTime(cc_time_ns<0, MaxDelayTime s_to_ns> Value)
	{
		m_Buffer.SetTime(Value);
	}
	float GetDelayTime(void) const
	{
		return m_Buffer.GetTime();
	}

	void SetFeedback(cc_dBGain<SILENCE_GAIN_VALUE, NORMAL_GAIN_VALUE> Value)
	{
		m_Buffer.SetFeedback(Value);
	}
	dBGain GetFeedback(void) const
	{
		return m_Buffer.GetFeedback();
	}

	void SetWetRate(cc_ratio_t Value)
	{
		m_WetRate = Value;
	}
	float GetWetRate(void) const
	{
		return m_WetRate;
	}

	void Clear(void)
	{
		m_Buffer.Clear();
	}

	void Process(T* Buffer, uint8_t Count) override
	{
		for (uint8_t i = 0; i < Count; ++i)
			Buffer[i] = Mix(Buffer[i], m_Buffer.Record(Buffer[i]));
	}

protected:
	T Mix(T A, T B) override
	{
		return Math::AdditiveMix(A, B, m_WetRate);
	}

private:
	BufferFilter<T, SampleRate, MaxDelayTime> m_Buffer;
	float m_WetRate;
};

#endif
