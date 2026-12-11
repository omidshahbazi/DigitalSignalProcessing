#include "DigitalSignalProcessing/Controls/Control.h"

Control::Control(IHAL* HAL, uint8_t Pin, IHAL::PinModes Mode, uint16_t UpdateRate)
	: ControlBase(HAL, UpdateRate),
	m_Pin(Pin),
	m_State(0)
{
	SetPinMode(m_Pin, Mode);
}

cc_ratio_t Control::AnalogRead(void) const
{
	return ControlBase::AnalogRead(m_Pin);
}

bool Control::DigitalRead(void) const
{
	return ControlBase::DigitalRead(m_Pin);
}

uint8_t Control::DigitalStateRead(void)
{
	m_State <<= 1;
	m_State |= (DigitalRead() ? 1 : 0);
	return m_State;
}

void Control::DigitalWrite(bool Value)
{
	ControlBase::DigitalWrite(m_Pin, Value);
}

void Control::PWMWrite(cc_ratio_t Value)
{
	ControlBase::PWMWrite(m_Pin, Value);
}