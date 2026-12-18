#include "core/notation/uci.hpp"
#include "core/primitives/board.hpp"
#include "core/primitives/move.hpp"
#include "dottest.hpp"
#include "gtest/gtest.h"

#include <core/generation.hpp>
#include <core/notation/fen.hpp>
#include <core/notation/pieces.hpp>

#include <format>
#include <string>
#include <variant>
#include <algorithm>
#include <filesystem>

namespace core::test {

std::string test_file_path;

class GenerationTest : public ::testing::Test {
   protected:
    bool execute_corruption_test(const Board& board, int depth) {
        if (depth == 0) return true;  // Success


        if (!board.is_valid_position()) {
            ADD_FAILURE() << std::format(
                "Passed invalid board into Corruption Test at depth {}, with "
                "FEN: {}",
                depth, notation::FEN::from_board(board));
        }

        Board copy = board;
        auto moves = generation::generate_moves(copy);

        for (const Move& m : moves) {
            auto s = copy.play(m);

            if (!copy.is_valid_position()) {
                ADD_FAILURE() << std::format(
                    "Board became invalid at depth {} after move {}, "
                    "with "
                    "FEN: {}"
                    "\n Resulted in position: {}",
                    depth, notation::MoveUCI::from_move(m).to_string(),
                    notation::FEN::from_board(board), notation::FEN::from_board(copy));

                return false;  // Stop recursion
            }

            copy.unplay(m, s);

            if (board != copy) {
                ADD_FAILURE() << std::format(
                    "Board mismatch after unmaking move at depth {} after move "
                    "{}::\n"
                    "\toriginal: {}\n"
                    "\tcopy:     {}\n",
                    depth, notation::MoveUCI::from_move(m).to_string(),
                    notation::FEN::from_board(board),
                    notation::FEN::from_board(copy));
                return false;  // Stop recursion
            }
        }

        for (const Move& m : moves) {
            auto s = copy.play(m);
            if (!execute_corruption_test(copy, depth - 1)) {
                return false;  // Propagate failure up
            }
            copy.unplay(m, s);
        }

        return true;
    }

    void execute_expect_count_test(
        const dottest::ExpectCountTest& instruction, const Board& board) {
        auto moves = generation::generate_moves(board);

        for (Piece piece : Piece::All) {
            int produced_count = std::ranges::count_if(
                moves, [&](Move move) { return move.moved == piece; });

            std::string piece_name = notation::piece_toname(piece);
            int expected_count = instruction.pieces[piece];

            EXPECT_EQ(produced_count, expected_count)
                << std::format("FEN: {}\n", notation::FEN::from_board(board))
                << std::format("Expected {} moves: {}, got: {}", piece_name,
                       expected_count, produced_count);
        }
    }

    void execute_expect_moves_test(
            std::string_view fen,
            const std::vector<core::Move>& moves,
            const std::vector<notation::MoveUCI>& expected
            ) {

        for (auto expt : expected) {
            bool is_generated = false;
            
            for (auto move : moves) {
                if (expt.matches_move(move)) {
                    is_generated = true;
                    break;
                }
            }

            if (!is_generated) {
                ADD_FAILURE() << std::format(
                    "MISSING MOVE:: Movement {} was expected in {}, but it wasn't generated.",
                    expt.to_string(), fen
                    );
            }
        }
    }

    void execute_illegal_moves_test(
            std::string_view fen,
            const std::vector<core::Move>& moves,
            const std::vector<notation::MoveUCI>& illegal
            ) {

        for (auto ill : illegal) {
            bool is_generated = false;
            
            for (auto move : moves) {
                if (ill.matches_move(move)) {
                    is_generated = true;
                    break;
                }
            }

            if (is_generated) {
                ADD_FAILURE() << std::format(
                    "ILLEGAL MOVE:: Movement {} was illegal in {}, but it was generated.",
                    ill.to_string(), fen
                    );
            }
        }
    }

