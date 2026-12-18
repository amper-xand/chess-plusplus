#include "uci.hpp"

#include "coordinates.hpp"
#include "pieces.hpp"

const core::notation::MoveUCI core::notation::MoveUCI::parse_string(
    std::string_view lan) {
    MoveUCI parsed{65, 65, Piece::NONE};

    parsed.from = notation::strto_square(lan.substr(0, 2));
    parsed.to = notation::strto_square(lan.substr(2, 2));

    if (lan.length() == 5) {
        auto [piece, _] = notation::cto_piece(lan[4]);
        parsed.promotion = piece;
    }

    return parsed;
}

const core::notation::MoveUCI core::notation::MoveUCI::from_move(
    Move move) noexcept(true) {
    return MoveUCI{move.from, move.to, move.promotion};
}

bool core::notation::MoveUCI::matches_move(Move move) const noexcept(true) {
    if (this->from != move.from) return false;
    if (this->to != move.to) return false;
    if (this->promotion != move.promotion) return false;

    return true;
}

const std::string core::notation::MoveUCI::to_string() const {
    auto str = square_tostr(this->from) + square_tostr(this->to);

    if (!this->promotion.isNone()) {
        str += piece_toc(this->promotion, false);
    }

    return str;
}
