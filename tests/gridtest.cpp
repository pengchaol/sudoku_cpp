// Offscreen render of v5's exact grid + text code. Verifies:
//  1) uniform grid lines (1px thin / 3px thick, pixel-exact)
//  2) ClearType antialiased Segoe UI text (multiple intermediate shades)
// Renders into a 490x618 32-bit DIB and dumps PPM (gridtest.ppm).
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#define CELL_SIZE 50
#define GRID_SIZE 9
#define MARGIN    20
#define GRID_PX   (CELL_SIZE * GRID_SIZE)
#define TITLE_H   20
#define GRID_TOP  (MARGIN + TITLE_H)
#define BTN_H     45
#define BTN_Y     (GRID_TOP + GRID_PX + 18)
#define CLEAR_Y   (BTN_Y + BTN_H + 8)
#define CLIENT_W  (MARGIN + GRID_PX + MARGIN)
#define CLIENT_H  (CLEAR_Y + BTN_H + 12)

#define COL_BG     RGB( 24, 34, 47)
#define COL_CELL   RGB( 40, 58, 78)
#define COL_GIVE   RGB(  0,200,255)
#define COL_BTN    RGB( 66,133,244)
#define COL_BTNTXT RGB(255,255,255)
#define COL_CLEAR  RGB(229, 57, 53)
#define COL_LINE   RGB(150,160,172)
#define COL_TITLE  RGB(  0,200,255)
#define COL_HINT   RGB(182,192,204)

#ifndef CLEARTYPE_NATURAL
#define CLEARTYPE_NATURAL 5
#endif

static const int puzzle0[9][9] = {
    {5,3,0,0,7,0,0,0,0},{6,0,0,1,9,5,0,0,0},{0,9,8,0,0,0,0,6,0},
    {8,0,0,0,6,0,0,0,3},{4,0,0,8,0,3,0,0,1},{7,0,0,0,2,0,0,0,6},
    {0,6,0,0,0,0,2,8,0},{0,0,0,4,1,9,0,0,5},{0,0,0,0,8,0,0,7,9}
};

static void PutTextCenter(HDC dc, HFONT f, RECT r, const char* s, COLORREF c) {
    HGDIOBJ of = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, c);
    SIZE sz; GetTextExtentPoint32A(dc, s, (int)strlen(s), &sz);
    int x = r.left + (r.right - r.left - sz.cx) / 2;
    int y = r.top  + (r.bottom - r.top  - sz.cy) / 2;
    TextOutA(dc, x, y, s, (int)strlen(s));
    SelectObject(dc, of);
}

