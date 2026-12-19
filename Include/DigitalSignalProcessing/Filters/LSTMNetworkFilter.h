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
	static constexpr uint16_t MaxColumnCount = 1 + MaxHiddenSize;

public:
	LSTMNetworkFilter(void)
		: m_HiddenSize(0),
		m_ConditionCount(0),
		m_OutputBias(0),
		m_Skip(0)
	{
		ClearState();
	}

	void SetData(const Data& Value)
	{
		AssertData(Value, MaxHiddenSize, MaxConditionCount);

		// Bypass while the weights change
		m_HiddenSize = 0;

		const uint8_t hiddenSize = Value.HiddenSize;
		const uint8_t conditionCount = Value.ConditionCount;
		const uint16_t rowCount = GateCount * hiddenSize;
		const uint16_t inputColumnCount = 1 + conditionCount;

		for (uint16_t r = 0; r < rowCount; ++r)
		{
			const float* inputRow = &Value.InputWeights[r * inputColumnCount];
			const float* hiddenRow = &Value.HiddenWeights[r * hiddenSize];
			T* kernelRow = &m_Kernel[r * (1 + hiddenSize)];

			kernelRow[0] = inputRow[0];
			for (uint8_t j = 0; j < hiddenSize; ++j)
				kernelRow[1 + j] = hiddenRow[j];

			for (uint8_t i = 0; i < conditionCount; ++i)
				m_ConditionKernel[r][i] = inputRow[1 + i];

			m_BaseBias[r] = Value.InputBias[r] + Value.HiddenBias[r];
		}

		for (uint8_t j = 0; j < hiddenSize; ++j)
			m_OutputWeights[j] = Value.OutputWeights[j];

		m_OutputBias = Value.OutputBias;
		m_Skip = Value.Skip;

		m_ConditionCount = conditionCount;

		const T zeroConditions[MaxConditionCount] = {};
		FoldConditions(m_BaseBias, m_ConditionKernel, rowCount, zeroConditions, conditionCount, m_Bias);

		ClearState();

		m_HiddenSize = hiddenSize;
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

		FoldConditions(m_BaseBias, m_ConditionKernel, GateCount * m_HiddenSize, Values, m_ConditionCount, m_Bias);
	}

	void Process(T* Buffer, uint8_t Count) override
	{
		const uint8_t hiddenSize = m_HiddenSize;
		if (hiddenSize == 0)
			return;

		T* hidden = &m_State[1];

		for (uint8_t n = 0; n < Count; ++n)
		{
			const T input = Buffer[n];
			m_State[0] = input;

			T gates[MaxRowCount];
			Math::MultiplyAdd(m_Kernel, GateCount * hiddenSize, 1 + hiddenSize, m_State, m_Bias, gates);

			const T* inputGate = gates;
			const T* forgetGate = &gates[hiddenSize];
			const T* cellGate = &gates[2 * hiddenSize];
			const T* outputGate = &gates[3 * hiddenSize];

			T output = m_OutputBias + (m_Skip * input);

			for (uint8_t j = 0; j < hiddenSize; ++j)
			{
				const T cell = (Math::Sigmoid(forgetGate[j]) * m_Cell[j]) + (Math::Sigmoid(inputGate[j]) * Math::TanH(cellGate[j]));
				m_Cell[j] = cell;

				const T h = Math::Sigmoid(outputGate[j]) * Math::TanH(cell);
				hidden[j] = h;

				output += m_OutputWeights[j] * h;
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
	void ClearState(void)
	{
		for (uint8_t i = 0; i < MaxColumnCount; ++i)
			m_State[i] = 0;

		for (uint8_t i = 0; i < MaxHiddenSize; ++i)
			m_Cell[i] = 0;
	}

private:
	uint8_t m_HiddenSize; // 0 in bypass
	uint8_t m_ConditionCount;

	T m_Kernel[MaxRowCount * MaxColumnCount]; // [Row][Input | Hidden]
	T m_ConditionKernel[MaxRowCount][MaxConditionCount];
	T m_BaseBias[MaxRowCount]; // bias_ih + bias_hh
	T m_Bias[MaxRowCount]; // m_BaseBias with the conditions folded in

	T m_OutputWeights[MaxHiddenSize];
	T m_OutputBias;
	T m_Skip;

	T m_State[MaxColumnCount]; // [Input | Hidden], the vector m_Kernel multiplies
	T m_Cell[MaxHiddenSize];
};

#endif
