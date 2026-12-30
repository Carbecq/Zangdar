#ifndef SIMD_H
#define SIMD_H

/*  Wrappers SIMD portables (AVX-512 / AVX2 / SSE2 / NEON) pour l'inférence NNUE.
 *
 *      Vepi16, Vepi32 : vecteurs d'entiers 16 et 32 bits (accumulateur)
 *      Vepi8, Vps     : octets et float, couches L1 à L3 (SSSE3, AVX2, AVX-512, NEON AArch64)
 *
 *  Largeur : 512 bits en AVX-512, 256 en AVX2, 128 en SSE2 et NEON.
 *  Chargements alignés : ALIGN vaut 64 (NNUE.h), ce qui convient à toutes les ISA.
 */

#if defined USE_SIMD

#include <cstddef>
#include <cstdint>

#if defined(__ARM_NEON)
#include <arm_neon.h>
#else
#include <immintrin.h>
#endif


namespace simd {

//--------------------------------------------------------------------------------- AVX512
// __AVX512F__ donne les instructions de base (entiers 32/64 bits),
// mais les opérations sur epi16 (16 bits) comme _mm512_add_epi16, _mm512_mullo_epi16, _mm512_min_epi16, etc.
// nécessitent AVX-512BW (Byte and Word).

#if defined(__AVX512F__) && defined(__AVX512BW__)

using Vepi16 = __m512i;
using Vepi32 = __m512i;

//=======================================================
//! \brief  Vecteur I16 mis à zéro (512 bits)
//-------------------------------------------------------
inline Vepi16 ZeroEpi16() {
    return _mm512_setzero_si512();
}
//=======================================================
//! \brief  Vecteur I32 mis à zéro (512 bits)
//-------------------------------------------------------
inline Vepi32 ZeroEpi32() {
    return _mm512_setzero_si512();
}

//=======================================================
//! \brief  Charge 32 I16 depuis une adresse alignée sur ALIGN octets
//! \param[in] memory_address   adresse mémoire alignée
//! \return Vecteur I16 chargé
//-------------------------------------------------------
inline Vepi16 LoadEpi16(const int16_t* memory_address) {
    return _mm512_load_si512(reinterpret_cast<const __m512i*>(memory_address));
}

//=======================================================
//! \brief  Charge 32 I08 et les élargit en I16
//! \param[in] memory_address   adresse mémoire alignée sur 32 octets
//! \return Vecteur I16 chargé
//-------------------------------------------------------
inline Vepi16 LoadEpi8ToEpi16(const int8_t* memory_address) {
    return _mm512_cvtepi8_epi16(_mm256_load_si256(reinterpret_cast<const __m256i*>(memory_address)));
}

//=======================================================
//! \brief  Stocke un vecteur I16 à une adresse alignée sur ALIGN octets
//! \param[out] memory_address  adresse mémoire alignée de destination
//! \param[in]  vector          vecteur I16 à stocker
//-------------------------------------------------------
inline void StoreEpi16(void* memory_address, Vepi16 vector) {
    _mm512_store_si512(memory_address, vector);
}

//=======================================================
//! \brief  Construit un vecteur I16 dont les 32 éléments valent num
//! \param[in] num  valeur à répliquer
//! \return Vecteur I16 rempli de num
//-------------------------------------------------------
inline Vepi16 SetEpi16(int num) {
    return _mm512_set1_epi16(num);
}

//=======================================================
//! \brief  Addition élément par élément de 2 vecteurs I16
//! \param[in] v1  premier opérande
//! \param[in] v2  second opérande
//! \return v1 + v2 (I16)
//-------------------------------------------------------
inline Vepi16 AddEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm512_add_epi16(v1, v2);
}

//=======================================================
//! \brief  Soustraction élément par élément de 2 vecteurs I16
//! \param[in] v1  minuende
//! \param[in] v2  soustrahende
//! \return v1 - v2 (I16)
//-------------------------------------------------------
inline Vepi16 SubEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm512_sub_epi16(v1, v2);
}

//=======================================================
//! \brief  Addition élément par élément de 2 vecteurs I32
//! \param[in] v1  premier opérande
//! \param[in] v2  second opérande
//! \return v1 + v2 (I32)
//-------------------------------------------------------
inline Vepi32 AddEpi32(Vepi32 v1, Vepi32 v2) {
    return _mm512_add_epi32(v1, v2);
}

//=======================================================
//! \brief  Écrêtage : clamp(vector, 0, l1q) élément par élément
//! \param[in] vector   vecteur I16 à écrêter
//! \param[in] l1q      borne supérieure de l'écrêtage (QA)
//! \return Vecteur I16 écrêté entre 0 et l1q
//-------------------------------------------------------
inline Vepi16 Clip(Vepi16 vector, int l1q) {
    return _mm512_min_epi16(_mm512_max_epi16(vector, ZeroEpi16()), SetEpi16(l1q));
}

//---------------------------------------------------------------------
//  Pipeline dense multi-couches (FT pairwise → L1 int8 → L2/L3 float)
//---------------------------------------------------------------------

using Vepi8      = __m512i;
using Vps        = __m512;
using Vepi16_128 = __m128i;

//! \brief  min élément par élément de 2 vecteurs I16 (sans le max(0) de Clip)
inline Vepi16 MinEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm512_min_epi16(v1, v2);
}

