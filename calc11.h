/*
 * PROJECT:     LiberNT Calculator 11
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     XAML-parsed styles, owner-drawn controls, and Graphing declarations
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 */

#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <strsafe.h>
#include <math.h>
#include <stdlib.h>
#include <ctype.h>
#include <wctype.h>

#include "resource.h"

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

#define CALC11_MAX_HISTORY  64
#define CALC11_MAX_MEMORY   32
#define CALC11_MAX_EQUATIONS 4

typedef enum _CALC11_MODE
{
    MODE_STANDARD = 0,
    MODE_SCIENTIFIC,
    MODE_GRAPHING,
    MODE_PROGRAMMER,
    MODE_DATE,
    MODE_CONVERTER,
    MODE_COUNT
} CALC11_MODE;

typedef enum _CALC11_BTN_KIND
{
    BTN_NUMBER = 0,
    BTN_OPERATOR,
    BTN_ACCENT,
    BTN_SUBTLE,
    BTN_TOGGLE
} CALC11_BTN_KIND;

typedef struct _CALC11_XAML_THEME
{
    BOOL Dark;
    BOOL HighContrast;
    UINT Dpi;

    COLORREF AppBackground;
    COLORREF NavPaneBackground;
    COLORREF SmokeBackground;
    COLORREF CardBackground;
    COLORREF CardBorder;

    COLORREF TextPrimary;
    COLORREF TextSecondary;
    COLORREF TextDisabled;

    COLORREF NumFillDefault;
    COLORREF NumFillHover;
    COLORREF NumFillPressed;
    COLORREF NumBorder;

    COLORREF AltFillDefault;
    COLORREF AltFillHover;
    COLORREF AltFillPressed;

    COLORREF SubtleHover;
    COLORREF SubtlePressed;

    COLORREF Accent;
    COLORREF AccentHover;
    COLORREF AccentPressed;
    COLORREF AccentText;

    COLORREF EquationBrush[14];

    HFONT FontHeader;
    HFONT FontDisplayLarge;
    HFONT FontDisplayExpr;
    HFONT FontNumButton;
    HFONT FontOpButton;
    HFONT FontBody;
    HFONT FontBodyBold;
    HFONT FontSmall;
    HFONT FontMono;
} CALC11_XAML_THEME;

typedef struct _CALC11_GRAPH_STATE
{
    WCHAR Equations[CALC11_MAX_EQUATIONS][128];
    BOOL Enabled[CALC11_MAX_EQUATIONS];
    double XMin;
    double XMax;
    double YMin;
    double YMax;
    BOOL HasTrace;
    POINT TracePt;
    int ActiveEq;
} CALC11_GRAPH_STATE;

extern CALC11_XAML_THEME g_Theme;
extern CALC11_GRAPH_STATE g_Graph;

int Calc11_Scale(int px);
void Calc11_InitXamlTheme(HWND hwnd);
void Calc11_FreeXamlTheme(void);
void Calc11_DrawRoundRect(HDC hdc, const RECT *rc, int radius, COLORREF fill, COLORREF border);

/* graph.c */
void Graph_Init(CALC11_GRAPH_STATE *st);
void Graph_ResetView(CALC11_GRAPH_STATE *st);
void Graph_Zoom(CALC11_GRAPH_STATE *st, double factor);
void Graph_Pan(CALC11_GRAPH_STATE *st, double dxRatio, double dyRatio);
BOOL Graph_EvalExpression(PCWSTR expr, double x, BOOL radians, double *outY);
void Graph_PaintCanvas(HDC hdc, const RECT *rc, const CALC11_GRAPH_STATE *st, BOOL radians);
