#pragma once
#ifndef GRU_NETWORK_FILTER_H
#define GRU_NETWORK_FILTER_H

#include "RecurrentNetworkFilter.h"

// GRU layer + dense output + skip (see RecurrentNetworkFilter.h).
//   r = sigmoid(W_ir x + b_ir + W_hr h + b_hr)
//   z = sigmoid(W_iz x + b_iz + W_hz h + b_hz)
//   n = tanh(W_in x + b_in + r * (W_hn h + b_hn))
//   h = (1 - z) * n + z * h
template <typename T, uint32_t SampleRate, uint8_t MaxHiddenSize, uint8_t MaxConditionCount, uint8_t OutputLimit = 8>
class GRUNetworkFilter : public RecurrentNetworkFilter<T, SampleRate, OutputLimit>
{
	STATIC_ASSERT(MaxHiddenSize != 0 && MaxHiddenSize % 4 == 0, "MaxHiddenSize must be a multiple of 4");
	STATIC_ASSERT(MaxConditionCount != 0, "MaxConditionCount cannot be 0");

public:
	RECURRENT_NETWORK_FILTER_FORWARD_DECLARATION()

private:
	// r and z share one kernel; n needs its own because r scales its hidden part
	static constexpr uint16_t MaxGateRowCount = 2 * MaxHiddenSize;
	static constexpr uint16_t MaxColumnCount = 1 + MaxHiddenSize;

public:
	GRUNetworkFilter(void)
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
		const uint16_t gateRowCount = 2 * hiddenSize;
		const uint16_t inputColumnCount = 1 + conditionCount;

		// Rows r, z
		for (uint16_t r = 0; r < gateRowCount; ++r)
		{
			const float* inputRow = &Value.InputWeights[r * inputColumnCount];
			const float* hiddenRow = &Value.HiddenWeights[r * hiddenSize];
			T* kernelRow = &m_GateKernel[r * (1 + hiddenSize)];

			kernelRow[0] = inputRow[0];
			for (uint8_t j = 0; j < hiddenSize; ++j)
				kernelRow[1 + j] = hiddenRow[j];

			for (uint8_t i = 0; i < conditionCount; ++i)
				m_GateConditionKernel[r][i] = inputRow[1 + i];

			m_GateBaseBias[r] = Value.InputBias[r] + Value.HiddenBias[r];
		}

		// Rows n
		for (uint8_t j = 0; j < hiddenSize; ++j)
		{
			const uint16_t r = gateRowCount + j;
			const float* inputRow = &Value.InputWeights[r * inputColumnCount];
			const float* hiddenRow = &Value.HiddenWeights[r * hiddenSize];

			m_CandidateInputKernel[j] = inputRow[0];
			for (uint8_t i = 0; i < conditionCount; ++i)
				m_CandidateConditionKernel[j][i] = inputRow[1 + i];
			m_CandidateBaseBias[j] = Value.InputBias[r];

			for (uint8_t k = 0; k < hiddenSize; ++k)
				m_CandidateHiddenKernel[(j * hiddenSize) + k] = hiddenRow[k];
			m_CandidateHiddenBias[j] = Value.HiddenBias[r];
		}

		for (uint8_t j = 0; j < hiddenSize; ++j)
			m_OutputWeights[j] = Value.OutputWeights[j];

		m_OutputBias = Value.OutputBias;
		m_Skip = Value.Skip;

		m_ConditionCount = conditionCount;

		const T zeroConditions[MaxConditionCount] = {};
		Fold(hiddenSize, zeroConditions);

		ClearState();

		m_HiddenSize = hiddenSize;
	}

	void SetBypass(void)
	{
		m_HiddenSize = 0;

		ClearState();
	}

	void SetConditions(NotNull<const T> Values)
	{
		ASSERT(m_HiddenSize != 0, "No model is set");

		Fold(m_HiddenSize, Values);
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

			T gates[MaxGateRowCount];
			Math::MultiplyAdd(m_GateKernel, 2 * hiddenSize, 1 + hiddenSize, m_State, m_GateBias, gates);

			T candidateHidden[MaxHiddenSize];
			Math::MultiplyAdd(m_CandidateHiddenKernel, hiddenSize, hiddenSize, hidden, m_CandidateHiddenBias, candidateHidden);

			const T* resetGate = gates;
			const T* updateGate = &gates[hiddenSize];

			T output = m_OutputBias + (m_Skip * input);

			for (uint8_t j = 0; j < hiddenSize; ++j)
			{
				const T candidate = Math::TanH((m_CandidateInputKernel[j] * input) + m_CandidateBias[j] + (Math::Sigmoid(resetGate[j]) * candidateHidden[j]));

				const T h = candidate + (Math::Sigmoid(updateGate[j]) * (hidden[j] - candidate));
				hidden[j] = h;

				output += m_OutputWeights[j] * h;
			}

			if (!IsValidOutput(output))
			{
				ClearState();
				output = 0;
			}

			Buffer[n] = output;
		}
	}

private:
	void Fold(uint8_t HiddenSize, const T* Values)
	{
		FoldConditions(m_GateBaseBias, m_GateConditionKernel, 2 * HiddenSize, Values, m_ConditionCount, m_GateBias);
		FoldConditions(m_CandidateBaseBias, m_CandidateConditionKernel, HiddenSize, Values, m_ConditionCount, m_CandidateBias);
	}

	void ClearState(void)
	{
		for (uint8_t i = 0; i < MaxColumnCount; ++i)
			m_State[i] = 0;
	}

private:
	uint8_t m_HiddenSize; // 0 in bypass
	uint8_t m_ConditionCount;

	T m_GateKernel[MaxGateRowCount * MaxColumnCount]; // [Row][Input | Hidden]; rows r, z
	T m_GateConditionKernel[MaxGateRowCount][MaxConditionCount];
	T m_GateBaseBias[MaxGateRowCount]; // bias_ih + bias_hh
	T m_GateBias[MaxGateRowCount]; // m_GateBaseBias with the conditions folded in

	T m_CandidateInputKernel[MaxHiddenSize];
	T m_CandidateConditionKernel[MaxHiddenSize][MaxConditionCount];
	T m_CandidateBaseBias[MaxHiddenSize]; // bias_ih
	T m_CandidateBias[MaxHiddenSize]; // m_CandidateBaseBias with the conditions folded in

	T m_CandidateHiddenKernel[MaxHiddenSize * MaxHiddenSize];
	T m_CandidateHiddenBias[MaxHiddenSize]; // bias_hh, stays inside r * (...)

	T m_OutputWeights[MaxHiddenSize];
	T m_OutputBias;
	T m_Skip;

	T m_State[MaxColumnCount]; // [Input | Hidden], the vector m_GateKernel multiplies
};

#endif