//! \brief  Calcule (v1 × v2) >> Shift élément par élément (v1 ∈ [0, QA], v2 I16 signé)
template <int Shift>
inline Vepi16 MulShiftEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm512_mulhi_epi16(_mm512_slli_epi16(v1, 16 - Shift), v2);
}

//! \brief  Pack de 2 vecteurs I16 en un vecteur U8 avec saturation [0, 255].
//! ATTENTION : opère par tranches de 128 bits → l'ordre des octets est entrelacé,
//! compensé dans l'ordre des poids L1 (packus_source, NNUE.cpp).
inline Vepi8 PackusEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm512_packus_epi16(v1, v2);
}

//! \brief  Construit un vecteur d'octets répliquant un bloc de 4 octets (num)
inline Vepi8 BroadcastEpi32(int32_t num) {
    return _mm512_set1_epi32(num);
}

//! \brief  Charge 64 U8 depuis une adresse alignée
inline Vepi8 LoadEpi8(const void* memory_address) {
    return _mm512_load_si512(memory_address);
}

//! \brief  Stocke un vecteur U8 à une adresse alignée
inline void StoreEpi8(void* memory_address, Vepi8 vector) {
    _mm512_store_si512(memory_address, vector);
}

//! \brief  Masque des I32 non nuls (1 bit par I32, 16 bits).
//! Utilise cmpgt SIGNÉ : valide car les U8 packés sont ≤ 127 (garanti par FT_SHIFT)
inline uint32_t NnzMask(Vepi8 v) {
    return _mm512_cmpgt_epi32_mask(v, _mm512_setzero_si512());
}

constexpr size_t kNnzBytes  = 2 * sizeof(Vepi8);
constexpr int    kNnzChunks = int(kNnzBytes / sizeof(int32_t));

//! \brief  Masque des blocs de 4 octets non nuls sur kNnzBytes octets (32 bits)
inline uint32_t NnzMaskChunk(const uint8_t* in) {
    return NnzMask(LoadEpi8(in)) | (NnzMask(LoadEpi8(in + sizeof(Vepi8))) << (kNnzChunks / 2));
}

inline Vepi16_128 ZeroEpi16_128()                              { return _mm_setzero_si128(); }
inline Vepi16_128 SetEpi16_128(int num)                        { return _mm_set1_epi16(num); }
inline Vepi16_128 LoaduEpi16_128(const uint16_t* mem)          { return _mm_loadu_si128(reinterpret_cast<const __m128i*>(mem)); }
inline void       StoreuEpi16_128(uint16_t* mem, Vepi16_128 v) { _mm_storeu_si128(reinterpret_cast<__m128i*>(mem), v); }
inline Vepi16_128 AddEpi16_128(Vepi16_128 v1, Vepi16_128 v2)   { return _mm_add_epi16(v1, v2); }

//! \brief  sum += dot4(u, w) par lane I32 (u = U8, w = I8).
//! VNNI : 1 instruction ; sinon fallback maddubs+madd (3 instructions).
inline Vepi32 DpbusdEpi32(Vepi32 sum, Vepi8 u, Vepi8 w) {
#if defined(__AVX512VNNI__)
    return _mm512_dpbusd_epi32(sum, u, w);
#else
    const __m512i product16 = _mm512_maddubs_epi16(u, w);
    return _mm512_add_epi32(sum, _mm512_madd_epi16(product16, _mm512_set1_epi16(1)));
#endif
}

//! \brief  Variante ×2 : sum += dot4(u0,w0) + dot4(u1,w1).
//! Sans VNNI, économise un madd en additionnant les 2 produits en I16 —
//! sûr uniquement si |produit| ≤ 32767/2 (garanti par FT_SHIFT + clipping poids L1)
inline Vepi32 Dpbusdx2Epi32(Vepi32 sum, Vepi8 u0, Vepi8 w0, Vepi8 u1, Vepi8 w1) {
#if defined(__AVX512VNNI__)
    return _mm512_dpbusd_epi32(_mm512_dpbusd_epi32(sum, u0, w0), u1, w1);
#else
    const __m512i product16a = _mm512_maddubs_epi16(u0, w0);
    const __m512i product16b = _mm512_maddubs_epi16(u1, w1);
    const __m512i product32  = _mm512_madd_epi16(_mm512_add_epi16(product16a, product16b), _mm512_set1_epi16(1));
    return _mm512_add_epi32(sum, product32);
#endif
}

//--- Vecteurs float (couches L1→L2→L3 en float après déquantification) ---

inline Vps   ZeroPs()                          { return _mm512_setzero_ps(); }
inline Vps   SetPs(float num)                  { return _mm512_set1_ps(num); }
inline Vps   LoadPs(const float* mem)          { return _mm512_load_ps(mem); }
inline void  StorePs(float* mem, Vps v)        { _mm512_store_ps(mem, v); }
inline Vps   MinPs(Vps v1, Vps v2)             { return _mm512_min_ps(v1, v2); }
inline Vps   MaxPs(Vps v1, Vps v2)             { return _mm512_max_ps(v1, v2); }
inline Vps   MulPs(Vps v1, Vps v2)             { return _mm512_mul_ps(v1, v2); }
inline Vps   AddPs(Vps v1, Vps v2)             { return _mm512_add_ps(v1, v2); }
inline Vps   CvtEpi32Ps(Vepi32 v)              { return _mm512_cvtepi32_ps(v); }

