#include "PawnPairs.h"
#include <algorithm>
#include "bitmask.h"
#include "Bitboard.h"
#include "Board.h"
#include "simd.h"

namespace {

//  Pour chaque colonne : elle-même et ses voisines
constexpr Bitboard NEAR_FILES[N_FILES] = {
    FILE_A_BB | FILE_B_BB,
    FILE_A_BB | FILE_B_BB | FILE_C_BB,
    FILE_B_BB | FILE_C_BB | FILE_D_BB,
    FILE_C_BB | FILE_D_BB | FILE_E_BB,
    FILE_D_BB | FILE_E_BB | FILE_F_BB,
    FILE_E_BB | FILE_F_BB | FILE_G_BB,
    FILE_F_BB | FILE_G_BB | FILE_H_BB,
    FILE_G_BB | FILE_H_BB
};

//  Lignes de poids à ajouter ou à retirer
struct RowList {
    static constexpr int MAX_PAIRS = 16 * 15 / 2;           // 16 pions : 120 paires au plus
    static constexpr int MARGIN    = 16;                    // l'AVX-512 écrit par blocs de 16

    std::array<const I08*, MAX_PAIRS + MARGIN> rows;
    int count = 0;
};

//  Les pions vus par un camp
struct PawnView {
    Bitboard friends;
    Bitboard enemies;
    U32      flip;                                          // retournement des cases (XOR)
};

//======================================================
//! \brief  Numéro d'un pion : 0 à 47 pour un ami, 48 à 95 pour un ennemi
//------------------------------------------------------
[[maybe_unused]] inline U32 pawn_number(const PawnView& view, SQUARE square)
{
    const U32 is_enemy = (view.enemies >> square) & 1;
    const U32 index    = (square ^ view.flip) - 8;          // la première rangée n'a pas de pion

    return 48 * is_enemy + index;
}

//======================================================
//! \brief  Numéro d'une paire, dans l'ordre (1,0) (2,0) (2,1) (3,0) (3,1) ...
//------------------------------------------------------
[[maybe_unused]] inline U32 pair_number(U32 pawn_1, U32 pawn_2)
{
    const U32 high = std::max(pawn_1, pawn_2);
    const U32 low  = std::min(pawn_1, pawn_2);

    return high * (high - 1) / 2 + low;
}

//======================================================
//! \brief  Ajoute à la liste les paires formées par un pion et ses partenaires
//! \param[in]     view      pions vus par le camp
//! \param[in]     square    case du pion
//! \param[in]     partners  cases des partenaires
//! \param[in]     weights   poids des paires
//! \param[in,out] list      liste à compléter
//------------------------------------------------------
#if defined USE_SIMD && defined(__AVX512VBMI2__)

// Même calcul que la version simple ci-dessous, pour tous les partenaires à la fois (15 au plus)
void add_pairs(const PawnView& view, SQUARE square, Bitboard partners, const I08* weights, RowList& list)
{
    static_assert(HIDDEN_LAYER_SIZE == 1 << 10);
    constexpr int ROW_SHIFT = 10;

    // Numéro de pion de chacune des 64 cases
    const __m512i squares = _mm512_set_epi8(63, 62, 61, 60, 59, 58, 57, 56, 55, 54, 53, 52, 51, 50, 49, 48,
                                            47, 46, 45, 44, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34, 33, 32,
                                            31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, 17, 16,
                                            15, 14, 13, 12, 11, 10,  9,  8,  7,  6,  5,  4,  3,  2,  1,  0);
    const __m512i flipped = _mm512_xor_si512(squares, _mm512_set1_epi8(static_cast<char>(view.flip)));
    const __m512i index   = _mm512_sub_epi8(flipped, _mm512_set1_epi8(8));
    const __m512i numbers = _mm512_mask_add_epi8(index, view.enemies, index, _mm512_set1_epi8(48));

    // Le pion, et ses partenaires tassés au début du registre
    const __m512i packed  = _mm512_maskz_compress_epi8(partners, numbers);
    const __m256i pawn_1  = _mm256_set1_epi16(static_cast<I16>(pawn_number(view, square)));
    const __m256i pawn_2  = _mm256_cvtepu8_epi16(_mm512_castsi512_si128(packed));

    // pair_number
    const __m256i high    = _mm256_max_epu16(pawn_1, pawn_2);
    const __m256i low     = _mm256_min_epu16(pawn_1, pawn_2);
    const __m256i product = _mm256_mullo_epi16(high, _mm256_sub_epi16(high, _mm256_set1_epi16(1)));
    const __m256i pair    = _mm256_add_epi16(_mm256_srli_epi16(product, 1), low);

    // Adresses des lignes : weights + pair × 1024
    const __m512i base    = _mm512_set1_epi64(reinterpret_cast<long long>(weights));
    const __m512i pair_a  = _mm512_cvtepu16_epi64(_mm256_castsi256_si128(pair));
    const __m512i pair_b  = _mm512_cvtepu16_epi64(_mm256_extracti128_si256(pair, 1));
    const __m512i rows_a  = _mm512_add_epi64(base, _mm512_slli_epi64(pair_a, ROW_SHIFT));
    const __m512i rows_b  = _mm512_add_epi64(base, _mm512_slli_epi64(pair_b, ROW_SHIFT));

    _mm512_storeu_si512(&list.rows[list.count],     rows_a);
    _mm512_storeu_si512(&list.rows[list.count + 8], rows_b);
    list.count += BB::count_bit(partners);
}

#else

void add_pairs(const PawnView& view, SQUARE square, Bitboard partners, const I08* weights, RowList& list)
{
    const U32 pawn_1 = pawn_number(view, square);

    while (partners)
    {
        const U32 pawn_2 = pawn_number(view, BB::pop_lsb(partners));

        list.rows[list.count] = weights + pair_number(pawn_1, pawn_2) * HIDDEN_LAYER_SIZE;
        list.count++;
    }
}

#endif

//======================================================
//! \brief  Liste les paires qui contiennent au moins un des pions donnés
//! \param[in]  view     pions vus par le camp
//! \param[in]  pawns    pions concernés, présents dans view
//! \param[in]  weights  poids des paires
//! \param[out] list     lignes de ces paires
//------------------------------------------------------
void list_pairs(const PawnView& view, Bitboard pawns, const I08* weights, RowList& list)
{
    Bitboard others = view.friends | view.enemies;

    while (pawns)
    {
        const SQUARE square = BB::pop_lsb(pawns);

        others ^= SQ::square_BB(square);                    // jamais deux fois la même paire
        add_pairs(view, square, others & NEAR_FILES[SQ::file(square)], weights, list);
    }
}

//======================================================
//! \brief  dst = src − lignes retirées + lignes ajoutées
//------------------------------------------------------
void update_sum(const PairSum& src, PairSum& dst, const RowList& removed, const RowList& added)
{
#if defined USE_SIMD
    // On avance par bandes de 8 registres : chaque bande est lue et écrite une seule fois
    constexpr size_t WIDTH   = sizeof(simd::Vepi16) / sizeof(I16);
    constexpr size_t NB_REGS = 8;
    constexpr size_t BAND    = NB_REGS * WIDTH;
    static_assert(HIDDEN_LAYER_SIZE % BAND == 0);

    for (size_t i = 0; i < HIDDEN_LAYER_SIZE; i += BAND)
    {
        simd::Vepi16 regs[NB_REGS];

        for (size_t r = 0; r < NB_REGS; ++r)
            regs[r] = simd::LoadEpi16(&src[i + r * WIDTH]);

        for (int k = 0; k < removed.count; ++k)
            for (size_t r = 0; r < NB_REGS; ++r)
                regs[r] = simd::SubEpi16(regs[r], simd::LoadEpi8ToEpi16(removed.rows[k] + i + r * WIDTH));

        for (int k = 0; k < added.count; ++k)
            for (size_t r = 0; r < NB_REGS; ++r)
                regs[r] = simd::AddEpi16(regs[r], simd::LoadEpi8ToEpi16(added.rows[k] + i + r * WIDTH));

        for (size_t r = 0; r < NB_REGS; ++r)
            simd::StoreEpi16(&dst[i + r * WIDTH], regs[r]);
    }
#else
    for (size_t i = 0; i < HIDDEN_LAYER_SIZE; ++i)
    {
        I32 value = src[i];

        for (int k = 0; k < removed.count; ++k)
            value -= removed.rows[k][i];
        for (int k = 0; k < added.count; ++k)
            value += added.rows[k][i];

        dst[i] = static_cast<I16>(value);
    }
#endif
}

} // namespace

