/*
 * PROJECT:     LiberNT Calculator 11
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     Graphing calculator mathematical parser and owner-drawn plotter
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 */

#include "calc11.h"

typedef struct _EXPR_PARSER
{
    PCWSTR Str;
    double X;
    BOOL Radians;
    BOOL Error;
} EXPR_PARSER;

static double ParseAddSub(EXPR_PARSER *p);

static void SkipSpaces(EXPR_PARSER *p)
{
    while (*p->Str == L' ' || *p->Str == L'\t')
        p->Str++;
}

static BOOL MatchIdent(EXPR_PARSER *p, PCWSTR kw)
{
    size_t len = wcslen(kw);
    if (_wcsnicmp(p->Str, kw, len) == 0 && !iswalnum(p->Str[len]))
    {
        p->Str += len;
        return TRUE;
    }
    return FALSE;
}

static double ToRad(double v, BOOL rad)
{
    return rad ? v : (v * 3.14159265358979323846 / 180.0);
}

static double ParsePrimary(EXPR_PARSER *p)
{
    double v = 0.0;
    SkipSpaces(p);

    if (*p->Str == L'(')
    {
        p->Str++;
        v = ParseAddSub(p);
        SkipSpaces(p);
        if (*p->Str == L')')
            p->Str++;
        return v;
    }
    if (*p->Str == L'|')
    {
        p->Str++;
        v = fabs(ParseAddSub(p));
        SkipSpaces(p);
        if (*p->Str == L'|')
            p->Str++;
        return v;
    }

    if (MatchIdent(p, L"x"))
        return p->X;
    if (MatchIdent(p, L"pi") || *p->Str == 0x03C0)
    {
        if (*p->Str == 0x03C0) p->Str++;
        return 3.14159265358979323846;
    }
    if (MatchIdent(p, L"e"))
        return 2.71828182845904523536;

    if (MatchIdent(p, L"sin"))  return sin(ToRad(ParsePrimary(p), p->Radians));
    if (MatchIdent(p, L"cos"))  return cos(ToRad(ParsePrimary(p), p->Radians));
    if (MatchIdent(p, L"tan"))  return tan(ToRad(ParsePrimary(p), p->Radians));
    if (MatchIdent(p, L"sinh")) return sinh(ParsePrimary(p));
    if (MatchIdent(p, L"cosh")) return cosh(ParsePrimary(p));
    if (MatchIdent(p, L"tanh")) return tanh(ParsePrimary(p));
    if (MatchIdent(p, L"asin")) return asin(ParsePrimary(p));
    if (MatchIdent(p, L"acos")) return acos(ParsePrimary(p));
    if (MatchIdent(p, L"atan")) return atan(ParsePrimary(p));
    if (MatchIdent(p, L"sqrt"))
    {
        double a = ParsePrimary(p);
        if (a < 0.0) { p->Error = TRUE; return 0.0; }
        return sqrt(a);
    }
    if (MatchIdent(p, L"cbrt"))
    {
        double a = ParsePrimary(p);
        return (a < 0.0) ? -pow(-a, 1.0 / 3.0) : pow(a, 1.0 / 3.0);
    }
    if (MatchIdent(p, L"abs"))  return fabs(ParsePrimary(p));
    if (MatchIdent(p, L"ln"))
    {
        double a = ParsePrimary(p);
        if (a <= 0.0) { p->Error = TRUE; return 0.0; }
        return log(a);
    }
    if (MatchIdent(p, L"log"))
    {
        double a = ParsePrimary(p);
        if (a <= 0.0) { p->Error = TRUE; return 0.0; }
        return log10(a);
    }
    if (MatchIdent(p, L"exp"))   return exp(ParsePrimary(p));
    if (MatchIdent(p, L"floor")) return floor(ParsePrimary(p));
    if (MatchIdent(p, L"ceil"))  return ceil(ParsePrimary(p));

    if (iswdigit(*p->Str) || *p->Str == L'.')
    {
        WCHAR *endPtr = NULL;
        v = wcstod(p->Str, &endPtr);
        if (endPtr == p->Str)
        {
            p->Error = TRUE;
            return 0.0;
        }
        p->Str = endPtr;
        return v;
    }

    p->Error = TRUE;
    return 0.0;
}