    void execute_sequence_test(const dottest::SequenceTest& instruction, Board board) {
        for (auto& expected : instruction.sequence) {
            auto moves = generation::generate_moves(board);

            bool is_generated = false;
            
            for (auto move : moves) {
                if (expected.matches_move(move)) {
                    is_generated = true;

                    board.play(move);

                    break;
                }
            }

            if (!is_generated) {
                FAIL() << std::format(
                    "BROKEN SEQUENCE:: Movement {} was expected in {}, but it wasn't generated.",
                    expected.to_string(), notation::FEN::from_board(board)
                    );
            }
        }
    }

   public:
    static core::test::dottest::TestFile test_file;
};

class GenerationTestWithParam : public GenerationTest,
                                public ::testing::WithParamInterface<size_t> {};

// Runs all the instructions of a given test case
TEST_P(GenerationTestWithParam, ExecuteAllInstructions) {
    const dottest::TestCase& test_case = test_file.cases[GetParam()];

    // verify we have instructions
    EXPECT_FALSE(test_case.instructions.empty())
        << "Test case " << GetParam() << " has no instructions";

    // bunch up expected and illegal moves to reduce generation
    std::vector<notation::MoveUCI> expected_moves;
    std::vector<notation::MoveUCI> illegal_moves;

    for (const dottest::TestInstruction& instruction : test_case.instructions) {
        if (std::holds_alternative<dottest::CorruptionTest>(instruction)) {
            const auto& corruption_test =
                std::get<dottest::CorruptionTest>(instruction);

            EXPECT_NO_FATAL_FAILURE({
                execute_corruption_test(
                    test_case.position, corruption_test.depth);
            });

        } else if (std::holds_alternative<dottest::ExpectCountTest>(instruction)) {
            const auto& expect_count_test =
                std::get<dottest::ExpectCountTest>(instruction);

            EXPECT_NO_FATAL_FAILURE({
                execute_expect_count_test(
                    expect_count_test, test_case.position);
            });
        } else if (std::holds_alternative<dottest::ExpectMoveTest>(instruction)) {
            const auto& expect_move_test =
                std::get<dottest::ExpectMoveTest>(instruction);

            expected_moves.emplace_back(expect_move_test.move);
        } else if (std::holds_alternative<dottest::SequenceTest>(instruction)) {
            const auto& expect_sequence_test =
                std::get<dottest::SequenceTest>(instruction);

            execute_sequence_test(expect_sequence_test, test_case.position);
        } else if (std::holds_alternative<dottest::IllegalMove>(instruction)) {
            const auto& illegal_move_test =
                std::get<dottest::IllegalMove>(instruction);

            illegal_moves.emplace_back(illegal_move_test.move);
        }

        auto fen = notation::FEN::from_board(test_case.position);
        auto moves = generation::generate_moves(test_case.position);

        EXPECT_NO_FATAL_FAILURE({
                execute_expect_moves_test(
                    fen, moves, expected_moves);
        });

        EXPECT_NO_FATAL_FAILURE({
                execute_illegal_moves_test(
                    fen, moves, illegal_moves);
        });
    }
}

// Instantiate the tests with all cases
INSTANTIATE_TEST_SUITE_P(AllCases, GenerationTestWithParam,

    // generate consecutive indices
    ::testing::Range<size_t>(
        0, []() { return GenerationTest::test_file.cases.size(); }()),

    [](const ::testing::TestParamInfo<size_t>& info) {
        return "Case_" + std::to_string(info.param);
    });

}  // namespace core::test

core::test::dottest::TestFile core::test::GenerationTest::test_file;

int main(int argc, char** argv) {
    core::test::test_file_path =
        (std::filesystem::canonical(argv[0]).parent_path() / "cases.test")
            .string();

    core::test::GenerationTest::test_file =
        core::test::dottest::read_test_file(core::test::test_file_path);

    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
