#include "fen.hpp"

#include "errors.hpp"
#include "coordinates.hpp"
#include "pieces.hpp"

#include <format>
#include <functional>
#include <ranges>

namespace core::notation::FEN {

void parse_fieldstr_into(
    Board& target, int index, std::string_view data) noexcept(false);

Board::Positions parse_placement_data(  //
    std::string_view data) noexcept(false);

Color parse_active_color(char c) noexcept(false);

Board::State::Castling parse_castling_availability(  //
    std::string_view str) noexcept(false);

square parse_en_passant_target_square(  //
    std::string_view str) noexcept(false);

}

// Takes a string formated with Forsyth–Edwards Notation
// then it parses every field.
// If the last fields aren't included then it fills them with defaults.
core::Board core::notation::FEN::parse_string(std::string_view fen) {
    Board parsed;

    parsed.active_color = Color::WHITE;
    parsed.castling_availability = {true, true, true, true};
    parsed.en_passant_target_square = square::out_of_bounds;
    parsed.halfmove_clock = 0;
    parsed.fullmove_number = 1;

    auto fields = std::views::split(fen, ' ');

    for (auto const [index, field] : std::views::enumerate(fields)) {
        auto data = std::string_view(field.begin(), field.end());

        try {
            FEN::parse_fieldstr_into(parsed, index, data);
        } catch (...) {
            std::throw_with_nested(notation::parse_error(std::format(  //
                "ERROR:: Failed to parse core::Board '{}'", fen)));
        }
    }

    return parsed;
}

const std::string core::notation::FEN::from_board(const Board& board) {
    using namespace std::placeholders;

    std::string str;

    for (int rank : std::views::iota(0, 8) | std::views::reverse) {
        auto files = std::views::iota(0, 8) | std::views::reverse;
        auto indices =
            files | std::views::transform(std::bind(square::at, rank, _1));

        auto pieces = indices | std::views::transform([&](square index) {
            return board.piece(index);
        });

        auto colors = indices | std::views::transform([&](square index) {
            return board.color(index);
        });

        int empty_tiles_count = 0;

        for (auto [piece, color] : std::views::zip(pieces, colors)) {
            if (piece.isNone()) {
                empty_tiles_count++;
            } else {
                if (empty_tiles_count != 0) {
                    str += '0' + empty_tiles_count;
                    empty_tiles_count = 0;
                }

                str += notation::piece_toc(piece, color);
            }
        }

        if (empty_tiles_count != 0) {
            str += '0' + empty_tiles_count;
        }

        if (rank > 0) str += '/';
    }

    str += ' ';

    str += board.active_color.isWhite() ? 'w' : 'b';

    str += ' ';

    bool some_castle = false;

    if (board.castling_availability.white_right) {
        str += 'K';
        some_castle = true;
    }

    if (board.castling_availability.white_left) {
        str += 'Q';
        some_castle = true;
    }

    if (board.castling_availability.black_right) {
        str += 'k';
        some_castle = true;
    }

    if (board.castling_availability.black_left) {
        str += 'q';
        some_castle = true;
    }

    if (!some_castle) str += '-';

    str += ' ';

    if (board.en_passant_target_square == square::out_of_bounds) {
        str += '-';
    } else {
        str += square_tostr(board.en_passant_target_square);
    }

    // TODO: half move, full move clocks

    return str;
}

