#include <fstream>
#include <iomanip>
#include <iostream>
#include <cmath>
#include <cstdlib>
#include <locale>
#include <limits>

#include "globals.h"

const int PIECES = 6;
const int SQUARES = 64;
const int INPUT_SIZE = 780;
const int MAX_HIDDEN = 1024;
int hidden_size = 64;

const float SCALE_CP = 400.0f;

const int CASTLE_STM_K = 768;
const int CASTLE_STM_Q = 769;
const int CASTLE_OTM_K = 770;
const int CASTLE_OTM_Q = 771;
const int ep_file[8] = { 772, 773, 774, 775, 776, 777, 778, 779 };

int input_list[40];
int list_count;
int index[2][2][6][64];

int total_error = 0;
const int MAX_ERRORS = 1000000;
float errors[MAX_ERRORS];

float input_weight[INPUT_SIZE][MAX_HIDDEN];
float hidden_bias[MAX_HIDDEN];
float hidden_weight[MAX_HIDDEN];
float hidden[MAX_HIDDEN];
float output_bias;
float learning_rate = 0.002f;

void SetIndex();
void SetInput(const int s, const int ep);
float ForwardProg(const int s, const int ep);
void BackProg(const int s, const float target, const float output, const int ep);
int GetEpFile(const int s);
float ClampOutput(float output);

float GetLearningRate()
{
    return learning_rate;
}

void SetLearningRate(const float rate)
{
    learning_rate = rate;
}

void SetIndex()
{
    int count = 0;
    for (int s = 0; s < 2; s++)
        for (int x = 0; x < PIECES; x++)
            for (int y = 0; y < SQUARES; y++)
                index[0][s][x][y] = count++;

    for (int s = 0; s < 2; s++)
        for (int x = 0; x < PIECES; x++)
            for (int y = 0; y < SQUARES; y++)
                index[1][s][x][y] = index[0][!s][x][Flip[y]];
}

void SetInput(const int s, const int ep)
{
    list_count = 0;
    const bool any_castle =
        game_list[hply].castle_k[WHITE] ||
        game_list[hply].castle_q[WHITE] ||
        game_list[hply].castle_k[BLACK] ||
        game_list[hply].castle_q[BLACK];

    const bool mirror = col[kingloc[s]] < 4 && !any_castle && ep == -1;

    for (int sq = 0; sq < SQUARES; sq++)
    {
        if (board[sq] != EMPTY)
        {
            int to = sq;
            if (mirror)
                to = Mirror[sq];
            input_list[list_count++] = index[s][color[sq]][board[sq]][to];
        }
    }
    if (game_list[hply].castle_k[s])
        input_list[list_count++] = CASTLE_STM_K;
    if (game_list[hply].castle_q[s])
        input_list[list_count++] = CASTLE_STM_Q;
    if (game_list[hply].castle_k[!s])
        input_list[list_count++] = CASTLE_OTM_K;
    if (game_list[hply].castle_q[!s])
        input_list[list_count++] = CASTLE_OTM_Q;
    if (ep >= 0 && ep < 8)
        input_list[list_count++] = ep_file[ep];
}

int NN_Train(const int s, const int target)
{
    int ep = GetEpFile(s);
    float output = ForwardProg(s, ep);
    BackProg(s, target, output, ep);
    return (int)(SCALE_CP * ClampOutput(output));
}

int NN_Play(const int s)
{
    int ep = GetEpFile(s);
    return (int)(SCALE_CP * ClampOutput(ForwardProg(s, ep)));
}

float ForwardProg(const int s, const int ep)
{
    SetInput(s, ep);
    for (int i = 0; i < hidden_size; i++)
        hidden[i] = hidden_bias[i];
    for (int j = 0; j < list_count; j++)
    {
        int x = input_list[j];
        for (int i = 0; i < hidden_size; i++)
            hidden[i] += input_weight[x][i];
    }
    float output = output_bias;
    for (int i = 0; i < hidden_size; i++)
    {
        if (hidden[i] < 0.0f)
            hidden[i] *= 0.01f;
        output += hidden_weight[i] * hidden[i];
    }
    return output;
}

void BackProg(const int s, const float target, const float output, const int ep)
{
    // Uses the active inputs and hidden values from ForwardProg().
    float raw_cp = target;
    if (raw_cp > SCALE_CP) 
        raw_cp = SCALE_CP;
    if (raw_cp < -SCALE_CP) 
        raw_cp = -SCALE_CP;
    float target_n = raw_cp / SCALE_CP;
    float error = output - target_n;
    const float huber_delta = 0.25f;
    float delta_out = error;
    if (delta_out > huber_delta) 
        delta_out = huber_delta;
    if (delta_out < -huber_delta) 
        delta_out = -huber_delta;

    float delta_hidden[MAX_HIDDEN];
    for (int i = 0; i < hidden_size; i++)
    {
        float delta_active = 0.01f;
        if (hidden[i] > 0.0f)
            delta_active = 1.0f;
        delta_hidden[i] = learning_rate * delta_out * hidden_weight[i] * delta_active;
    }
    for (int i = 0; i < hidden_size; i++)
    {
        hidden_weight[i] -= learning_rate * delta_out * hidden[i];
        hidden_bias[i] -= delta_hidden[i];
    }
    output_bias -= learning_rate * delta_out;

    for (int j = 0; j < list_count; j++)
    {
        int x = input_list[j];
        for (int i = 0; i < hidden_size; i++)
            input_weight[x][i] -= delta_hidden[i];
    }

    if (total_error < MAX_ERRORS)
        errors[total_error++] = SCALE_CP * error;
}

