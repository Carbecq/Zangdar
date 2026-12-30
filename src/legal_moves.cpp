#include "Board.h"
#include "Attacks.h"
#include "Move.h"

constexpr int PUSH[] = {8, -8};



//=================================================================
//! \brief  Génération de tous les coups légaux
//! \param  ml  Liste des coups dans laquelle on va stocker les coups
//!
//! algorithme de Mperft
//-----------------------------------------------------------------
template <Color US, MoveGenType MGType>
void Board::legal_moves(MoveList& ml) const
{
    constexpr Color THEM = ~US;
    constexpr bool GenNoisy = (MGType & MoveGenType::NOISY) != 0;
    constexpr bool GenQuiet = (MGType & MoveGenType::QUIET) != 0;

    const U32     K = get_king_square<US>();
    
    const Bitboard occupiedBB = occupancy_all();        // toutes les pièces (Blanches + Noires)
    Bitboard emptyBB          = ~occupiedBB;            // ATTENTION emptyBB sera redéfini
    Bitboard enemyBB          = colorPiecesBB[THEM];

    const Bitboard bq         = typePiecesBB[PieceType::BISHOP] | typePiecesBB[PieceType::QUEEN];
    const Bitboard rq         = typePiecesBB[PieceType::ROOK]   | typePiecesBB[PieceType::QUEEN];

    //  Échecs et clouages : calculés par calculate_checkers_pinned (algorithme de Surge)

    const Bitboard checkersBB = get_status().checkers;
    const Bitboard pinnedBB   = get_status().pinned[US];
    const Bitboard unpinnedBB = colorPiecesBB[US] & ~pinnedBB;

    //-----------------------------------------------------------------------------------------

    constexpr int pawn_left  = PUSH[US] - 1;
    constexpr int pawn_right = PUSH[US] + 1;
    constexpr int pawn_push  = PUSH[US];

    Bitboard pieceBB;
    Bitboard attackBB;
    U32 from, to;
    U32 ep;
    U32 x_checker = Square::SQUARE_NONE;

    //-------------------------------------------------------------------------------------------

    ml.clear();

    // en échec : capturer ou bloquer l'unique pièce qui donne échec, s'il y en a une ;
    if (checkersBB)
    {
        if (BB::count_bit(checkersBB) == 1)
        {
            x_checker = BB::get_lsb(checkersBB);
            emptyBB = squares_between(K, x_checker);
            enemyBB = checkersBB;
        } else {
            emptyBB = enemyBB  = 0;
        }
    }
    else
    {
        // pas en échec : roques & coups des pièces clouées

        // castling
        if constexpr (GenQuiet)
        {
            gen_castle<US, CastleSide::KING_SIDE>(ml);
            gen_castle<US, CastleSide::QUEEN_SIDE>(ml);
        }

        // pawn (pinned) : un pion cloué ne peut se déplacer que sur la ligne du clouage
        pieceBB = typePiecesBB[PieceType::PAWN] & pinnedBB;

        while (pieceBB) {
            from = BB::pop_lsb(pieceBB);
            const Bitboard lineBB = line_through(from, K);

            if constexpr (GenNoisy)
            {
                Bitboard capturesBB = Attacks::pawn_attacks<US>(from) & enemyBB & lineBB;
                while (capturesBB)
                {
                    to = BB::pop_lsb(capturesBB);
                    if (SQ::is_on_seventh_rank<US>(from))
                        push_capture_promotion(ml, from, to, US);
                    else
                        add_capture_move(ml, from, to, Move::make_piece(US, PieceType::PAWN), piece_square[to], Move::FLAG_NONE);
                }
            }

            if constexpr (GenQuiet)
            {
                if (SQ::square_BB(to = from + pawn_push) & emptyBB & lineBB)
                {
                    add_quiet_move(ml, from, to, Move::make_piece(US, PieceType::PAWN), Move::FLAG_NONE);
                    if (SQ::is_on_second_rank<US>(from) && (SQ::square_BB(to += pawn_push) & emptyBB))
                        add_quiet_move(ml, from, to, Move::make_piece(US, PieceType::PAWN), Move::FLAG_DOUBLE_MASK);
                }
            }
        }

        // bishop or queen (pinned)
        pieceBB = bq & pinnedBB;

        while (pieceBB)
        {
            from     = BB::pop_lsb(pieceBB);
            attackBB = Attacks::bishop_moves(from, occupiedBB) & line_through(from, K);

            if constexpr (GenNoisy) push_capture_moves(ml, attackBB & enemyBB, from);
            if constexpr (GenQuiet) push_quiet_moves(ml,   attackBB & emptyBB, from);
        }

        // tour ou dame (clouée)
        pieceBB = rq & pinnedBB;

        while (pieceBB)
        {
            from     = BB::pop_lsb(pieceBB);
            attackBB = Attacks::rook_moves(from, occupiedBB) & line_through(from, K);

            if constexpr (GenNoisy) push_capture_moves(ml, attackBB & enemyBB, from);
            if constexpr (GenQuiet) push_quiet_moves(ml,   attackBB & emptyBB, from);
        }
    }


    // common moves

    // enpassant capture
    if constexpr (GenNoisy)
    {
        if (   get_status().ep_square != Square::SQUARE_NONE
            && (!checkersBB || x_checker == get_status().ep_square - pawn_push))
        {
            to = get_status().ep_square;
            ep = to - pawn_push;        // case du pion pris
            from = ep - 1;              // pion preneur à gauche

            Bitboard our_pawns = occupancy_cp<US, PieceType::PAWN>();
            if (SQ::file(to) > 0 && our_pawns & SQ::square_BB(from) )
            {
                pieceBB = occupiedBB ^ SQ::square_BB(from) ^ SQ::square_BB(ep) ^ SQ::square_BB(to);

                if (!(Attacks::bishop_moves(K, pieceBB) & bq & colorPiecesBB[THEM]) &&
                    !(Attacks::rook_moves(K, pieceBB)   & rq & colorPiecesBB[THEM]) )
                {
                    add_capture_move(ml, from, to,
                                     Move::make_piece(US, PieceType::PAWN),
                                     Move::make_piece(THEM, PieceType::PAWN), Move::FLAG_ENPASSANT_MASK);
                }
            }

            from = ep + 1;          // pion preneur à droite
            if (SQ::file(to) < 7 && our_pawns & SQ::square_BB(from) )
            {
                pieceBB = occupiedBB ^ SQ::square_BB(from) ^ SQ::square_BB(ep) ^ SQ::square_BB(to);

                if (!(Attacks::bishop_moves(K, pieceBB) & bq & colorPiecesBB[THEM]) &&
                    !(Attacks::rook_moves(K, pieceBB)   & rq & colorPiecesBB[THEM]) )
                {
                    add_capture_move(ml, from, to, Move::make_piece(US, PieceType::PAWN), Move::make_piece(THEM, PieceType::PAWN), Move::FLAG_ENPASSANT_MASK);
                }
            }
        }
    }

    // pion
    pieceBB = typePiecesBB[PieceType::PAWN] & unpinnedBB;

    if constexpr (GenNoisy)
    {
        if constexpr (US==Color::WHITE)
            attackBB = ((pieceBB & ~FILE_A_BB) << 7) & enemyBB;
        else
            attackBB = ((pieceBB & ~FILE_A_BB) >> 9 ) & enemyBB;

        push_capture_promotions(ml, attackBB & PromotionRank[US], pawn_left, US);
        push_pawn_capture_moves(ml, attackBB & ~PromotionRank[US], pawn_left, US);

        if constexpr (US==Color::WHITE)
            attackBB = ((pieceBB & ~FILE_H_BB) << 9) & enemyBB;
        else
            attackBB = ((pieceBB & ~FILE_H_BB) >> 7) & enemyBB;

        push_capture_promotions(ml, attackBB & PromotionRank[US], pawn_right, US);
        push_pawn_capture_moves(ml, attackBB & ~PromotionRank[US], pawn_right, US);
    }

    if constexpr (US==Color::WHITE)
        attackBB = (pieceBB << 8) & emptyBB;
    else
        attackBB = (pieceBB >> 8) & emptyBB;

    // promotions sans prise : rangées avec les coups tactiques
    if constexpr (GenNoisy)
    {
        push_quiet_promotions(ml, attackBB & PromotionRank[US], pawn_push, US);
    }

    if constexpr (GenQuiet)
    {
        push_pawn_quiet_moves(ml, attackBB & ~PromotionRank[US], pawn_push, US, Move::FLAG_NONE);

        if constexpr (US==Color::WHITE)
            attackBB = ((((pieceBB & RANK_2_BB) << 8) & ~occupiedBB) << 8) & emptyBB;
        else
            attackBB = ((((pieceBB & RANK_7_BB) >> 8) & ~occupiedBB) >> 8) & emptyBB;

        push_pawn_quiet_moves(ml, attackBB, 2 * pawn_push, US, Move::FLAG_DOUBLE_MASK);
    }

    // Cavalier

    pieceBB = typePiecesBB[PieceType::KNIGHT] & unpinnedBB;
    while (pieceBB)
    {
        from = BB::pop_lsb(pieceBB);
        attackBB = Attacks::knight_moves(from);
        if constexpr (GenNoisy) push_piece_capture_moves(ml, attackBB & enemyBB, from, US, PieceType::KNIGHT);
        if constexpr (GenQuiet) push_piece_quiet_moves(ml,   attackBB & emptyBB, from, US, PieceType::KNIGHT);
    }

    // Fou or Dame
    pieceBB = bq & unpinnedBB;
    while (pieceBB)
    {
        from = BB::pop_lsb(pieceBB);
        attackBB = Attacks::bishop_moves(from, occupiedBB);
        if constexpr (GenNoisy) push_capture_moves(ml, attackBB & enemyBB, from);
        if constexpr (GenQuiet) push_quiet_moves(ml,   attackBB & emptyBB, from);
    }

    // Tour ou Dame
    pieceBB = rq & unpinnedBB;
    while (pieceBB)
    {
        from = BB::pop_lsb(pieceBB);
        attackBB = Attacks::rook_moves(from, occupiedBB);
        if constexpr (GenNoisy) push_capture_moves(ml, attackBB & enemyBB, from);
        if constexpr (GenQuiet) push_quiet_moves(ml,   attackBB & emptyBB, from);
    }

    // Roi
    // retirer le roi ne change que les glisseurs qui atteignent sa case, donc ceux qui font échec
    const Bitboard sliders = typePiecesBB[PieceType::BISHOP] | typePiecesBB[PieceType::ROOK] | typePiecesBB[PieceType::QUEEN];
    attackBB = (checkersBB & sliders)
             ? squares_attacked<THEM>(occupiedBB ^ SQ::square_BB(K))
             : threats_from<THEM>();

    if constexpr (GenNoisy)
    {
        auto maskn = Attacks::king_moves(K) & colorPiecesBB[THEM];
        while (maskn)
        {
            to = BB::pop_lsb(maskn);

            if (BB::empty(attackBB & SQ::square_BB(to)))
                add_capture_move(ml, K, to, Move::make_piece(US, PieceType::KING), piece_square[to], Move::FLAG_NONE);
        }
    }

    if constexpr (GenQuiet)
    {
        auto maskq = Attacks::king_moves(K) & ~occupiedBB;
        while (maskq)
        {
            to = BB::pop_lsb(maskq);

            if (BB::empty(attackBB & SQ::square_BB(to)))
                add_quiet_move(ml, K, to, Move::make_piece(US, PieceType::KING), Move::FLAG_NONE);
        }
    }

}

