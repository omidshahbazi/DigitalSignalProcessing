#pragma once
#ifndef Math_H
#define Math_H

#include <cmath>
#include <limits>
#include <algorithm>
#include "DataTypes.h"
#include "Notes.h"

template<bool FastMath>
class MathImplementation
{
public:
	static constexpr double PI_VALUE = 3.14159265;
	static constexpr double HALF_PI_VALUE = PI_VALUE / 2;
	static constexpr double TWO_PI_VALUE = 2 * PI_VALUE;
	static constexpr double EPSILON = std::numeric_limits<float>::epsilon();
	static constexpr double TO_RADIANS = PI_VALUE / 180;
	static constexpr double TO_DEGREES = 180 / PI_VALUE;
	static constexpr double LOG_NATURAL_2 = 0.69314718;
	static constexpr double HALF_LOG_NATURAL_2 = LOG_NATURAL_2 * 0.5;

	struct MIDIInfo
	{
		float MIDI;
		uint8_t Octave;
	};

private:
	class LookupTable
	{
	private:
		static constexpr uint16_t SinSize = 512;
		static constexpr float SinScale = (SinSize - 1) / TWO_PI_VALUE;

		static constexpr uint16_t TanHSize = 1024;
		static constexpr float TanHRange = 8;
		static constexpr float TanHScale = (TanHSize - 1) / (2 * TanHRange);

		static constexpr uint16_t ATanSize = 512;
		static constexpr float ATanRange = 8;
		static constexpr float ATanScale = (ATanSize - 1) / (2 * ATanRange);

		static constexpr uint16_t LogSize = 512;

	public:
		LookupTable(void)
		{
			static_assert(FastMath, "FastMath is not enabled");

#define FILL_TABLE(Table, ValueExpression, Size) \
			for (uint16_t i = 0; i < Size; i++) \
			{ \
				const float Ratio = (float)i / (Size - 1); \
				Table[i] = ValueExpression; \
			}

			FILL_TABLE(m_SinLUT, std::sin((float)TWO_PI_VALUE * Ratio), SinSize);

			FILL_TABLE(m_TanHLUT, std::tanh(-TanHRange + (2 * TanHRange) * Ratio), TanHSize);
			m_TanHLUT[0] = -1;
			m_TanHLUT[TanHSize - 1] = 1;

			FILL_TABLE(m_ATanLUT, std::atan(-ATanRange + (2 * ATanRange) * Ratio), ATanSize);
			m_ATanLUT[0] = -HALF_PI_VALUE;
			m_ATanLUT[ATanSize - 1] = HALF_PI_VALUE;

			FILL_TABLE(m_LogLUT, std::log(1 + Ratio), LogSize);

#undef FILL_TABLE
		}

		template <typename T>
		inline T Sin(T Value) const
		{
			ASSERT_ON_FLOATING_TYPE(T);

			Value = std::fmod(Value, (T)TWO_PI_VALUE);
			if (Value < 0)
				Value += (T)TWO_PI_VALUE;

			float pos = Value * SinScale;
			uint16_t index = (uint16_t)pos;
			uint16_t next = (index + 1) % SinSize;
			float frac = pos - index;

			return m_SinLUT[index] + (frac * (m_SinLUT[next] - m_SinLUT[index]));
		}

		template <typename T>
		inline T Cos(T Value) const
		{
			return Sin(Value + (T)HALF_PI_VALUE);
		}

		template <typename T>
		inline T TanH(T Value) const
		{
			ASSERT_ON_FLOATING_TYPE(T);

			if (Value <= -TanHRange)
				return -1;
			if (Value >= TanHRange)
				return 1;

			float pos = (Value + TanHRange) * TanHScale;
			uint16_t index = (uint16_t)pos;
			if (index >= TanHSize)
				index = TanHSize - 1;
			uint16_t next = (index < TanHSize - 1) ? index + 1 : index;
			float frac = pos - index;

			return m_TanHLUT[index] + (frac * (m_TanHLUT[next] - m_TanHLUT[index]));
		}

