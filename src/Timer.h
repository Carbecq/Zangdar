#ifndef TIMER_H
#define TIMER_H

class Timer;

#include <chrono>
#include "defines.h"
#include "types.h"

enum TimerMode {
    TIME,
    MOVETIME,
    DEPTH,
    NODE
};

struct Limits {
    int  time[2];   // temps restant, par camp
    int  incr[2];   // incrément, par camp
    int  movestogo; // coups restants
    int  depth;     // limite la recherche par profondeur
    U64  nodes;     // limite la recherche par nombre de nodes cherchés
    int  movetime;  // limite la recherche par temps
    bool infinite;  // ignore les limites (recherche infinie)
    bool is_set;    // une pendule a été fournie, même à zéro

    Limits() : time{}, incr{}, movestogo(0), depth(0), nodes(0), movetime(0), infinite(false), is_set(false) {}
};

class Timer
{
public:
    Timer(bool _infinite,
          int  _wtime,
          int  _btime,
          int  _winc,
          int  _binc,
          int  _movestogo,
          int  _depth,
          U64  _nodes,
          int  _movetime,
          int  _moveOverhead = MOVE_OVERHEAD,
          bool _is_set  = false);

    //===========================================================
    //! \brief  Constructeur par défaut
    //! Délègue au constructeur principal avec toutes les limites à zéro
    //-----------------------------------------------------------
    Timer() : Timer(false,
               0,
               0,
               0,
               0,
               0,
               0,
               0,
               0) {}

    void debug(Color color) const;

    void start();
    void setup(Color color, int fullmove = 1);
    void setup(U64 soft_limit, U64 hard_limit);
    bool check_limits(const int depth, const int index, const U64 total_nodes);
    bool finishOnThisDepth(int elapsed, int depth, U64 total_nodes, const int* pv_scores, const MOVE *pv_moves, int previous_score);

    //===========================================================
    //! \brief  Retourne la profondeur de recherche imposée
    //-----------------------------------------------------------
    int  getSearchDepth() const { return(searchDepth); }
    I64  elapsedTime() const;

    void updateMoveNodes(MOVE move, U64 nodes);
    void update(int depth, MOVE last_move, MOVE this_move);

private:
    Limits limits;

    constexpr static U32 MAX_COUNTER = 2048;
    U32 counter {MAX_COUNTER};

    // donne le moment exact où cette recherche a démarré.
    TimePoint::time_point startTime;

    int  mode;
    bool timeBased;              // mode TIME ou MOVETIME : évite deux comparaisons par noeud
    int  moveOverhead;           // temps de réserve pour l'interface (option UCI MoveOverhead)
    I64  timeForThisDepth;       // borne souple : pas de nouvelle itération au-delà
    I64  timeForThisMove;        // borne dure : coupure en pleine recherche
    int  searchDepth;
    U64  nodesForThisDepth;       // borne souple, en nœuds
    U64  nodesForThisMove;        // borne dure, en nœuds

    std::array<U64, 4096>   MoveNodeCounts{};   // nœuds par coup racine, indexés par from/dest
    U32                     pv_stability = 0;   // itérations avec le même meilleur coup (max 10)

};

#endif // TIMER_H