//--------------------------------------------------------------------------------- AVX2
#elif defined __AVX2__

using Vepi16 = __m256i;
using Vepi32 = __m256i;

//=======================================================
//! \brief  Vecteur I16 mis à zéro (256 bits)
//-------------------------------------------------------
inline Vepi16 ZeroEpi16() {
    return _mm256_setzero_si256();
}

//=======================================================
//! \brief  Vecteur I32 mis à zéro (256 bits)
//-------------------------------------------------------
inline Vepi32 ZeroEpi32() {
    return _mm256_setzero_si256();
}

//=======================================================
//! \brief  Charge 16 I16 depuis une adresse alignée sur ALIGN octets
//! \param[in] memory_address   adresse mémoire alignée
//! \return Vecteur I16 chargé
//-------------------------------------------------------
inline Vepi16 LoadEpi16(const int16_t* memory_address) {
    return _mm256_load_si256(reinterpret_cast<const __m256i*>(memory_address));
}

//=======================================================
//! \brief  Charge 16 I08 et les élargit en I16
//! \param[in] memory_address   adresse mémoire alignée sur 16 octets
//! \return Vecteur I16 chargé
//-------------------------------------------------------
inline Vepi16 LoadEpi8ToEpi16(const int8_t* memory_address) {
    return _mm256_cvtepi8_epi16(_mm_load_si128(reinterpret_cast<const __m128i*>(memory_address)));
}

//=======================================================
//! \brief  Stocke un vecteur I16 à une adresse alignée sur ALIGN octets
//! \param[out] memory_address  adresse mémoire alignée de destination
//! \param[in]  vector          vecteur I16 à stocker
//-------------------------------------------------------
inline void StoreEpi16(void* memory_address, Vepi16 vector) {
    _mm256_store_si256(reinterpret_cast<__m256i*>(memory_address), vector);
}

//=======================================================
//! \brief  Construit un vecteur I16 dont les 16 éléments valent num
//! \param[in] num  valeur à répliquer
//! \return Vecteur I16 rempli de num
//-------------------------------------------------------
inline Vepi16 SetEpi16(int num) {
    return _mm256_set1_epi16(num);
}

//=======================================================
//! \brief  Addition élément par élément de 2 vecteurs I16
//! \param[in] v1  premier opérande
//! \param[in] v2  second opérande
//! \return v1 + v2 (I16)
//-------------------------------------------------------
inline Vepi16 AddEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm256_add_epi16(v1, v2);
}

//=======================================================
//! \brief  Addition élément par élément de 2 vecteurs I32
//! \param[in] v1  premier opérande
//! \param[in] v2  second opérande
//! \return v1 + v2 (I32)
//-------------------------------------------------------
inline Vepi32 AddEpi32(Vepi32 v1, Vepi32 v2) {
    return _mm256_add_epi32(v1, v2);
}

//=======================================================
//! \brief  Soustraction élément par élément de 2 vecteurs I16
//! \param[in] v1  minuende
//! \param[in] v2  soustrahende
//! \return v1 - v2 (I16)
//-------------------------------------------------------
inline Vepi16 SubEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm256_sub_epi16(v1, v2);
}

//=======================================================
//! \brief  Écrêtage : clamp(vector, 0, l1q) élément par élément
//! \param[in] vector   vecteur I16 à écrêter
//! \param[in] l1q      borne supérieure de l'écrêtage (QA)
//! \return Vecteur I16 écrêté entre 0 et l1q
//-------------------------------------------------------
inline Vepi16 Clip(Vepi16 vector, int l1q) {
    return _mm256_min_epi16(_mm256_max_epi16(vector, ZeroEpi16()), SetEpi16(l1q));
}


//---------------------------------------------------------------------
//  Pipeline dense multi-couches (FT pairwise → L1 int8 → L2/L3 float)
//---------------------------------------------------------------------

using Vepi8      = __m256i;
using Vps        = __m256;
using Vepi16_128 = __m128i;

//! \brief  min élément par élément de 2 vecteurs I16 (sans le max(0) de Clip)
inline Vepi16 MinEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm256_min_epi16(v1, v2);
}

//! \brief  Calcule (v1 × v2) >> Shift élément par élément (v1 ∈ [0, QA], v2 I16 signé)
template <int Shift>
inline Vepi16 MulShiftEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm256_mulhi_epi16(_mm256_slli_epi16(v1, 16 - Shift), v2);
}

//! \brief  Pack de 2 vecteurs I16 en un vecteur U8 avec saturation [0, 255].
//! ATTENTION : opère par tranches de 128 bits → l'ordre des octets est entrelacé,
//! compensé dans l'ordre des poids L1 (packus_source, NNUE.cpp).
inline Vepi8 PackusEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm256_packus_epi16(v1, v2);
}

//! \brief  Construit un vecteur d'octets répliquant un bloc de 4 octets (num)
inline Vepi8 BroadcastEpi32(int32_t num) {
    return _mm256_set1_epi32(num);
}