static double ParsePower(EXPR_PARSER *p)
{
    double left = ParsePrimary(p);
    SkipSpaces(p);
    while (*p->Str == L'^')
    {
        p->Str++;
        double right = ParsePrimary(p);
        left = pow(left, right);
        SkipSpaces(p);
    }
    return left;
}

static double ParseUnary(EXPR_PARSER *p)
{
    SkipSpaces(p);
    if (*p->Str == L'-')
    {
        p->Str++;
        return -ParseUnary(p);
    }
    if (*p->Str == L'+')
    {
        p->Str++;
        return ParseUnary(p);
    }
    return ParsePower(p);
}

static double ParseMulDiv(EXPR_PARSER *p)
{
    double left = ParseUnary(p);
    for (;;)
    {
        SkipSpaces(p);
        if (*p->Str == L'*')
        {
            p->Str++;
            left *= ParseUnary(p);
        }
        else if (*p->Str == L'/')
        {
            p->Str++;
            double r = ParseUnary(p);
            if (r == 0.0)
            {
                p->Error = TRUE;
                return 0.0;
            }
            left /= r;
        }
        else if (*p->Str == L'x' || *p->Str == L'X' || *p->Str == L'(' ||
                 (_wcsnicmp(p->Str, L"sin", 3) == 0) ||
                 (_wcsnicmp(p->Str, L"cos", 3) == 0) ||
                 (_wcsnicmp(p->Str, L"tan", 3) == 0) ||
                 (_wcsnicmp(p->Str, L"sqrt", 4) == 0) ||
                 (_wcsnicmp(p->Str, L"pi", 2) == 0))
        {
            /* Implicit multiplication e.g. 2x, 3sin(x), 2(x+1) */
            left *= ParseUnary(p);
        }
        else
        {
            break;
        }
    }
    return left;
}

static double ParseAddSub(EXPR_PARSER *p)
{
    double left = ParseMulDiv(p);
    for (;;)
    {
        SkipSpaces(p);
        if (*p->Str == L'+')
        {
            p->Str++;
            left += ParseMulDiv(p);
        }
        else if (*p->Str == L'-')
        {
            p->Str++;
            left -= ParseMulDiv(p);
        }
        else
        {
            break;
        }
    }
    return left;
}

BOOL Graph_EvalExpression(PCWSTR expr, double x, BOOL radians, double *outY)
{
    EXPR_PARSER p;
    double val;

    if (!expr || !*expr)
        return FALSE;

    /* Skip optional "y =" or "f(x) =" prefix */
    PCWSTR eq = wcschr(expr, L'=');
    if (eq)
        expr = eq + 1;

    p.Str = expr;
    p.X = x;
    p.Radians = radians;
    p.Error = FALSE;

    val = ParseAddSub(&p);
    SkipSpaces(&p);
    if (p.Error || *p.Str != L'\0' || isnan(val) || isinf(val))
        return FALSE;

    *outY = val;
    return TRUE;
}

void Graph_Init(CALC11_GRAPH_STATE *st)
{
    ZeroMemory(st, sizeof(*st));
    StringCchCopyW(st->Equations[0], ARRAYSIZE(st->Equations[0]), L"sin(x)");
    StringCchCopyW(st->Equations[1], ARRAYSIZE(st->Equations[1]), L"0.25*x^2 - 2");
    StringCchCopyW(st->Equations[2], ARRAYSIZE(st->Equations[2]), L"cos(2*x)");
    StringCchCopyW(st->Equations[3], ARRAYSIZE(st->Equations[3]), L"");
    st->Enabled[0] = TRUE;
    st->Enabled[1] = TRUE;
    st->Enabled[2] = FALSE;
    st->Enabled[3] = FALSE;
    Graph_ResetView(st);
}

void Graph_ResetView(CALC11_GRAPH_STATE *st)
{
    st->XMin = -10.0;
    st->XMax = 10.0;
    st->YMin = -7.0;
    st->YMax = 7.0;
}

void Graph_Zoom(CALC11_GRAPH_STATE *st, double factor)
{
    double cx = (st->XMin + st->XMax) * 0.5;
    double cy = (st->YMin + st->YMax) * 0.5;
    double hw = (st->XMax - st->XMin) * 0.5 * factor;
    double hh = (st->YMax - st->YMin) * 0.5 * factor;
    if (hw < 0.001 || hw > 1000000.0)
        return;
    st->XMin = cx - hw;
    st->XMax = cx + hw;
    st->YMin = cy - hh;
    st->YMax = cy + hh;
}

