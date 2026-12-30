#ifndef NETWORKSIZES_H
#define NETWORKSIZES_H

#include <cstddef>
#include "types.h"

//  Alignement des poids et des accumulateurs : une ligne de cache, sur toutes les architectures.
#define ALIGN 64

//  Tailles des couches du réseau (description dans NNUE.h)
constexpr size_t INPUT_LAYER_SIZE  = N_COLORS * 6 * N_SQUARES;        // = 768
constexpr size_t PAWN_NUMBERS      = 2 * 48;                          // pion ami ou ennemi, rangées 2 à 7
constexpr size_t PAIR_LAYER_SIZE   = PAWN_NUMBERS * (PAWN_NUMBERS - 1) / 2;   // = 4560 paires de pions
constexpr size_t HIDDEN_LAYER_SIZE = 1024;                            // neurones par perspective (FT)
constexpr size_t FT_OUT_SIZE       = HIDDEN_LAYER_SIZE;               // sortie FT totale : (HL/2 par perspective) × 2
constexpr size_t L2_SIZE           = 16;                              // largeur physique de L1
constexpr size_t EFFECTIVE_L2_SIZE = 2 * L2_SIZE;                     // = 32 après dual activation
constexpr size_t L3_SIZE           = 32;

#endif // NETWORKSIZES_H