//! \brief  Charge 32 U8 depuis une adresse alignée
inline Vepi8 LoadEpi8(const void* memory_address) {
    return _mm256_load_si256(reinterpret_cast<const __m256i*>(memory_address));
}

//! \brief  Stocke un vecteur U8 à une adresse alignée
inline void StoreEpi8(void* memory_address, Vepi8 vector) {
    _mm256_store_si256(reinterpret_cast<__m256i*>(memory_address), vector);
}

//! \brief  Masque des I32 non nuls (1 bit par I32, 8 bits).
//! Utilise cmpgt SIGNÉ : valide car les U8 packés sont ≤ 127 (garanti par FT_SHIFT)
inline uint32_t NnzMask(Vepi8 v) {
    return _mm256_movemask_ps(_mm256_castsi256_ps(_mm256_cmpgt_epi32(v, _mm256_setzero_si256())));
}

constexpr size_t kNnzBytes  = 2 * sizeof(Vepi8);
constexpr int    kNnzChunks = int(kNnzBytes / sizeof(int32_t));

//! \brief  Masque des blocs de 4 octets non nuls sur kNnzBytes octets (16 bits)
inline uint32_t NnzMaskChunk(const uint8_t* in) {
    return NnzMask(LoadEpi8(in)) | (NnzMask(LoadEpi8(in + sizeof(Vepi8))) << (kNnzChunks / 2));
}

inline Vepi16_128 ZeroEpi16_128()                              { return _mm_setzero_si128(); }
inline Vepi16_128 SetEpi16_128(int num)                        { return _mm_set1_epi16(num); }
inline Vepi16_128 LoaduEpi16_128(const uint16_t* mem)          { return _mm_loadu_si128(reinterpret_cast<const __m128i*>(mem)); }
inline void       StoreuEpi16_128(uint16_t* mem, Vepi16_128 v) { _mm_storeu_si128(reinterpret_cast<__m128i*>(mem), v); }
inline Vepi16_128 AddEpi16_128(Vepi16_128 v1, Vepi16_128 v2)   { return _mm_add_epi16(v1, v2); }

//! \brief  sum += dot4(u, w) par lane I32 (u = U8, w = I8).
//! Pas de VNNI en AVX2 → fallback maddubs+madd (3 instructions).
inline Vepi32 DpbusdEpi32(Vepi32 sum, Vepi8 u, Vepi8 w) {
    const __m256i product16 = _mm256_maddubs_epi16(u, w);
    return _mm256_add_epi32(sum, _mm256_madd_epi16(product16, _mm256_set1_epi16(1)));
}

//! \brief  Variante ×2 : sum += dot4(u0,w0) + dot4(u1,w1).
//! Économise un madd en additionnant les 2 produits en I16 —
//! sûr uniquement si |produit| ≤ 32767/2 (garanti par FT_SHIFT + clipping poids L1)
inline Vepi32 Dpbusdx2Epi32(Vepi32 sum, Vepi8 u0, Vepi8 w0, Vepi8 u1, Vepi8 w1) {
    const __m256i product16a = _mm256_maddubs_epi16(u0, w0);
    const __m256i product16b = _mm256_maddubs_epi16(u1, w1);
    const __m256i product32  = _mm256_madd_epi16(_mm256_add_epi16(product16a, product16b), _mm256_set1_epi16(1));
    return _mm256_add_epi32(sum, product32);
}

//--- Vecteurs float (couches L1→L2→L3 en float après déquantification) ---

inline Vps   ZeroPs()                          { return _mm256_setzero_ps(); }
inline Vps   SetPs(float num)                  { return _mm256_set1_ps(num); }
inline Vps   LoadPs(const float* mem)          { return _mm256_load_ps(mem); }
inline void  StorePs(float* mem, Vps v)        { _mm256_store_ps(mem, v); }
inline Vps   MinPs(Vps v1, Vps v2)             { return _mm256_min_ps(v1, v2); }
inline Vps   MaxPs(Vps v1, Vps v2)             { return _mm256_max_ps(v1, v2); }
inline Vps   MulPs(Vps v1, Vps v2)             { return _mm256_mul_ps(v1, v2); }
inline Vps   AddPs(Vps v1, Vps v2)             { return _mm256_add_ps(v1, v2); }
inline Vps   CvtEpi32Ps(Vepi32 v)              { return _mm256_cvtepi32_ps(v); }

//--------------------------------------------------------------------------------- SSE2
#elif defined __SSE2__

using Vepi16 = __m128i;
using Vepi32 = __m128i;

//=======================================================
//! \brief  Vecteur I16 mis à zéro (128 bits)
//-------------------------------------------------------
inline Vepi16 ZeroEpi16() {
    return _mm_setzero_si128();
}

//=======================================================
//! \brief  Vecteur I32 mis à zéro (128 bits)
//-------------------------------------------------------
inline Vepi32 ZeroEpi32() {
    return _mm_setzero_si128();
}

//=======================================================
//! \brief  Charge 8 I16 depuis une adresse alignée sur ALIGN octets
//! \param[in] memory_address   adresse mémoire alignée
//! \return Vecteur I16 chargé
//-------------------------------------------------------
inline Vepi16 LoadEpi16(const int16_t* memory_address) {
    return _mm_load_si128(reinterpret_cast<const __m128i*>(memory_address));
}

