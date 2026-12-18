#pragma once

#include <core/primitives/bitboards.hpp>

#include <string>

namespace core::notation {

square strto_square(std::string_view str) noexcept(false);
std::string square_tostr(square square) noexcept(false);

}
