#pragma once

#include <core/primitives/board.hpp>

#include <string>

// Forsyth–Edwards Notation
namespace core::notation::FEN {

Board parse_string(std::string_view fen) noexcept(false);

const std::string from_board(const Board& board);

}  // namespace core::notation::FEN