//=======================================================
//! \brief  Charge 8 I08 et les élargit en I16
//! \param[in] memory_address   adresse mémoire alignée sur 8 octets
//! \return Vecteur I16 chargé
//-------------------------------------------------------
inline Vepi16 LoadEpi8ToEpi16(const int8_t* memory_address) {
    const __m128i bytes = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(memory_address));
    return _mm_srai_epi16(_mm_unpacklo_epi8(bytes, bytes), 8);      // SSE2 : pas de cvtepi8_epi16
}

//=======================================================
//! \brief  Stocke un vecteur I16 à une adresse alignée sur ALIGN octets
//! \param[out] memory_address  adresse mémoire alignée de destination
//! \param[in]  vector          vecteur I16 à stocker
//-------------------------------------------------------
inline void StoreEpi16(void* memory_address, Vepi16 vector) {
    _mm_store_si128(reinterpret_cast<__m128i*>(memory_address), vector);
}

//=======================================================
//! \brief  Construit un vecteur I16 dont les 8 éléments valent num
//! \param[in] num  valeur à répliquer
//! \return Vecteur I16 rempli de num
//-------------------------------------------------------
inline Vepi16 SetEpi16(int num) {
    return _mm_set1_epi16(num);
}

//=======================================================
//! \brief  Addition élément par élément de 2 vecteurs I16
//! \param[in] v1  premier opérande
//! \param[in] v2  second opérande
//! \return v1 + v2 (I16)
//-------------------------------------------------------
inline Vepi16 AddEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm_add_epi16(v1, v2);
}

//=======================================================
//! \brief  Addition élément par élément de 2 vecteurs I32
//! \param[in] v1  premier opérande
//! \param[in] v2  second opérande
//! \return v1 + v2 (I32)
//-------------------------------------------------------
inline Vepi32 AddEpi32(Vepi32 v1, Vepi32 v2) {
    return _mm_add_epi32(v1, v2);
}

//=======================================================
//! \brief  Soustraction élément par élément de 2 vecteurs I16
//! \param[in] v1  minuende
//! \param[in] v2  soustrahende
//! \return v1 - v2 (I16)
//-------------------------------------------------------
inline Vepi16 SubEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm_sub_epi16(v1, v2);
}

//=======================================================
//! \brief  Écrêtage : clamp(vector, 0, l1q) élément par élément
//! \param[in] vector   vecteur I16 à écrêter
//! \param[in] l1q      borne supérieure de l'écrêtage (QA)
//! \return Vecteur I16 écrêté entre 0 et l1q
//-------------------------------------------------------
inline Vepi16 Clip(Vepi16 vector, int l1q) {
    // _mm_min_epi16 et _mm_max_epi16 (signés) existent dès SSE2
    return _mm_min_epi16(_mm_max_epi16(vector, ZeroEpi16()), SetEpi16(l1q));
}

//---------------------------------------------------------------------
//  Pipeline dense multi-couches en 128 bits : maddubs exige SSSE3 (cible sse41)
//---------------------------------------------------------------------
#if defined(__SSSE3__)

using Vepi8      = __m128i;
using Vps        = __m128;
using Vepi16_128 = __m128i;

//! \brief  min élément par élément de 2 vecteurs I16 (sans le max(0) de Clip)
inline Vepi16 MinEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm_min_epi16(v1, v2);
}

//! \brief  Calcule (v1 × v2) >> Shift élément par élément (v1 ∈ [0, QA], v2 I16 signé)
template <int Shift>
inline Vepi16 MulShiftEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm_mulhi_epi16(_mm_slli_epi16(v1, 16 - Shift), v2);
}

//! \brief  Pack de 2 vecteurs I16 en un vecteur U8 avec saturation [0, 255].
//! Un seul bloc de 128 bits : l'ordre des octets est conservé (packus_source = identité).
inline Vepi8 PackusEpi16(Vepi16 v1, Vepi16 v2) {
    return _mm_packus_epi16(v1, v2);
}

//! \brief  Construit un vecteur d'octets répliquant un bloc de 4 octets (num)
inline Vepi8 BroadcastEpi32(int32_t num) {
    return _mm_set1_epi32(num);
}

//! \brief  Charge 16 U8 depuis une adresse alignée
inline Vepi8 LoadEpi8(const void* memory_address) {
    return _mm_load_si128(reinterpret_cast<const __m128i*>(memory_address));
}

//! \brief  Stocke un vecteur U8 à une adresse alignée
inline void StoreEpi8(void* memory_address, Vepi8 vector) {
    _mm_store_si128(reinterpret_cast<__m128i*>(memory_address), vector);
}

//! \brief  Masque des I32 non nuls (1 bit par I32, 4 bits).
//! Utilise cmpgt SIGNÉ : valide car les U8 packés sont ≤ 127 (garanti par FT_SHIFT)
inline uint32_t NnzMask(Vepi8 v) {
    return _mm_movemask_ps(_mm_castsi128_ps(_mm_cmpgt_epi32(v, _mm_setzero_si128())));
}

constexpr size_t kNnzBytes  = 2 * sizeof(Vepi8);
constexpr int    kNnzChunks = int(kNnzBytes / sizeof(int32_t));

