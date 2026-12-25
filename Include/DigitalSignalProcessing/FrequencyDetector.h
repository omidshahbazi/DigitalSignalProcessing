#pragma once
#ifndef FREQUENCY_DETECTOR_H
#define FREQUENCY_DETECTOR_H

#include "Filters/LowPassFilter.h"
#include "Frequency.h"
#include "Math.h"
#include "Memory.h"

// Finds the pitch by comparing the signal with a delayed copy of itself (autocorrelation).
// The delay which gives the best match is the period of the note.
template <typename T, uint32_t SampleRate, uint16_t SampleCount>
class FrequencyDetector
{
	STATIC_ASSERT(Math::IsPowerOfTwo(SampleCount), "SampleCount must be power-of-two");

private:
	// Only one of every few samples is stored, so the same buffer covers a longer time
	static constexpr uint8_t DecimationFactor = 4;
	static constexpr uint32_t DetectionRate = SampleRate / DecimationFactor;
	static constexpr uint16_t FilterCutoff = 2000;

	static constexpr uint16_t MinimumFrequency = 50;
	static constexpr uint16_t MaximumPeriod = DetectionRate / MinimumFrequency;

	static constexpr uint8_t CalculationsPerSecond = 15;
	static constexpr uint16_t CalculationInterval = DetectionRate / CalculationsPerSecond;

	// Half of the buffer is compared with a window of the same size, up to half a buffer later
	static constexpr uint16_t WindowSize = SampleCount / 2;

	static constexpr float SilenceLevel = 0.0001; // RMS
	static constexpr float MinimumSimilarity = 0.8;
	static constexpr float PeakTolerance = 0.9;

	STATIC_ASSERT(MaximumPeriod < WindowSize, "SampleCount is too small to detect MinimumFrequency");
	STATIC_ASSERT(CalculationInterval < SampleCount, "SampleCount is too small for CalculationsPerSecond");

public:
	FrequencyDetector(void)
		: m_Buffer{},
		  m_BufferIndex(0),
		  m_DecimationIndex(0),
		  m_CalculatedIndex(0),
		  m_Frequency(0)
	{
		m_Filter.SetCutoffFrequency(Frequency(FilterCutoff));
	}

	void Process(const T *const Buffer, uint8_t Count)
	{
		for (uint8_t i = 0; i < Count; ++i)
			Process(Buffer[i]);
	}

	void Process(T Value)
	{
		Value = m_Filter.Process(Value);

		if (++m_DecimationIndex < DecimationFactor)
			return;

		m_DecimationIndex = 0;

		m_Buffer[m_BufferIndex] = Value;

		m_BufferIndex = (m_BufferIndex + 1) & (SampleCount - 1);
	}

	// Returns the previous result until enough new samples have arrived, 0 means no note
	Frequency CalculateFrequency(void)
	{
		const uint16_t bufferIndex = m_BufferIndex;

		const uint16_t newSampleCount = (bufferIndex - m_CalculatedIndex) & (SampleCount - 1);
		if (newSampleCount < CalculationInterval)
			return m_Frequency;

		m_CalculatedIndex = bufferIndex;

		T samples[SampleCount];
		for (uint16_t i = 0; i < SampleCount; ++i)
			samples[i] = m_Buffer[(bufferIndex + i) & (SampleCount - 1)];

		const float period = CalculatePeriod(samples);

		m_Frequency = Frequency(period == 0 ? 0 : DetectionRate / period);

		return m_Frequency;
	}

	void Reset(void)
	{
		Memory::Set(m_Buffer, 0, SampleCount);

		m_BufferIndex = 0;
		m_DecimationIndex = 0;
		m_CalculatedIndex = 0;
		m_Frequency = Frequency(0);
	}

private:
	static float CalculatePeriod(const T *const Samples)
	{
		const float energy = Correlate(Samples, Samples);
		if (energy < SilenceLevel * SilenceLevel * WindowSize)
			return 0;

		float similarities[MaximumPeriod + 1];
		CalculateSimilarities(Samples, energy, similarities);

		const uint16_t peak = FindFirstPeak(similarities);
		if (peak == 0)
			return 0;

		float period = FindExactPeak(Samples, energy, peak);

		// The same error is divided by the number of periods, so measure over as many of them as possible
		for (uint16_t count = 2; period * count < WindowSize - 2; count *= 2)
			period = FindExactPeak(Samples, energy, FindClosestPeak(Samples, energy, period * count)) / count;

		return period;
	}

