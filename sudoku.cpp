// Sudoku Pro - Win32 GDI  (v5)
//  - Random puzzle generation (unique solution guaranteed by a counting solver)
//  - "Show Solution" toggle (green digits in empty cells, red for wrong entries)
//  - Options drop-down menu on the title bar
//  - Uniform grid lines: cells + lines are written pixel-by-pixel into a
//    32-bit DIB section, so thickness is exact (1px thin / 3px thick) and
//    independent of GDI rect/pen rasterization quirks
//  - Sharp text on HD / high-DPI screens: Per-Monitor V2 DPI awareness,
//    DPI-scaled layout, ClearType Segoe UI fonts
//
// Controls:
//   Mouse:  click a cell, then a 1-9 button (or the red CLEAR button).
//   Keys:   arrows move the selection, 1-9 (top row or numpad) fill a cell,
//           Backspace/Delete/0 clear, R = new random puzzle, Esc = reset.
#include <windows.h>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>

#define CELL_SIZE 50
#define GRID_SIZE 9
#define MARGIN    20
#define GRID_PX   (CELL_SIZE * GRID_SIZE)   // 450
#define TITLE_H   20                        // title band above the grid ("SUDOKU PRO")
#define GRID_TOP  (MARGIN + TITLE_H)        // Y origin of the grid
#define BTN_H     45
#define BTN_Y     (GRID_TOP + GRID_PX + 18) // top of number-button row
#define CLEAR_Y   (BTN_Y + BTN_H + 8)
#define CLIENT_W  (MARGIN + GRID_PX + MARGIN)
#define CLIENT_H  (CLEAR_Y + BTN_H + 12)

#define ID_NEW_RANDOM 1001
#define ID_SHOW_SOL   1002
#define ID_RESET      1003
#define ID_QUIT       1004
#define ID_INFO_ABOUT 1005
#define ID_DIFF_EASY  1006
#define ID_DIFF_MED   1007
#define ID_DIFF_HARD  1008

// This MinGW build lacks MF_IS_CHECKED (MS value 0x800; its MFS_CHECKED
// alias wrongly maps to MF_CHECKED=0x8, which would not set the checkmark).
#ifndef MF_IS_CHECKED
#define MF_IS_CHECKED 0x800
#endif

// Palette (high contrast so every digit is always visible)
#define COL_BG        RGB( 24,  34,  47)
#define COL_CELL      RGB( 40,  58,  78)
#define COL_CELL_SEL  RGB( 72,  94, 120)
#define COL_GIVE      RGB(  0, 200, 255)   // pre-filled numbers (cyan)
#define COL_USER      RGB(255, 255, 255)   // player numbers (white)
#define COL_BTN       RGB( 66, 133, 244)
#define COL_BTN_TXT   RGB(255, 255, 255)
#define COL_CLEAR     RGB(229,  57,  53)
#define COL_LINE      RGB(150, 160, 172)
#define COL_LINE_SEL  RGB(255,  80,  80)
#define COL_TITLE     RGB(  0, 200, 255)
#define COL_HINT      RGB(182, 192, 204)
#define COL_WIN       RGB( 46, 204, 113)   // win banner + solution digits
#define COL_WRONG     RGB(231,  76,  60)   // wrong entry while solution shown

#ifndef CLEARTYPE_NATURAL
#define CLEARTYPE_NATURAL 5
#endif

static int board[GRID_SIZE][GRID_SIZE];
static int initial_board[GRID_SIZE][GRID_SIZE];
static int solution[GRID_SIZE][GRID_SIZE];
static int selected_row = -1;
static int selected_col = -1;
static bool is_won = false;
static bool show_solution = false;
static int g_dpi = 96;    // current monitor DPI of the window
static int g_difficulty = 1;   // 0=Easy 1=Medium 2=Hard
static const int GIVENS_BY_DIFF[3] = { 45, 36, 25 };  // target givens per level
static const char* DIFF_NAMES[3] = { "EASY", "MEDIUM", "HARD" };

// ---------------- DPI awareness (sharp text on HD/high-DPI screens) --------
// Per-Monitor V2 awareness makes Windows hand us the true pixel grid of the
// monitor instead of bitmap-scaling the whole window (which is what makes
// text look blurry on HD displays). APIs are loaded dynamically so the
// binary still runs on older Windows with the legacy system-DPI fallback.
#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
typedef HANDLE DPI_AWARENESS_CONTEXT;
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((DPI_AWARENESS_CONTEXT)-4)
#endif

