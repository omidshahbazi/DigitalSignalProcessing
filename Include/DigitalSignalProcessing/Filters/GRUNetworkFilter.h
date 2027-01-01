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
class GRUNetworkFilter final : public RecurrentNetworkFilter<T, SampleRate, 3, 2, MaxHiddenSize, MaxConditionCount, OutputLimit>
{
public:
	RECURRENT_NETWORK_FILTER_FORWARD_DECLARATION(3, 2)

private:
	// Rows r and z come first. Rows n (the candidate) are separate, because r scales their hidden part
	static constexpr uint8_t CandidateGateIndex = 2;

public:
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
};

#endif