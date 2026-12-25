#pragma once
#ifndef SIGNAL_LEVEL_METER_H
#define SIGNAL_LEVEL_METER_H

#include "Math.h"
#include "Log.h"

template <typename T, uint16_t SampleCount>
class SignalLevelMeter
{
public:
	SignalLevelMeter(void)
		: m_Buffer{},
		  m_BufferIndex(0)
	{
	}

	void Process(T Value)
	{
		m_Buffer[m_BufferIndex] = Value;
		m_BufferIndex = Math::Wrap(m_BufferIndex + 1, 0, SampleCount - 1);
	}

	LinearGain GetMean(void) const
	{
		double sum = 0;
		for (uint16_t i = 0; i < SampleCount; ++i)
			sum += Math::Absolute(m_Buffer[i]);

		return (LinearGain)(sum / SampleCount);
	}

	LinearGain GetMin(void) const
	{
		T min = 1;
		for (uint16_t i = 0; i < SampleCount; ++i)
			if (min > m_Buffer[i])
				min = m_Buffer[i];

		return (LinearGain)min;
	}

	LinearGain GetMax(void) const
	{
		T max = -1;
		for (uint16_t i = 0; i < SampleCount; ++i)
			if (max < m_Buffer[i])
				max = m_Buffer[i];

		return (LinearGain)max;
	}

	LinearGain GetPeak(void) const
	{
		return (LinearGain)Math::Max((float)GetMax(), Math::Absolute((float)GetMin()));
	}

	LinearGain GetRMS(void) const
	{
		T sum = 0;
		for (uint16_t i = 0; i < SampleCount; ++i)
			sum += m_Buffer[i] * m_Buffer[i];

		return (LinearGain)Math::Max(0, Math::SquareRoot(sum / SampleCount));
	}

	T GetCrestFactor(void) const
	{
		return dBGain(GetPeak()) - dBGain(GetRMS());
	}

	void Reset(void)
	{
		Memory::Set(m_Buffer, 0, SampleCount);

		m_BufferIndex = 0;
	}

	void Print(void) const
	{
		float min = dBGain(GetMin());
		float max = dBGain(GetMax());
		float mean = dBGain(GetMean());
		float peak = dBGain(GetPeak());
		float crestFactor = GetCrestFactor();

		Log::WriteInfo("Samples Min: " FLOAT_FORMAT "dB Max: " FLOAT_FORMAT "dB Mean: " FLOAT_FORMAT "dB Peak: " FLOAT_FORMAT "dB Crest Factor: " FLOAT_FORMAT "dB", FLOAT_VALUE(min), FLOAT_VALUE(max), FLOAT_VALUE(mean), FLOAT_VALUE(peak), FLOAT_VALUE(crestFactor));
	}

private:
	T m_Buffer[SampleCount];
	uint16_t m_BufferIndex;
};
#endif