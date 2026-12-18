#include "pieces.hpp"

#include "errors.hpp"

#include <format>

std::tuple<core::Piece, core::Color> core::notation::cto_piece(char c) {
    Color color = !!std::isupper(c);

    // clang-format off
    switch (c) {
    case 'p': case 'P':
        return {Piece::PAWNS, color};

    case 'n': case 'N':
        return {Piece::KNIGHTS, color};

    case 'b': case 'B':
        return {Piece::BISHOPS, color};

    case 'r': case 'R':
        return {Piece::ROOKS, color};

    case 'q': case 'Q':
        return {Piece::QUEENS, color};

    case 'k': case 'K':
        return {Piece::KINGS, color};
    }
    // clang-format on

    throw notation::invalid_token(std::format(  //
        "ERROR:: Unexpected character {} when parsing core::Piece", c));
}

char core::notation::piece_toc(Piece piece, Color color) {
    // clang-format off
    switch (piece) {
        case Piece::PAWNS   : return color ? 'P' : 'p';
        case Piece::KNIGHTS : return color ? 'N' : 'n';
        case Piece::BISHOPS : return color ? 'B' : 'b';
        case Piece::ROOKS   : return color ? 'R' : 'r';
        case Piece::QUEENS  : return color ? 'Q' : 'q';
        case Piece::KINGS   : return color ? 'K' : 'k';

        case Piece::NONE: return '-';
    }

    throw notation::invalid_token(std::format( //
                "ERROR:: Could not convert core::Piece {} into char", (piece_t) piece));
    // clang-format on
}

std::string core::notation::piece_toname(Piece piece) {
    if (piece == Piece::PAWNS) return "pawn";
    if (piece == Piece::KNIGHTS) return "knight";
    if (piece == Piece::BISHOPS) return "bishop";
    if (piece == Piece::ROOKS) return "rook";
    if (piece == Piece::QUEENS) return "queen";
    if (piece == Piece::KINGS) return "king";

    if (piece == Piece::NONE) return "none";

    throw notation::invalid_token(std::format(  //
        "ERROR:: Could not map core::Piece {} into name", (piece_t)piece));
}

core::Piece core::notation::name_topiece(std::string_view name) {
    if (name == "pawn") return Piece::PAWNS;
    if (name == "knight") return Piece::KNIGHTS;
    if (name == "bishop") return Piece::BISHOPS;
    if (name == "rook") return Piece::ROOKS;
    if (name == "queen") return Piece::QUEENS;
    if (name == "king") return Piece::KINGS;

    if (name == "none") return Piece::NONE;

    throw notation::invalid_token(
        std::format("ERROR:: Could not map name '{}' into core::Piece", name));
}