//=================================================================
//! \brief  Vérifie en O(1) si un coup est strictement légal
//!
//! Équivalent à l'appartenance exacte de "move" à legal_moves<US, ALL>(),
//! sans générer les coups de la position (évite la génération complète sur
//! les coupures TT, killers et countermove).
//!
//! \param[in]  move  coup encodé sur 32 bits à vérifier
//!
//! \return true si le coup est légal dans la position courante
//-----------------------------------------------------------------
template <Color US>
bool Board::is_legal(const MOVE move) const noexcept
{
    constexpr Color THEM = ~US;

    if (move == Move::MOVE_NONE || (move >> 27) != 0)
        return false;

    const SQUARE from = Move::from(move);
    const SQUARE dest = Move::dest(move);
    if (from == dest)
        return false;

    const Piece piece = Move::piece(move);
    if (piece == Piece::PIECE_NONE || piece != piece_square[from] || Move::color(piece) != US)
        return false;

    const PieceType pt       = Move::type(piece);
    const Piece     captured = Move::captured(move);
    const Piece     promoted = Move::promoted(move);
    const U32       flags    = Move::flags(move);

    const SQUARE   K          = get_king_square<US>();
    const Bitboard occupiedBB = occupancy_all();
    const Bitboard checkersBB = get_status().checkers;
    const Bitboard pinnedBB   = get_status().pinned[US];
    const Bitboard fromBB     = SQ::square_BB(from);
    const Bitboard destBB     = SQ::square_BB(dest);

    //------------------------------------------------------------------
    //  Coups spéciaux (roque, prise en passant, double poussée)
    //------------------------------------------------------------------
    if (flags != Move::FLAG_NONE)
    {
        if (promoted != Piece::PIECE_NONE)
            return false;

        if (flags == Move::FLAG_CASTLE_MASK)
        {
            if (pt != PieceType::KING || captured != Piece::PIECE_NONE || checkersBB != 0ULL)
                return false;
            if (from != get_king_from<US>())
                return false;

            if (dest == get_king_dest<US, CastleSide::KING_SIDE>())
                return can_castle<US, CastleSide::KING_SIDE>()
                    && BB::empty(get_rook_path<US, CastleSide::KING_SIDE>() & occupiedBB)
                    && BB::empty(threats_from<THEM>() & get_king_path<US, CastleSide::KING_SIDE>());

            if (dest == get_king_dest<US, CastleSide::QUEEN_SIDE>())
                return can_castle<US, CastleSide::QUEEN_SIDE>()
                    && BB::empty(get_rook_path<US, CastleSide::QUEEN_SIDE>() & occupiedBB)
                    && BB::empty(threats_from<THEM>() & get_king_path<US, CastleSide::QUEEN_SIDE>());

            return false;
        }

        if (flags == Move::FLAG_ENPASSANT_MASK)
        {
            if (pt != PieceType::PAWN || captured != Move::make_piece(THEM, PieceType::PAWN))
                return false;
            if (dest != get_status().ep_square || piece_square[dest] != Piece::PIECE_NONE)
                return false;
            if ((Attacks::pawn_attacks<THEM>(dest) & fromBB) == 0ULL)
                return false;

            constexpr int pawn_push = PUSH[US];
            const SQUARE ep = static_cast<SQUARE>(static_cast<int>(dest) - pawn_push);

            if (checkersBB != 0ULL && checkersBB != SQ::square_BB(ep))
                return false;

            const Bitboard bq = typePiecesBB[PieceType::BISHOP] | typePiecesBB[PieceType::QUEEN];
            const Bitboard rq = typePiecesBB[PieceType::ROOK]   | typePiecesBB[PieceType::QUEEN];
            const Bitboard occ_after = occupiedBB ^ fromBB ^ SQ::square_BB(ep) ^ destBB;

            return !(Attacks::bishop_moves(K, occ_after) & bq & colorPiecesBB[THEM])
                && !(Attacks::rook_moves(K, occ_after)   & rq & colorPiecesBB[THEM]);
        }

        if (flags == Move::FLAG_DOUBLE_MASK)
        {
            if (pt != PieceType::PAWN || captured != Piece::PIECE_NONE)
                return false;
            if (!SQ::is_on_second_rank<US>(from))
                return false;

            constexpr int pawn_push = PUSH[US];
            if (static_cast<int>(dest) != static_cast<int>(from) + 2 * pawn_push)
                return false;

            const SQUARE mid = static_cast<SQUARE>(static_cast<int>(from) + pawn_push);
            if ((occupiedBB & (SQ::square_BB(mid) | destBB)) != 0ULL)
                return false;

            if (checkersBB != 0ULL)
            {
                if ((checkersBB & (checkersBB - 1)) != 0ULL || (fromBB & pinnedBB) != 0ULL)
                    return false;
                return (destBB & squares_between(K, BB::get_lsb(checkersBB))) != 0ULL;
            }

            return (fromBB & pinnedBB) == 0ULL || (destBB & line_through(from, K)) != 0ULL;
        }

        // Combinaison de drapeaux invalide
        return false;
    }

    //------------------------------------------------------------------
    //  Coups normaux (drapeau nul)
    //------------------------------------------------------------------
    if (captured != piece_square[dest])
        return false;
    if (captured != Piece::PIECE_NONE
        && (Move::color(captured) != THEM || Move::type(captured) == PieceType::KING))
        return false;

    // Roi
    if (pt == PieceType::KING)
    {
        if (promoted != Piece::PIECE_NONE)
            return false;
        if ((Attacks::king_moves(from) & destBB) == 0ULL)
            return false;

        const Bitboard sliders = typePiecesBB[PieceType::BISHOP]
                               | typePiecesBB[PieceType::ROOK]
                               | typePiecesBB[PieceType::QUEEN];
        if (checkersBB & sliders)
        {
            const Bitboard occ_no_king = occupiedBB ^ fromBB;
            return ((Attacks::pawn_attacks<US>(dest)          & occupancy_cp<THEM, PieceType::PAWN>())
                  | (Attacks::knight_moves(dest)              & occupancy_cp<THEM, PieceType::KNIGHT>())
                  | (Attacks::king_moves(dest)                & occupancy_cp<THEM, PieceType::KING>())
                  | (Attacks::bishop_moves(dest, occ_no_king) & diagonal_sliders<THEM>())
                  | (Attacks::rook_moves(dest, occ_no_king)   & orthogonal_sliders<THEM>())) == 0ULL;
        }
        return BB::empty(threats_from<THEM>() & destBB);
    }

    // Autres pièces : résolution d'échec et clouage
    if (checkersBB != 0ULL)
    {
        if ((checkersBB & (checkersBB - 1)) != 0ULL || (fromBB & pinnedBB) != 0ULL)
            return false;
        const SQUARE checker = BB::get_lsb(checkersBB);
        if ((destBB & (checkersBB | squares_between(K, checker))) == 0ULL)
            return false;
    }
    else if ((fromBB & pinnedBB) != 0ULL)
    {
        if ((destBB & line_through(from, K)) == 0ULL)
            return false;
    }

    // Pion
    if (pt == PieceType::PAWN)
    {
        if (SQ::is_on_seventh_rank<US>(from))
        {
            if (promoted == Piece::PIECE_NONE || Move::color(promoted) != US)
                return false;
            const PieceType ptype = Move::type(promoted);
            if (ptype < PieceType::KNIGHT || ptype > PieceType::QUEEN)
                return false;
        }
        else if (promoted != Piece::PIECE_NONE)
        {
            return false;
        }

        if (captured != Piece::PIECE_NONE)
            return (Attacks::pawn_attacks<US>(from) & destBB) != 0ULL;

        constexpr int pawn_push = PUSH[US];
        return static_cast<int>(dest) == static_cast<int>(from) + pawn_push;
    }

    // Cavalier, Fou, Tour, Dame
    if (promoted != Piece::PIECE_NONE)
        return false;

    if (pt == PieceType::KNIGHT)
        return (Attacks::knight_moves(from) & destBB) != 0ULL;
    if (pt == PieceType::BISHOP)
        return (Attacks::bishop_moves(from, occupiedBB) & destBB) != 0ULL;
    if (pt == PieceType::ROOK)
        return (Attacks::rook_moves(from, occupiedBB) & destBB) != 0ULL;
    if (pt == PieceType::QUEEN)
        return ((Attacks::bishop_moves(from, occupiedBB) | Attacks::rook_moves(from, occupiedBB)) & destBB) != 0ULL;

    return false;
}

// Explicit instantiations.
template void Board::legal_moves<WHITE, MoveGenType::NOISY>(MoveList& ml) const ;
template void Board::legal_moves<BLACK, MoveGenType::NOISY>(MoveList& ml) const ;

template void Board::legal_moves<WHITE, MoveGenType::QUIET>(MoveList& ml) const ;
template void Board::legal_moves<BLACK, MoveGenType::QUIET>(MoveList& ml) const ;

template void Board::legal_moves<WHITE, MoveGenType::ALL>(MoveList& ml) const ;
template void Board::legal_moves<BLACK, MoveGenType::ALL>(MoveList& ml) const ;

template bool Board::is_legal<WHITE>(const MOVE move) const noexcept;
template bool Board::is_legal<BLACK>(const MOVE move) const noexcept;
