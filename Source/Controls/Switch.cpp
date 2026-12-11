#include "DigitalSignalProcessing/Controls/Switch.h"
#include "DigitalSignalProcessing/Debug.h"

// The input must stay at a new level this long before the state changes, for both press and release.
// Time based, so it doesn't depend on how fast the main loop runs.
static constexpr uint32_t DEBOUNCE_TIME_MS = 20;

Switch::Switch(IHAL* HAL, uint8_t Pin)
	: Control(HAL, Pin, IHAL::PinModes::DigitalInput, 1000),
	m_TurnedOn(false),
	m_RawValue(false),
	m_RawChangedTime(0),
	m_TurnedOnTime(0),
	m_HeldTime(0)
{
	ASSERT(HAL->IsADigitalPin(Pin), "Pin %i is not an digital pin", Pin);

	m_TurnedOn = DigitalRead();
	m_RawValue = m_TurnedOn;
	m_RawChangedTime = HAL->GetTimeSinceStartupMs();
}

void Switch::Update(void)
{
	const uint32_t time = GetHAL()->GetTimeSinceStartupMs();

	const bool rawValue = DigitalRead();
	if (rawValue != m_RawValue)
	{
		m_RawValue = rawValue;
		m_RawChangedTime = time;
	}

	bool newValue = m_TurnedOn;
	if (m_RawValue != m_TurnedOn && (time - m_RawChangedTime) >= DEBOUNCE_TIME_MS)
		newValue = m_RawValue;

	if (m_TurnedOn == newValue)
	{
		if (m_TurnedOn)
			m_HeldTime = GetHAL()->GetTimeSinceStartup() - m_TurnedOnTime;

		return;
	}

	m_TurnedOn = newValue;

	if (m_TurnedOn)
	{
		m_TurnedOnTime = GetHAL()->GetTimeSinceStartup();
		m_HeldTime = 0;

		m_OnTurnedOn();
	}
	else
		m_OnTurnedOff(m_HeldTime);

	m_OnStateChanged(m_TurnedOn);

	if (!m_TurnedOn)
	{
		m_HeldTime = 0;
	}
}