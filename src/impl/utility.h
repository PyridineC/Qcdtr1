/**
* @file utility.h
*
* @brief little useful functions
*/
#pragma once

#include <limits>




template<typename Uint>
inline constexpr bool isPowerOf2(Uint integer) {
	static_assert(!std::numeric_limits<Uint>::is_signed, "must pass an unsigned type");
	return integer != 0 && (integer & (integer - 1)) == 0;
}

template<typename Uint>
inline constexpr Uint toPowerOf2Down(Uint integer) {
	static_assert(!std::numeric_limits<Uint>::is_signed, "must pass an unsigned type");
	if (integer == 0) return 0;
	for (unsigned shift = 1; shift < sizeof(Uint) * 8; shift <<= 1)
		integer |= integer >> shift;
	return (integer + 1) >> 1;
}

template<typename Uint>
inline constexpr Uint toPowerOf2Up(Uint integer) {
	static_assert(!std::numeric_limits<Uint>::is_signed, "must pass an unsigned type");
	if (integer == 0) return 1;
	--integer;
	for (unsigned shift = 1; shift < sizeof(Uint) * 8; shift <<= 1) {
		integer |= integer >> shift;
	}
	return ++integer;
}
