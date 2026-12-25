#include "DigitalSignalProcessing/Controls/Potentiometer.h"
#include "DigitalSignalProcessing/Log.h"

Potentiometer::Potentiometer(IHAL* HAL, uint8_t Pin, uint16_t UpdateRate, bool FilterSwings)
	: Control(HAL, Pin, IHAL::PinModes::AnalogInput, UpdateRate),
	m_FilterSwings(FilterSwings),
	m_CalibrationMin(0),
	m_CalibrationMax(1),
	m_Value(-1),
	m_Precision(0),
	m_PrecisionScale(1)
{
	ASSERT(HAL->IsAnAnalogPin(Pin), "Pin %i is not an analog pin", Pin);

	if (m_FilterSwings)
		BiquadFilter<float, MIN_SAMPLE_RATE>::SetLowPassCoefficients(&m_Filter, Frequency(UpdateRate), QUALITY_FACTOR_CRITICAL_DAMPING);

	SetCalibrationValues(0, 1);
	SetPrecision(4);
}

void Potentiometer::SetPrecision(cc_uint8_t<1, 4> Precision)
{
	m_Precision = Precision;
	m_PrecisionScale = Math::Power(10, m_Precision);
}

void Potentiometer::Update(void)
{
	float prevValue = m_Value;

	m_Value = Math::Clamp01(Math::Map((float)AnalogRead(), m_CalibrationMin, m_CalibrationMax, 0.0F, 1.0F));
	if (m_FilterSwings)
	{
		if (0 < m_Value && m_Value < 1)
		{
			m_Filter.Process(&m_Value, 1);
			m_Value = Math::Clamp01(m_Value);
		}
	}

	m_Value = (uint16_t)(m_Value * m_PrecisionScale) / m_PrecisionScale;

	if (m_FilterSwings)
	{
		if (Math::Absolute(prevValue - m_Value) < 0.005F)
			return;
	}
	else if (m_Value == prevValue)
		return;

	Log::WriteDebug("Potentiometer", "Potentiometer GPIOPins::Pin%i value: " DOUBLE_FORMAT ", diff " DOUBLE_FORMAT, GetPin(), DOUBLE_VALUE(m_Value), DOUBLE_VALUE(Math::Absolute(prevValue - m_Value)));

	m_OnChanged(m_Value);
}