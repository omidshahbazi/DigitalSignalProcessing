#pragma once
#ifndef LSTM_NETWORK_FILTER_H
#define LSTM_NETWORK_FILTER_H

#include "RecurrentNetworkFilter.h"

// LSTM layer + dense output + skip (see RecurrentNetworkFilter.h).
//   i = sigmoid(W_ii x + b_ii + W_hi h + b_hi)
//   f = sigmoid(W_if x + b_if + W_hf h + b_hf)
//   g = tanh(W_ig x + b_ig + W_hg h + b_hg)
//   o = sigmoid(W_io x + b_io + W_ho h + b_ho)
//   c = f * c + i * g
//   h = o * tanh(c)
template <typename T, uint32_t SampleRate, uint8_t MaxHiddenSize, uint8_t MaxConditionCount, uint8_t OutputLimit = 8>
class LSTMNetworkFilter : public RecurrentNetworkFilter<T, SampleRate, OutputLimit>
{
	STATIC_ASSERT(MaxHiddenSize != 0 && MaxHiddenSize % 4 == 0, "MaxHiddenSize must be a multiple of 4");
	STATIC_ASSERT(MaxConditionCount != 0, "MaxConditionCount cannot be 0");

public:
	RECURRENT_NETWORK_FILTER_FORWARD_DECLARATION()

private:
	static constexpr uint8_t GateCount = 4;
	static constexpr uint16_t MaxRowCount = GateCount * MaxHiddenSize;

public:
	LSTMNetworkFilter(void)
		: m_HiddenSize(0),
		m_ConditionCount(0),
		m_InputWeights(nullptr),
		m_HiddenWeights(nullptr),
		m_InputBias(nullptr),
		m_HiddenBias(nullptr),
		m_OutputWeights(nullptr),
		m_OutputBias(0),
		m_Skip(0),
		m_Bias{}
	{
		ClearState();
	}

	// The weights are not copied, so they have to stay in memory as long as the model is in use
	void SetData(const Data& Value)
	{
		AssertData(Value, MaxHiddenSize, MaxConditionCount);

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

	void Process(T* Buffer, uint8_t Count) override
	{
		const uint8_t hiddenSize = m_HiddenSize;
		if (hiddenSize == 0)
			return;

		const uint16_t rowCount = GateCount * hiddenSize;
		const uint8_t inputColumnCount = 1 + m_ConditionCount;

		for (uint8_t n = 0; n < Count; ++n)
		{
			const T input = Buffer[n];

			T gates[MaxRowCount];
			Math::MultiplyAdd(m_HiddenWeights, rowCount, hiddenSize, m_Hidden, m_Bias, gates);

			for (uint16_t r = 0; r < rowCount; ++r)
				gates[r] += m_InputWeights[r * inputColumnCount] * input;

			T* inputGate = gates;
			T* forgetGate = &gates[hiddenSize];
			T* cellGate = &gates[2 * hiddenSize];
			T* outputGate = &gates[3 * hiddenSize];

			Math::Sigmoid(inputGate, 2 * hiddenSize); // The forget gate is right after it
			Math::TanH(cellGate, hiddenSize);
			Math::Sigmoid(outputGate, hiddenSize);

			for (uint8_t j = 0; j < hiddenSize; ++j)
			{
				m_Cell[j] = (forgetGate[j] * m_Cell[j]) + (inputGate[j] * cellGate[j]);
				m_Hidden[j] = m_Cell[j];
			}

			Math::TanH(m_Hidden, hiddenSize);

			T output = m_OutputBias + (m_Skip * input);

			for (uint8_t j = 0; j < hiddenSize; ++j)
			{
				m_Hidden[j] *= outputGate[j];

				output += m_OutputWeights[j] * m_Hidden[j];
			}

			// Restart from silence instead of breaking the rest of the chain
			if (!IsValidOutput(output))
			{
				ClearState();
				output = 0;
			}

			Buffer[n] = output;
		}
	}

private:
	// Folds everything that doesn't change per sample into one bias per row
	void UpdateBias(const T* Conditions, uint8_t HiddenSize)
	{
		const uint16_t rowCount = GateCount * HiddenSize;
		const uint8_t inputColumnCount = 1 + m_ConditionCount;

		for (uint16_t r = 0; r < rowCount; ++r)
		{
			const T bias = m_InputBias[r] + m_HiddenBias[r];

			m_Bias[r] = FoldConditions(bias, &m_InputWeights[(r * inputColumnCount) + 1], Conditions, m_ConditionCount);
		}
	}

	void ClearState(void)
	{
		for (uint8_t i = 0; i < MaxHiddenSize; ++i)
		{
			m_Hidden[i] = 0;
			m_Cell[i] = 0;
		}
	}

private:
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

	T m_Bias[MaxRowCount]; // m_InputBias + m_HiddenBias with the conditions folded in

	T m_Hidden[MaxHiddenSize];
	T m_Cell[MaxHiddenSize];
};

#endif