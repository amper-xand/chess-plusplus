#include "dottest.hpp"

#include <core/notation/pieces.hpp>
#include <core/notation/fen.hpp>

#include <cctype>
#include <charconv>
#include <exception>
#include <format>
#include <ranges>
#include <system_error>

#include <fstream>
#include <iostream>
#include <variant>

namespace core::test::dottest {

struct test_parse_error : std::runtime_error {
    using std::runtime_error::runtime_error;
};

namespace TOKENIZER {
/**
 * Use a state machine to
 * separate the string representation of the test format
 * into tokens.
 *
 * Separates by spaces, unless inside quotes
 */

struct tokenizer_error : test_parse_error {
    using test_parse_error::test_parse_error;
};

/**
 * @brief State machine states for the tokenizer.
 *
 * Used to track the current parsing state while tokenizing
 * a test format string representation.
 */
enum MACHINE_STATE {
    /**
     * TOKENIZER MACHINE STATES
     */

    AWAITING_TOKEN,  ///< Waiting for the start of a token
    READ_SPC_TOKEN,  ///< Reading a token delimited by spaces
    READ_QOU_TOKEN,  ///< Reading a token delimited by quotes
    STORING__TOKEN,  ///< Finalized reading a token, ready to store its value
    SKIPPING_COMMT,  ///< Found a comment, skipping until next line
};

/**
 * @brief Handles the start of a new token.
 *
 * Determines the next state based on the current character.
 * Separates by spaces, unless inside quotes.
 *
 * @param n The index position of the character
 * @param c The current character
 * @param tk_start Reference to store the start position of the token
 * @return MACHINE_STATE The next state of the tokenizer
 */
MACHINE_STATE await_token(auto n, auto c,  //
    auto& tk_start) {
    if (std::isspace(c)) return AWAITING_TOKEN;

    switch (c) {
        case '"':
            tk_start = n + 1;
            return READ_QOU_TOKEN;

        case ';':
            return SKIPPING_COMMT;

        default:
            tk_start = n;
            return READ_SPC_TOKEN;
    }
}

/**
 * @brief Reads a token and determines its end position.
 *
 * Continues reading the current token until a delimiter is found.
 * The delimiter depends on the current state.
 *
 * @param n The index position of the character
 * @param c The current character
 * @param state The current machine state (must be READ_SPC_TOKEN or
 * READ_QOU_TOKEN)
 * @param tk_end Reference to store the end position of the token
 * @return MACHINE_STATE The next state (STORING__TOKEN on completion, or
 * current state)
 */
MACHINE_STATE read_token(auto n, auto c,  //
    MACHINE_STATE state, auto& tk_end) {
    bool should_stop = false;

    if (READ_SPC_TOKEN == state) {
        should_stop = std::isspace(static_cast<unsigned char>(c));
    } else if (READ_QOU_TOKEN == state) {
        should_stop = (c == '"');
    } else {
        throw tokenizer_error(
            "ERROR:: Invalid tokenizer state: expected READ_SPC_TOKEN or "
            "READ_QOU_TOKEN");
    }

    if (should_stop) {
        tk_end = n - 1;
        return STORING__TOKEN;
    }

    return state;  // Keep reading
}

/**
 * @brief Stores a completed token.
 *
 * Extracts the token substring from the input and adds it to the token list.
 *
 * @param tk_start The start position of the token
 * @param tk_end The end position of the token
 * @param tokens Reference to the vector where tokens will be stored
 * @param input The original input string view
 * @return MACHINE_STATE Always returns AWAITING_TOKEN
 */
MACHINE_STATE store_token(auto tk_start, auto tk_end,  //
    std::vector<std::string_view>& tokens, std::string_view input) {
    tokens.emplace_back(input.substr(tk_start, tk_end - tk_start + 1));

    return AWAITING_TOKEN;
}

/**
 * @brief Skips characters until the end of the current line.
 *
 * Used to handle comments that start with ';' and continue to the end of line.
 *
 * @param c The current character
 * @return MACHINE_STATE AWAITING_TOKEN if newline is found, otherwise
 * SKIPPING_COMMT
 */
MACHINE_STATE skip_comment(auto c) {
    if (c == '\n') {
        return AWAITING_TOKEN;
    } else {
        return SKIPPING_COMMT;
    }
}

/**
 * @brief Tokenizes a test format string into individual tokens.
 *
 * Separates the string representation of the test format into tokens.
 * Tokens are delimited by spaces, unless inside quotes.
 * Comments starting with ';' are ignored until the end of the line.
 *
 * @param input The input string view to tokenize
 * @return std::vector<std::string_view> A vector of token string views
 */
std::vector<std::string_view> tokenize(std::string_view input) {
    MACHINE_STATE state = AWAITING_TOKEN;

    std::vector<std::string_view> tokens;

    int tk_start = 0, tk_end = 0;

    for (auto [n, c] : std::views::enumerate(input)) {
        if (AWAITING_TOKEN == state) {
            state = TOKENIZER::await_token(n, c, tk_start);
            continue;
        }

        if (READ_SPC_TOKEN == state || READ_QOU_TOKEN == state) {
            state = TOKENIZER::read_token(n, c, state, tk_end);
        }

        if (STORING__TOKEN == state) {
            state = TOKENIZER::store_token(tk_start, tk_end, tokens, input);
        }

        if (SKIPPING_COMMT == state) {
            state = TOKENIZER::skip_comment(c);
        }
    }

    // If we're still reading a token at the end, store it
    if (READ_SPC_TOKEN == state || READ_QOU_TOKEN == state) {
        tk_end = input.size() - 1;
        TOKENIZER::store_token(tk_start, tk_end, tokens, input);
    }

    // Check for unterminated quoted token
    if (READ_QOU_TOKEN == state) {
        throw tokenizer_error("ERROR:: Unterminated quoted string in input");
    }

    return tokens;
}
}  // namespace TOKENIZER

TestFile parse(std::string_view input);

namespace PARSER {
/*
 * Use a state machine to
 * take a series of string tokens
 * and turn then into structures
 * */

struct parser_error : test_parse_error {
    using test_parse_error::test_parse_error;
};

/**
 * @brief Parser machine states for test file parsing.
 *
 * Used to track the current parsing state while processing
 * test case definitions and instructions.
 */
enum MACHINE_STATE {
    /*
     * PARSER MACHINE STATES
     * */