		template <typename T>
		inline T ATan(T Value) const
		{
			ASSERT_ON_FLOATING_TYPE(T);

			if (Value <= -ATanRange)
				return -HALF_PI_VALUE;
			if (Value >= ATanRange)
				return HALF_PI_VALUE;

			float pos = (Value + ATanRange) * ATanScale;
			uint16_t index = (uint16_t)pos;
			if (index >= ATanSize)
				index = ATanSize - 1;
			uint16_t next = (index < ATanSize - 1) ? index + 1 : index;
			float frac = pos - index;

			return m_ATanLUT[index] + (frac * (m_ATanLUT[next] - m_ATanLUT[index]));
		}

		template <typename T>
		inline T Log(T Value) const
		{
			ASSERT_ON_FLOATING_TYPE(T);

			if (Value <= 0)
				return -std::numeric_limits<T>::infinity();

			int n;
			float f = std::frexp((float)Value, &n);

			f *= 2.0f;
			n -= 1;

			float pos = (f - 1.0f) * (LogSize - 1);
			uint16_t index = (uint16_t)pos;
			if (index > LogSize - 2)
				index = LogSize - 2;

			float frac = pos - index;

			float result = m_LogLUT[index] + (frac * (m_LogLUT[index + 1] - m_LogLUT[index]));

			return (T)(result + (n * (float)LOG_NATURAL_2));
		}

	private:
		float m_SinLUT[SinSize];
		float m_TanHLUT[TanHSize];
		float m_ATanLUT[ATanSize];
		float m_LogLUT[LogSize];
	};

	static const LookupTable& GetLUT(void)
	{
		static LookupTable lut;
		return lut;
	}

public:
	template <typename T>
	static bool IsNAN(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		return std::isnan(Value);
	}

	template <typename T>
	static T Absolute(T Value)
	{
		return std::fabs(Value);
	}

	template <typename T, typename U>
	static T Moderate(T X, U Y)
	{
		if constexpr (IS_INTEGRAL(T))
			return X % (T)Y;
		else
			return std::fmod(X, (T)Y);
	}

	template <typename T>
	static int8_t Sign(T Value)
	{
		return (0 < Value) - (Value < 0);
	}

	template <typename Out, typename In>
	static Out Round(In A)
	{
		ASSERT_ON_FLOATING_TYPE(In);
		ASSERT_ON_NOT_FLOATING_TYPE(Out);

		return (Out)(A + (A >= 0 ? (In)0.5 : (In)-0.5));
	}

	template <typename T, typename U>
	static auto Min(T A, U B) -> decltype(A* B)
	{
		return (A < B ? A : B);
	}

	template <typename T, typename U>
	static auto Max(T A, U B) -> decltype(A* B)
	{
		return (A > B ? A : B);
	}

	template <typename T>
	static T Ceil(T Value)
	{
		return std::ceil(Value);
	}

	template <typename T, typename U, typename V>
	static auto Clamp(T Value, U Min, V Max) -> decltype(Value* Min* Max)
	{
		if (Value < Min)
			return Min;

		if (Value > Max)
			return Max;

		return Value;
	}

	template <typename T>
	static auto Clamp01(T Value)
	{
		return Clamp(Value, 0, 1);
	}

	template <typename T>
	static auto ClampSignal(T Value)
	{
		return Clamp(Value, -1, 1);
	}

	template <typename T>
	static auto ClampExcluded0To1(T Value)
	{
		return Clamp(Value, (T)EPSILON, 1);
	}

	template <typename T, typename U, typename V>
	static auto Wrap(T Value, U Min, V Max) -> decltype(Value* Min* Max)
	{
		ASSERT_ON_NOT_FLOATING_TYPE(T);
		ASSERT_ON_NOT_FLOATING_TYPE(U);
		ASSERT_ON_NOT_FLOATING_TYPE(V);

		T rangeSize = Max - Min + 1;

		if (Value < Min)
			Value += rangeSize * ((Min - Value) / rangeSize + 1);

		return Min + (Value - Min) % rangeSize;
	}

