#pragma once
#ifndef FILTER_H
#define FILTER_H

#include "DigitalSignalProcessing/Common.h"

template <typename T, uint32_t SampleRate>
class Filter
{
	ASSERT_ON_FLOATING_TYPE(T);
	ASSERT_ON_SAMPLE_RATE(SampleRate);

public:
	virtual void Process(T *Buffer, uint8_t Count) = 0;

	virtual T Process(T Value)
	{
		Process(&Value, 1);
		return Value;
	}

	virtual T Process(void)
	{
		T dummy = 0;
		Process(&dummy, 1);
		return dummy;
	}
};

#define FILTER_FORWARD_DECLARATION() \
	typedef Filter<T, SampleRate> FilterBase; \
	using FilterBase::Process;

#endif