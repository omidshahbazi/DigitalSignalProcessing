#include "DigitalSignalProcessing/Controls/ControlBase.h"

ControlBase::ControlBase(IHAL* HAL, uint16_t UpdateRate)
	: m_HAL(HAL),
	m_Enabled(true),
	m_UpdateStep(1000 / UpdateRate),
	m_NextUpdateTime(0)
{}

void ControlBase::SetPinMode(uint8_t Pin, IHAL::PinModes Mode)
{
	m_HAL->SetPinMode(Pin, Mode);
}

cc_ratio_t ControlBase::AnalogRead(uint8_t Pin) const
{
	return m_HAL->AnalogRead(Pin);
}

bool ControlBase::DigitalRead(uint8_t Pin) const
{
	return m_HAL->DigitalRead(Pin);
}

void ControlBase::DigitalWrite(uint8_t Pin, bool Value)
{
	m_HAL->DigitalWrite(Pin, Value);
}

void ControlBase::PWMWrite(uint8_t Pin, cc_ratio_t Value)
{
	m_HAL->PWMWrite(Pin, Value);
}

void ControlBase::Process(void)
{
	if (!m_Enabled)
		return;

	uint32_t time = m_HAL->GetTimeSinceStartupMs();
	if (time < m_NextUpdateTime)
		return;
	m_NextUpdateTime = time + m_UpdateStep;

	Update();
}