	template <typename T, typename U, typename V, typename W>
	static auto Map(T Value, T OldMin, U OldMax, V NewMin, W NewMax) -> decltype(NewMin* NewMax)
	{
		return (Value - OldMin) / (float)(OldMax - OldMin) * (float)(NewMax - NewMin) + NewMin;
	}

	template <typename T, typename U, typename V, typename W>
	static auto MapLinearToLogarithmic(T Value, T OldMin, U OldMax, V NewMin, W NewMax) -> decltype(NewMin* NewMax)
	{
		float newMinLog = Log2(NewMin);
		float newMaxLog = Log2(NewMax);

		return Clamp(Power2(Map(Value, (float)OldMin, (float)OldMax, newMinLog, newMaxLog)), NewMin, NewMax);
	}

	template <typename T, typename U, typename V, typename W>
	static auto MapLogarithmicToLinear(T Value, T OldMin, U OldMax, V NewMin, W NewMax) -> decltype(NewMin* NewMax)
	{
		float oldMinLog = Log2(OldMin);
		float oldMaxLog = Log2(OldMax);

		return Map((float)Log2(Value), oldMinLog, oldMaxLog, (float)NewMin, (float)NewMax);
	}

	template <typename T, typename U>
	static auto Lerp(T Min, U Max, float Time) -> decltype(Min* Max)
	{
		Time = Clamp01(Time);

		return (Min * (1 - Time)) + (Max * Time);
	}

	template <typename T, typename U>
	static auto ExponentialLerp(T Min, U Max, float Time) -> decltype(Min* Max)
	{
		return Min * Power(Max / Min, Time);
	}

	template <typename T, typename U>
	static auto FrequencyDiff(T Min, U Max) -> decltype(Min* Max)
	{
		return Log2(Max / Min);
	}

	template <typename T>
	static T Fraction(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		return Value - (int32_t)Value;
	}

	template <typename T>
	static T Cube(T Value)
	{
		return (Value * Value) * Value;
	}

	template <typename T>
	static T Sin(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		if constexpr (FastMath)
			return (T)GetLUT().Sin(Value);
		else
			return (T)std::sin(Value);
	}

	template <typename T>
	static T ASinH(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		if constexpr (FastMath)
		{
			const T magnitude = Absolute(Value);

			return Sign(Value) * Log(magnitude + SquareRoot(magnitude * magnitude + 1));
		}
		else
			return (T)std::asinh(Value);
	}

	template <typename T>
	static T SinH(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		if constexpr (FastMath)
			return (Exponential(Value) - Exponential(-Value)) / 2;
		else
			return (T)std::sinh(Value);
	}

	template <typename T>
	static T Cos(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		if constexpr (FastMath)
			return (T)GetLUT().Cos(Value);
		else
			return (T)std::cos(Value);
	}

	template <typename T>
	static T TanH(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		if constexpr (FastMath)
			return (T)GetLUT().TanH(Value);
		else
			return (T)std::tanh(Value);
	}

	template <typename T>
	static T Tan(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		return (T)std::tan(Value);
	}

	template <typename T>
	static T ATan(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		if constexpr (FastMath)
			return (T)GetLUT().ATan(Value);
		else
			return (T)std::atan(Value);
	}

	template <typename T>
	static T Log(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		if constexpr (FastMath)
			return (T)GetLUT().Log(Value);
		else
			return std::log(Value);
	}

