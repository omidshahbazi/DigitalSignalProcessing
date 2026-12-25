#pragma once
#ifndef POTENTIOMETER_H
#define POTENTIOMETER_H

#include "Control.h"
#include "DigitalSignalProcessing/Filters/BiquadFilter.h"

class Potentiometer : public Control
{
public:
	typedef FixedFunction<void(float)> EventHandler;

public:
	Potentiometer(IHAL* HAL, uint8_t Pin, uint16_t UpdateRate, bool FilterSwings = false);

	float GetValue(void) const
	{
		return m_Value;
	}

	void SetOnChangedListener(EventHandler Listener)
	{
		m_OnChanged = Listener;
	}

	void SetCalibrationValues(cc_ratio_t Min, cc_ratio_t Max)
	{
		ASSERT_VALUE_LESS_EQUAL(Min, Max);

		m_CalibrationMin = Min;
		m_CalibrationMax = Max;
	}

	// Number of decimals to keep, the rest is cut off (0.968 with 2 becomes 0.96)
	void SetPrecision(cc_uint8_t<1, 4> Precision);
	uint8_t GetPrecision(void) const
	{
		return m_Precision;
	}

	float GetCalibrationMin(void) const
	{
		return m_CalibrationMin;
	}

	float GetCalibrationMax(void) const
	{
		return m_CalibrationMax;
	}

protected:
	void Update(void) override;

private:
	BiquadFilter<float, MIN_SAMPLE_RATE> m_Filter;
	bool m_FilterSwings;
	float m_Value;
	float m_CalibrationMin;
	float m_CalibrationMax;
	uint8_t m_Precision;
	float m_PrecisionScale;
	EventHandler m_OnChanged;
};

#endif