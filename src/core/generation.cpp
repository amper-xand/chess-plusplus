#include <core/generation.hpp>

#include <core/magic.hpp>

#include <array>
#include <bit>

namespace core {

/***************************# Main Generation Path #***************************/

/*
 * Returns a reference to the next available Move slot
 * and advances the internal insertion index.
 */
Move& generation::GenerationContext::next() { return moves.at(nxt++); }

/*
 * Generates individual Move objects from precomputed bitboards.
 *
 * Iterates over all set bits in `moves`, treating each bit as a destination
 * square reachable by `moved` from `origin`.
 *
 * If the destination square is also set in `captures`, the move is marked
 * as a capture and the captured piece is read from the board at that square.
 */
void generation::GenerationContext::bulk(
    Piece moved, square origin, bitboard moves, bitboard captures) {
    for (; moves != 0; moves ^= moves.LSB()) {
        square index = std::countr_zero((bitboard_t)moves);

        Move& move = this->next();

        move.moved = moved;

        move.from = origin;
        move.to = index;

        if (captures[index]) {
            move.target = board.piece(move.to);
        }
    }
}

/*
 * Returns a copy of all moves generated so far.
 *
 * Copies the range `[moves.begin(), moves.begin() + nxt)` into a new vector,
 * containing only the moves that were written via the generation context.
 */
std::vector<Move> generation::GenerationContext::get_generated_moves() {
    return std::vector(moves.begin(), moves.begin() + nxt);
}

/*
 * Generates all legal moves for the side to move.
 *
 * Initializes a GenerationContext for the given board
 * to store auxiliary calculation
 */
std::vector<Move> generation::generate_moves(const Board& board) {
    GenerationContext context(board);

    generation::get_bitboard_squares_attacked(
        context, context.attacked_squares);

    generation::get_bitboard_pieces_pinned(
        context, context.pinned.absolute, context.pinned.partial, context.pinned.en_passant);

    context.in_check =
        0 != context.board.allied(Piece::KINGS).mask(context.attacked_squares);

    if (context.in_check) {
        // TODO: check generation path (WORKING 0N THIS)
        // TEST: MAKE TESTS FOR THIS
        bool can_block_check = generation::get_bitboard_check_blocks(
            context, context.allowed_squares);

        if (!can_block_check) {
            generate_moves_king(context);
            return context.get_generated_moves();
        }
    }

    generation::generate_moves_pawn(context);
    generation::generate_moves_knight(context);
    generation::generate_moves_rook(context);
    generation::generate_moves_bishop(context);
    generation::generate_moves_queen(context);
    generation::generate_moves_king(context);

    return context.get_generated_moves();
}

/***************************# Pawn Move Generation #***************************/

//
void generation::generate_moves_pawn(GenerationContext& context) {
    auto& board = context.board;

    bitboard pawns = board.allied(Piece::PAWNS);

    bitboard pawns_pinned = pawns.mask(context.pinned.absolute);

    pawns = pawns ^ pawns_pinned;

    bitboard capturable = board.enemies();
    bitboard blockers = board.all();

    // set bit for en passant capture
    if (!context.pinned.en_passant)
        capturable |= board.en_passant_target_square.bb();

    // Advance the pawns then remove those who were blocked
    bitboard advances_single = pawns;
    advances_single = advances_single.forward(board.active_color, 8);
    advances_single = advances_single.exclude(blockers);

    bitboard pawns_can_advance_again = board.active_color.isWhite()
        ? bitboard::masks::rank(2)
        : bitboard::masks::rank(5);

    // Advance the pawns that were not blocked
    bitboard advances_double = advances_single.mask(pawns_can_advance_again);
    advances_double = advances_double.forward(board.active_color, 8);
    advances_double = advances_double.exclude(blockers);

    // Advance the pawns to a capture position

    // Add pinned pawns that can capture
    bitboard king_front =
        board.allied(Piece::KINGS).forward(board.active_color, 8);

    square iking = std::countr_zero((bitboard_t)board.allied(Piece::KINGS));

    bitboard side_right =
        bitboard::masks::file(iking.column()) - bitboard::masks::file(0);
    bitboard side_left = ~side_right;

    bitboard slider = magic::bishops::get_slider(iking);
    side_right &= slider;
    side_left &= slider;

    bitboard capture_direction = board.allied(Piece::KINGS) - 1;

    if (board.active_color.isWhite()) capture_direction = ~capture_direction;

    side_left &= capture_direction;
    side_right &= capture_direction;

    bitboard pinned_left = pawns_pinned.mask(side_left);
    bitboard pinned_right = pawns_pinned.mask(side_right);

    bitboard captures_left = pawns | pinned_left;
    bitboard captures_right = pawns | pinned_right;

    // Remove pawns that will overflow
    captures_left = captures_left.exclude(bitboard::masks::file(7));
    captures_right = captures_right.exclude(bitboard::masks::file(0));

    // Move pawns to capture
    captures_left = captures_left.forward(board.active_color, 8) << 1;
    captures_right = captures_right.forward(board.active_color, 8) >> 1;

    // keep the pawns that are over an enemy piece
    captures_left = captures_left.mask(capturable);
    captures_right = captures_right.mask(capturable);

    for (auto moves :
        {&advances_single, &advances_double, &captures_left, &captures_right}) {
        *moves = moves->mask(context.allowed_squares);
    }

    for (; advances_single != 0; advances_single ^= advances_single.LSB()) {
        square index = std::countr_zero((bitboard_t)advances_single);

        Move& m = context.next();

        m.moved = Piece::PAWNS;
        m.from = board.active_color.isWhite() ? index.down() : index.up();
        m.to = index;
    }

    for (; advances_double != 0; advances_double ^= advances_double.LSB()) {
        square index = std::countr_zero((bitboard_t)advances_double);

        Move& m = context.next();

        m.moved = Piece::PAWNS;
        m.from = board.active_color.isWhite() ? index.down(2) : index.up(2);
        m.to = index;

        m.en_passant = true;
    }

    for (; captures_left != 0; captures_left ^= captures_left.LSB()) {
        square index = std::countr_zero((bitboard_t)captures_left);

        Move& m = context.next();

        m.moved = Piece::PAWNS;
        m.from =
            (board.active_color.isWhite() ? index.down() : index.up()).right();
        m.to = index;
        m.target = board.piece(m.to);

        if (index == board.en_passant_target_square) {
            m.en_passant = true;
            m.target = Piece::PAWNS;
        }
    }

    for (; captures_right != 0; captures_right ^= captures_right.LSB()) {
        square index = std::countr_zero((bitboard_t)captures_right);

        Move& m = context.next();

        m.moved = Piece::PAWNS;
        m.from =
            (board.active_color.isWhite() ? index.down() : index.up()).left();
        m.to = index;
        m.target = board.piece(m.to);

        if (index == board.en_passant_target_square) {
            m.en_passant = true;
            m.target = Piece::PAWNS;
        }
    }
}

/**************************# Knight Move Generation #**************************/

//
consteval std::array<bitboard, 64> intialize_knight_table() {
    std::array<bitboard, 64> moves = {0};

    for (square index = 0; index < 64; ++index) {
        uint8_t row = index.row();
        uint8_t column = index.column();

        auto move_set = [&](int row, int col) {
            if (row >= 0 && row < 8 && col >= 0 && col < 8)
                moves[index] |= square::at(row, col).bb();
        };

        move_set(row + 2, column + 1);
        move_set(row + 1, column + 2);
        move_set(row - 1, column + 2);
        move_set(row - 2, column + 1);
        move_set(row - 2, column - 1);
        move_set(row - 1, column - 2);
        move_set(row + 1, column - 2);
        move_set(row + 2, column - 1);
    }

    return moves;
};

constexpr auto knights_moves = intialize_knight_table();

void generation::generate_moves_knight(GenerationContext& context) {
    auto& board = context.board;

    bitboard knights = board.allied(Piece::KNIGHTS);
    knights = knights.exclude(context.pinned.absolute);

    bitboard capturable = board.enemies();
    bitboard blockers = board.allies();

    for (; knights != 0; knights ^= knights.LSB()) {
        square index = std::countr_zero((bitboard_t)knights);

        bitboard moves = knights_moves[index].exclude(blockers);
        moves = moves.mask(context.allowed_squares);
        context.bulk(Piece::KNIGHTS, index, moves, capturable);
    }
}

/**************************# Slider Move Generation #**************************/

//
void generation::generate_moves_rook(GenerationContext& context) {
    auto& board = context.board;

    bitboard rooks = board.allied(Piece::ROOKS);
    rooks = rooks.exclude(context.pinned.absolute | context.pinned.partial);

    bitboard capturable = board.enemies();
    bitboard blockers = board.all();

    for (; rooks != 0; rooks ^= rooks.LSB()) {
        square index = std::countr_zero((bitboard_t)rooks);

        bitboard moves = magic::rooks::get_avail_moves(blockers, index);
        moves = moves.exclude(blockers ^ capturable);
        moves = moves.mask(context.allowed_squares);

        bitboard captures = moves.mask(capturable);

        context.bulk(Piece::ROOKS, index, moves, captures);
    }

    if (board.allied(Piece::KINGS) == 0) return;

    if (context.in_check) return;

    bitboard pinned_partially = context.pinned.partial.mask(board.rooks);

    square iking = std::countr_zero((bitboard_t)board.allied(Piece::KINGS));
    bitboard king_slider = magic::rooks::get_slider(iking);

    for (; pinned_partially != 0; pinned_partially ^= pinned_partially.LSB()) {
        square index = std::countr_zero((bitboard_t)pinned_partially);

        bitboard moves = magic::rooks::get_avail_moves(blockers, index);
        moves = moves.mask(king_slider);

        bitboard captures = moves.mask(capturable);

        context.bulk(Piece::ROOKS, index, moves, captures);
    }
}

void generation::generate_moves_bishop(GenerationContext& context) {
    auto& board = context.board;

    bitboard bishops = board.allied(Piece::BISHOPS);
    bishops = bishops.exclude(context.pinned.absolute | context.pinned.partial);

    bitboard capturable = board.enemies();
    bitboard blockers = board.all();

    for (; bishops != 0; bishops ^= bishops.LSB()) {
        square index = std::countr_zero((bitboard_t)bishops);

        bitboard moves = magic::bishops::get_avail_moves(blockers, index);
        moves = moves.exclude(blockers ^ capturable);
        moves = moves.mask(context.allowed_squares);

        bitboard captures = moves.mask(capturable);

        context.bulk(Piece::BISHOPS, index, moves, captures);
    }

    if (board.allied(Piece::KINGS) == 0) return;

    if (context.in_check) return;

    bitboard pinned_partially = context.pinned.partial.mask(board.bishops);

    square iking = std::countr_zero((bitboard_t)board.allied(Piece::KINGS));
    bitboard king_slider = magic::bishops::get_slider(iking);

    for (; pinned_partially != 0; pinned_partially ^= pinned_partially.LSB()) {
        square index = std::countr_zero((bitboard_t)pinned_partially);

        bitboard moves = magic::bishops::get_avail_moves(blockers, index);
        moves = moves.mask(king_slider);

        bitboard captures = moves.mask(capturable);

        context.bulk(Piece::BISHOPS, index, moves, captures);
    }
}

void generation::generate_moves_queen(GenerationContext& context) {
    auto& board = context.board;

    bitboard queens = board.allied(Piece::QUEENS);
    queens = queens.exclude(context.pinned.absolute | context.pinned.partial);

    bitboard capturable = board.enemies();
    bitboard blockers = board.all();

    for (; queens != 0; queens ^= queens.LSB()) {
        square index = std::countr_zero((bitboard_t)queens);

        bitboard moves =  //
            magic::rooks::get_avail_moves(blockers, index) |
            magic::bishops::get_avail_moves(blockers, index);

        moves = moves.exclude(blockers ^ capturable);
        moves = moves.mask(context.allowed_squares);

        bitboard captures = moves.mask(capturable);

        context.bulk(Piece::QUEENS, index, moves, captures);
    }

    if (board.allied(Piece::KINGS) == 0) return;

    if (context.in_check) return;

    square iking = std::countr_zero((bitboard_t)board.allied(Piece::KINGS));

    bitboard pins_diagonal = context.pinned.partial.mask(board.queens);
    pins_diagonal = pins_diagonal.mask(magic::bishops::get_slider(iking));

    bitboard king_slider = magic::bishops::get_slider(iking);

    for (; pins_diagonal != 0; pins_diagonal ^= pins_diagonal.LSB()) {
        square index = std::countr_zero((bitboard_t)pins_diagonal);

        bitboard moves =
            magic::bishops::get_avail_moves(blockers, index).mask(king_slider);

        bitboard captures = moves.mask(capturable);

        context.bulk(Piece::QUEENS, index, moves, captures);
    }

    bitboard pins_straight = context.pinned.partial.mask(board.queens);
    pins_straight = pins_straight.mask(magic::rooks::get_slider(iking));

    king_slider = magic::rooks::get_slider(iking);

    for (; pins_straight != 0; pins_straight ^= pins_straight.LSB()) {
        square index = std::countr_zero((bitboard_t)pins_straight);

        bitboard moves =
            magic::rooks::get_avail_moves(blockers, index).mask(king_slider);

        bitboard captures = moves.mask(capturable);

        context.bulk(Piece::QUEENS, index, moves, captures);
    }
}

/***************************# King Move Generation #***************************/

//
consteval std::array<bitboard, 64> intialize_king_table() {
    std::array<bitboard, 64> moves = {0};

    for (square index = 0; index < 64; ++index) {
        uint8_t row = index.row();
        uint8_t column = index.column();

        auto move_set = [&](int row, int col) {
            if (row >= 0 && row < 8 && col >= 0 && col < 8)
                moves[index] |= square::at(row, col).bb();
        };

        move_set(row + 1, column + 1);
        move_set(row + 1, column);
        move_set(row + 1, column - 1);

        move_set(row, column + 1);
        move_set(row, column - 1);

        move_set(row - 1, column + 1);
        move_set(row - 1, column);
        move_set(row - 1, column - 1);
    }

    return moves;
}

constexpr auto king_moves = intialize_king_table();

void generation::generate_moves_king(GenerationContext& context) {
    auto& board = context.board;

    bitboard king = board.allied(Piece::KINGS);

    // some test positions don't have a king
    if (!king) return;

    bitboard capturable = board.enemies();
    bitboard blockers = board.allies();

    square index = std::countr_zero((bitboard_t)king);

    bitboard moves =
        king_moves[index].exclude(blockers | context.attacked_squares);
    bitboard captures = moves.mask(capturable);

    context.bulk(Piece::KINGS, index, moves, captures);

    if (context.in_check) return;

    bitboard home_rank;
    home_rank = board.active_color ? bitboard::masks::rank(0)
                                   : bitboard::masks::rank(7);

    // only allow castling if the king is on its original square
    if (index != (board.active_color ? square::at(0, 4)
                                    : square::at(7, 4))) {
        return;
    }

    // check blockers for queenside castling
    bitboard left_blockers;
    left_blockers =
        bitboard::masks::file(1) |
        bitboard::masks::file(2) |
        bitboard::masks::file(3);

    left_blockers &= home_rank;
    left_blockers &= board.all();

    // check attacked squares for queenside castling
    bitboard left_attacked;
    left_attacked =
        bitboard::masks::file(2) |
        bitboard::masks::file(3);

    left_attacked &= home_rank;
    left_attacked &= context.attacked_squares;

    // check the queenside rook
    bitboard left_rook = board.allied(Piece::ROOKS);
    left_rook &= bitboard::masks::file(0);
    left_rook &= home_rank;

    if (board.get_castling_left() &&
        left_blockers == 0 &&
        left_attacked == 0 &&
        left_rook != 0) {
        Move& m = context.next();

        m.moved = Piece::KINGS;
        m.from = index;
        m.to = index - 2;

        m.castle = true;
    }

    // check blockers for kingside castling
    bitboard right_blockers;
    right_blockers =
        bitboard::masks::file(5) |
        bitboard::masks::file(6);

    right_blockers &= home_rank;
    right_blockers &= board.all();

    // check attacked squares for kingside castling
    bitboard right_attacked = right_blockers;
    right_attacked &= context.attacked_squares;

    // check the kingside rook
    bitboard right_rook = board.allied(Piece::ROOKS);
    right_rook &= bitboard::masks::file(7);
    right_rook &= home_rank;

    if (board.get_castling_right() &&
        right_blockers == 0 &&
        right_attacked == 0 &&
        right_rook != 0) {
        Move& m = context.next();

        m.moved = Piece::KINGS;
        m.from = index;
        m.to = index + 2;

        m.castle = true;
    }
}

/***********************# Context Bitboards Generation #***********************/

/*
 * Sets a bitboard of squares that are attacked by the enemy pieces.
 */
void generation::get_bitboard_squares_attacked(
    GenerationContext& context, bitboard& attacked_squares) {
    auto board = context.board;

    // bitboard attacked_squares = 0;

    struct {
        bitboard diagonal_sliders;
        bitboard straight_sliders;
        bitboard knights;
    } attackers;

    attackers.diagonal_sliders =
        board.enemies().mask(board.bishops | board.queens);

    attackers.straight_sliders =
        board.enemies().mask(board.rooks | board.queens);

    attackers.knights = board.enemy(Piece::KNIGHTS);

    bitboard blockers = board.all().exclude(board.allied(Piece::KINGS));

    for (; attackers.diagonal_sliders != 0;
        attackers.diagonal_sliders ^= attackers.diagonal_sliders.LSB()) {
        square index = std::countr_zero((bitboard_t)attackers.diagonal_sliders);

        attacked_squares |= magic::bishops::get_avail_moves(blockers, index);
    }

    for (; attackers.straight_sliders != 0;
        attackers.straight_sliders ^= attackers.straight_sliders.LSB()) {
        square index = std::countr_zero((bitboard_t)attackers.straight_sliders);

        attacked_squares |= magic::rooks::get_avail_moves(blockers, index);
    }

    for (; attackers.knights != 0;
        attackers.knights ^= attackers.knights.LSB()) {
        square index = std::countr_zero((bitboard_t)attackers.knights);

        attacked_squares |= knights_moves[index];
    }

    bitboard pawns = board.enemy(Piece::PAWNS);

    // left pawn attacks
    attacked_squares |=  //
        pawns
            .exclude(bitboard::masks::file(7))  //
            .forward(!board.active_color, 8)    //
        << 1;

    // right pawn attacks
    attacked_squares |=  //
        pawns
            .exclude(bitboard::masks::file(0))  //
            .forward(!board.active_color, 8)    //
        >> 1;

    if (board.enemy(Piece::KINGS) != 0)
        attacked_squares |=
            king_moves[std::countr_zero((bitboard_t)board.enemy(Piece::KINGS))];

    // return attacked_squares;
}

/*
 * Sets bitboards of pieces of pieces that
 * are between a the king and an enemy slider.
 *
 * `absolute` contains pieces that cannot move at all.
 * `partial`  contains pieces that can move along the pin.
 * `en_passant` flag that indicates whether capturing en passant causes a discover check.
 */
void generation::get_bitboard_pieces_pinned(
    GenerationContext& context, bitboard& absolute, bitboard& partial, bool& en_passant) {

    auto& board = context.board;

    // en passant pinning:
    // --- case 1: the captured pawn was covering a check
    //      this is impossible in a normal game but it can happen after reading a FEN describing the situation.
    //      this is only possible with a diagonal attacker
    //      in this case there should only be an enemy pawn between the atacker and the king
    //
    // --- case 2: the captured pawn and the capturing pawn were blocking a check
    //      this is only possible with an horizontal attacker
    //      in this case there should be only a friendly pawn and an enemy pawn between the attacker and the king
    
    // some test position lack king
    if (!board.allied(Piece::KINGS)) return;

    const square en_passant_pawn = 
        board.en_passant_target_square == square::out_of_bounds
        ? (square) square::out_of_bounds
        : board.active_color.isWhite() 
         // move in reverse because the pawn is the enemy's
         ? board.en_passant_target_square.down()
         : board.en_passant_target_square.up();

    bitboard pinned = 0;

    const bitboard king = board.allied(Piece::KINGS);

    const bitboard blockers = board.all();

    bitboard candidates;
    bitboard pinners;

    const square iking = std::countr_zero((bitboard_t)king);

    // get the pieces that are blocking the king

    candidates =
        magic::bishops::get_avail_moves(blockers, iking).mask(board.allies() | /*case 1:*/ en_passant_pawn.bb());
    candidates |=
        magic::rooks::get_avail_moves(blockers, iking).mask(board.allies());

    bitboard discovered = blockers.exclude(candidates);

    // get the sliders that were discovered

    pinners = magic::bishops::get_avail_moves(discovered, iking)
                  .mask(board.enemies())
                  .mask(board.bishops | board.queens);

    pinners |= magic::rooks::get_avail_moves(discovered, iking)
                   .mask(board.enemies())
                   .mask(board.rooks | board.queens);

    struct {
        bitboard before;
        bitboard after;
    } side;

    side.before = king - 1;
    side.after = ~side.before;

    union {
        struct {
            bitboard_t vertical;
            bitboard_t horizontal;
            bitboard_t diagonal;
            bitboard_t rdiagonal;
        };
        bitboard all[4] = {0};
    } sliders;

    sliders.diagonal = bitboard::masks::diagonal_at(iking);
    sliders.rdiagonal = bitboard::masks::rev_diagonal_at(iking);
    sliders.vertical = bitboard::masks::file(iking.column());
    sliders.horizontal = bitboard::masks::rank(iking.row());

    for (const bitboard& slider : sliders.all) {
        bitboard curr_mask;

        curr_mask = slider.mask(side.before);

        pinned |= candidates
                      .mask(curr_mask)  //
                      .mask(-(!!pinners.mask(curr_mask)));

        curr_mask = slider.mask(side.after);

        pinned |= candidates
                      .mask(curr_mask)  //
                      .mask(-(!!pinners.mask(curr_mask)));
    }

    if /*case 2:*/ (iking.row() == en_passant_pawn.row()) {
        bitboard attacker = board.enemies().mask(board.rooks | board.queens);
        attacker &= sliders.horizontal;
        if (iking > en_passant_pawn) /*pawn to the right*/ {
            attacker &= side.before;
            attacker = attacker.MSB();
        } else if (iking < en_passant_pawn) /*pawn to the left*/ {
            attacker &= side.after;
            attacker = attacker.LSB();
        }

        if (attacker != 0) {
            bitboard attack_ray = bitboard::masks::interval(king, attacker);

            if (
                (attack_ray & en_passant_pawn.bb()) != 0
             && (std::popcount((bitboard_t) blockers.mask(attack_ray).exclude(king | attacker | en_passant_pawn.bb())) == 1)
               ) {
                pinned |= en_passant_pawn.bb(); // set it this way to have consistency with the approach taken for the case 1.
            }
        }
    }

    if (
        (en_passant_pawn != square::out_of_bounds)
     && (en_passant_pawn.bb() & pinned)
       ) {
        en_passant = true;
    }

    bitboard partial_pin = 0;

    partial = pinned.mask(board.queens);

    partial |=
        pinned.mask(board.rooks).mask(sliders.vertical | sliders.horizontal);

    partial |=
        pinned.mask(board.bishops).mask(sliders.diagonal | sliders.rdiagonal);

    absolute = pinned.exclude(partial);
    partial = partial;
}

/*
 * Sets a bitboard of squares that allow a piece to block a check.
 * King moves are considered evasions not blocks.
 *
 * Returns `true` if the check can be blocked.
 * Returns `false` if only the king can evade the block.
 */
bool generation::get_bitboard_check_blocks(
    GenerationContext& context, bitboard& check_blocks) {
    auto& board = context.board;

    // HANDLE EN PASSANT

    bitboard king = board.allied(Piece::KINGS);
    square iking = std::countr_zero((bitboard_t)king);

    struct {
        bitboard knight;
        bitboard diagonal;
        bitboard straight;
        bitboard pawn;
    } check_pattern, checking_piece;

    check_pattern.knight = knights_moves[iking];
    checking_piece.knight = check_pattern.knight & board.enemy(Piece::KNIGHTS);

    if (checking_piece.knight != 0) {
        // Cannot block check
        check_blocks = checking_piece.knight;
        return true;  // NOTE: Can optimize the generation by detecting which
                      // pieces can capture the knight directly.
    }

    // GET ATTACKING SLIDER
    check_pattern.diagonal =
        magic::bishops::get_avail_moves(board.all(), iking);
    checking_piece.diagonal =
        board.enemies().mask(board.bishops | board.queens);

    check_pattern.straight =
        magic::bishops::get_avail_moves(board.all(), iking);
    checking_piece.straight = board.enemies().mask(board.rooks | board.queens);

    check_pattern.pawn =
        king.exclude(bitboard::masks::file(0)).forward(board.active_color, 7);
    check_pattern.pawn |=
        king.exclude(bitboard::masks::file(7)).forward(board.active_color, 9);

    checking_piece.pawn = board.enemy(Piece::PAWNS).mask(check_pattern.pawn);

    bitboard all_attackers =
        checking_piece.diagonal | checking_piece.straight | checking_piece.pawn;

    if (std::popcount((bitboard_t)all_attackers) != 1) {
        // Cannot block check
        check_blocks = 0;
        return false;
    }

    if (0 != checking_piece.pawn) {
        check_blocks = checking_piece.pawn;
        return true;
    }

    // GET RAY TO CHECKING PIECE

    bitboard checking_ray;

    if (0 != checking_piece.diagonal) {
        square attacker = std::countr_zero((bitboard_t)checking_piece.diagonal);

        checking_ray = check_pattern.diagonal.mask(
            magic::bishops::get_avail_moves(board.all(), attacker));

        checking_ray |= checking_piece.diagonal;
    }

    if (0 != checking_piece.straight) {
        square attacker = std::countr_zero((bitboard_t)checking_piece.straight);

        checking_ray = check_pattern.straight.mask(
            magic::rooks::get_avail_moves(board.all(), attacker));

        checking_ray |= checking_piece.straight;
    }

    return true;

    // TODO: GENERATE MOVES ONLY ON THE CHECKING RAY (DONE I THINK)
}

}  // namespace core
