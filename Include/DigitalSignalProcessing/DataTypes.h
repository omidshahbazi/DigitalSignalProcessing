#pragma once

#ifdef __GNUC__
#include <stdint.h>
#else
#include <cstdint>
#endif

#ifdef ENABLE_TYPE_TRAITS
#include <type_traits>
#endif

#ifdef ENABLE_TYPE_TRAITS
#define ARE_TYPES_THE_SAME(A, B) std::is_same<A, B>::value
#else
#define ARE_TYPES_THE_SAME(A, B) true
#endif

#ifdef ENABLE_TYPE_TRAITS
#define IS_INTEGRAL(A) std::is_integral<A>::value
#else
#define IS_INTEGRAL(A) false
#endif

#ifdef ENABLE_TYPE_TRAITS
#define ASSERT_ON_ONLY_FLOAT_TYPE(T) static_assert(ARE_TYPES_THE_SAME(T, float), "T must be float")
#define ASSERT_ON_FLOATING_TYPE(T) static_assert(ARE_TYPES_THE_SAME(T, float) || ARE_TYPES_THE_SAME(T, double), "T must be float or double")
#define ASSERT_ON_NOT_FLOATING_TYPE(T) static_assert(!ARE_TYPES_THE_SAME(T, float) && !ARE_TYPES_THE_SAME(T, double), "T must not be float or double")
#else
#define ASSERT_ON_ONLY_FLOAT_TYPE(T)
#define ASSERT_ON_FLOATING_TYPE(T)
#define ASSERT_ON_NOT_FLOATING_TYPE(T)
#endif

#ifdef __GNUC__
#define STRINGIFY_PRAGMA(x) _Pragma(#x)
#define BEGIN_PACK(n)       STRINGIFY_PRAGMA(pack(push, n))
#define END_PACK()          STRINGIFY_PRAGMA(pack(pop))
#else
#define BEGIN_PACK(n) __pragma(pack(push, n))
#define END_PACK()    __pragma(pack(pop))
#endif

template <typename T>
struct is_trivially_copyable
{
#if defined(__GNUC__) || defined(_MSC_VER)
	static constexpr bool value = __is_trivially_copyable(T);
#elif defined(ENABLE_TYPE_TRAITS)
	static constexpr bool value = std::is_trivially_copyable<T>::value;
#else
	#error "Trivially copyable type check is not supported on this platform"
#endif
};

template <typename T>
inline constexpr bool is_trivially_copyable_v = is_trivially_copyable<T>::value;

typedef char* str;
typedef const char* cstr;

BEGIN_PACK(1);
struct int24_t
{
private:
	uint8_t m_Bytes[3];

public:
	int24_t(void) = default;

	int24_t(int32_t Value)
	{
		*this = Value;
	}

	int24_t& operator=(int32_t Value)
	{
		m_Bytes[0] = static_cast<uint8_t>(Value & 0xFF);
		m_Bytes[1] = static_cast<uint8_t>((Value >> 8) & 0xFF);
		m_Bytes[2] = static_cast<uint8_t>((Value >> 16) & 0xFF);

		return *this;
	}

	operator int32_t(void) const
	{
		uint32_t value = static_cast<uint32_t>(m_Bytes[0]) |
			(static_cast<uint32_t>(m_Bytes[1]) << 8) |
			(static_cast<uint32_t>(m_Bytes[2]) << 16);

		if (value & 0x00800000)
			value |= 0xFF000000;

		return static_cast<int32_t>(value);
	}
};
END_PACK();

BEGIN_PACK(1);
struct uint24_t
{
private:
	uint8_t m_Bytes[3];

public:
	uint24_t(void) = default;

	uint24_t(uint32_t Value)
	{
		*this = Value;
	}

	uint24_t& operator=(uint32_t Value)
	{
		m_Bytes[0] = static_cast<uint8_t>(Value & 0xFF);
		m_Bytes[1] = static_cast<uint8_t>((Value >> 8) & 0xFF);
		m_Bytes[2] = static_cast<uint8_t>((Value >> 16) & 0xFF);

		return *this;
	}

	operator uint32_t() const
	{
		return static_cast<uint32_t>(m_Bytes[0]) |
			(static_cast<uint32_t>(m_Bytes[1]) << 8) |
			(static_cast<uint32_t>(m_Bytes[2]) << 16);
	}
};
END_PACK();

#define INT24_MAX        8388607
#define UINT24_MAX       0xffffff

#ifdef __GNUC__
static constexpr uint8_t PointerSize = sizeof(uint32_t);
#else
static constexpr uint8_t PointerSize = sizeof(uint64_t);
#endif

#define SIGNED_INTEGER_TYPES() \
	HANDLE_TYPE(int8_t) \
	HANDLE_TYPE(int16_t) \
	HANDLE_TYPE(int24_t) \
	HANDLE_TYPE(int32_t) \
	HANDLE_TYPE(int64_t)

#define UNSIGNED_INTEGER_TYPES() \
	HANDLE_TYPE(uint8_t) \
	HANDLE_TYPE(uint16_t) \
	HANDLE_TYPE(uint24_t) \
	HANDLE_TYPE(uint32_t) \
	HANDLE_TYPE(uint64_t)

#define FLOATING_POINT_TYPES() \
	HANDLE_TYPE(float) \
	HANDLE_TYPE(double)