// Parses the data of a field and parses it based on its position.
//
// Helper function to fill data during parsing.
void core::notation::FEN::parse_fieldstr_into(
    Board& target, int index, std::string_view data) {
    constexpr int PLACEMENT_DATA = 0;
    constexpr int ACTIVE_COLOR = 1;
    constexpr int CASTLING_AVAILABILITY = 2;
    constexpr int EN_PASSANT_TARGET_SQUARE = 3;
    constexpr int HALF_MOVE_CLOCK = 4;
    constexpr int FULL_MOVE_NUMBER = 5;
    constexpr int INVALID_FIELD = 6;

    auto parse_or_throw =  //
        [](auto&& parser, auto&& value, const char* field_name) {
            try {
                return parser(value);
            } catch (...) {
                std::throw_with_nested(notation::parse_error(std::format(
                    "ERROR:: Failed parsing {} '{}'", field_name, value)));
            }
        };

    if (index == PLACEMENT_DATA) {
        static_cast<Positions&>(target) = parse_or_throw(  //
            FEN::parse_placement_data, data, "PLACEMENT_DATA");
        return;
    }

    if (index == ACTIVE_COLOR) {
        target.active_color = parse_or_throw(  //
            FEN::parse_active_color, data[0], "ACTIVE_COLOR");
        return;
    }

    if (index == CASTLING_AVAILABILITY) {
        target.castling_availability = parse_or_throw(  //
            FEN::parse_castling_availability, data, "CASTLING_AVAILABILITY");
        return;
    }

    if (index == EN_PASSANT_TARGET_SQUARE) {
        target.en_passant_target_square = parse_or_throw(  //
            FEN::parse_en_passant_target_square, data,
            "EN_PASSANT_TARGET_SQUARE");
        return;
    }

    if (index == HALF_MOVE_CLOCK) {
        target.halfmove_clock = parse_or_throw(  //
            [&](std::string_view data) { return std::stoi((std::string)data); },
            data, "HALF_MOVE_CLOCK");
        return;
    }

    if (index == FULL_MOVE_NUMBER) {
        target.fullmove_number = parse_or_throw(  //
            [&](std::string_view data) { return std::stoi((std::string)data); },
            data, "FULL_MOVE_NUMBER");
        return;
    }

    if (index >= INVALID_FIELD) {
        throw notation::malformed_data(
            std::format("ERROR:: Unexpected field '{}'", data));
    }
}

core::Board::Positions core::notation::FEN::parse_placement_data(
    std::string_view data) {
    if (data.find_first_not_of("PNBRQKpnbrqk12345678/") !=
        std::string_view::npos) {
        throw notation::invalid_token(std::format(  //
            "ERROR:: Unexpected token in '{}'"
            "while parsing core::Board::Postions",
            data));
    }

    namespace views = std::views;

    Board::Positions parsed;

    auto ranks = views::split(data, '/');

    if (std::ranges::distance(ranks) != 8) {
        throw notation::malformed_data(std::format(  //
            "ERROR:: Expected field of length `8` got "
            "data='{}' while creating Board",
            ranks));
    }

    int rank = 7;

    for (auto data : ranks) {
        int file = 7;

        for (char d : data) {
            if (std::isdigit(d)) {
                file -= d - '0';
            } else {
                auto [piece, color] = notation::cto_piece(d);

                square index = square::at(rank, file);

                parsed.pieces[piece] |= index.bb();
                parsed.colors[color] |= index.bb();

                file--;
            }
        }

        rank--;
    }

    return parsed;
}

core::Color core::notation::FEN::parse_active_color(char c) {
    if (c == 'w') {
        return Color::WHITE;
    }

    if (c == 'b') {
        return Color::BLACK;
    }

    throw notation::invalid_token(std::format(  //
        "ERROR:: Unexpected character {} while parsing core::Color", c));
}

core::Board::State::Castling core::notation::FEN::parse_castling_availability(
    std::string_view str) {
    if (str.find_first_not_of("KQkq-") != std::string::npos) {
        throw notation::invalid_token(std::format(  //
            "ERROR:: Unexpected token in '{}'"
            "while parsing core::Board::State::Castling",
            str));
    }

    Board::State::Castling castling = {false, false, false, false};

    if (str == "-") {
        return castling;
    }

    if (str.find('K') != std::string::npos) {
        castling.white_right = true;
    }

    if (str.find('k') != std::string::npos) {
        castling.black_right = true;
    }

    if (str.find('Q') != std::string::npos) {
        castling.white_left = true;
    }

    if (str.find('q') != std::string::npos) {
        castling.black_left = true;
    }

    return castling;
}

core::square core::notation::FEN::parse_en_passant_target_square(
    std::string_view str) {
    if (str == "-") {
        return square::out_of_bounds;
    }

    return strto_square(str);
}
