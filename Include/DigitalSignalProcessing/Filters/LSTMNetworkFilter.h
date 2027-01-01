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
class LSTMNetworkFilter final : public RecurrentNetworkFilter<T, SampleRate, 4, 4, MaxHiddenSize, MaxConditionCount, OutputLimit>
{
public:
	RECURRENT_NETWORK_FILTER_FORWARD_DECLARATION(4, 4)

private:
	static constexpr uint8_t GateCount = 4;
	static constexpr uint16_t MaxRowCount = GateCount * MaxHiddenSize;

public:
	LSTMNetworkFilter(void)
		: m_Cell{}
	{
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

protected:
	void ClearState(void) override
	{
		RecurrentNetworkBase::ClearState();

		for (uint8_t i = 0; i < MaxHiddenSize; ++i)
			m_Cell[i] = 0;
	}

private:
	T m_Cell[MaxHiddenSize];
};

#endif