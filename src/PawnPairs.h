#ifndef PAWNPAIRS_H
#define PAWNPAIRS_H

#include <array>
#include "defines.h"
#include "types.h"
#include "NetworkSizes.h"

//------------------------------------------------------------------------------
//  Les paires de pions
//
//  Une paire, ce sont deux pions, amis ou ennemis, sur la même colonne ou sur deux
//  colonnes voisines : d4 et e5, oui ; a2 et h2, non.
//
//  Le réseau a une ligne de 1024 poids par paire. On additionne les lignes de toutes
//  les paires présentes, et cette somme s'ajoute à l'accumulateur au moment de l'éval.
//
//  La somme ne dépend que des pions, qui bougent peu : on la garde dans un cache.
//  Quand une structure de pions n'y est pas, on part de la dernière lue. Pour e2-e4 :
//    1. lister les paires disparues (celles du pion e2) et apparues (celles du pion e4) ;
//    2. retirer les lignes des premières, ajouter celles des secondes.
//
//  Chaque camp a sa propre somme, car il voit l'échiquier de son côté.
//------------------------------------------------------------------------------

using PairSum = std::array<I16, HIDDEN_LAYER_SIZE>;

class Board;

class PawnPairs
{
public:
    const PairSum& get_sum(const Board& board, Color side, const I08* weights);

private:
    // Petit exprès : avec 15 parties à la fois, 512 entrées coûtent 4 % de vitesse (la mémoire cache du processeur sature)
    static constexpr size_t CACHE_SIZE = 128;

    // Une structure de pions et sa somme. Sans pion, la somme est nulle : une entrée neuve est donc juste.
    struct Entry {
        Bitboard friends = 0;
        Bitboard enemies = 0;
        alignas(ALIGN) PairSum sum = {};
    };

    struct Cache {
        std::array<Entry, CACHE_SIZE> entries;
        size_t                        last = 0;     // dernière entrée lue
    };

    Cache caches[N_COLORS][2];                      // [camp][échiquier en miroir]

    static void compute(Entry& entry, const Entry& last,
                        Bitboard friends, Bitboard enemies, U32 flip, const I08* weights);
};

#endif // PAWNPAIRS_H
