#pragma once

#include "literal_wrapper.hpp"

namespace core {

typedef uint8_t color_t;
typedef uint8_t piece_t;

struct Color : public LiteralWrapper<color_t> {
   public:
    static constexpr color_t BLACK = false, WHITE = true;

    constexpr Color(color_t color = WHITE) : LiteralWrapper<color_t>(color) {}

    static constexpr color_t Both[]{BLACK, WHITE};

    inline constexpr bool isWhite() const { return value_; }
    inline constexpr bool isBlack() const { return !value_; }
};

struct Piece : public LiteralWrapper<piece_t> {
   public:
    static constexpr piece_t PAWNS = 0, KNIGHTS = 1, BISHOPS = 2, ROOKS = 3,
                             QUEENS = 4, KINGS = 5, NONE = 6;

    constexpr Piece(piece_t piece) : LiteralWrapper<piece_t>(piece) {}

    static constexpr piece_t All[]{
        PAWNS, KNIGHTS, BISHOPS, ROOKS, QUEENS, KINGS};

    inline constexpr bool isPawn() const { return value_ == PAWNS; }
    inline constexpr bool isKnight() const { return value_ == KNIGHTS; }
    inline constexpr bool isBishop() const { return value_ == BISHOPS; }
    inline constexpr bool isRook() const { return value_ == ROOKS; }
    inline constexpr bool isQueen() const { return value_ == QUEENS; }
    inline constexpr bool isKing() const { return value_ == KINGS; }
    inline constexpr bool isNone() const { return value_ == NONE; }
    inline constexpr bool isValid() const { return value_ < NONE; }
};

}