	template <typename T>
	static T Log2(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		if constexpr (FastMath)
		{
			// union
			// {
			// 	float f;
			// 	uint32_t i;
			// } vx = {(float)Value};
			// union
			// {
			// 	uint32_t i;
			// 	float f;
			// } mx;

			// float exp = (float)((vx.i >> 23) & 0xFF) - 127;

			// mx.i = (vx.i & 0x007FFFFF) | 0x3f800000;

			// float y = mx.f;
			// float log_m = -0.34484843f * y * y + 2.02466578f * y - 1.67487566f;

			// return (T)(exp + log_m);

			return Log(Value) * (T)1.4426950408889634;
		}
		else
			return (T)std::log2f(Value);
	}

	template <typename T>
	static T Log10(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		if constexpr (FastMath)
			return Log2(Value) * (T)0.3010299956639812;
		else
			return (T)std::log10f(Value);
	}

	template <typename T>
	static T Exponential(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		if constexpr (FastMath)
			return Power2(Value * (T)1.4426950408);
		else
			return AccurateExponential(Value);
	}

	template <typename T>
	static T AccurateExponential(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		return (T)std::exp(Value);
	}

	template <typename T>
	static T Sigmoid(T Value)
	{
		return (T)0.5 + ((T)0.5 * TanH((T)0.5 * Value));
	}

	template <typename T, typename U>
	static auto Power(T Value, U N)
	{
		// Don't use std::pow for integer powers, it's slow and heavy
		return powf(Value, N);
	}

	template <typename T>
	static T Power2(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		if constexpr (FastMath)
		{
			float clipp = Value < -126.0f ? -126.0f : Value;
			union
			{
				uint32_t i;
				float f;
			} v;

			int32_t i = (int)clipp;
			float f = clipp - i;
			if (clipp < 0)
			{
				i--;
				f++;
			}

			v.i = (uint32_t)((i + 127) << 23);
			v.f *= (1.0f + 0.69314718f * f + 0.24022650f * f * f);

			return (T)v.f;
		}
		else
			return Power((T)2, Value);
	}

	template <typename T>
	static constexpr bool IsPowerOfTwo(T Value)
	{
		return (Value != 0) && ((Value & (Value - 1)) == 0);
	}

	template <typename T>
	static T SquareRoot(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		return (T)(std::sqrt(Value));
	}

	template <typename T>
	static T dBToLinear(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		return Power((T)10, Value / 20);
	}

	template <typename T>
	static T LinearTodB(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		return 20 * Log10(Value + (T)EPSILON);
	}