void Graph_Pan(CALC11_GRAPH_STATE *st, double dxRatio, double dyRatio)
{
    double dx = (st->XMax - st->XMin) * dxRatio;
    double dy = (st->YMax - st->YMin) * dyRatio;
    st->XMin += dx;
    st->XMax += dx;
    st->YMin += dy;
    st->YMax += dy;
}

static double CalcNiceStep(double span)
{
    if (span <= 0.0)
        return 1.0;
    double raw = span / 10.0;
    double mag = pow(10.0, floor(log10(raw)));
    double norm = raw / mag;
    if (norm < 1.5) return 1.0 * mag;
    if (norm < 3.5) return 2.0 * mag;
    if (norm < 7.5) return 5.0 * mag;
    return 10.0 * mag;
}

void Graph_PaintCanvas(HDC hdc, const RECT *rc, const CALC11_GRAPH_STATE *st, BOOL radians)
{
    int w = rc->right - rc->left;
    int h = rc->bottom - rc->top;
    if (w <= 8 || h <= 8)
        return;

    int saved = SaveDC(hdc);
    IntersectClipRect(hdc, rc->left, rc->top, rc->right, rc->bottom);

    COLORREF bgCol = g_Theme.Dark ? RGB(0x16, 0x16, 0x16) : RGB(0xFC, 0xFC, 0xFC);
    COLORREF gridCol = g_Theme.Dark ? RGB(0x2A, 0x2A, 0x2A) : RGB(0xE6, 0xE6, 0xE6);
    COLORREF axisCol = g_Theme.Dark ? RGB(0x80, 0x80, 0x80) : RGB(0x70, 0x70, 0x70);

    Calc11_DrawRoundRect(hdc, rc, Calc11_Scale(6), bgCol, g_Theme.CardBorder);

    double xSpan = st->XMax - st->XMin;
    double ySpan = st->YMax - st->YMin;
    double xStep = CalcNiceStep(xSpan);
    double yStep = CalcNiceStep(ySpan);

    HPEN hGridPen = CreatePen(PS_SOLID, 1, gridCol);
    HPEN hAxisPen = CreatePen(PS_SOLID, 2, axisCol);
    HGDIOBJ oldPen = SelectObject(hdc, hGridPen);
    HGDIOBJ oldFont = SelectObject(hdc, g_Theme.FontSmall);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, g_Theme.TextSecondary);

    int x0Px = rc->left + (int)((0.0 - st->XMin) / xSpan * w);
    int y0Px = rc->bottom - (int)((0.0 - st->YMin) / ySpan * h);

    /* Vertical grid lines */
    double gxStart = floor(st->XMin / xStep) * xStep;
    for (double gx = gxStart; gx <= st->XMax; gx += xStep)
    {
        int px = rc->left + (int)((gx - st->XMin) / xSpan * w);
        if (px <= rc->left + 2 || px >= rc->right - 2)
            continue;
        MoveToEx(hdc, px, rc->top + 2, NULL);
        LineTo(hdc, px, rc->bottom - 2);

        if (fabs(gx) > xStep * 0.01)
        {
            WCHAR lbl[32];
            StringCchPrintfW(lbl, ARRAYSIZE(lbl), L"%.4g", gx);
            int ly = (y0Px >= rc->top + 16 && y0Px <= rc->bottom - 20) ? y0Px + 4 : rc->bottom - 18;
            RECT lrc = { px - 24, ly, px + 24, ly + 16 };
            DrawTextW(hdc, lbl, -1, &lrc, DT_CENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
    }

    /* Horizontal grid lines */
    double gyStart = floor(st->YMin / yStep) * yStep;
    for (double gy = gyStart; gy <= st->YMax; gy += yStep)
    {
        int py = rc->bottom - (int)((gy - st->YMin) / ySpan * h);
        if (py <= rc->top + 2 || py >= rc->bottom - 2)
            continue;
        MoveToEx(hdc, rc->left + 2, py, NULL);
        LineTo(hdc, rc->right - 2, py);

        if (fabs(gy) > yStep * 0.01)
        {
            WCHAR lbl[32];
            StringCchPrintfW(lbl, ARRAYSIZE(lbl), L"%.4g", gy);
            int lx = (x0Px >= rc->left + 36 && x0Px <= rc->right - 36) ? x0Px + 4 : rc->left + 6;
            RECT lrc = { lx, py - 8, lx + 48, py + 8 };
            DrawTextW(hdc, lbl, -1, &lrc, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        }
    }

    /* Primary X & Y axes */
    SelectObject(hdc, hAxisPen);
    if (x0Px >= rc->left && x0Px <= rc->right)
    {
        MoveToEx(hdc, x0Px, rc->top + 2, NULL);
        LineTo(hdc, x0Px, rc->bottom - 2);
    }
    if (y0Px >= rc->top && y0Px <= rc->bottom)
    {
        MoveToEx(hdc, rc->left + 2, y0Px, NULL);
        LineTo(hdc, rc->right - 2, y0Px);
    }

    /* Plot each active equation using XAML EquationBrush1..4 */
    for (int eq = 0; eq < CALC11_MAX_EQUATIONS; ++eq)
    {
        if (!st->Enabled[eq] || !st->Equations[eq][0])
            continue;

        HPEN hCurvePen = CreatePen(PS_SOLID, Calc11_Scale(2), g_Theme.EquationBrush[eq]);
        SelectObject(hdc, hCurvePen);

        BOOL prevValid = FALSE;
        int prevY = 0;

        for (int px = rc->left + 2; px < rc->right - 2; ++px)
        {
            double xVal = st->XMin + ((double)(px - rc->left) / (double)w) * xSpan;
            double yVal = 0.0;
            if (Graph_EvalExpression(st->Equations[eq], xVal, radians, &yVal))
            {
                double normY = (yVal - st->YMin) / ySpan;
                if (normY >= -2.0 && normY <= 3.0)
                {
                    int py = rc->bottom - (int)(normY * h);
                    if (prevValid && abs(py - prevY) < h)
                        LineTo(hdc, px, py);
                    else
                        MoveToEx(hdc, px, py, NULL);
                    prevValid = TRUE;
                    prevY = py;
                }
                else
                {
                    prevValid = FALSE;
                }
            }
            else
            {
                prevValid = FALSE;
            }
        }

        SelectObject(hdc, hAxisPen);
        DeleteObject(hCurvePen);
    }

    /* Interactive crosshair trace */
    if (st->HasTrace && PtInRect(rc, st->TracePt))
    {
        double tx = st->XMin + ((double)(st->TracePt.x - rc->left) / (double)w) * xSpan;
        double ty = st->YMin + ((double)(rc->bottom - st->TracePt.y) / (double)h) * ySpan;
        double snapY = ty;
        int traceEq = -1;

        for (int eq = 0; eq < CALC11_MAX_EQUATIONS; ++eq)
        {
            double ey = 0.0;
            if (st->Enabled[eq] && st->Equations[eq][0] &&
                Graph_EvalExpression(st->Equations[eq], tx, radians, &ey))
            {
                snapY = ey;
                traceEq = eq;
                break;
            }
        }

        int spy = rc->bottom - (int)((snapY - st->YMin) / ySpan * h);
        if (spy >= rc->top && spy <= rc->bottom)
        {
            COLORREF dotCol = (traceEq >= 0) ? g_Theme.EquationBrush[traceEq] : g_Theme.Accent;
            RECT dotRc = { st->TracePt.x - 4, spy - 4, st->TracePt.x + 5, spy + 5 };
            Calc11_DrawRoundRect(hdc, &dotRc, 4, dotCol, g_Theme.TextPrimary);
        }

        WCHAR coord[96];
        StringCchPrintfW(coord, ARRAYSIZE(coord), L"x = %.4f,  y = %.4f", tx, snapY);
        RECT badge = { rc->left + Calc11_Scale(10), rc->top + Calc11_Scale(10),
                       rc->left + Calc11_Scale(210), rc->top + Calc11_Scale(34) };
        Calc11_DrawRoundRect(hdc, &badge, Calc11_Scale(4), g_Theme.CardBackground, g_Theme.CardBorder);
        SetTextColor(hdc, g_Theme.TextPrimary);
        DrawTextW(hdc, coord, -1, &badge, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    SelectObject(hdc, oldFont);
    SelectObject(hdc, oldPen);
    DeleteObject(hGridPen);
    DeleteObject(hAxisPen);
    RestoreDC(hdc, saved);
}
