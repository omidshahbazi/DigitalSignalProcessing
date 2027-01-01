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
//
// GateCount is the number of gates of the layer. The hidden bias of the first FoldedGateCount gates
// is added to m_Bias as well, the other gates have to apply it themselves.
template <typename T, uint32_t SampleRate, uint8_t GateCount, uint8_t FoldedGateCount, uint8_t MaxHiddenSize, uint8_t MaxConditionCount, uint8_t OutputLimit>
class RecurrentNetworkFilter : public Filter<T, SampleRate>
{
	STATIC_ASSERT(FoldedGateCount <= GateCount, "FoldedGateCount cannot be more than GateCount");
	STATIC_ASSERT(MaxHiddenSize != 0 && MaxHiddenSize % 4 == 0, "MaxHiddenSize must be a multiple of 4");
	STATIC_ASSERT(MaxConditionCount != 0, "MaxConditionCount cannot be 0");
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

public:
	RecurrentNetworkFilter(void)
		: m_HiddenSize(0),
		m_ConditionCount(0),
		m_InputWeights(nullptr),
		m_HiddenWeights(nullptr),
		m_InputBias(nullptr),
		m_HiddenBias(nullptr),
		m_OutputWeights(nullptr),
		m_OutputBias(0),
		m_Skip(0),
		m_Bias{},
		m_Hidden{}
	{
	}

	// The weights are not copied, so they have to stay in memory as long as the model is in use
	void SetData(const Data& Value)
	{
		ASSERT_VALUE_RANGE_ALL_INCLUSIVE(Value.HiddenSize, 4, MaxHiddenSize);
		ASSERT(Value.HiddenSize % 4 == 0, "HiddenSize must be a multiple of 4 [%i]", Value.HiddenSize);
		ASSERT_VALUE_LESS_EQUAL(Value.ConditionCount, MaxConditionCount);

		// Bypass while the model changes
		m_HiddenSize = 0;

		m_ConditionCount = Value.ConditionCount;

		m_InputWeights = Value.InputWeights;
		m_HiddenWeights = Value.HiddenWeights;
		m_InputBias = Value.InputBias;
		m_HiddenBias = Value.HiddenBias;

		m_OutputWeights = Value.OutputWeights;
		m_OutputBias = Value.OutputBias;
		m_Skip = Value.Skip;

		const T zeroConditions[MaxConditionCount] = {};
		UpdateBias(zeroConditions, Value.HiddenSize);

		ClearState();

		m_HiddenSize = Value.HiddenSize;
	}

	void SetBypass(void)
	{
		m_HiddenSize = 0;

		ClearState();
	}

	// One value per condition of the model, in the units it was trained with
	void SetConditions(NotNull<const T> Values)
	{
		ASSERT(m_HiddenSize != 0, "No model is set");

		UpdateBias(Values, m_HiddenSize);
	}

protected:
	// The derived filters are final, so Process calls it directly and not as a virtual function
	virtual void ClearState(void)
	{
		for (uint8_t i = 0; i < MaxHiddenSize; ++i)
			m_Hidden[i] = 0;
	}

	static bool IsValidOutput(T Value)
	{
		return (Value > -OutputLimit && Value < OutputLimit);
	}

private:
	// Folds everything that doesn't change per sample into one bias per row
	void UpdateBias(const T* Conditions, uint8_t HiddenSize)
	{
		const uint16_t rowCount = GateCount * HiddenSize;
		const uint16_t foldedRowCount = FoldedGateCount * HiddenSize;
		const uint8_t inputColumnCount = 1 + m_ConditionCount;

		for (uint16_t r = 0; r < rowCount; ++r)
		{
			T bias = m_InputBias[r];
			if (r < foldedRowCount)
				bias += m_HiddenBias[r];

			const float* conditionWeights = &m_InputWeights[(r * inputColumnCount) + 1];
			for (uint8_t i = 0; i < m_ConditionCount; ++i)
				bias += conditionWeights[i] * Conditions[i];

			m_Bias[r] = bias;
		}
	}

protected:
	uint8_t m_HiddenSize; // 0 in bypass
	uint8_t m_ConditionCount;

	// The model, owned by the caller of SetData
	const float* m_InputWeights; // [Row][Input | Conditions]
	const float* m_HiddenWeights; // [Row][Hidden]
	const float* m_InputBias;
	const float* m_HiddenBias;
	const float* m_OutputWeights;
	float m_OutputBias;
	float m_Skip;

	T m_Bias[GateCount * MaxHiddenSize]; // The biases with the conditions folded in

	T m_Hidden[MaxHiddenSize];
};

#define RECURRENT_NETWORK_FILTER_FORWARD_DECLARATION(GateCount, FoldedGateCount) \
	FILTER_FORWARD_DECLARATION() \
	typedef RecurrentNetworkFilter<T, SampleRate, GateCount, FoldedGateCount, MaxHiddenSize, MaxConditionCount, OutputLimit> RecurrentNetworkBase; \
	typedef typename RecurrentNetworkBase::Data Data; \
protected: \
	using RecurrentNetworkBase::ClearState; \
	using RecurrentNetworkBase::IsValidOutput; \
	using RecurrentNetworkBase::m_HiddenSize; \
	using RecurrentNetworkBase::m_ConditionCount; \
	using RecurrentNetworkBase::m_InputWeights; \
	using RecurrentNetworkBase::m_HiddenWeights; \
	using RecurrentNetworkBase::m_HiddenBias; \
	using RecurrentNetworkBase::m_OutputWeights; \
	using RecurrentNetworkBase::m_OutputBias; \
	using RecurrentNetworkBase::m_Skip; \
	using RecurrentNetworkBase::m_Bias; \
	using RecurrentNetworkBase::m_Hidden;

#endif