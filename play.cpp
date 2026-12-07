#include "globals.h"
#include <cstdlib>

int NN_Play(const int);
int NN_Train(const int, const int);
int CaptureSearch();
int SelectMove(const int from);
int Reps2();
bool IsMate();
bool CanMove();
int ReCaptureSearch(int taker, const int sq);

extern int hits, moves;
extern int move_start, move_dest;
extern U64 diff;

move_data root_move;

const int FUTILITY_SCORE = 900;

void z()
{
    DisplayBoard();
    _getch();
}

void play(int nn)
{
    int bestscore = -10000;
    int best_train_score = -10000;
    int teacher_score = 0;
    int count = 0;

    move_data train_move = {};
    root_move = {};

    ply = 0;
    first_move[0] = 0;
    Gen();;

    int lastmove = first_move[1];

    for (int i = 0; i < lastmove; i++)
    {
        move_data candidate = move_list[i];
        int from = candidate.from;
        int to = candidate.to;

        if (!MakeMove(from, to))
            continue;

        count++;

        // Checkmate takes precedence over draw adjudication.
        bool check = Attack(xside, kingloc[side]);
        if (check && IsMate())
        {
            root_move = candidate;
            train_move = candidate;
            bestscore = 10000;
            best_train_score = 10000;
            teacher_score = 10000;
            UnMakeMove();
            break;
        }

        int score = 0;
        int score2 = 0;

        // Retain the original fifty counter threshold.
        bool draw = Reps2() || fifty >= 50;

        if (!draw && !check && !CanMove())
            draw = true;

        if (!draw)
        {
            int mat = piece_mat[xside] + pawn_mat[xside]
                - piece_mat[side] - pawn_mat[side];

            int see = -CaptureSearch();
            int target = 0;
            int eval = 0;

            // The NN predicts the positional score for the player
            // who just moved, using inputs indexed by side to move.
            if (nn == NN_TRAIN)
            {
                target = -Eval();
                eval = NN_Train(side, target);
            }
            else if (nn == NN_PLAY)
            {
                eval = NN_Play(side);
            }
            else if (nn == NN_TEACHER)
            {
                eval = -Eval();
            }

            score = mat + see + eval;
            score2 = mat + see + target;
        }
        if (count == 1 || score > bestscore)
        {
            bestscore = score;
            root_move = candidate;

            if (nn == NN_TRAIN)
                teacher_score = score2;
        }
        if (nn == NN_TRAIN)
        {
            if (count == 1 || score2 > best_train_score)
            {
                best_train_score = score2;
                train_move = candidate;
            }
        }

        UnMakeMove();
    }
    if (nn == NN_TRAIN && count > 0)
    {
        moves++;

       diff += std::llabs((long long)teacher_score - bestscore);

        if (train_move.from == root_move.from &&
            train_move.to == root_move.to)
            hits++;
    }

    move_start = root_move.from;
    move_dest = root_move.to;
}

int CaptureSearch()
{
    nodes++;

    int score = 0;
    int best = 0;
    int from, to;

    GenCaptures();

    for (int i = first_move[ply]; i < first_move[ply + 1]; ++i)
    {
        SelectMove(i);
        from = move_list[i].from;
        to = move_list[i].to;

        if (best >= piece_value[board[to]])
            continue;

        score = ReCaptureSearch(from, to);

        if (score > best)
            best = score;
    }
    return best;
}

bool IsMate()
{
    Gen();
    int firstmove = first_move[ply];
    int lastmove = first_move[ply + 1];
    int from, to;
    for (int i = firstmove; i < lastmove; i++)
    {
        SelectMove(i);
        from = move_list[i].from;
        to = move_list[i].to;

        if (!MakeMove(from, to))
            continue;

        UnMakeMove();
        return false;
    }
    return true;
}
