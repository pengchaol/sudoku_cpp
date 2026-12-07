// Deterministic logic test for Sudoku: compiles the EXACT generator/solver
// functions from sudoku.cpp (kept in sync) and verifies:
//   1) NewRandomPuzzle -> complete grid is a valid full sudoku
//   2) the remaining puzzle has exactly ONE solution
//   3) that unique solution equals the generated full grid
//   4) givens reach the per-difficulty target, and avg givens strictly
//      decrease easy -> medium -> hard (harder = more cells to fill in)
//   5) built-in puzzle #1 (InitPuzzle) solves uniquely
// C-style to match this environment's constraints.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GRID_SIZE 9

static int board[GRID_SIZE][GRID_SIZE];
static int initial_board[GRID_SIZE][GRID_SIZE];
static int solution[GRID_SIZE][GRID_SIZE];
static int selected_row, selected_col;
static bool is_won;
static int g_difficulty = 1;
static const int GIVENS_BY_DIFF[3] = { 45, 36, 25 };

// ---- verbatim from sudoku_v5.cpp ----
static void Shuffle(int *a, int n) {
    for (int i = n - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int t = a[i]; a[i] = a[j]; a[j] = t;
    }
}

static bool CellUsed(const int g[GRID_SIZE][GRID_SIZE], int r, int c, int v) {
    for (int i = 0; i < GRID_SIZE; i++)
        if (g[r][i] == v || g[i][c] == v) return true;
    int br = (r / 3) * 3, bc = (c / 3) * 3;
    for (int i = br; i < br + 3; i++)
        for (int j = bc; j < bc + 3; j++)
            if (g[i][j] == v) return true;
    return false;
}

static void CountSolutions(int g[GRID_SIZE][GRID_SIZE], int &count, int limit) {
    if (count >= limit) return;
    int r = -1, c = -1;
    for (int i = 0; i < GRID_SIZE && r < 0; i++)
        for (int j = 0; j < GRID_SIZE && r < 0; j++)
            if (g[i][j] == 0) { r = i; c = j; }
    if (r < 0) { count++; return; }
    int ord[GRID_SIZE] = {1,2,3,4,5,6,7,8,9};
    Shuffle(ord, GRID_SIZE);
    for (int k = 0; k < GRID_SIZE; k++) {
        int v = ord[k];
        if (!CellUsed(g, r, c, v)) {
            g[r][c] = v;
            CountSolutions(g, count, limit);
            if (count >= limit) return;   // keep the completed grid intact in g
            g[r][c] = 0;
        }
    }
}

static void NewRandomPuzzle() {
    int full[GRID_SIZE][GRID_SIZE];
    memset(full, 0, sizeof(full));
    int cnt = 0;
    CountSolutions(full, cnt, 1);
    memcpy(solution, full, sizeof(solution));

    int puzzle[GRID_SIZE][GRID_SIZE];
    memcpy(puzzle, full, sizeof(full));

    int order[81];
    for (int i = 0; i < 81; i++) order[i] = i;
    Shuffle(order, 81);

    int removed = 0;
    const int TARGET_REMOVED = 81 - GIVENS_BY_DIFF[g_difficulty];
    for (int i = 0; i < 81 && removed < TARGET_REMOVED; i++) {
        int idx = order[i], r = idx / 9, c = idx % 9;
        int saved = puzzle[r][c];
        puzzle[r][c] = 0;
        int test[GRID_SIZE][GRID_SIZE];
        memcpy(test, puzzle, sizeof(test));
        int cnt2 = 0;
        CountSolutions(test, cnt2, 2);
        if (cnt2 == 1) removed++;
        else puzzle[r][c] = saved;   // removal would break uniqueness
    }

    memcpy(board, puzzle, sizeof(board));
    memcpy(initial_board, puzzle, sizeof(initial_board));
    selected_row = selected_col = -1;
    is_won = false;
}
// ---- end verbatim ----

static bool IsValidFull(const int g[GRID_SIZE][GRID_SIZE]) {
    for (int i = 0; i < GRID_SIZE; i++) {
        int rs[10] = {0}, cs[10] = {0};
        for (int j = 0; j < GRID_SIZE; j++) {
            if (g[i][j] < 1 || g[i][j] > 9) return false;
            if (rs[g[i][j]]++) return false;
            if (cs[g[j][i]]++) return false;
        }
    }
    for (int bi = 0; bi < 3; bi++)
        for (int bj = 0; bj < 3; bj++) {
            int bs[10] = {0};
            for (int i = bi * 3; i < bi * 3 + 3; i++)
                for (int j = bj * 3; j < bj * 3 + 3; j++)
                    if (bs[g[i][j]]++) return false;
        }
    return true;
}