//======================================================
//! \brief  Somme des paires de pions de la position, vue par un camp
//! \param[in] board    position
//! \param[in] side     camp
//! \param[in] weights  poids des paires
//! \return Somme, valable jusqu'au prochain appel
//------------------------------------------------------
const PairSum& PawnPairs::get_sum(const Board& board, Color side, const I08* weights)
{
    const Bitboard white_pawns = board.occupancy_cp<WHITE, PieceType::PAWN>();
    const Bitboard black_pawns = board.occupancy_cp<BLACK, PieceType::PAWN>();
    const Bitboard friends     = (side == WHITE) ? white_pawns : black_pawns;
    const Bitboard enemies     = (side == WHITE) ? black_pawns : white_pawns;

    const bool   mirror = SQ::file(board.king_square[side]) > FILE_D;
    Cache&       cache  = caches[side][mirror];
    const size_t index  = board.get_status().pawn_key % CACHE_SIZE;
    Entry&       entry  = cache.entries[index];

    if (entry.friends != friends || entry.enemies != enemies)
    {
        // Même retournement que NNUE::get_indice : colonnes si miroir, rangées pour les Noirs
        const U32 flip_file = mirror ? 7 : 0;
        const U32 flip_rank = (side == WHITE) ? 0 : 56;

        compute(entry, cache.entries[cache.last], friends, enemies, flip_file ^ flip_rank, weights);
    }

    cache.last = index;
    return entry.sum;
}

//======================================================
//! \brief  Remplit une entrée du cache à partir de la dernière lue
//! \param[out] entry    entrée à remplir (peut être last)
//! \param[in]  last     dernière entrée lue, en général à un ou deux pions près
//! \param[in]  friends  pions amis de la position
//! \param[in]  enemies  pions ennemis de la position
//! \param[in]  flip     retournement des cases (XOR)
//! \param[in]  weights  poids des paires
//------------------------------------------------------
void PawnPairs::compute(Entry& entry, const Entry& last,
                        Bitboard friends, Bitboard enemies, U32 flip, const I08* weights)
{
    const PawnView old_view = {last.friends, last.enemies, flip};
    const PawnView new_view = {friends, enemies, flip};

    // Un pion qui a bougé disparaît d'une case et apparaît sur une autre
    const Bitboard old_pawns = (last.friends & ~friends) | (last.enemies & ~enemies);
    const Bitboard new_pawns = (friends & ~last.friends) | (enemies & ~last.enemies);

    RowList removed;
    RowList added;
    list_pairs(old_view, old_pawns, weights, removed);
    list_pairs(new_view, new_pawns, weights, added);

    update_sum(last.sum, entry.sum, removed, added);
    entry.friends = friends;
    entry.enemies = enemies;
}
