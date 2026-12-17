#include <algorithm>
#include <core/generation.hpp>

#include "dottest.hpp"
#include "gtest/gtest.h"
// #include <core/notation.hpp>

#include <core/types.hpp>
#include <format>
#include <string>
#include <variant>

#include <gtest/gtest.h>
#define TOML_EXCEPTIONS 0
#include <toml++/toml.hpp>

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
                    depth, notation::MoveLAN::from_move(m).to_string(),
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
                    depth, notation::MoveLAN::from_move(m).to_string(),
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

    for (const dottest::TestInstruction& instruction : test_case.instructions) {
        if (std::holds_alternative<dottest::CorruptionTest>(instruction)) {
            const auto& corruption_test =
                std::get<dottest::CorruptionTest>(instruction);

            EXPECT_NO_FATAL_FAILURE({
                execute_corruption_test(
                    test_case.position, corruption_test.depth);
            });

        } else if (std::holds_alternative<dottest::ExpectCountTest>(
                       instruction)) {
            const auto& expect_count_test =
                std::get<dottest::ExpectCountTest>(instruction);

            EXPECT_NO_FATAL_FAILURE({
                execute_expect_count_test(
                    expect_count_test, test_case.position);
            });
        } else if (std::holds_alternative<dottest::ExpectMoveTest>(
                       instruction)) {
        } else if (std::holds_alternative<dottest::SequenceTest>(instruction)) {
        }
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
