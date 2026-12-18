#include "ascii.hpp"

#include "pieces.hpp"

#include <functional>
#include <ranges>

const std::string core::notation::draw_board_ascii(const Board& board) {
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

        auto tiles_chars =
            std::views::zip_transform(notation::piece_toc, pieces, colors);

        for (auto tile : tiles_chars) {
            str += ' ';
            str += tile;
            str += ' ';
        }

        str += '\n';
    }

    return str;
}