static int CountGivens(const int g[GRID_SIZE][GRID_SIZE]) {
    int n = 0;
    for (int i = 0; i < GRID_SIZE; i++)
        for (int j = 0; j < GRID_SIZE; j++)
            if (g[i][j] != 0) n++;
    return n;
}

int main() {
    srand(12345);
    int fails = 0;
    const int TRIALS = 3;
    const char *DN[3] = { "easy  ", "medium", "hard  " };
    long sum_givens[3] = { 0, 0, 0 };
    for (int d = 0; d < 3; d++) {
        g_difficulty = d;
        for (int trial = 0; trial < TRIALS; trial++) {
            NewRandomPuzzle();
            // 1) solution must be a valid full grid
            bool valid = IsValidFull(solution);
            // 2) the board (puzzle) must have exactly one solution (count with limit 2)
            int count_test[GRID_SIZE][GRID_SIZE];
            memcpy(count_test, board, sizeof(count_test));
            int cnt = 0;
            CountSolutions(count_test, cnt, 2);
            // 3) solve with limit 1 -> the unique solution grid; must equal full grid
            int solve_test[GRID_SIZE][GRID_SIZE];
            memcpy(solve_test, board, sizeof(solve_test));
            int cnt3 = 0;
            CountSolutions(solve_test, cnt3, 1);
            bool match = (cnt3 == 1) && (memcmp(solve_test, solution, sizeof(solution)) == 0);
            int givens = CountGivens(board);
            sum_givens[d] += givens;
            // 4) givens must reach the target (81 - target removals); it can only
            //    exceed the target if some removals would break uniqueness.
            bool ok = valid && cnt == 1 && match && givens >= GIVENS_BY_DIFF[d];
            printf("%s trial %d: valid_full=%d unique_solution=%d (cnt=%d) solution_matches=%d givens=%d (target %d) %s\n",
                   DN[d], trial + 1, valid, cnt == 1, cnt, match, givens, GIVENS_BY_DIFF[d], ok ? "PASS" : "FAIL");
            if (!ok) fails++;
        }
    }
    // Harder difficulty must mean more cells to fill in:
    // average givens must strictly decrease easy -> medium -> hard.
    bool order_ok = (sum_givens[0] > sum_givens[1]) && (sum_givens[1] > sum_givens[2]);
    printf("avg givens: easy=%ld medium=%ld hard=%ld %s\n",
           sum_givens[0] / TRIALS, sum_givens[1] / TRIALS, sum_givens[2] / TRIALS,
           order_ok ? "PASS" : "FAIL");
    if (!order_ok) fails++;

    // Built-in puzzle #1 must also solve uniquely (InitPuzzle path)
    static const int p1[GRID_SIZE][GRID_SIZE] = {
        {5, 3, 0, 0, 7, 0, 0, 0, 0},
        {6, 0, 0, 1, 9, 5, 0, 0, 0},
        {0, 9, 8, 0, 0, 0, 0, 6, 0},
        {8, 0, 0, 0, 6, 0, 0, 0, 3},
        {4, 0, 0, 8, 0, 3, 0, 0, 1},
        {7, 0, 0, 0, 2, 0, 0, 0, 6},
        {0, 6, 0, 0, 0, 0, 2, 8, 0},
        {0, 0, 0, 4, 1, 9, 0, 0, 5},
        {0, 0, 0, 0, 8, 0, 0, 7, 9}};
    int c2[GRID_SIZE][GRID_SIZE];
    memcpy(c2, p1, sizeof(c2));
    int cntc = 0;
    CountSolutions(c2, cntc, 2);
    int s2[GRID_SIZE][GRID_SIZE];
    memcpy(s2, p1, sizeof(s2));
    int cnts = 0;
    CountSolutions(s2, cnts, 1);
    bool b1ok = (cntc == 1) && (cnts == 1) && IsValidFull(s2);
    printf("builtin puzzle #1: unique_solution=%d (cnt=%d) valid_full=%d %s\n",
           cntc == 1, cntc, IsValidFull(s2), b1ok ? "PASS" : "FAIL");
    if (!b1ok) fails++;

    printf(fails ? "LOGIC TEST FAILED (%d)\n" : "ALL LOGIC TESTS PASSED\n", fails);
    return fails ? 1 : 0;
}
