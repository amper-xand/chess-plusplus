#pragma once

#include <core/primitives/pieces.hpp>

#include <string>

namespace core::notation {

std::tuple<Piece, Color> cto_piece(char c) noexcept(false);
char piece_toc(Piece piece, Color color) noexcept(false);
std::string piece_toname(Piece piece) noexcept(false);
Piece name_topiece(std::string_view name);

}
