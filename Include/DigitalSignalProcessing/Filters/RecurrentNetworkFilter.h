#pragma once
#ifndef RECURRENT_NETWORK_FILTER_H
#define RECURRENT_NETWORK_FILTER_H

#include "Filter.h"
#include "DigitalSignalProcessing/Math.h"
#include "DigitalSignalProcessing/Debug.h"
#include "DigitalSignalProcessing/NotNull.h"

// Shared parts of LSTMNetworkFilter and GRUNetworkFilter.
//
// Both are one recurrent layer followed by a dense output and a skip path:
//   Output = OutputWeights * Hidden + OutputBias + Skip * Input
// with the same equations and weight order as torch.nn.LSTM and torch.nn.GRU.
//
// The layer input is [Input, Condition 1 .. Condition C], where the conditions are the knobs of
// the modeled device. They only change at control rate, so SetConditions() folds their weights
// into the biases and the per-sample loop only multiplies [Input | Hidden].
template <typename T, uint32_t SampleRate, uint8_t OutputLimit>
class RecurrentNetworkFilter : public Filter<T, SampleRate>
{
	STATIC_ASSERT(OutputLimit != 0, "OutputLimit cannot be 0");

public:
	// The trained model, with the torch tensors as they are.
	// G is the gate count (LSTM 4: i, f, g, o / GRU 3: r, z, n), H the hidden size, C the condition count.
	struct Data
	{
		uint8_t HiddenSize;			 // H, a multiple of 4
		uint8_t ConditionCount;		 // C, can be 0

		NotNull<const float> InputWeights;	 // weight_ih_l0 [G * H][1 + C], columns Input, conditions
		NotNull<const float> HiddenWeights;	 // weight_hh_l0 [G * H][H]
		NotNull<const float> InputBias;		 // bias_ih_l0 [G * H]
		NotNull<const float> HiddenBias;	 // bias_hh_l0 [G * H]

		NotNull<const float> OutputWeights;	 // dense weight [H]
		float OutputBias;			 // dense bias
		float Skip;					 // Input gain added to the output, 0 when the model has no skip
	};

protected:
	static void AssertData(const Data& Value, uint8_t MaxHiddenSize, uint8_t MaxConditionCount)
	{
		ASSERT_VALUE_RANGE_ALL_INCLUSIVE(Value.HiddenSize, 4, MaxHiddenSize);
		ASSERT(Value.HiddenSize % 4 == 0, "HiddenSize must be a multiple of 4 [%i]", Value.HiddenSize);
		ASSERT_VALUE_LESS_EQUAL(Value.ConditionCount, MaxConditionCount);
	}

	static bool IsValidOutput(T Value)
	{
		return (Value > -OutputLimit && Value < OutputLimit);
	}

	// Bias + ConditionWeights * Conditions, for one row
	static T FoldConditions(T Bias, const float* ConditionWeights, const T* Conditions, uint8_t ConditionCount)
	{
		for (uint8_t i = 0; i < ConditionCount; ++i)
			Bias += ConditionWeights[i] * Conditions[i];

		return Bias;
	}
};

#define RECURRENT_NETWORK_FILTER_FORWARD_DECLARATION() \
	FILTER_FORWARD_DECLARATION() \
	typedef RecurrentNetworkFilter<T, SampleRate, OutputLimit> RecurrentNetworkBase; \
	typedef typename RecurrentNetworkBase::Data Data; \
	using RecurrentNetworkBase::AssertData; \
	using RecurrentNetworkBase::IsValidOutput; \
	using RecurrentNetworkBase::FoldConditions;

#endif