int main() {
    int W = CLIENT_W, H = CLIENT_H;
    HDC s = GetDC(NULL);
    HDC mem = CreateCompatibleDC(s);
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    uint32_t* bits = NULL;
    HBITMAP bmp = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);
    SelectObject(mem, bmp);

    auto BGRA = [](COLORREF c) -> uint32_t {
        // 32bpp BI_RGB: byte0=B, byte1=G, byte2=R, byte3 unused (0xFF).
        return 0xFF000000u | (uint32_t(GetRValue(c)) << 16)
             | (uint32_t(GetGValue(c)) << 8) | uint32_t(GetBValue(c));
    };
    auto BufRect = [&](int x0,int y0,int x1,int y1,COLORREF c){
        if (x1<=x0||y1<=y0) return;
        uint32_t col = BGRA(c);
        int xs=x0<0?0:x0, xe=x1>W?W:x1, ys=y0<0?0:y0, ye=y1>H?H:y1;
        for (int y=ys;y<ye;y++) for (int x=xs;x<xe;x++)
            bits[(size_t)y*W+x]=col;
    };

    // Background + grid (identical to v5)
    RECT rc={0,0,W,H};
    FillRect(mem,&rc,CreateSolidBrush(COL_BG));
    int M=MARGIN, GT=GRID_TOP, CS=CELL_SIZE, GP=GRID_PX, w1=1, w3=3;
    BufRect(M,GT,M+GP,GT+GP,COL_CELL);
    BufRect(M-1,GT-1,M+GP+2,GT+2,COL_LINE);
    BufRect(M-1,GT+GP-1,M+GP+2,GT+GP+2,COL_LINE);
    BufRect(M-1,GT-1,M+2,GT+GP+2,COL_LINE);
    BufRect(M+GP-1,GT-1,M+GP+2,GT+GP+2,COL_LINE);
    for (int i=1;i<9;i++){
        int x=M+i*CS; BufRect(x,GT,x+w1,GT+GP,COL_LINE);
        int y=GT+i*CS; BufRect(M,y,M+GP,y+w1,COL_LINE);
    }
    for (int i=3;i<9;i+=3){
        int x=M+i*CS; int h=w3/2;
        BufRect(x-h,GT,x+w3-h,GT+GP,COL_LINE);
        int y=GT+i*CS;
        BufRect(M,y-h,M+GP,y+w3-h,COL_LINE);
    }

    // ClearType text (identical to v5)
    typedef void (WINAPI *STRI_t)(HDC,int);
    STRI_t stri=(STRI_t)GetProcAddress(GetModuleHandleA("gdi32.dll"),"SetTextRenderingIntent");
    if (stri) stri(mem, CLEARTYPE_NATURAL);
    HFONT hfDigit=CreateFontA(-26,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,VARIABLE_PITCH|FF_SWISS,"Segoe UI");
    HFONT hfBtn=CreateFontA(-15,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,VARIABLE_PITCH|FF_SWISS,"Segoe UI");
    HFONT hfTitle=CreateFontA(-15,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,VARIABLE_PITCH|FF_SWISS,"Segoe UI");
    for (int i=0;i<GRID_SIZE;i++) for (int j=0;j<GRID_SIZE;j++){
        int x=M+j*CS,y=GT+i*CS; RECT cr={x,y,x+CS,y+CS};
        if (puzzle0[i][j]!=0){
            char d[8]; snprintf(d,8,"%d",puzzle0[i][j]);
            PutTextCenter(mem,hfDigit,cr,d,COL_GIVE);
        }
    }
    // button row
    for (int i=0;i<GRID_SIZE;i++){
        RECT br={M+i*CS,BTN_Y,M+(i+1)*CS,BTN_Y+BTN_H};
        FillRect(mem,&br,CreateSolidBrush(COL_BTN));
        char d[8]; snprintf(d,8,"%d",i+1);
        PutTextCenter(mem,hfBtn,br,d,COL_BTNTXT);
    }
    { RECT cr={M,CLEAR_Y,M+CS,CLEAR_Y+BTN_H}; FillRect(mem,&cr,CreateSolidBrush(COL_CLEAR));
      PutTextCenter(mem,hfBtn,cr,"CLEAR",COL_BTNTXT); }
    PutTextCenter(mem,hfTitle,{M,0,M+GP,20},"SUDOKU PRO",COL_TITLE);
    // difficulty label (right-aligned, matches app PutTextR call)
    {
        const char* dn="MEDIUM";
        HGDIOBJ of=SelectObject(mem,hfTitle);
        SetBkMode(mem,TRANSPARENT);
        SetTextColor(mem,COL_HINT);
        SIZE sz; GetTextExtentPoint32A(mem,dn,(int)strlen(dn),&sz);
        TextOutA(mem,M+GP-sz.cx,3,dn,(int)strlen(dn));
        SelectObject(mem,of);
    }

    // Dump PPM (RGB, from 32-bit BGRA)
    FILE* f=fopen("gridtest.ppm","wb");
    fprintf(f,"P6\n%d %d\n255\n",W,H);
    for (int y=0;y<H;y++) for (int x=0;x<W;x++){
        uint32_t p=bits[(size_t)y*W+x];
        fputc((p>>16)&255,f); fputc((p>>8)&255,f); fputc(p&255,f);
    }
    fclose(f);
    printf("rendered gridtest.ppm %dx%d\n",W,H);
    DeleteObject(bmp); DeleteDC(mem); ReleaseDC(NULL,s);
    return 0;
}
