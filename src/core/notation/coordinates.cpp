#include "coordinates.hpp"
#include "errors.hpp"

#include <format>

core::square core::notation::strto_square(std::string_view str) {
    if (str.length() != 2) {
        throw notation::malformed_data(std::format(  //
            "ERROR:: data='{}' is not of length=2 while parsing core::square",
            str));
    }

    if ((std::string("abcdefgh").find(str[0]) == std::string::npos) ||
        (std::string("12345678").find(str[1]) == std::string::npos)) {
        throw notation::invalid_token(std::format(  //
            "ERROR:: Unexpected token in '{}' while parsing core::square",
            str));
    }

    int file = 'h' - str[0];
    int rank = str[1] - '1';

    return square::at(rank, file);
}

std::string core::notation::square_tostr(square square) {
    char file = std::string("hgfedcba").at(square.column());
    char rank = std::string("12345678").at(square.row());

    return (std::string){file, rank};
}