//! \brief  Masque des blocs de 4 octets non nuls sur kNnzBytes octets (8 bits)
inline uint32_t NnzMaskChunk(const uint8_t* in) {
    return NnzMask(LoadEpi8(in)) | (NnzMask(LoadEpi8(in + sizeof(Vepi8))) << (kNnzChunks / 2));
}

inline Vepi16_128 ZeroEpi16_128()                              { return _mm_setzero_si128(); }
inline Vepi16_128 SetEpi16_128(int num)                        { return _mm_set1_epi16(num); }
inline Vepi16_128 LoaduEpi16_128(const uint16_t* mem)          { return _mm_loadu_si128(reinterpret_cast<const __m128i*>(mem)); }
inline void       StoreuEpi16_128(uint16_t* mem, Vepi16_128 v) { _mm_storeu_si128(reinterpret_cast<__m128i*>(mem), v); }
inline Vepi16_128 AddEpi16_128(Vepi16_128 v1, Vepi16_128 v2)   { return _mm_add_epi16(v1, v2); }

//! \brief  sum += dot4(u, w) par lane I32 (u = U8, w = I8) : maddubs + madd, comme en AVX2
inline Vepi32 DpbusdEpi32(Vepi32 sum, Vepi8 u, Vepi8 w) {
    const __m128i product16 = _mm_maddubs_epi16(u, w);
    return _mm_add_epi32(sum, _mm_madd_epi16(product16, _mm_set1_epi16(1)));
}

//! \brief  Variante ×2 : sum += dot4(u0,w0) + dot4(u1,w1), mêmes bornes qu'en AVX2
inline Vepi32 Dpbusdx2Epi32(Vepi32 sum, Vepi8 u0, Vepi8 w0, Vepi8 u1, Vepi8 w1) {
    const __m128i product16a = _mm_maddubs_epi16(u0, w0);
    const __m128i product16b = _mm_maddubs_epi16(u1, w1);
    const __m128i product32  = _mm_madd_epi16(_mm_add_epi16(product16a, product16b), _mm_set1_epi16(1));
    return _mm_add_epi32(sum, product32);
}

//--- Vecteurs float (couches L1→L2→L3 en float après déquantification) ---

inline Vps   ZeroPs()                          { return _mm_setzero_ps(); }
inline Vps   SetPs(float num)                  { return _mm_set1_ps(num); }
inline Vps   LoadPs(const float* mem)          { return _mm_load_ps(mem); }
inline void  StorePs(float* mem, Vps v)        { _mm_store_ps(mem, v); }
inline Vps   MinPs(Vps v1, Vps v2)             { return _mm_min_ps(v1, v2); }
inline Vps   MaxPs(Vps v1, Vps v2)             { return _mm_max_ps(v1, v2); }
inline Vps   MulPs(Vps v1, Vps v2)             { return _mm_mul_ps(v1, v2); }
inline Vps   AddPs(Vps v1, Vps v2)             { return _mm_add_ps(v1, v2); }
inline Vps   CvtEpi32Ps(Vepi32 v)              { return _mm_cvtepi32_ps(v); }

#endif // __SSSE3__

//--------------------------------------------------------------------------------- ARM NEON
// NEON : 128 bits, présent sur tout AArch64 ; même largeur et mêmes résultats que SSE2.
// Vepi16 et Vepi32 y sont des types distincts (int16x8_t, int32x4_t), pas des alias.
#elif defined(__ARM_NEON)

using Vepi16 = int16x8_t;
using Vepi32 = int32x4_t;

//=======================================================
//! \brief  Vecteur I16 mis à zéro (128 bits)
//-------------------------------------------------------
inline Vepi16 ZeroEpi16() {
    return vdupq_n_s16(0);
}

//=======================================================
//! \brief  Vecteur I32 mis à zéro (128 bits)
//-------------------------------------------------------
inline Vepi32 ZeroEpi32() {
    return vdupq_n_s32(0);
}

//=======================================================
//! \brief  Charge 8 I16 depuis mémoire (vld1q ne requiert pas d'alignement)
//! \param[in] memory_address   adresse mémoire
//! \return Vecteur I16 chargé
//-------------------------------------------------------
inline Vepi16 LoadEpi16(const int16_t* memory_address) {
    return vld1q_s16(memory_address);
}

//=======================================================
//! \brief  Charge 8 I08 et les élargit en I16
//! \param[in] memory_address   adresse mémoire alignée sur 8 octets
//! \return Vecteur I16 chargé
//-------------------------------------------------------
inline Vepi16 LoadEpi8ToEpi16(const int8_t* memory_address) {
    return vmovl_s8(vld1_s8(memory_address));
}

//=======================================================
//! \brief  Stocke un vecteur I16 en mémoire
//! \param[out] memory_address  adresse mémoire de destination
//! \param[in]  vector          vecteur I16 à stocker
//-------------------------------------------------------
inline void StoreEpi16(void* memory_address, Vepi16 vector) {
    vst1q_s16(reinterpret_cast<int16_t*>(memory_address), vector);
}

//=======================================================
//! \brief  Construit un vecteur I16 dont les 8 éléments valent num
//! \param[in] num  valeur à répliquer
//! \return Vecteur I16 rempli de num
//-------------------------------------------------------
inline Vepi16 SetEpi16(int num) {
    return vdupq_n_s16(static_cast<int16_t>(num));
}