float ClampOutput(float output)
{
    if (output > 1.0f) output = 1.0f;
    if (output < -1.0f) output = -1.0f;
    return output;
}

void InitWeights()
{
    for (int i = 0; i < INPUT_SIZE; i++)
        for (int j = 0; j < hidden_size; j++)
        {
            input_weight[i][j] = ((float)rand() / RAND_MAX) * 2 - 1;
            input_weight[i][j] *= sqrt(2.0f / INPUT_SIZE);
        }

    for (int j = 0; j < hidden_size; j++)
    {
        hidden_bias[j] = 0.01f;
        hidden_weight[j] = ((float)rand() / RAND_MAX) * 2 - 1;
        hidden_weight[j] *= sqrt(2.0f / hidden_size);
    }
    output_bias = 0.0f;
    SetIndex();
}

int GetHiddenSize()
{
    return hidden_size;
}

bool SetHiddenSize(int size)
{
    if (size < 1 || size > MAX_HIDDEN)
        return false;
    if (size != hidden_size)
    {
        hidden_size = size;
        InitWeights();
    }
    return true;
}

static string WeightFileName()
{
    return "weights" + to_string(hidden_size) + ".txt";
}

int SaveWeights(int epochs, U64 time)
{
    ofstream file(WeightFileName());
    if (!file)
    {
        cerr << "Could not open " << WeightFileName() << " for writing." << endl;
        return 1;
    }
    file.imbue(locale::classic());
    file << setprecision(9);
    file << "Neurons " << hidden_size << endl;
    file << "Epochs " << epochs << endl;
    file << "Time " << time << endl;

    for (int x = 0; x < INPUT_SIZE; x++)
        for (int y = 0; y < hidden_size; y++)
            file << input_weight[x][y] << '\n';
    for (int y = 0; y < hidden_size; y++)
        file << hidden_weight[y] << '\n';
    for (int y = 0; y < hidden_size; y++)
        file << hidden_bias[y] << '\n';
    file << output_bias << '\n';
    file << "SETTINGS\n" << hidden_size << '\n'
        << learning_rate << '\n' << games_per_side * 2 << '\n';
    file.close();
    if (!file)
        return 2;
    cout << "Weights saved to " << WeightFileName() << endl;
    return 0;
}

int LoadWeights()
{
    ifstream file(WeightFileName());
    if (!file)
    {
        cerr << WeightFileName() << " not found!" << endl;
        return -1;
    }
    file.imbue(locale::classic());
    int epochs;
    U64 time;
    string label;

    if (!(file >> label >> hidden_size
        >> label >> epochs
        >> label >> time)
        || epochs < 0 || time < 0
        || hidden_size < 1 || hidden_size > 1024)
    {
        cerr << "Invalid weights file header." << endl;
        return -2;
    }

    // Read into temporary storage so a failed load leaves weights unchanged.
    static float new_input[INPUT_SIZE][MAX_HIDDEN];
    float new_weight[MAX_HIDDEN];
    float new_bias[MAX_HIDDEN];
    float new_output;
    for (int x = 0; x < INPUT_SIZE; x++)
        for (int y = 0; y < hidden_size; y++)
            if (!(file >> new_input[x][y]) || !std::isfinite(new_input[x][y])) return -3;
    for (int y = 0; y < hidden_size; y++)
        if (!(file >> new_weight[y]) || !std::isfinite(new_weight[y])) return -4;
    for (int y = 0; y < hidden_size; y++)
        if (!(file >> new_bias[y]) || !std::isfinite(new_bias[y])) return -5;
    if (!(file >> new_output) || !std::isfinite(new_output)) return -6;

    float new_rate = 0.002f;
    int new_games = 200;
    string marker;
    if (file >> marker)
    {
        int size;
        if (marker != "SETTINGS" || !(file >> size >> new_rate >> new_games) ||
            size != hidden_size || !std::isfinite(new_rate) || new_rate <= 0 ||
            new_games < 2 || new_games > 200 || new_games % 2)
            return -7;
        if (file >> marker)
            return -7;
    }
    if (!file.eof()) return -7;

    for (int x = 0; x < INPUT_SIZE; x++)
        for (int y = 0; y < hidden_size; y++)
            input_weight[x][y] = new_input[x][y];
    for (int y = 0; y < hidden_size; y++)
    {
        hidden_weight[y] = new_weight[y];
        hidden_bias[y] = new_bias[y];
    }
    output_bias = new_output;
    SetIndex();
    learning_rate = new_rate;
    games_per_side = new_games / 2;
    training_time = time;
    cout << "Weights loaded from " << WeightFileName() << endl;
    return epochs;
}

int GetEpFile(const int s)
{
    if (hply <= 0) return -1;
    int ep = GetHistoryTo(hply - 1);
    int from = GetHistoryFrom(hply - 1);
    if (ep < 0 || ep >= 64 || from < 0 || from >= 64) 
        return -1;
    if (board[ep] != P || color[ep] != !s) 
        return -1;
    if (abs(from - ep) != 16) 
        return -1;
    if (col[ep] > 0 && board[ep - 1] == P && color[ep - 1] == s)
        return col[ep];
    if (col[ep] < 7 && board[ep + 1] == P && color[ep + 1] == s)
        return col[ep];
    return -1;
}

