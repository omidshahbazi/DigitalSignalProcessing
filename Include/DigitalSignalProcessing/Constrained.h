#pragma once
#ifndef CONSTRAINED_H
#define CONSTRAINED_H

#include "DataTypes.h"
#include "Debug.h"

typedef int64_t ConstraintValue_t;

#define DEFINE_CONDITIONAL_CONSTRAINTS(Name, Op) \
template<ConstraintValue_t V, ConstraintValue_t Denominator = 1> \
struct Name \
{ \
	STATIC_ASSERT(Denominator > 0, "Denominator must be positive"); \
	static constexpr double Value = static_cast<double>(V) / Denominator; \
	static constexpr const char* Operator = #Op; \
	template<typename T> \
	static constexpr bool Check(T X) \
	{ \
		STATIC_ASSERT(!IS_INTEGRAL(T) || Denominator == 1, "Denominator needs a floating point T"); \
		STATIC_ASSERT(static_cast<T>(V) == V, "Constraint value not representable in T"); \
		return X Op static_cast<T>(Value); \
	} \
}

DEFINE_CONDITIONAL_CONSTRAINTS(Greater, > );
DEFINE_CONDITIONAL_CONSTRAINTS(GreaterEqual, >= );
DEFINE_CONDITIONAL_CONSTRAINTS(Less, < );
DEFINE_CONDITIONAL_CONSTRAINTS(LessEqual, <= );
DEFINE_CONDITIONAL_CONSTRAINTS(NotEqual, != );

template<typename T, typename... Constraints>
class Constrained
{
	STATIC_ASSERT(sizeof...(Constraints) > 0, "At least one constraint is required");

public:
	Constrained(void) = delete;

	constexpr Constrained(T Value)
		: m_Value{ Validate(Value) }
	{}

	template<typename... OtherConstraints>
	constexpr Constrained(Constrained<T, OtherConstraints...> Other)
		: m_Value{ Validate(static_cast<T>(Other)) }
	{}

	Constrained& operator=(T Value)
	{
		m_Value = Validate(Value);
		return *this;
	}

	template<typename... OtherConstraints>
	Constrained& operator=(Constrained<T, OtherConstraints...> Other)
	{
		m_Value = Validate(static_cast<T>(Other));
		return *this;
	}

	constexpr operator T(void) const
	{
		return m_Value;
	}

private:
	template<typename Constraint>
	static constexpr void Validate(T Value)
	{
		ASSERT(Constraint::Check(Value), "Expected [%g] %s [%g]", static_cast<double>(Value), Constraint::Operator, Constraint::Value);
	}

	static constexpr T Validate(T Value)
	{
		(Validate<Constraints>(Value), ...);

		return Value;
	}

	T m_Value;
};

template<typename T>
using non_negative_value = Constrained<T, GreaterEqual<0>>;

template<typename T>
using non_zero_value = Constrained<T, NotEqual<0>>;

template<typename T>
using positive_value = Constrained<T, Greater<0>>;

template<typename T, ConstraintValue_t Min, ConstraintValue_t Max, ConstraintValue_t Denominator = 1>
using cc_range_value = Constrained<T, GreaterEqual<Min, Denominator>, LessEqual<Max, Denominator>>;

template<typename T, ConstraintValue_t Min, ConstraintValue_t Max, ConstraintValue_t Denominator = 1>
using oc_range_value = Constrained<T, Greater<Min, Denominator>, LessEqual<Max, Denominator>>;

template<typename T, ConstraintValue_t Min, ConstraintValue_t Max, ConstraintValue_t Denominator = 1>
using co_range_value = Constrained<T, GreaterEqual<Min, Denominator>, Less<Max, Denominator>>;

template<typename T, ConstraintValue_t Min, ConstraintValue_t Max, ConstraintValue_t Denominator = 1>
using oo_range_value = Constrained<T, Greater<Min, Denominator>, Less<Max, Denominator>>;

#endif