//=======================================================
//! \brief  Addition élément par élément de 2 vecteurs I16
//! \param[in] v1  premier opérande
//! \param[in] v2  second opérande
//! \return v1 + v2 (I16)
//-------------------------------------------------------
inline Vepi16 AddEpi16(Vepi16 v1, Vepi16 v2) {
    return vaddq_s16(v1, v2);
}

//=======================================================
//! \brief  Addition élément par élément de 2 vecteurs I32
//! \param[in] v1  premier opérande
//! \param[in] v2  second opérande
//! \return v1 + v2 (I32)
//-------------------------------------------------------
inline Vepi32 AddEpi32(Vepi32 v1, Vepi32 v2) {
    return vaddq_s32(v1, v2);
}

//=======================================================
//! \brief  Soustraction élément par élément de 2 vecteurs I16
//! \param[in] v1  minuende
//! \param[in] v2  soustrahende
//! \return v1 - v2 (I16)
//-------------------------------------------------------
inline Vepi16 SubEpi16(Vepi16 v1, Vepi16 v2) {
    return vsubq_s16(v1, v2);
}

//=======================================================
//! \brief  Écrêtage : clamp(vector, 0, l1q) élément par élément
//! \param[in] vector   vecteur I16 à écrêter
//! \param[in] l1q      borne supérieure de l'écrêtage (QA)
//! \return Vecteur I16 écrêté entre 0 et l1q
//-------------------------------------------------------
inline Vepi16 Clip(Vepi16 vector, int l1q) {
    return vminq_s16(vmaxq_s16(vector, ZeroEpi16()), SetEpi16(l1q));
}

//---------------------------------------------------------------------
//  Pipeline dense multi-couches en 128 bits (AArch64 NEON)
//---------------------------------------------------------------------
#if defined(__aarch64__) || defined(_M_ARM64)

using Vepi8      = int8x16_t;
using Vps        = float32x4_t;
using Vepi16_128 = uint16x8_t;

//! \brief  min élément par élément de 2 vecteurs I16 (sans le max(0) de Clip)
inline Vepi16 MinEpi16(Vepi16 v1, Vepi16 v2) {
    return vminq_s16(v1, v2);
}

//! \brief  Calcule (v1 × v2) >> Shift élément par élément (v1 ∈ [0, QA], v2 I16 signé).
//! sqdmulh calcule (2 × a × b) >> 16 : avec a = v1 << (15 − Shift), le facteur 2
//! complète le décalage sans saturation (a ∈ [0, 8160] pour QA = 255, Shift = 10).
template <int Shift>
inline Vepi16 MulShiftEpi16(Vepi16 v1, Vepi16 v2) {
    static_assert(Shift > 0 && Shift < 16);
    return vqdmulhq_s16(vshlq_n_s16(v1, 15 - Shift), v2);
}

//! \brief  Pack de 2 vecteurs I16 en un vecteur d'octets avec saturation [0, 255].
//! Un seul bloc de 128 bits : l'ordre des octets est conservé (packus_source = identité).
inline Vepi8 PackusEpi16(Vepi16 v1, Vepi16 v2) {
    return vreinterpretq_s8_u8(vqmovun_high_s16(vqmovun_s16(v1), v2));
}

//! \brief  Construit un vecteur d'octets répliquant un bloc de 4 octets (num)
inline Vepi8 BroadcastEpi32(int32_t num) {
    return vreinterpretq_s8_s32(vdupq_n_s32(num));
}

//! \brief  Charge 16 octets depuis mémoire
inline Vepi8 LoadEpi8(const void* memory_address) {
    return vld1q_s8(reinterpret_cast<const int8_t*>(memory_address));
}

//! \brief  Stocke 16 octets en mémoire
inline void StoreEpi8(void* memory_address, Vepi8 vector) {
    vst1q_s8(reinterpret_cast<int8_t*>(memory_address), vector);
}

constexpr size_t kNnzBytes  = 8 * sizeof(Vepi8);
constexpr int    kNnzChunks = int(kNnzBytes / sizeof(int32_t));

