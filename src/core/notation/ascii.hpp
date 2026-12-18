#pragma once

#include <core/primitives/board.hpp>

#include <string>

namespace core::notation {
    const std::string draw_board_ascii(const Board& board) noexcept(false);
}