static void EnableDpiAwareness() {
    HMODULE shcore = LoadLibraryA("shcore.dll");
    if (shcore) {
        typedef BOOL (WINAPI *SetCtx_t)(DPI_AWARENESS_CONTEXT);
        SetCtx_t f = (SetCtx_t)GetProcAddress(shcore, "SetProcessDpiAwarenessContext");
        if (f && f(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) return;
    }
    typedef BOOL (WINAPI *SetAware_t)(void);
    SetAware_t f2 = (SetAware_t)GetProcAddress(GetModuleHandleA("user32.dll"),
                                               "SetProcessDPIAware");
    if (f2) f2();
}

static int GetWindowDpi(HWND hwnd) {
    typedef UINT (WINAPI *GetDpiForWindow_t)(HWND);
    GetDpiForWindow_t f = (GetDpiForWindow_t)GetProcAddress(
        GetModuleHandleA("user32.dll"), "GetDpiForWindow");
    if (f) return (int)f(hwnd);
    HDC dc = GetDC(hwnd);
    UINT d = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(hwnd, dc);
    return (int)d;
}

// Built-in fallback puzzles (used at startup before any random puzzle).
static int puzzles[3][GRID_SIZE][GRID_SIZE] = {
    {
        {5, 3, 0, 0, 7, 0, 0, 0, 0},
        {6, 0, 0, 1, 9, 5, 0, 0, 0},
        {0, 9, 8, 0, 0, 0, 0, 6, 0},
        {8, 0, 0, 0, 6, 0, 0, 0, 3},
        {4, 0, 0, 8, 0, 3, 0, 0, 1},
        {7, 0, 0, 0, 2, 0, 0, 0, 6},
        {0, 6, 0, 0, 0, 0, 2, 8, 0},
        {0, 0, 0, 4, 1, 9, 0, 0, 5},
        {0, 0, 0, 0, 8, 0, 0, 7, 9}
    },
    {
        {0, 0, 0, 2, 6, 0, 7, 0, 1},
        {6, 8, 0, 0, 7, 0, 0, 9, 0},
        {1, 9, 0, 0, 0, 4, 5, 0, 0},
        {8, 2, 0, 1, 0, 0, 0, 4, 0},
        {0, 0, 4, 6, 0, 2, 0, 0, 0},
        {0, 5, 0, 0, 0, 3, 0, 2, 8},
        {0, 0, 9, 3, 0, 0, 0, 7, 4},
        {0, 4, 0, 0, 5, 0, 0, 3, 6},
        {7, 0, 3, 0, 1, 8, 0, 0, 0}
    },
    {
        {0, 2, 0, 6, 0, 8, 0, 0, 0},
        {5, 8, 0, 0, 0, 9, 7, 0, 0},
        {0, 0, 0, 0, 4, 0, 0, 0, 0},
        {3, 7, 0, 0, 0, 0, 5, 0, 0},
        {6, 0, 0, 0, 0, 0, 0, 0, 8},
        {0, 0, 8, 5, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0}
    }
};

// ---------------- puzzle generation / solving ----------------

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

// Backtracking solution counter (stops at `limit`). Mutates g in place;
// when a solution is found, g holds a (randomized) completed grid.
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

static void InitPuzzle(int level) {
    for (int i = 0; i < GRID_SIZE; i++)
        for (int j = 0; j < GRID_SIZE; j++)
            board[i][j] = initial_board[i][j] = puzzles[level % 3][i][j];
    // Solve the built-in grid to know its unique solution.
    memcpy(solution, initial_board, sizeof(solution));
    int cnt = 0;
    CountSolutions(solution, cnt, 1);
    selected_row = selected_col = -1;
    is_won = false;
}

// Generate a fresh random puzzle with exactly one solution:
// 1) solve an empty grid with randomized candidates -> random full grid,
// 2) remove cells one by one (random order), keeping a cell only while the
//    remaining puzzle still has a unique solution.
//    Target givens follow g_difficulty (Easy 45 / Medium 36 / Hard 25):
//    the harder the level, the more cells the player must fill in.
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

static void ResetPuzzle() {
    memcpy(board, initial_board, sizeof(initial_board));
    selected_row = selected_col = -1;
    is_won = false;
}

static void CheckWin() {
    is_won = true;
    for (int i = 0; i < GRID_SIZE; i++)
        for (int j = 0; j < GRID_SIZE; j++)
            if (board[i][j] == 0) { is_won = false; return; }
}

// ---------------- text helpers (explicit ClearType fonts) ------------------

static void PutTextL(HDC hdc, HFONT hf, int x, int y,
                     const std::string &s, COLORREF color) {
    HGDIOBJ old = SelectObject(hdc, hf);
    SetTextColor(hdc, color);
    SetBkMode(hdc, TRANSPARENT);
    TextOutA(hdc, x, y, s.c_str(), (int)s.size());
    SelectObject(hdc, old);
}

static void PutTextCenter(HDC hdc, HFONT hf, const RECT &rc,
                          const std::string &s, COLORREF color) {
    HGDIOBJ old = SelectObject(hdc, hf);
    SIZE sz; GetTextExtentPoint32A(hdc, s.c_str(), (int)s.size(), &sz);
    int x = rc.left + ((rc.right - rc.left) - sz.cx) / 2;
    int y = rc.top  + ((rc.bottom - rc.top)  - sz.cy) / 2;
    SetTextColor(hdc, color);
    SetBkMode(hdc, TRANSPARENT);
    TextOutA(hdc, x, y, s.c_str(), (int)s.size());
    SelectObject(hdc, old);
}

static void PutTextR(HDC hdc, HFONT hf, int x, int y,
                     const std::string &s, COLORREF color) {
    HGDIOBJ old = SelectObject(hdc, hf);
    SIZE sz; GetTextExtentPoint32A(hdc, s.c_str(), (int)s.size(), &sz);
    SetTextColor(hdc, color);
    SetBkMode(hdc, TRANSPARENT);
    TextOutA(hdc, x - sz.cx, y, s.c_str(), (int)s.size());
    SelectObject(hdc, old);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_ERASEBKGND:
        // Whole client area is repainted (double-buffered) in WM_PAINT.
        return 1;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_NEW_RANDOM:
            NewRandomPuzzle();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case ID_SHOW_SOL: {
            show_solution = !show_solution;
            HMENU m = GetMenu(hwnd);
            CheckMenuItem(m, ID_SHOW_SOL,
                          show_solution ? MF_CHECKED : MF_UNCHECKED);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        case ID_RESET:
            ResetPuzzle();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case ID_DIFF_EASY:
        case ID_DIFF_MED:
        case ID_DIFF_HARD: {
            g_difficulty = LOWORD(wParam) - ID_DIFF_EASY;
            HMENU bar = GetMenu(hwnd);
            HMENU opt = bar ? GetSubMenu(bar, 0) : NULL;
            HMENU dif = opt ? GetSubMenu(opt, 0) : NULL;
            if (dif) {
                CheckMenuItem(dif, ID_DIFF_EASY, MF_IS_CHECKED);
                CheckMenuItem(dif, ID_DIFF_MED,  MF_IS_CHECKED);
                CheckMenuItem(dif, ID_DIFF_HARD, MF_IS_CHECKED);
                CheckMenuItem(dif, ID_DIFF_EASY + g_difficulty, MF_UNCHECKED);
            }
            NewRandomPuzzle();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        case ID_INFO_ABOUT:
            MessageBoxA(hwnd,
                "Sudoku Pro\n\n"
                "Author: Pengchao L\n"
                "Repo:   https://github.com/pengchaol/sudoku_cpp",
                "Sudoku Pro - Info", MB_OK | MB_ICONINFORMATION);
            return 0;
        case ID_QUIT:
            DestroyWindow(hwnd);
            return 0;
        }
        return 0;

    case WM_LBUTTONDOWN: {
        // Convert physical client pixels back to 96-dpi logical units.
        int x = MulDiv(LOWORD(lParam), 96, g_dpi);
        int y = MulDiv(HIWORD(lParam), 96, g_dpi);

        // Grid: select a cell
        if (x >= MARGIN && x < MARGIN + GRID_PX && y >= GRID_TOP && y < GRID_TOP + GRID_PX) {
            int c = (x - MARGIN) / CELL_SIZE;
            int r = (y - GRID_TOP) / CELL_SIZE;
            if (c >= 0 && c < GRID_SIZE && r >= 0 && r < GRID_SIZE) {
                selected_col = c;
                selected_row = r;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        // Number buttons 1-9
        if (y >= BTN_Y && y < BTN_Y + BTN_H && x >= MARGIN && x < MARGIN + GRID_PX) {
            int c = (x - MARGIN) / CELL_SIZE;
            if (c >= 0 && c < GRID_SIZE &&
                selected_row >= 0 && selected_col >= 0 &&
                initial_board[selected_row][selected_col] == 0) {
                board[selected_row][selected_col] = c + 1;
                CheckWin();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        // Clear button
        if (y >= CLEAR_Y && y < CLEAR_Y + BTN_H && x >= MARGIN && x < MARGIN + CELL_SIZE) {
            if (selected_row >= 0 && selected_col >= 0 &&
                initial_board[selected_row][selected_col] == 0) {
                board[selected_row][selected_col] = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        // Clicked empty space: deselect
        selected_row = -1;
        selected_col = -1;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_KEYDOWN: {
        int val = 0;
        if (wParam >= '1' && wParam <= '9')
            val = (int)wParam - '0';
        else if (wParam >= VK_NUMPAD1 && wParam <= VK_NUMPAD9)
            val = (int)wParam - VK_NUMPAD1 + 1;

        if (val != 0) {
            if (selected_row >= 0 && selected_col >= 0 &&
                initial_board[selected_row][selected_col] == 0) {
                board[selected_row][selected_col] = val;
                CheckWin();
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        else if (wParam == VK_BACK || wParam == VK_DELETE || wParam == '0' || wParam == VK_NUMPAD0) {
            if (selected_row >= 0 && selected_col >= 0 &&
                initial_board[selected_row][selected_col] == 0) {
                board[selected_row][selected_col] = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        else if (wParam == VK_UP)    { if (selected_row > 0)          selected_row--; InvalidateRect(hwnd, NULL, FALSE); }
        else if (wParam == VK_DOWN)  { if (selected_row < GRID_SIZE-1) selected_row++; InvalidateRect(hwnd, NULL, FALSE); }
        else if (wParam == VK_LEFT)  { if (selected_col > 0)          selected_col--; InvalidateRect(hwnd, NULL, FALSE); }
        else if (wParam == VK_RIGHT) { if (selected_col < GRID_SIZE-1) selected_col++; InvalidateRect(hwnd, NULL, FALSE); }
        else if (wParam == 'R')      { NewRandomPuzzle(); InvalidateRect(hwnd, NULL, FALSE); }
        else if (wParam == VK_ESCAPE){ ResetPuzzle(); InvalidateRect(hwnd, NULL, FALSE); }
        return 0;
    }

    case WM_DPICHANGED: {
        // The window moved to a monitor with a different DPI: keep the client
        // area at CLIENT_W x CLIENT_H logical pixels (scaled), then let
        // WM_PAINT redraw everything at the new scale. Trust the DC's DPI
        // (the same value WM_PAINT uses) over the message's value.
        HDC dc0 = GetDC(hwnd);
        int dpi = GetDeviceCaps(dc0, LOGPIXELSY);
        ReleaseDC(hwnd, dc0);
        if (dpi <= 0) dpi = HIWORD(wParam) > 0 ? (int)HIWORD(wParam) : 96;
        g_dpi = dpi;
        RECT *prc = (RECT*)lParam;
        int tw = MulDiv(CLIENT_W, dpi, 96), th = MulDiv(CLIENT_H, dpi, 96);
        RECT wr0, cr0;
        GetWindowRect(hwnd, &wr0);
        GetClientRect(hwnd, &cr0);
        prc->right  = prc->left  + (wr0.right  - wr0.left) + (tw - cr0.right);
        prc->bottom = prc->top   + (wr0.bottom - wr0.top)  + (th - cr0.bottom);
        SetWindowPos(hwnd, NULL, prc->left, prc->top,
                     prc->right - prc->left, prc->bottom - prc->top, SWP_NOZORDER);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_SIZE:
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        int W = rc.right, H = rc.bottom;

        // This window's monitor DPI; scale all 96-dpi logical lengths to it.
        int dpi = GetDeviceCaps(hdc, LOGPIXELSY);
        if (dpi <= 0) dpi = 96;
        g_dpi = dpi;
        auto S = [dpi](int v) { return MulDiv(v, dpi, 96); };

        // ---- Double buffer as a 32-bit DIB section.
        // Cells, grid lines and the selection frame are written pixel by
        // pixel into the DIB (exact 1px/3px thickness, no GDI quirks);
        // background, buttons and text use normal GDI.
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = W;
        bi.bmiHeader.biHeight = -H;          // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        uint32_t *bits = NULL;
        HBITMAP bmp = CreateDIBSection(hdc, &bi, DIB_RGB_COLORS,
                                       (void**)&bits, NULL, 0);
        HDC mem = CreateCompatibleDC(hdc);
        HGDIOBJ oldBmp = SelectObject(mem, bmp);

        struct Buf { uint32_t *p; int w, h; };
        Buf B = { bits, W, H };
        auto BGRA = [](COLORREF c) -> uint32_t {
            // 32bpp BI_RGB: byte0=B, byte1=G, byte2=R, byte3 unused (0xFF).
            return 0xFF000000u |
                   (uint32_t(GetRValue(c)) << 16) |
                   (uint32_t(GetGValue(c)) << 8)  |
                   uint32_t(GetBValue(c));
        };
        // Fill [x0,x1) x [y0,y1) in the pixel buffer (clipped to the image).
        auto BufRect = [&](int x0, int y0, int x1, int y1, COLORREF c) {
            if (x1 <= x0 || y1 <= y0) return;
            uint32_t col = BGRA(c);
            int xs = x0 < 0 ? 0 : x0, xe = x1 > W ? W : x1;
            int ys = y0 < 0 ? 0 : y0, ye = y1 > H ? H : y1;
            for (int y = ys; y < ye; y++)
                for (int x = xs; x < xe; x++)
                    B.p[(size_t)y * W + x] = col;
        };

        // GDI objects, created once per frame.
        HBRUSH hbg      = CreateSolidBrush(COL_BG);
        HBRUSH hbtn     = CreateSolidBrush(COL_BTN);
        HBRUSH hclear   = CreateSolidBrush(COL_CLEAR);

        // Background
        FillRect(mem, &rc, hbg);

        int M  = S(MARGIN), GT = S(GRID_TOP);
        int CS = S(CELL_SIZE), GP = S(GRID_PX);
        int w1 = S(1), w3 = S(3);   // thin / thick line widths in px

        // ---- Grid: flat cell fill, then pixel-exact line bars ----
        BufRect(M, GT, M + GP, GT + GP, COL_CELL);

        // Outer thick frame: a clean, symmetric 3px border spanning the full
        // line extent (x = M-1 .. M+GP+1, y = GT-1 .. GT+GP+1) so all four
        // corners close as 3x3 squares with no step and identical thickness
        // on every side.
        BufRect(M - 1, GT - 1, M + GP + 2, GT + 2, COL_LINE);              // top
        BufRect(M - 1, GT + GP - 1, M + GP + 2, GT + GP + 2, COL_LINE);    // bottom
        BufRect(M - 1, GT - 1, M + 2, GT + GP + 2, COL_LINE);              // left
        BufRect(M + GP - 1, GT - 1, M + GP + 2, GT + GP + 2, COL_LINE);    // right

        // Thin lines on every interior cell boundary
        for (int i = 1; i < 9; i++) {
            int x = M + i * CS;
            BufRect(x, GT, x + w1, GT + GP, COL_LINE);    // vertical
            int y = GT + i * CS;
            BufRect(M, y, M + GP, y + w1, COL_LINE);      // horizontal
        }
        // Thick lines on the interior 3x3 block borders (i=3,6), centered on the boundary
        for (int i = 3; i < 9; i += 3) {
            int x = M + i * CS;
            int h = w3 / 2;
            BufRect(x - h, GT, x + w3 - h, GT + GP, COL_LINE);   // vertical
            int y = GT + i * CS;
            BufRect(M, y - h, M + GP, y + w3 - h, COL_LINE);     // horizontal
        }

        // Selected cell + 3px red frame
        if (selected_row >= 0 && selected_col >= 0) {
            int x0 = M + selected_col * CS, y0 = GT + selected_row * CS;
            int x1 = x0 + CS, y1 = y0 + CS;
            BufRect(x0, y0, x1, y1, COL_CELL_SEL);
            int h = w3 / 2;
            BufRect(x0 - h, y0 - h, x1 + h, y0 + w3 - h, COL_LINE_SEL);       // top
            BufRect(x0 - h, y1 - w3 + h, x1 + h, y1 + h, COL_LINE_SEL);       // bottom
            BufRect(x0 - h, y0 + w3 - h, x0 + w3 - h, y1 - w3 + h, COL_LINE_SEL); // left
            BufRect(x1 - w3 + h, y0 + w3 - h, x1 + h, y1 - w3 + h, COL_LINE_SEL); // right
        }

        // ---- Sharp text: ClearType + Segoe UI, sizes scale with DPI ----
        {
            typedef void (WINAPI *STRI_t)(HDC, int);
            STRI_t stri = (STRI_t)GetProcAddress(GetModuleHandleA("gdi32.dll"),
                                                 "SetTextRenderingIntent");
            if (stri) stri(mem, CLEARTYPE_NATURAL);
        }
        HFONT hfDigit = CreateFontA(-S(26), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, VARIABLE_PITCH | FF_SWISS, "Segoe UI");
        HFONT hfBtn   = CreateFontA(-S(15), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, VARIABLE_PITCH | FF_SWISS, "Segoe UI");
        HFONT hfTitle = CreateFontA(-S(15), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, VARIABLE_PITCH | FF_SWISS, "Segoe UI");
        HFONT hfHint  = CreateFontA(-S(10), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, VARIABLE_PITCH | FF_SWISS, "Segoe UI");
        HFONT hfWin   = CreateFontA(-S(34), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, VARIABLE_PITCH | FF_SWISS, "Segoe UI");

        // Digits
        for (int i = 0; i < GRID_SIZE; i++) {
            for (int j = 0; j < GRID_SIZE; j++) {
                int x = M + j * CS, y = GT + i * CS;
                RECT cr = { x, y, x + CS, y + CS };
                if (board[i][j] != 0) {
                    COLORREF tc;
                    if (initial_board[i][j] != 0)
                        tc = COL_GIVE;                       // given
                    else if (show_solution && board[i][j] != solution[i][j])
                        tc = COL_WRONG;                       // wrong entry
                    else
                        tc = COL_USER;                        // correct entry
                    PutTextCenter(mem, hfDigit, cr, std::to_string(board[i][j]), tc);
                }
                else if (show_solution && solution[i][j] != 0) {
                    // Show-solution hint in empty cells
                    PutTextCenter(mem, hfDigit, cr, std::to_string(solution[i][j]), COL_WIN);
                }
            }
        }

        // Number buttons
        int BY = S(BTN_Y), BH = S(BTN_H);
        for (int i = 0; i < GRID_SIZE; i++) {
            RECT br = { M + i * CS, BY, M + (i + 1) * CS, BY + BH };
            FillRect(mem, &br, hbtn);
            PutTextCenter(mem, hfBtn, br, std::to_string(i + 1), COL_BTN_TXT);
        }

        // Clear button
        {
            RECT cr = { M, S(CLEAR_Y), M + CS, S(CLEAR_Y) + BH };
            FillRect(mem, &cr, hclear);
            PutTextCenter(mem, hfBtn, cr, "CLEAR", COL_BTN_TXT);
        }

        PutTextL(mem, hfTitle, M, S(3), "SUDOKU PRO", COL_TITLE);
        PutTextR(mem, hfTitle, M + GP, S(3), DIFF_NAMES[g_difficulty], COL_HINT);
        PutTextL(mem, hfHint, M, GT + GP + S(3),
                 "Click a cell, then a button (or 1-9).  Backspace clears.  R=new, Esc=reset.",
                 COL_HINT);
        if (is_won) {
            RECT wr2 = { M, GT + GP / 2 - S(24), M + GP, GT + GP / 2 + S(24) };
            PutTextCenter(mem, hfWin, wr2, "YOU WIN!", COL_WIN);
        }

        // Blit the finished frame to the window.
        BitBlt(hdc, 0, 0, W, H, mem, 0, 0, SRCCOPY);

        // Release GDI objects.
        DeleteObject(hfDigit); DeleteObject(hfBtn); DeleteObject(hfTitle);
        DeleteObject(hfHint); DeleteObject(hfWin);
        DeleteObject(hbg); DeleteObject(hbtn); DeleteObject(hclear);
        SelectObject(mem, oldBmp);
        DeleteObject(bmp);
        DeleteDC(mem);

        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    EnableDpiAwareness();   // must happen before any window is created
    srand((unsigned)(GetTickCount() + GetCurrentProcessId()));
    InitPuzzle(0);
    const char CLASS_NAME[] = "SudokuWindowClass";

    WNDCLASS wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); // WM_ERASEBKGND is handled
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClass(&wc);

    // Options and Info drop-down menus on the title bar
    HMENU hMenu = CreateMenu();
    HMENU hOpt  = CreatePopupMenu();
    HMENU hDiff = CreatePopupMenu();
    AppendMenuA(hDiff, MF_STRING | (g_difficulty == 0 ? MF_CHECKED : 0), ID_DIFF_EASY, "Easy");
    AppendMenuA(hDiff, MF_STRING | (g_difficulty == 1 ? MF_CHECKED : 0), ID_DIFF_MED,  "Medium");
    AppendMenuA(hDiff, MF_STRING | (g_difficulty == 2 ? MF_CHECKED : 0), ID_DIFF_HARD, "Hard");
    AppendMenuA(hOpt, MF_POPUP, (UINT_PTR)hDiff, "Difficulty");
    AppendMenuA(hOpt, MF_SEPARATOR, 0, NULL);
    AppendMenuA(hOpt, MF_STRING,    ID_NEW_RANDOM, "New Random Puzzle\tR");
    AppendMenuA(hOpt, MF_STRING,    ID_SHOW_SOL,   "Show Solution");
    AppendMenuA(hOpt, MF_SEPARATOR, 0, NULL);
    AppendMenuA(hOpt, MF_STRING,    ID_RESET,      "Reset Current Puzzle\tEsc");
    AppendMenuA(hOpt, MF_SEPARATOR, 0, NULL);
    AppendMenuA(hOpt, MF_STRING,    ID_QUIT,       "Quit");
    AppendMenuA(hMenu, MF_POPUP, (UINT_PTR)hOpt, "Options");
    HMENU hInfo = CreatePopupMenu();
    AppendMenuA(hInfo, MF_STRING, ID_INFO_ABOUT, "About");
    AppendMenuA(hMenu, MF_POPUP, (UINT_PTR)hInfo, "Info");

    // Create the window, then size it for the monitor it actually landed on,
    // so the client area is always CLIENT_W x CLIENT_H logical pixels.
    RECT wr = { 0, 0, CLIENT_W, CLIENT_H };
    AdjustWindowRectEx(&wr, WS_OVERLAPPEDWINDOW, TRUE, 0);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;

    HWND hwnd = CreateWindowEx(0, CLASS_NAME, "Sudoku Pro", WS_OVERLAPPEDWINDOW,
                               CW_USEDEFAULT, CW_USEDEFAULT, winW, winH,
                               NULL, NULL, hInstance, NULL);
    if (!hwnd) return 0;
    SetMenu(hwnd, hMenu);

    // Use the same DPI value that WM_PAINT will use for its scaling, and
    // force the client area to be exactly CLIENT_W x CLIENT_H (scaled)
    // regardless of how large the window manager makes the decorations.
    HDC dc0 = GetDC(hwnd);
    int dpi0 = GetDeviceCaps(dc0, LOGPIXELSY);
    ReleaseDC(hwnd, dc0);
    if (dpi0 <= 0) dpi0 = 96;
    g_dpi = dpi0;
    int tw = MulDiv(CLIENT_W, g_dpi, 96), th = MulDiv(CLIENT_H, g_dpi, 96);
    for (int iter = 0; iter < 3; iter++) {
        RECT wr0, cr0;
        GetWindowRect(hwnd, &wr0);
        GetClientRect(hwnd, &cr0);
        int nw = (wr0.right - wr0.left) + (tw - cr0.right);
        int nh = (wr0.bottom - wr0.top) + (th - cr0.bottom);
        if (nw == wr0.right - wr0.left && nh == wr0.bottom - wr0.top) break;
        SetWindowPos(hwnd, NULL, 0, 0, nw, nh, SWP_NOMOVE | SWP_NOZORDER);
    }

    ShowWindow(hwnd, nCmdShow);
    // Decorations can settle differently once the window is visible; re-fit.
    for (int iter = 0; iter < 2; iter++) {
        RECT wr0, cr0;
        GetWindowRect(hwnd, &wr0);
        GetClientRect(hwnd, &cr0);
        int nw = (wr0.right - wr0.left) + (tw - cr0.right);
        int nh = (wr0.bottom - wr0.top) + (th - cr0.bottom);
        if (nw == wr0.right - wr0.left && nh == wr0.bottom - wr0.top) break;
        SetWindowPos(hwnd, NULL, 0, 0, nw, nh, SWP_NOMOVE | SWP_NOZORDER);
    }
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