//! \brief  Masque des blocs de 4 octets non nuls sur 128 octets (32 bits, 1 transfert NEON→GPR)
inline uint32_t NnzMaskChunk(const uint8_t* in) {
    static constexpr uint8_t kBitMask[16] = {
        1, 2, 4, 8, 16, 32, 64, 128,
        1, 2, 4, 8, 16, 32, 64, 128
    };
    const uint8x16_t bit_mask = vld1q_u8(kBitMask);

    const auto cmp_nz = [&](size_t off) -> uint32x4_t {
        const uint32x4_t v = vreinterpretq_u32_s8(LoadEpi8(in + off));
        return vtstq_u32(v, v);
    };

    const uint16x8_t p01 = vuzp1q_u16(vreinterpretq_u16_u32(cmp_nz(0)),   vreinterpretq_u16_u32(cmp_nz(16)));
    const uint16x8_t p23 = vuzp1q_u16(vreinterpretq_u16_u32(cmp_nz(32)),  vreinterpretq_u16_u32(cmp_nz(48)));
    const uint16x8_t p45 = vuzp1q_u16(vreinterpretq_u16_u32(cmp_nz(64)),  vreinterpretq_u16_u32(cmp_nz(80)));
    const uint16x8_t p67 = vuzp1q_u16(vreinterpretq_u16_u32(cmp_nz(96)),  vreinterpretq_u16_u32(cmp_nz(112)));

    const uint8x16_t b0  = vandq_u8(vuzp1q_u8(vreinterpretq_u8_u16(p01), vreinterpretq_u8_u16(p23)), bit_mask);
    const uint8x16_t b1  = vandq_u8(vuzp1q_u8(vreinterpretq_u8_u16(p45), vreinterpretq_u8_u16(p67)), bit_mask);

    const uint8x16_t s1  = vpaddq_u8(b0, b1);
    const uint8x16_t s2  = vpaddq_u8(s1, s1);
    const uint8x16_t s3  = vpaddq_u8(s2, s2);
#if defined(__AARCH64EB__)
    return static_cast<uint32_t>(vgetq_lane_u8(s3, 0))
         | (static_cast<uint32_t>(vgetq_lane_u8(s3, 1)) << 8)
         | (static_cast<uint32_t>(vgetq_lane_u8(s3, 2)) << 16)
         | (static_cast<uint32_t>(vgetq_lane_u8(s3, 3)) << 24);
#else
    return vgetq_lane_u32(vreinterpretq_u32_u8(s3), 0);
#endif
}

inline Vepi16_128 ZeroEpi16_128()                              { return vdupq_n_u16(0); }
inline Vepi16_128 SetEpi16_128(int num)                        { return vdupq_n_u16(static_cast<uint16_t>(num)); }
inline Vepi16_128 LoaduEpi16_128(const uint16_t* mem)          { return vld1q_u16(mem); }
inline void       StoreuEpi16_128(uint16_t* mem, Vepi16_128 v) { vst1q_u16(mem, v); }
inline Vepi16_128 AddEpi16_128(Vepi16_128 v1, Vepi16_128 v2)   { return vaddq_u16(v1, v2); }

//! \brief  sum += dot4(u, w) par lane I32 (u = U8 ≤ 63, w = I8).
//! i8mm : usdot (1 instruction) ; dotprod : sdot (1 instruction, valide car u ≤ 127) ;
//! ARMv8-A de base : smull/smull2 + addp + sadalp.
inline Vepi32 DpbusdEpi32(Vepi32 sum, Vepi8 u, Vepi8 w) {
#if defined(__ARM_FEATURE_MATMUL_INT8)
    return vusdotq_s32(sum, vreinterpretq_u8_s8(u), w);
#elif defined(__ARM_FEATURE_DOTPROD)
    return vdotq_s32(sum, u, w);
#else
    const int16x8_t p_lo = vmull_s8(vget_low_s8(u), vget_low_s8(w));
    const int16x8_t p_hi = vmull_high_s8(u, w);
    return vpadalq_s16(sum, vpaddq_s16(p_lo, p_hi));
#endif
}

//! \brief  Variante ×2 : sum += dot4(u0,w0) + dot4(u1,w1).
//! En ARMv8-A de base, cumule les 2 produits en I16 avant addp + sadalp
//! (|somme de 4 termes| ≤ 4 × 63 × 128 = 32256 ≤ 32767 : pas de débordement I16).
inline Vepi32 Dpbusdx2Epi32(Vepi32 sum, Vepi8 u0, Vepi8 w0, Vepi8 u1, Vepi8 w1) {
#if defined(__ARM_FEATURE_MATMUL_INT8)
    return vusdotq_s32(vusdotq_s32(sum, vreinterpretq_u8_s8(u0), w0), vreinterpretq_u8_s8(u1), w1);
#elif defined(__ARM_FEATURE_DOTPROD)
    return vdotq_s32(vdotq_s32(sum, u0, w0), u1, w1);
#else
    int16x8_t p_lo = vmull_s8(vget_low_s8(u0), vget_low_s8(w0));
    p_lo           = vmlal_s8(p_lo, vget_low_s8(u1), vget_low_s8(w1));
    int16x8_t p_hi = vmull_high_s8(u0, w0);
    p_hi           = vmlal_high_s8(p_hi, u1, w1);
    return vpadalq_s16(sum, vpaddq_s16(p_lo, p_hi));
#endif
}

//--- Vecteurs float (couches L1→L2→L3 en float après déquantification ; pas de FMA) ---

inline Vps   ZeroPs()                          { return vdupq_n_f32(0.0f); }
inline Vps   SetPs(float num)                  { return vdupq_n_f32(num); }
inline Vps   LoadPs(const float* mem)          { return vld1q_f32(mem); }
inline void  StorePs(float* mem, Vps v)        { vst1q_f32(mem, v); }
inline Vps   MinPs(Vps v1, Vps v2)             { return vminq_f32(v1, v2); }
inline Vps   MaxPs(Vps v1, Vps v2)             { return vmaxq_f32(v1, v2); }
inline Vps   MulPs(Vps v1, Vps v2)             { return vmulq_f32(v1, v2); }
inline Vps   AddPs(Vps v1, Vps v2)             { return vaddq_f32(v1, v2); }
inline Vps   CvtEpi32Ps(Vepi32 v)              { return vcvtq_f32_s32(v); }

#endif // __aarch64__ || _M_ARM64

#endif

} // namespace simd

#endif
#endif // SIMD_H
