#pragma once

#include <cstdint>

namespace core {

typedef uint8_t square_t;
typedef uint64_t bitboard_t;

typedef uint8_t color_t;
typedef uint8_t piece_t;

/**
 * @brief Wraps a literal or primitive type
 * to allow extended behavior
 * while retaining implicit conversions.
 *
 * @tparam type The underlying type to wrap.
 *
 * This class allows derived classes to behave like the wrapped type while
 * adding utility methods.
 * Implicit conversions and pointer access operators
 * are forwarded to the underlying value.
 * Gets optimized out as wrapped type.
 * */
template <typename type>
class LiteralWrapper {
   protected:
    type value_ = 0;

   public:
    constexpr LiteralWrapper(type value) : value_(value) {}

    constexpr operator type &() { return value_; }
    constexpr operator const type &() const { return value_; }

    constexpr type *operator->() { return &value_; }
    constexpr const type *operator->() const { return &value_; }
};

}
