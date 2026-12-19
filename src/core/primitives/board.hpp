#pragma once

#include "bitboards.hpp"
#include "pieces.hpp"
#include "move.hpp"

namespace core {
/*
 * Represents pieces distributions and colors
 */
struct Positions {
    // clang-format off
    union  { bitboard colors[2]; 
    struct { bitboard_t black, white; }; };

    union  { bitboard pieces[6];
    struct { bitboard_t pawns, knights, bishops, rooks, queens, kings; }; };

    Positions() : colors{bitboard(0)}, pieces{bitboard(0)} {}

    inline bitboard all() const { return white | black; }

    inline Color color(square index) const {
        return Color::Both[bitboard(white)[index]];
    }

    inline Piece piece(square index) const {
        for (auto piece : Piece::All) {
            if (pieces[piece][index]) return piece;
        }

        return Piece::NONE;
    }

    constexpr inline bool operator==(const Positions &other) const {
        for (auto piece : Piece::All) {
            if (this->pieces[piece] != other.pieces[piece]) return false;
        }

        if (this->white != other.white) return false;

        if (this->black != other.black) return false;

        return true;
    }

    constexpr inline bool is_valid_position() const {
        // check that black and white don't share pieces
        if ((white & black) != 0) return false;

        // check that there are not two pieces in the same spot

        bitboard seen = 0;
        bitboard shared = 0;

        for (auto piece : Piece::All) {
            shared |= seen & pieces[piece];
            seen |= pieces[piece];
        }

        if (shared != 0) return false;

        // check that there are no colorless pieces
        // or pieceless colors

        if ((seen & white) != white) return false;

        if ((seen & black) != black) return false;

        if (all().exclude(seen) != 0) return false;

        return  true;
    }
};


/*
 * Represents the state of a game
 */
struct State {
    Color active_color;

    // clang-format off
    struct Castling {
        bool white_left  : 1;
        bool white_right : 1;
        bool black_left  : 1;
        bool black_right : 1;
    };
    // clang-format on

    State::Castling castling_availability{false, false, false, false};

    // This is a square over which
    // a pawn has just passed
    // while moving two squares
    square en_passant_target_square = square::out_of_bounds;

    // The number of halfmoves since
    // the last capture or pawn advance,
    // used for the fifty-move rule
    uint8_t halfmove_clock = 0;

    // The number of the full moves.
    // It starts at 1 and is incremented after Black's move.
    uint16_t fullmove_number = 1;

    inline bool can_active_castle() const {
        return active_color
            ? (castling_availability.white_left | castling_availability.white_right)
            : (castling_availability.black_left | castling_availability.black_right);
    }

    inline bool get_castling_left() const {
        return active_color ? castling_availability.white_left
                            : castling_availability.black_left;
    }

    inline bool get_castling_right() const {
        return active_color ? castling_availability.white_right
                            : castling_availability.black_right;
    }

    inline void set_castling_left(bool value) {
        (active_color ? castling_availability.white_left
                      : castling_availability.black_left) = value;
    }

    inline void set_castling_right(bool value) {
        (active_color ? castling_availability.white_right
                      : castling_availability.black_right) = value;
    }

    constexpr inline bool operator==(const State &other) const {
        if (this->active_color != other.active_color) return false;

        if (this->halfmove_clock != other.halfmove_clock) return false;

        if (this->en_passant_target_square !=  //
            other.en_passant_target_square)
            return false;

        if (this->castling_availability.white_left !=  //
            other.castling_availability.white_left)
            return false;

        if (this->castling_availability.black_left !=  //
            other.castling_availability.black_left)
            return false;

        if (this->castling_availability.white_right !=
            other.castling_availability.white_right)
            return false;

        if (this->castling_availability.black_right !=
            other.castling_availability.black_right)
            return false;

        return true;
    }
};

/*
 * Represents game state
 * */
struct Board : public Positions, public State {
    Board() : Positions() {}

    const State play(const Move move);
    void unplay(const Move move, const State prev);

    inline bitboard allies() const { return colors[active_color]; }

    inline bitboard allied(Piece piece) const {
        return pieces[piece] & colors[active_color];
    }

    inline bitboard enemies() const { return colors[!active_color]; }

    inline bitboard enemy(Piece piece) const {
        return pieces[piece] & colors[!active_color];
    }

    constexpr inline bool operator==(const Board &other) const {
        return Positions::operator==(other) && State::operator==(other);
    }
};
}
