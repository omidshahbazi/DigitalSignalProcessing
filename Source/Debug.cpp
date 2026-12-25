#ifndef __GNUC__
#include <Windows.h>
#endif

#include "DigitalSignalProcessing/Debug.h"

Debug::CrashHandler Debug::s_Handler = nullptr;

void Debug::SetCrashHandler(CrashHandler Handler)
{
	s_Handler = Handler;
}

bool Debug::IsDebuggerPresent(void)
{
#ifdef __GNUC__
	//const bool IsDebuggerConnected = CoreDebug->DHCSR & CoreDebug_DHCSR_C_DEBUGEN_Msk;
	return true;
#else
	return ::IsDebuggerPresent();
#endif

	return false;
}

void Debug::Crash(void)
{
	s_Handler();
}

void Debug::Break(void)
{
#ifdef __GNUC__
	asm("bkpt 255");

	while (1);
#else
	__debugbreak();
#endif
}

#ifdef ENABLE_ASSERTS
void ValueDebug::OnCompareFailed(cstr Expression, float Value, cstr Operator, float Constraint)
{
	Log::WriteCritical(Expression, "Expected [" FLOAT_FORMAT "] %s [" FLOAT_FORMAT "]", FLOAT_VALUE(Value), Operator, FLOAT_VALUE(Constraint));

	Debug::Crash();

	std::abort();
}

void ValueDebug::OnRangeFailed(cstr Expression, float MinValue, cstr OpMin, float Value, cstr OpMax, float MaxValue)
{
	Log::WriteCritical(Expression, "Expected [" FLOAT_FORMAT "] %s [" FLOAT_FORMAT "] %s [" FLOAT_FORMAT "]", FLOAT_VALUE(MinValue), OpMin, FLOAT_VALUE(Value), OpMax, FLOAT_VALUE(MaxValue));

	Debug::Crash();

	std::abort();
}
#endif