    AWAITING_CASE,                  ///< Waiting for the start of a case
    AWAITING__INSTRUCTION_or_CASE,  ///< Waiting for the next test instruction
                                    ///< or case

    ARGUMENT__CASE_FEN,           ///< Reading the FEN string of the case
    ARGUMENT__INSTRUCCTION_KIND,  ///< Reading the type of test instruction

    AWAITING__ARGNAME_or_INSTRUCTION_or_CASE,  ///< Reading test argument,
                                               ///< next instruction,
                                               ///< or next case

    ARGUMENT__ARGVALUE,  ///< Reading the value of the test argument
};

/**
 * @brief Handles the start of a new test case.
 *
 * Expects the next token to be the "CASE" keyword.
 *
 * @param token The current token to evaluate
 * @return MACHINE_STATE ARGUMENT__CASE_FEN if token is "CASE", otherwise [...]
 */
MACHINE_STATE await_case(std::string_view token) {
    if (token == "CASE")
        return ARGUMENT__CASE_FEN;
    else
        throw parser_error(
            std::format("Error:: Expected 'CASE' got '{}'", token));
}

/**
 * @brief Determines if the next token is an instruction or a case.
 *
 * Expects "::" for instruction start, or delegates to await_case().
 *
 * @param token The current token to evaluate
 * @return MACHINE_STATE ARGUMENT__INSTRUCCTION_KIND for "::", otherwise result
 * of await_case()
 */
MACHINE_STATE await_instruction_or_case(std::string_view token) {
    if (token == "::")
        return ARGUMENT__INSTRUCCTION_KIND;
    else
        return await_case(token);
}

/**
 * @brief Processes a FEN string argument for a test case.
 *
 * Parses the FEN string and creates a new test case in the output.
 *
 * @param token The FEN string token
 * @param output Reference to the TestFile being built
 * @return MACHINE_STATE Always returns AWAITING__INSTRUCTION_or_CASE
 */
MACHINE_STATE arg_case_fen(std::string_view token, TestFile& output) {
    // Store a new case with the position read
    output.cases.emplace_back(notation::FEN::parse_string(token));
    return AWAITING__INSTRUCTION_or_CASE;
}

/**
 * @brief Processes the instruction kind token.
 *
 * Determines the type of test instruction and adds it to the current test case.
 *
 * @param token The instruction type token
 * @param target Reference to the current TestCase
 * @return MACHINE_STATE AWAITING__ARGNAME_or_INSTRUCTION_or_CASE on success,
 * TEMP_ERROR_STATE on failure
 */
MACHINE_STATE arg_instruction_kind(std::string_view token, TestCase& target) {
    // Determine the type of test and store it in its case

    if ("CORRUPTION_TEST" == token) {
        target.instructions.emplace_back(CorruptionTest());
        return AWAITING__ARGNAME_or_INSTRUCTION_or_CASE;
    }

    if ("EXPECT_COUNT_TEST" == token) {
        target.instructions.emplace_back(ExpectCountTest({0, 0, 0, 0, 0, 0}));
        return AWAITING__ARGNAME_or_INSTRUCTION_or_CASE;
    }

    if ("EXPECT_MOVE_TEST" == token) {
        target.instructions.emplace_back(ExpectMoveTest(
            notation::MoveUCI{Piece::NONE, Piece::NONE, Piece::NONE}));
        return AWAITING__ARGNAME_or_INSTRUCTION_or_CASE;
    }

    if ("SEQUENCE_TEST" == token) {
        target.instructions.emplace_back(SequenceTest());
        return AWAITING__ARGNAME_or_INSTRUCTION_or_CASE;
    }

    if ("ILLEGAL_MOVE_TEST" == token) {
        target.instructions.emplace_back(IllegalMove(
            notation::MoveUCI{Piece::NONE, Piece::NONE, Piece::NONE}));
        return AWAITING__ARGNAME_or_INSTRUCTION_or_CASE;
    }

    throw parser_error(
        std::format("Error:: Unkown instruction type: '{}'", token));
}

/**
 * @brief Determines if the token is an argument name or an instruction/case.
 *
 * Checks if the token ends with '=' to identify it as an argument name.
 *
 * @param token The current token to evaluate
 * @return MACHINE_STATE ARGUMENT__ARGVALUE if token ends with '=', otherwise
 * result of await_instruction_or_case()
 */
MACHINE_STATE await_argname_or_instruction_or_case(std::string_view token) {
    if (token.back() == '=')
        return ARGUMENT__ARGVALUE;
    else
        return await_instruction_or_case(token);
}

/**
 * @brief Processes an argument value for a test instruction.
 *
 * Parses and stores argument values for the current test instruction.
 * Handles different argument types based on the instruction type.
 *
 * @param token The argument value token
 * @param argname The argument name (including trailing '=')
 * @param target Reference to the current TestInstruction
 * @return MACHINE_STATE AWAITING__ARGNAME_or_INSTRUCTION_or_CASE on success,
 * TEMP_ERROR_STATE on failure
 */
MACHINE_STATE arg_argvalue(
    std::string_view token, std::string_view argname, TestInstruction& target) {
    if (std::holds_alternative<CorruptionTest>(target)) {
        if (argname == "depth=") {
            auto result = std::from_chars(token.begin(), token.end(),
                std::get<CorruptionTest>(target).depth);

            if (result.ec == std::errc::invalid_argument) {
                throw parser_error(
                    std::format("ERROR:: Invalid depth value: '{}'", token));
            }

            if (result.ec == std::errc::result_out_of_range) {
                throw parser_error(std::format(
                    "ERROR:: Depth value out of range: '{}'", token));
            }

            return AWAITING__ARGNAME_or_INSTRUCTION_or_CASE;
        }

        throw parser_error(std::format(
            "ERROR:: Unkown argument for CORRUPTION_TEST: '{}'", token));
    }

    if (std::holds_alternative<ExpectCountTest>(target)) {
        Piece piece = Piece::NONE;

        try {
            piece =
                notation::name_topiece(argname.substr(0, argname.size() - 1));
        } catch (...) {
            std::throw_with_nested(parser_error(
                std::format("ERROR:: Invalid piece name: '{}'", token)));
        }

        if (piece == Piece::NONE) {
            throw parser_error(
                std::format("ERROR:: Piece cannot be none: '{}'", token));
        }

        int value;
        auto result = std::from_chars(token.begin(), token.end(), value);

        if (result.ec == std::errc::invalid_argument) {
            throw parser_error(
                std::format("ERROR:: Invalid count value: '{}'", token));
        }

        if (result.ec == std::errc::result_out_of_range) {
            throw parser_error(
                std::format("ERROR:: Count value out of range: '{}'", token));
        }

        std::get<ExpectCountTest>(target).pieces[piece] = value;

        return AWAITING__ARGNAME_or_INSTRUCTION_or_CASE;
    }

    if (std::holds_alternative<ExpectMoveTest>(target)) {
        if (argname == "move=") {
            notation::MoveUCI move = notation::MoveUCI::parse_string(token);

            std::get<ExpectMoveTest>(target).move = move;

            return AWAITING__ARGNAME_or_INSTRUCTION_or_CASE;
        }

        throw parser_error(std::format(
            "ERROR:: Unkown argument for EXPECT_MOVE_TEST: '{}'", token));
    }

    if (std::holds_alternative<SequenceTest>(target)) {
        if (argname == "sequence=") {
            auto moves = token | std::views::split('+') |
                std::views::transform([](auto&& r) {
                    return notation::MoveUCI::parse_string(
                        std::string_view(r.begin(), r.end()));
                });

            std::get<SequenceTest>(target).sequence.append_range(moves);

            return AWAITING__ARGNAME_or_INSTRUCTION_or_CASE;
        }

        if (argname == "end=") {
            std::get<SequenceTest>(target).end.emplace(
                notation::FEN::parse_string(token));

            return AWAITING__ARGNAME_or_INSTRUCTION_or_CASE;
        }

        throw parser_error(std::format(
            "ERROR:: Unkown argument for SEQUENCE_TEST: '{}'", token));
    }

    if (std::holds_alternative<IllegalMove>(target)) {
        if (argname == "move=") {
            notation::MoveUCI move = notation::MoveUCI::parse_string(token);

            std::get<IllegalMove>(target).move = move;

            return AWAITING__ARGNAME_or_INSTRUCTION_or_CASE;
        }

        throw parser_error(std::format(
            "ERROR:: Unkown argument for ILLEGAL_MOVE_TEST: '{}'", token));
    }

    throw parser_error("ERROR:: Invalid instruction type in arg_argvalue");
}

/**
 * @brief Parses a test file from a string input.
 *
 * Tokenizes the input and processes tokens through the state machine
 * to build a TestFile structure containing test cases and instructions.
 *
 * @param input The input string to parse
 * @return TestFile The parsed test file structure
 */
TestFile parse(std::string_view input) {
    auto tokens = TOKENIZER::tokenize(input);

    TestFile output;

    MACHINE_STATE state = AWAITING_CASE;
    std::string_view argname;

    for (auto token : tokens) {
        if (AWAITING_CASE == state) {
            state = await_case(token);
            continue;
        }

        if (AWAITING__INSTRUCTION_or_CASE == state) {
            state = await_instruction_or_case(token);
            continue;
        }

        if (ARGUMENT__CASE_FEN == state) {
            state = arg_case_fen(token, output);
            continue;
        }

        if (ARGUMENT__INSTRUCCTION_KIND == state) {
            state = arg_instruction_kind(token, output.cases.back());
            continue;
        }

        if (AWAITING__ARGNAME_or_INSTRUCTION_or_CASE == state) {
            argname = token;
            state = await_argname_or_instruction_or_case(token);
            continue;
        }

        if (ARGUMENT__ARGVALUE == state) {
            state = arg_argvalue(
                token, argname, output.cases.back().instructions.back());
            continue;
        }
    }

    if (output.cases.empty()) {
        throw parser_error("ERROR:: No test cases found in input");
    }

    for (const auto& test_case : output.cases) {
        if (test_case.instructions.empty()) {
            throw parser_error("ERROR:: Test case has no instructions");
        }
    }

    return output;
}
}  // namespace PARSER

TestFile parse(std::string_view input) { return PARSER::parse(input); }

TestFile read_test_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open test file: " + path);
    }

    file.seekg(0, std::ios::end);
    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::string content(static_cast<size_t>(size), '\0');
    if (!file.read(content.data(), size)) {
        throw std::runtime_error("Failed to read test file: " + path);
    }

    return parse(content);
}

}  // namespace core::test::dottest

// clang-format off
/**
CASE "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1" ;; comment
:: EXPECT_COUNT_TEST pawns= 16 knights= 4
:: CORRUPTION_TEST depth= 4
:: EXPECT_MOVE_TEST move= e2e4 ;; promotion= none [and other fields]
:: SEQUENCE_TEST sequence= e2e4+d7d5+e4d5+d8d5 end= "rnb1kbnr/ppp1pppp/8/3q4/8/8/PPPP1PPP/RNBQKBNR w KQkq - 0 1"
**/