	static void CalculateSimilarities(const T *const Samples, float Energy, float *Similarities)
	{
		float delayedEnergy = Energy;

		for (uint16_t i = 0; i <= MaximumPeriod; ++i)
		{
			Similarities[i] = 2 * Correlate(Samples, Samples + i) / (Energy + delayedEnergy);

			// Slide the delayed window by one sample
			const float oldSample = Samples[i];
			const float newSample = Samples[i + WindowSize];
			delayedEnergy += (newSample * newSample) - (oldSample * oldSample);
		}
	}

	// The first strong peak is the note itself, the next ones are its multiples
	static uint16_t FindFirstPeak(const float *const Similarities)
	{
		// Skip the peak at zero delay, where the signal is compared with itself
		uint16_t start = 1;
		while (start < MaximumPeriod && Similarities[start] > 0)
			++start;

		float highest = 0;
		for (uint16_t i = start; i < MaximumPeriod; ++i)
			highest = Math::Max(highest, Similarities[i]);

		if (highest < MinimumSimilarity)
			return 0;

		for (uint16_t i = start; i < MaximumPeriod; ++i)
		{
			const bool isPeak = (Similarities[i] >= Similarities[i - 1] && Similarities[i] > Similarities[i + 1]);

			if (isPeak && Similarities[i] >= highest * PeakTolerance)
				return i;
		}

		return 0;
	}

	static uint16_t FindClosestPeak(const T *const Samples, float Energy, float Delay)
	{
		const uint16_t center = Math::Round<uint16_t>(Delay);

		uint16_t closest = center;
		float highest = 0;
		for (uint16_t i = center - 1; i <= center + 1; ++i)
		{
			const float similarity = CalculateSimilarity(Samples, Energy, i);
			if (similarity <= highest)
				continue;

			highest = similarity;
			closest = i;
		}

		return closest;
	}

	// Finds the top of the peak between the samples, by fitting a parabola to it
	static float FindExactPeak(const T *const Samples, float Energy, uint16_t Peak)
	{
		const float previous = CalculateSimilarity(Samples, Energy, Peak - 1);
		const float current = CalculateSimilarity(Samples, Energy, Peak);
		const float next = CalculateSimilarity(Samples, Energy, Peak + 1);

		const float curvature = previous - (2 * current) + next;
		if (curvature >= 0)
			return Peak;

		return Peak + (0.5f * (previous - next) / curvature);
	}

	// 1 means the delayed signal is the same, 0 means they are not related
	static float CalculateSimilarity(const T *const Samples, float Energy, uint16_t Delay)
	{
		const T *const delayed = Samples + Delay;

		return 2 * Correlate(Samples, delayed) / (Energy + Correlate(delayed, delayed));
	}

	static float Correlate(const T *const A, const T *const B)
	{
		float sum = 0;

		// Four samples at a time, to spend less time on the loop itself
		for (uint16_t i = 0; i < WindowSize; i += 4)
		{
			sum += A[i] * B[i];
			sum += A[i + 1] * B[i + 1];
			sum += A[i + 2] * B[i + 2];
			sum += A[i + 3] * B[i + 3];
		}

		return sum;
	}

private:
	T m_Buffer[SampleCount];
	uint16_t m_BufferIndex;

	LowPassFilter<T, SampleRate, 2, BiquadFilterDesigns::Butterworth> m_Filter;
	uint8_t m_DecimationIndex;

	uint16_t m_CalculatedIndex;
	Frequency m_Frequency;
};

#endif