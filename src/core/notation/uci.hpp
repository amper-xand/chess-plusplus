#pragma once

#include <core/primitives/bitboards.hpp>
#include <core/primitives/pieces.hpp>
#include <core/primitives/move.hpp>

#include <string>

namespace core::notation {

// Represents the fields of a move in Long Algebraic Notation (as in UCI)
struct MoveUCI {
    square from;
    square to;
    Piece promotion;

    static const MoveUCI parse_string(std::string_view lan) noexcept(false);
    static const MoveUCI from_move(Move move) noexcept(true);

    bool matches_move(Move move) const noexcept(true);

    const std::string to_string() const;
};

}
