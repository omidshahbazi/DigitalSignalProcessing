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
	static constexpr uint8_t GateCount = 3;

	// Rows r and z come first. Rows n (the candidate) are separate, because r scales their hidden part
	static constexpr uint8_t CandidateGateIndex = 2;

public:
	GRUNetworkFilter(void)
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

		const uint16_t gateRowCount = CandidateGateIndex * hiddenSize;
		const uint8_t inputColumnCount = 1 + m_ConditionCount;

		const float* candidateInputWeights = &m_InputWeights[gateRowCount * inputColumnCount];
		const float* candidateHiddenWeights = &m_HiddenWeights[gateRowCount * hiddenSize];
		const float* candidateHiddenBias = &m_HiddenBias[gateRowCount];
		const T* candidateBias = &m_Bias[gateRowCount];

		for (uint8_t n = 0; n < Count; ++n)
		{
			const T input = Buffer[n];

			T gates[CandidateGateIndex * MaxHiddenSize];
			Math::MultiplyAdd(m_HiddenWeights, gateRowCount, hiddenSize, m_Hidden, m_Bias, gates);

			for (uint16_t r = 0; r < gateRowCount; ++r)
				gates[r] += m_InputWeights[r * inputColumnCount] * input;

			T* resetGate = gates;
			T* updateGate = &gates[hiddenSize];

			Math::Sigmoid(resetGate, 2 * hiddenSize); // The update gate is right after it

			T candidate[MaxHiddenSize];
			Math::MultiplyAdd(candidateHiddenWeights, hiddenSize, hiddenSize, m_Hidden, candidateHiddenBias, candidate);

			for (uint8_t j = 0; j < hiddenSize; ++j)
				candidate[j] = (candidateInputWeights[j * inputColumnCount] * input) + candidateBias[j] + (resetGate[j] * candidate[j]);

			Math::TanH(candidate, hiddenSize);

			T output = m_OutputBias + (m_Skip * input);

			for (uint8_t j = 0; j < hiddenSize; ++j)
			{
				m_Hidden[j] = candidate[j] + (updateGate[j] * (m_Hidden[j] - candidate[j]));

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
		const uint16_t gateRowCount = CandidateGateIndex * HiddenSize;
		const uint8_t inputColumnCount = 1 + m_ConditionCount;

		for (uint16_t r = 0; r < rowCount; ++r)
		{
			// The hidden bias of the candidate has to stay inside r * (...)
			const T bias = m_InputBias[r] + (r < gateRowCount ? m_HiddenBias[r] : 0);

			m_Bias[r] = FoldConditions(bias, &m_InputWeights[(r * inputColumnCount) + 1], Conditions, m_ConditionCount);
		}
	}

	void ClearState(void)
	{
		for (uint8_t i = 0; i < MaxHiddenSize; ++i)
			m_Hidden[i] = 0;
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

	T m_Bias[GateCount * MaxHiddenSize]; // The biases with the conditions folded in

	T m_Hidden[MaxHiddenSize];
};

#endif