	template <typename T>
	static T OctaveToLinear(T Value)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		return Power((T)2, Value);
	}

	template <typename T>
	static T AdditiveMix(T Dry, T Wet, float WetRatio = 1)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		return Dry + (Wet * WetRatio);
	}

	template <typename T>
	static T MultiplicativeMix(T A, T B)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		return A * B;
	}

	template <typename T>
	static T LinearCrossFadeMix(T A, T B, float Ratio)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		return Lerp(A, B, Ratio);
	}

	template <typename T>
	static T ConstantPowerCrossFadeMix(T Dry, T Wet, float WetRatio)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		const float angle = WetRatio * (float)HALF_PI_VALUE;
		const T gainA = cosf(angle);
		const T gainB = sinf(angle);

		return (Dry * gainA) + (Wet * gainB);
	}

	// The integer MIDI note (440 -> 69 (A4))
	// The deviation in cents +/-0.5
	static MIDIInfo FrequencyToMIDI(float Value, float A4Frequency = NOTE_A4)
	{
		MIDIInfo info = {};

		if (Value > 0)
		{
			info.MIDI = Clamp(12 * Log2(Value / A4Frequency) + 69, 0, 128);
			info.Octave = uint8_t(info.MIDI / 12) - 1;
		}

		return info;
	}

	template <typename T, bool ZeroStuffing = true>
	static void UpSample(const T* Input, uint16_t Count, T* Output, uint8_t Ratio)
	{
		if constexpr (ZeroStuffing)
		{
			for (uint16_t i = 0; i < Count * Ratio; ++i)
				Output[i] = 0;

			for (uint16_t i = 0; i < Count; ++i)
				Output[i * Ratio] = Input[i];
		}
		else
		{
			const float InvRatio = 1.0f / Ratio;

			for (uint16_t i = 0; i < Count - 1; ++i)
			{
				T current = Input[i];
				T next = Input[i + 1];

				for (uint16_t j = 0; j < Ratio; ++j)
				{
					float fraction = j * InvRatio;

					Output[i * Ratio + j] = Lerp(current, next, fraction);
				}
			}

			Output[(Count * Ratio) - 1] = Input[Count - 1];
		}
	}

	template <typename T>
	static void UpSampleMakeup(T* Buffer, uint16_t Count, uint8_t Ratio)
	{
		for (uint16_t i = 0; i < Count; ++i)
			Buffer[i] *= Ratio;
	}

	template <typename T, bool ZeroStuffing = true>
	static void DownSample(const T* Input, uint16_t Count, T* Output, uint8_t Ratio)
	{
		uint16_t outputIndex = 0;

		if constexpr (ZeroStuffing)
		{
			for (uint16_t i = 0; i < Count; i += Ratio)
				Output[outputIndex++] = Input[i];
		}
		else
		{
			const float InvRatio = 1.0f / (float)Ratio;

			for (uint16_t i = 0; i < Count; i += Ratio)
			{
				float sum = 0;
				for (uint8_t j = i; j < i + Ratio; ++j)
					sum += (float)Input[j];

				Output[outputIndex++] = (T)(sum * InvRatio);
			}
		}
	}

	template <typename T>
	static T GetMeanValue(T* Buffer, uint16_t Count)
	{
		if (Buffer == nullptr)
			return 0;

		if (Count == 0)
			return 0;

		T* middle = Buffer + (Count / 2);

		std::nth_element(Buffer, middle, Buffer + Count);

		return *middle;
	}

	template <typename T, uint16_t SampleCount>
	static T HannWindow(T Value, uint16_t Index)
	{
		ASSERT_ON_FLOATING_TYPE(T);

		const T window = (T)0.5 * (1 - Cos((T)TWO_PI_VALUE * Index / (SampleCount - 1)));

		return Value * window;
	}

	template <typename T, uint16_t SampleCount>
	static void HannWindow(T* Buffer, uint16_t Count)
	{
		for (uint16_t i = 0; i < Count; ++i)
			Buffer[i] *= HannWindow(Buffer[i], i);
	}

	// Output = Matrix * Vector + Bias, for a row-major matrix whose RowCount is a multiple of 4.
	// Four rows at a time keep four independent sums in flight so the FPU pipeline doesn't stall.
	template <typename T>
	static void MultiplyAdd(const T* Matrix, uint16_t RowCount, uint16_t ColumnCount, const T* Vector, const T* Bias, T* Output)
	{
		for (uint16_t r = 0; r < RowCount; r += 4)
		{
			const T* row0 = &Matrix[r * ColumnCount];
			const T* row1 = row0 + ColumnCount;
			const T* row2 = row1 + ColumnCount;
			const T* row3 = row2 + ColumnCount;

			T sum0 = Bias[r];
			T sum1 = Bias[r + 1];
			T sum2 = Bias[r + 2];
			T sum3 = Bias[r + 3];

			for (uint16_t c = 0; c < ColumnCount; ++c)
			{
				const T value = Vector[c];

				sum0 += row0[c] * value;
				sum1 += row1[c] * value;
				sum2 += row2[c] * value;
				sum3 += row3[c] * value;
			}

			Output[r] = sum0;
			Output[r + 1] = sum1;
			Output[r + 2] = sum2;
			Output[r + 3] = sum3;
		}
	}
};

typedef MathImplementation<false> SlowMath;
typedef MathImplementation<true> FastMath;

#ifdef SLOW_MATH
typedef SlowMath Math;
#else
typedef FastMath Math;
#endif

#endif