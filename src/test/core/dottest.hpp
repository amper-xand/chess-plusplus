#include <core/primitives/board.hpp>
#include <core/notation/uci.hpp>

#include <optional>
#include <string_view>
#include <variant>
#include <vector>

namespace core::test::dottest {

struct CorruptionTest {
    // Plays and restores every available move until certain depth
    uint16_t depth;
};

struct ExpectCountTest {
    // Expects to generate certain number of moves per piece
    // clang-format off
    union { struct {
        uint16_t pawns, knights, bishops, rooks, queens, kings;
    }; uint16_t pieces[6]; };
    // clang-format on
};

struct ExpectMoveTest {
    // Expects to generate a specific move
    notation::MoveUCI move;
};

struct SequenceTest {
    // Expects to generate a sequence of moves
    // ?Expects a final position
    std::vector<notation::MoveUCI> sequence;
    std::optional<core::Board> end;
};

struct IllegalMove {
    // Checks that a given move is not generated
    // that is to say it is illegal
    notation::MoveUCI move;
};

using TestInstruction =
    std::variant<ExpectCountTest, CorruptionTest, ExpectMoveTest, SequenceTest, IllegalMove>;

struct TestCase {
    // A game position with a series of tests
    const core::Board position;
    std::vector<TestInstruction> instructions;
};

struct TestFile {
    // A game containing a series of cases
    std::vector<TestCase> cases;
};

TestFile parse(std::string_view input);
TestFile read_test_file(const std::string& path);

}  // namespace core::test::dottest
