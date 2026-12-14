/*
 * PROJECT:     LiberNT Calculator 11
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     C-based Win32 Calculator with XAML-parsed owner-drawn controls and Graphing
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 */

#include "calc11.h"

CALC11_XAML_THEME g_Theme;
CALC11_GRAPH_STATE g_Graph;

/*Embedded XAML ThemeDictionary stylesheet parsed at runtime*/
static const char g_EmbeddedAppXaml[] =
    "<ResourceDictionary>\n"
    "  <ThemeDictionary Key=\"Default\">\n"
    "    <Color Key=\"ChromeMediumLowColor\">#FF202020</Color>\n"
    "    <Color Key=\"NavPaneBackground\">#FF2B2B2B</Color>\n"
    "    <Color Key=\"CalcButtonBaseFillColor\">#FFFFFFFF</Color>\n"
    "    <Brush Key=\"CalcButtonFillColorDefaultBrush\" Opacity=\"0.125\"/>\n"
    "    <Brush Key=\"CalcButtonFillColorHoverBrush\" Opacity=\"0.0852\"/>\n"
    "    <Brush Key=\"CalcButtonFillColorPressedBrush\" Opacity=\"0.0359\"/>\n"
    "    <Brush Key=\"CalcButtonAltFillColorDefaultBrush\" Opacity=\"0.0852\"/>\n"
    "    <Brush Key=\"CalcButtonAltFillColorHoverBrush\" Opacity=\"0.1256\"/>\n"
    "    <Brush Key=\"CalcButtonAltFillColorPressedBrush\" Opacity=\"0.055\"/>\n"
    "    <Color Key=\"EquationBrush1\">#FF4D92C8</Color>\n"
    "    <Color Key=\"EquationBrush2\">#FF4DCDD5</Color>\n"
    "    <Color Key=\"EquationBrush3\">#FFA366E0</Color>\n"
    "    <Color Key=\"EquationBrush4\">#FF58A358</Color>\n"
    "    <Color Key=\"EquationBrush5\">#FF4DDB97</Color>\n"
    "    <Color Key=\"EquationBrush6\">#FF4DA688</Color>\n"
    "    <Color Key=\"EquationBrush7\">#FF8A8B8C</Color>\n"
    "    <Color Key=\"EquationBrush8\">#FFEF5865</Color>\n"
    "    <Color Key=\"EquationBrush9\">#FFEB4DAF</Color>\n"
    "    <Color Key=\"EquationBrush10\">#FFCA5B93</Color>\n"
    "    <Color Key=\"EquationBrush11\">#FFFFCE4D</Color>\n"
    "    <Color Key=\"EquationBrush12\">#FFF99255</Color>\n"
    "    <Color Key=\"EquationBrush13\">#FFB0896D</Color>\n"
    "    <Color Key=\"EquationBrush14\">#FFFFFFFF</Color>\n"
    "  </ThemeDictionary>\n"
    "  <ThemeDictionary Key=\"Light\">\n"
    "    <Color Key=\"ChromeMediumLowColor\">#FFF3F3F3</Color>\n"
    "    <Color Key=\"NavPaneBackground\">#FFEAEAEA</Color>\n"
    "    <Color Key=\"CalcButtonBaseFillColor\">#FFFFFFFF</Color>\n"
    "    <Brush Key=\"CalcButtonFillColorDefaultBrush\" Opacity=\"1.0\"/>\n"
    "    <Brush Key=\"CalcButtonFillColorHoverBrush\" Opacity=\"0.75\"/>\n"
    "    <Brush Key=\"CalcButtonFillColorPressedBrush\" Opacity=\"0.50\"/>\n"
    "    <Brush Key=\"CalcButtonAltFillColorDefaultBrush\" Opacity=\"0.50\"/>\n"
    "    <Brush Key=\"CalcButtonAltFillColorHoverBrush\" Opacity=\"0.78\"/>\n"
    "    <Brush Key=\"CalcButtonAltFillColorPressedBrush\" Opacity=\"0.35\"/>\n"
    "    <Color Key=\"EquationBrush1\">#FF0063B1</Color>\n"
    "    <Color Key=\"EquationBrush2\">#FF00B7C3</Color>\n"
    "    <Color Key=\"EquationBrush3\">#FF6600CC</Color>\n"
    "    <Color Key=\"EquationBrush4\">#FF107C10</Color>\n"
    "    <Color Key=\"EquationBrush5\">#FF00CC6A</Color>\n"
    "    <Color Key=\"EquationBrush6\">#FF008055</Color>\n"
    "    <Color Key=\"EquationBrush7\">#FF58595B</Color>\n"
    "    <Color Key=\"EquationBrush8\">#FFE81123</Color>\n"
    "    <Color Key=\"EquationBrush9\">#FFE3008C</Color>\n"
    "    <Color Key=\"EquationBrush10\">#FFB31564</Color>\n"
    "    <Color Key=\"EquationBrush11\">#FFFFB900</Color>\n"
    "    <Color Key=\"EquationBrush12\">#FFF7630C</Color>\n"
    "    <Color Key=\"EquationBrush13\">#FF8E562E</Color>\n"
    "    <Color Key=\"EquationBrush14\">#FF000000</Color>\n"
    "  </ThemeDictionary>\n"
    "</ResourceDictionary>\n";

static COLORREF BlendRgb(COLORREF back, COLORREF over, double opacity)
{
    int r = (int)(GetRValue(back) * (1.0 - opacity) + GetRValue(over) * opacity + 0.5);
    int g = (int)(GetGValue(back) * (1.0 - opacity) + GetGValue(over) * opacity + 0.5);
    int b = (int)(GetBValue(back) * (1.0 - opacity) + GetBValue(over) * opacity + 0.5);
    return RGB(min(255, max(0, r)), min(255, max(0, g)), min(255, max(0, b)));
}

static const char *FindXamlSection(const char *xaml, BOOL dark)
{
    const char *tag = dark ? "Key=\"Default\"" : "Key=\"Light\"";
    const char *p = strstr(xaml, tag);
    return p ? p : xaml;
}

static COLORREF ParseXamlColorAttr(const char *section, const char *key, COLORREF fallback)
{
    char pattern[96];
    const char *p;
    const char *hash;
    unsigned long val;

    StringCchPrintfA(pattern, ARRAYSIZE(pattern), "Key=\"%s\"", key);
    p = strstr(section, pattern);
    if (!p)
        return fallback;
    hash = strchr(p, '#');
    if (!hash || (hash - p) > 64)
        return fallback;
    val = strtoul(hash + 1, NULL, 16);
    if (strlen(hash + 1) >= 8)
        return RGB((val >> 16) & 0xFF, (val >> 8) & 0xFF, val & 0xFF);
    return RGB((val >> 16) & 0xFF, (val >> 8) & 0xFF, val & 0xFF);
}

static double ParseXamlOpacityAttr(const char *section, const char *key, double fallback)
{
    char pattern[96];
    const char *p;
    const char *op;

    StringCchPrintfA(pattern, ARRAYSIZE(pattern), "Key=\"%s\"", key);
    p = strstr(section, pattern);
    if (!p)
        return fallback;
    op = strstr(p, "Opacity=\"");
    if (!op || (op - p) > 80)
        return fallback;
    return atof(op + 9);
}

int Calc11_Scale(int px)
{
    return MulDiv(px, (int)(g_Theme.Dpi ? g_Theme.Dpi : 96), 96);
}

static HFONT MakeCalcFont(int ptSize, int weight, PCWSTR face)
{
    LOGFONTW lf;
    ZeroMemory(&lf, sizeof(lf));
    lf.lfHeight = -MulDiv(ptSize, (int)g_Theme.Dpi, 72);
    lf.lfWeight = weight;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    StringCchCopyW(lf.lfFaceName, ARRAYSIZE(lf.lfFaceName), face);
    return CreateFontIndirectW(&lf);
}

void Calc11_FreeXamlTheme(void)
{
    HFONT *fonts[] = {
        &g_Theme.FontHeader, &g_Theme.FontDisplayLarge, &g_Theme.FontDisplayExpr,
        &g_Theme.FontNumButton, &g_Theme.FontOpButton, &g_Theme.FontBody,
        &g_Theme.FontBodyBold, &g_Theme.FontSmall, &g_Theme.FontMono
    };
    for (size_t i = 0; i < ARRAYSIZE(fonts); ++i)
    {
        if (*fonts[i])
        {
            DeleteObject(*fonts[i]);
            *fonts[i] = NULL;
        }
    }
}

void Calc11_InitXamlTheme(HWND hwnd)
{
    HDC hdc;
    DWORD lightVal = 1, cb = sizeof(lightVal);
    DWORD accentVal = 0;
    HIGHCONTRASTW hc = { sizeof(hc) };
    const char *sec;
    COLORREF baseBtn;
    int i;

    Calc11_FreeXamlTheme();

    hdc = GetDC(hwnd);
    g_Theme.Dpi = hdc ? (UINT)GetDeviceCaps(hdc, LOGPIXELSX) : 96;
    if (hdc) ReleaseDC(hwnd, hdc);
    if (!g_Theme.Dpi) g_Theme.Dpi = 96;

    g_Theme.HighContrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) &&
                           (hc.dwFlags & HCF_HIGHCONTRASTON);

    if (RegGetValueW(HKEY_CURRENT_USER,
                     L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme",
                     RRF_RT_REG_DWORD, NULL, &lightVal, &cb) == ERROR_SUCCESS)
    {
        g_Theme.Dark = (lightVal == 0);
    }
    else
    {
        g_Theme.Dark = FALSE;
    }

    g_Theme.Accent = g_Theme.Dark ? RGB(0x4C, 0xC2, 0xFF) : RGB(0x00, 0x67, 0xC0);
    cb = sizeof(accentVal);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"AccentColor",
                     RRF_RT_REG_DWORD, NULL, &accentVal, &cb) == ERROR_SUCCESS && accentVal != 0)
    {
        g_Theme.Accent = RGB(accentVal & 0xFF, (accentVal >> 8) & 0xFF, (accentVal >> 16) & 0xFF);
    }

    sec = FindXamlSection(g_EmbeddedAppXaml, g_Theme.Dark);
    g_Theme.AppBackground = ParseXamlColorAttr(sec, "ChromeMediumLowColor",
                                               g_Theme.Dark ? RGB(0x20, 0x20, 0x20) : RGB(0xF3, 0xF3, 0xF3));
    g_Theme.NavPaneBackground = ParseXamlColorAttr(sec, "NavPaneBackground",
                                                   g_Theme.Dark ? RGB(0x2B, 0x2B, 0x2B) : RGB(0xEA, 0xEA, 0xEA));
    baseBtn = ParseXamlColorAttr(sec, "CalcButtonBaseFillColor", RGB(0xFF, 0xFF, 0xFF));

    g_Theme.NumFillDefault = BlendRgb(g_Theme.AppBackground, baseBtn,
                                      ParseXamlOpacityAttr(sec, "CalcButtonFillColorDefaultBrush", g_Theme.Dark ? 0.125 : 1.0));
    g_Theme.NumFillHover   = BlendRgb(g_Theme.AppBackground, baseBtn,
                                      ParseXamlOpacityAttr(sec, "CalcButtonFillColorHoverBrush", g_Theme.Dark ? 0.0852 : 0.75));
    g_Theme.NumFillPressed = BlendRgb(g_Theme.AppBackground, baseBtn,
                                      ParseXamlOpacityAttr(sec, "CalcButtonFillColorPressedBrush", g_Theme.Dark ? 0.0359 : 0.50));

    g_Theme.AltFillDefault = BlendRgb(g_Theme.AppBackground, baseBtn,
                                      ParseXamlOpacityAttr(sec, "CalcButtonAltFillColorDefaultBrush", g_Theme.Dark ? 0.0852 : 0.50));
    g_Theme.AltFillHover   = BlendRgb(g_Theme.AppBackground, baseBtn,
                                      ParseXamlOpacityAttr(sec, "CalcButtonAltFillColorHoverBrush", g_Theme.Dark ? 0.1256 : 0.78));
    g_Theme.AltFillPressed = BlendRgb(g_Theme.AppBackground, baseBtn,
                                      ParseXamlOpacityAttr(sec, "CalcButtonAltFillColorPressedBrush", g_Theme.Dark ? 0.055 : 0.35));

    g_Theme.NumBorder      = g_Theme.Dark ? RGB(0x3A, 0x3A, 0x3A) : RGB(0xE2, 0xE2, 0xE2);
    g_Theme.CardBackground = g_Theme.NumFillDefault;
    g_Theme.CardBorder     = g_Theme.NumBorder;
    g_Theme.SmokeBackground = g_Theme.Dark ? RGB(0x14, 0x14, 0x14) : RGB(0xD8, 0xD8, 0xD8);

    g_Theme.TextPrimary   = g_Theme.Dark ? RGB(0xFF, 0xFF, 0xFF) : RGB(0x1A, 0x1A, 0x1A);
    g_Theme.TextSecondary = g_Theme.Dark ? RGB(0xB8, 0xB8, 0xB8) : RGB(0x5E, 0x5E, 0x5E);
    g_Theme.TextDisabled  = g_Theme.Dark ? RGB(0x66, 0x66, 0x66) : RGB(0x9E, 0x9E, 0x9E);

    g_Theme.SubtleHover   = g_Theme.Dark ? RGB(0x34, 0x34, 0x34) : RGB(0xE5, 0xE5, 0xE5);
    g_Theme.SubtlePressed = g_Theme.Dark ? RGB(0x29, 0x29, 0x29) : RGB(0xDA, 0xDA, 0xDA);

    g_Theme.AccentHover   = BlendRgb(g_Theme.Accent, RGB(0xFF, 0xFF, 0xFF), 0.15);
    g_Theme.AccentPressed = BlendRgb(g_Theme.Accent, RGB(0x00, 0x00, 0x00), 0.15);
    g_Theme.AccentText    = g_Theme.Dark ? RGB(0x00, 0x00, 0x00) : RGB(0xFF, 0xFF, 0xFF);

    for (i = 0; i < 14; ++i)
    {
        char key[32];
        StringCchPrintfA(key, ARRAYSIZE(key), "EquationBrush%d", i + 1);
        g_Theme.EquationBrush[i] = ParseXamlColorAttr(sec, key, g_Theme.Accent);
    }

    g_Theme.FontHeader       = MakeCalcFont(15, FW_SEMIBOLD, L"Segoe UI");
    g_Theme.FontDisplayLarge = MakeCalcFont(32, FW_SEMIBOLD, L"Segoe UI");
    g_Theme.FontDisplayExpr  = MakeCalcFont(11, FW_NORMAL,   L"Segoe UI");
    g_Theme.FontNumButton    = MakeCalcFont(15, FW_SEMIBOLD, L"Segoe UI");
    g_Theme.FontOpButton     = MakeCalcFont(12, FW_NORMAL,   L"Segoe UI");
    g_Theme.FontBody         = MakeCalcFont(10, FW_NORMAL,   L"Segoe UI");
    g_Theme.FontBodyBold     = MakeCalcFont(10, FW_SEMIBOLD, L"Segoe UI");
    g_Theme.FontSmall        = MakeCalcFont(9,  FW_NORMAL,   L"Segoe UI");
    g_Theme.FontMono         = MakeCalcFont(10, FW_NORMAL,   L"Consolas");

    if (hwnd)
    {
        BOOL darkMode = g_Theme.Dark;
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode));
    }
}

void Calc11_DrawRoundRect(HDC hdc, const RECT *rc, int radius, COLORREF fill, COLORREF border)
{
    HBRUSH hBrush = CreateSolidBrush(fill);
    HPEN hPen = CreatePen(PS_SOLID, 1, (border == CLR_NONE) ? fill : border);
    HGDIOBJ oldB = SelectObject(hdc, hBrush);
    HGDIOBJ oldP = SelectObject(hdc, hPen);
    RoundRect(hdc, rc->left, rc->top, rc->right, rc->bottom, radius * 2, radius * 2);
    SelectObject(hdc, oldP);
    SelectObject(hdc, oldB);
    DeleteObject(hPen);
    DeleteObject(hBrush);
}

/* ================================================================== */
/*  Calculator State & Owner-Drawn Button Definitions                  */
/* ================================================================== */

typedef enum _BTN_ID
{
    BID_NONE = 0,
    BID_HAMBURGER,
    BID_AOT,
    BID_TAB_HISTORY,
    BID_TAB_MEMORY,
    BID_MEM_MC,
    BID_MEM_MR,
    BID_MEM_MPLUS,
    BID_MEM_MMINUS,
    BID_MEM_MS,
    BID_NUM_0 = 100,
    BID_NUM_1, BID_NUM_2, BID_NUM_3, BID_NUM_4,
    BID_NUM_5, BID_NUM_6, BID_NUM_7, BID_NUM_8, BID_NUM_9,
    BID_HEX_A, BID_HEX_B, BID_HEX_C, BID_HEX_D, BID_HEX_E, BID_HEX_F,
    BID_DECIMAL,
    BID_NEGATE,
    BID_ADD,
    BID_SUB,
    BID_MUL,
    BID_DIV,
    BID_MOD,
    BID_POW,
    BID_EQUALS,
    BID_CLEAR,
    BID_CE,
    BID_BACK,
    BID_PERCENT,
    BID_INV,
    BID_SQR,
    BID_CUBE,
    BID_SQRT,
    BID_SIN,
    BID_COS,
    BID_TAN,
    BID_LN,
    BID_LOG,
    BID_EXP10,
    BID_FACT,
    BID_PI,
    BID_E,
    BID_ABS,
    BID_DEG_RAD,
    BID_HYP,
    BID_2ND,
    /* Programmer */
    BID_RADIX_HEX,
    BID_RADIX_DEC,
    BID_RADIX_OCT,
    BID_RADIX_BIN,
    BID_WORD_SIZE,
    BID_BIT_AND,
    BID_BIT_OR,
    BID_BIT_XOR,
    BID_BIT_NOT,
    BID_BIT_LSH,
    BID_BIT_RSH,
    BID_BIT_TOGGLE_BASE = 300,
    /* Graphing controls */
    BID_GRAPH_PLOT = 400,
    BID_GRAPH_ZOOM_IN,
    BID_GRAPH_ZOOM_OUT,
    BID_GRAPH_RESET,
    BID_GRAPH_LEFT,
    BID_GRAPH_RIGHT,
    BID_GRAPH_UP,
    BID_GRAPH_DOWN,
    BID_GRAPH_TOGGLE_1,
    BID_GRAPH_TOGGLE_2,
    BID_GRAPH_TOGGLE_3,
    BID_GRAPH_TOGGLE_4,
    /* Navigation menu items */
    BID_NAV_BASE = 500
} BTN_ID;

typedef struct _CALC_BTN
{
    int Id;
    PCWSTR Label;
    CALC11_BTN_KIND Kind;
    RECT Rc;
    BOOL Enabled;
    BOOL Toggled;
} CALC_BTN;

typedef struct _HISTORY_ITEM
{
    WCHAR Expr[128];
    WCHAR Result[64];
    double Value;
} HISTORY_ITEM;

static struct
{
    HWND Hwnd;
    CALC11_MODE Mode;
    BOOL NavOpen;
    BOOL AlwaysOnTop;
    BOOL ShowMemoryTab;

    /* Math state */
    WCHAR InputBuf[128];
    WCHAR ExprText[160];
    double AccVal;
    double LastRhs;
    int PendingOp;
    BOOL NewEntry;
    BOOL ErrorState;
    BOOL Radians;
    BOOL SecondFn;
    BOOL HypFn;

    /* Programmer state */
    LONGLONG ProgVal;
    int ProgRadix;      /* 16, 10, 8, 2 */
    int ProgBits;       /* 64, 32, 16, 8 */

    /* Memory & History */
    double Memory[CALC11_MAX_MEMORY];
    int MemoryCount;
    HISTORY_ITEM History[CALC11_MAX_HISTORY];
    int HistoryCount;

    /* Date calculator child controls */
    HWND HwndDateFrom;
    HWND HwndDateTo;
    WCHAR DateDiffText[160];

    /* Converter child controls & state */
    HWND HwndConvCat;
    HWND HwndConvFrom;
    HWND HwndConvTo;
    int ConvCategory;
    int ConvUnitFrom;
    int ConvUnitTo;
    WCHAR ConvResultText[64];

    /* Graphing child edits */
    HWND HwndGraphEq[CALC11_MAX_EQUATIONS];
    RECT RcGraphCanvas;
    BOOL GraphDragging;
    POINT GraphDragStart;

    /* Dynamic owner-drawn buttons */
    CALC_BTN Buttons[128];
    int ButtonCount;
    int HotBtnId;
    int PressedBtnId;
    BOOL TrackingMouse;

    /* Layout regions */
    RECT RcDisplay;
    RECT RcSidePanel;
    RECT RcNavOverlay;
} g_App;

static const PCWSTR g_ModeNames[MODE_COUNT] = {
    L"Standard",
    L"Scientific",
    L"Graphing",
    L"Programmer",
    L"Date Calculation",
    L"Unit Converter"
};

/* Unit converter definitions (offline only: Length, Weight, Temperature, Data) */
typedef struct _UNIT_DEF
{
    PCWSTR Name;
    double ToBase;
} UNIT_DEF;

static const UNIT_DEF g_UnitsLength[] = {
    { L"Millimeters (mm)", 0.001 },
    { L"Centimeters (cm)", 0.01 },
    { L"Meters (m)",       1.0 },
    { L"Kilometers (km)",  1000.0 },
    { L"Inches (in)",      0.0254 },
    { L"Feet (ft)",        0.3048 },
    { L"Yards (yd)",       0.9144 },
    { L"Miles (mi)",       1609.344 }
};

static const UNIT_DEF g_UnitsWeight[] = {
    { L"Grams (g)",        0.001 },
    { L"Kilograms (kg)",   1.0 },
    { L"Metric Tons (t)",  1000.0 },
    { L"Ounces (oz)",      0.0283495231 },
    { L"Pounds (lb)",      0.45359237 }
};

static const UNIT_DEF g_UnitsTemp[] = {
    { L"Celsius (\x00B0" L"C)",    1.0 },
    { L"Fahrenheit (\x00B0" L"F)", 2.0 },
    { L"Kelvin (K)",               3.0 }
};

static const UNIT_DEF g_UnitsData[] = {
    { L"Bytes (B)",        1.0 },
    { L"Kilobytes (KB)",   1024.0 },
    { L"Megabytes (MB)",   1048576.0 },
    { L"Gigabytes (GB)",   1073741824.0 },
    { L"Terabytes (TB)",   1099511627776.0 }
};

static void FormatNumber(double val, PWSTR out, size_t cch)
{
    if (isnan(val) || isinf(val))
    {
        StringCchCopyW(out, cch, L"Cannot divide by zero");
        g_App.ErrorState = TRUE;
        return;
    }
    if (fabs(val) < 1e-15)
        val = 0.0;
    StringCchPrintfW(out, cch, L"%.12g", val);
}

static LONGLONG MaskProgVal(LONGLONG v)
{
    if (g_App.ProgBits == 8)  return (LONGLONG)(signed char)(v & 0xFF);
    if (g_App.ProgBits == 16) return (LONGLONG)(short)(v & 0xFFFF);
    if (g_App.ProgBits == 32) return (LONGLONG)(int)(v & 0xFFFFFFFFULL);
    return v;
}

static void FormatRadix(LONGLONG val, int radix, PWSTR out, size_t cch)
{
    ULONGLONG u;
    WCHAR rev[72];
    int pos = 0, i;

    if (g_App.ProgBits == 8)       u = (ULONGLONG)(val & 0xFF);
    else if (g_App.ProgBits == 16) u = (ULONGLONG)(val & 0xFFFF);
    else if (g_App.ProgBits == 32) u = (ULONGLONG)(val & 0xFFFFFFFFULL);
    else                           u = (ULONGLONG)val;

    if (radix == 10)
    {
        StringCchPrintfW(out, cch, L"%lld", MaskProgVal(val));
        return;
    }
    if (u == 0)
    {
        StringCchCopyW(out, cch, L"0");
        return;
    }
    while (u > 0 && pos < 68)
    {
        int d = (int)(u % (ULONGLONG)radix);
        rev[pos++] = (WCHAR)(d < 10 ? (L'0' + d) : (L'A' + d - 10));
        u /= (ULONGLONG)radix;
    }
    for (i = 0; i < pos && (size_t)i + 1 < cch; ++i)
        out[i] = rev[pos - 1 - i];
    out[i] = L'\0';
}

static double GetCurrentVal(void)
{
    if (g_App.Mode == MODE_PROGRAMMER)
        return (double)g_App.ProgVal;
    return wcstod(g_App.InputBuf, NULL);
}

static void SetCurrentVal(double v)
{
    if (g_App.Mode == MODE_PROGRAMMER)
    {
        g_App.ProgVal = MaskProgVal((LONGLONG)v);
        FormatRadix(g_App.ProgVal, g_App.ProgRadix, g_App.InputBuf, ARRAYSIZE(g_App.InputBuf));
    }
    else
    {
        FormatNumber(v, g_App.InputBuf, ARRAYSIZE(g_App.InputBuf));
    }
}

static void PushHistory(PCWSTR expr, PCWSTR res, double val)
{
    if (g_App.HistoryCount >= CALC11_MAX_HISTORY)
    {
        memmove(&g_App.History[1], &g_App.History[0], sizeof(HISTORY_ITEM) * (CALC11_MAX_HISTORY - 1));
        g_App.HistoryCount = CALC11_MAX_HISTORY - 1;
    }
    else if (g_App.HistoryCount > 0)
    {
        memmove(&g_App.History[1], &g_App.History[0], sizeof(HISTORY_ITEM) * g_App.HistoryCount);
    }
    StringCchCopyW(g_App.History[0].Expr, ARRAYSIZE(g_App.History[0].Expr), expr);
    StringCchCopyW(g_App.History[0].Result, ARRAYSIZE(g_App.History[0].Result), res);
    g_App.History[0].Value = val;
    g_App.HistoryCount++;
}

static void UpdateDateDiff(void)
{
    SYSTEMTIME st1 = {0}, st2 = {0};
    FILETIME ft1 = {0}, ft2 = {0};
    ULARGE_INTEGER u1, u2;
    LONGLONG diffDays;

    if (!g_App.HwndDateFrom || !g_App.HwndDateTo)
        return;

    DateTime_GetSystemtime(g_App.HwndDateFrom, &st1);
    DateTime_GetSystemtime(g_App.HwndDateTo, &st2);
    st1.wHour = st1.wMinute = st1.wSecond = st1.wMilliseconds = 0;
    st2.wHour = st2.wMinute = st2.wSecond = st2.wMilliseconds = 0;

    SystemTimeToFileTime(&st1, &ft1);
    SystemTimeToFileTime(&st2, &ft2);
    u1.LowPart = ft1.dwLowDateTime; u1.HighPart = ft1.dwHighDateTime;
    u2.LowPart = ft2.dwLowDateTime; u2.HighPart = ft2.dwHighDateTime;

    diffDays = ((LONGLONG)u2.QuadPart - (LONGLONG)u1.QuadPart) / (10000000LL * 60LL * 60LL * 24LL);
    if (diffDays == 0)
        StringCchCopyW(g_App.DateDiffText, ARRAYSIZE(g_App.DateDiffText), L"Same dates");
    else
        StringCchPrintfW(g_App.DateDiffText, ARRAYSIZE(g_App.DateDiffText), L"%lld days (%lld weeks, %lld days)",
                         llabs(diffDays), llabs(diffDays) / 7, llabs(diffDays) % 7);
}

static void UpdateConversion(void)
{
    double inVal = wcstod(g_App.InputBuf, NULL);
    double outVal = 0.0;
    const UNIT_DEF *table = NULL;
    int count = 0;

    switch (g_App.ConvCategory)
    {
    case 0: table = g_UnitsLength; count = ARRAYSIZE(g_UnitsLength); break;
    case 1: table = g_UnitsWeight; count = ARRAYSIZE(g_UnitsWeight); break;
    case 2: table = g_UnitsTemp;   count = ARRAYSIZE(g_UnitsTemp);   break;
    case 3: table = g_UnitsData;   count = ARRAYSIZE(g_UnitsData);   break;
    }
    if (!table || g_App.ConvUnitFrom >= count || g_App.ConvUnitTo >= count)
        return;

    if (g_App.ConvCategory == 2)
    {
        double c = inVal;
        if (g_App.ConvUnitFrom == 1) c = (inVal - 32.0) * 5.0 / 9.0;
        else if (g_App.ConvUnitFrom == 2) c = inVal - 273.15;

        if (g_App.ConvUnitTo == 0) outVal = c;
        else if (g_App.ConvUnitTo == 1) outVal = c * 9.0 / 5.0 + 32.0;
        else outVal = c + 273.15;
    }
    else
    {
        double base = inVal * table[g_App.ConvUnitFrom].ToBase;
        outVal = base / table[g_App.ConvUnitTo].ToBase;
    }

    FormatNumber(outVal, g_App.ConvResultText, ARRAYSIZE(g_App.ConvResultText));
}

static void PopulateConverterCombos(void)
{
    const UNIT_DEF *table = g_UnitsLength;
    int count = ARRAYSIZE(g_UnitsLength);
    int i;

    if (!g_App.HwndConvFrom || !g_App.HwndConvTo)
        return;

    switch (g_App.ConvCategory)
    {
    case 0: table = g_UnitsLength; count = ARRAYSIZE(g_UnitsLength); break;
    case 1: table = g_UnitsWeight; count = ARRAYSIZE(g_UnitsWeight); break;
    case 2: table = g_UnitsTemp;   count = ARRAYSIZE(g_UnitsTemp);   break;
    case 3: table = g_UnitsData;   count = ARRAYSIZE(g_UnitsData);   break;
    }

    SendMessageW(g_App.HwndConvFrom, CB_RESETCONTENT, 0, 0);
    SendMessageW(g_App.HwndConvTo, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < count; ++i)
    {
        SendMessageW(g_App.HwndConvFrom, CB_ADDSTRING, 0, (LPARAM)table[i].Name);
        SendMessageW(g_App.HwndConvTo, CB_ADDSTRING, 0, (LPARAM)table[i].Name);
    }
    g_App.ConvUnitFrom = 0;
    g_App.ConvUnitTo = (count > 1) ? 1 : 0;
    SendMessageW(g_App.HwndConvFrom, CB_SETCURSEL, g_App.ConvUnitFrom, 0);
    SendMessageW(g_App.HwndConvTo, CB_SETCURSEL, g_App.ConvUnitTo, 0);
    UpdateConversion();
}

static void AddBtn(int id, PCWSTR label, CALC11_BTN_KIND kind, int x, int y, int w, int h, BOOL enabled, BOOL toggled)
{
    if (g_App.ButtonCount >= (int)ARRAYSIZE(g_App.Buttons))
        return;
    CALC_BTN *b = &g_App.Buttons[g_App.ButtonCount++];
    b->Id = id;
    b->Label = label;
    b->Kind = kind;
    SetRect(&b->Rc, x, y, x + w, y + h);
    b->Enabled = enabled;
    b->Toggled = toggled;
}

static void AddGridBtns(const int *ids, const PCWSTR *labels, const CALC11_BTN_KIND *kinds,
                        int rows, int cols, RECT area, int gap)
{
    int totalW = area.right - area.left;
    int totalH = area.bottom - area.top;
    int r, c;

    for (r = 0; r < rows; ++r)
    {
        int y0 = area.top + (r * totalH) / rows;
        int y1 = area.top + ((r + 1) * totalH) / rows - gap;
        for (c = 0; c < cols; ++c)
        {
            int idx = r * cols + c;
            int x0 = area.left + (c * totalW) / cols;
            int x1 = area.left + ((c + 1) * totalW) / cols - gap;
            BOOL en = TRUE;

            if (ids[idx] == BID_NONE)
                continue;

            if (g_App.Mode == MODE_PROGRAMMER)
            {
                if (ids[idx] >= BID_HEX_A && ids[idx] <= BID_HEX_F && g_App.ProgRadix < 16)
                    en = FALSE;
                if (ids[idx] >= BID_NUM_8 && ids[idx] <= BID_NUM_9 && g_App.ProgRadix < 10)
                    en = FALSE;
                if (ids[idx] >= BID_NUM_2 && ids[idx] <= BID_NUM_7 && g_App.ProgRadix < 8)
                    en = FALSE;
                if (ids[idx] == BID_DECIMAL)
                    en = FALSE;
            }
            AddBtn(ids[idx], labels[idx], kinds[idx], x0, y0, max(8, x1 - x0), max(8, y1 - y0), en, FALSE);
        }
    }
}

static void ShowModeChildControls(void)
{
    int i;
    BOOL isDate = (g_App.Mode == MODE_DATE) && !g_App.NavOpen;
    BOOL isConv = (g_App.Mode == MODE_CONVERTER) && !g_App.NavOpen;
    BOOL isGraph = (g_App.Mode == MODE_GRAPHING) && !g_App.NavOpen;

    ShowWindow(g_App.HwndDateFrom, isDate ? SW_SHOW : SW_HIDE);
    ShowWindow(g_App.HwndDateTo,   isDate ? SW_SHOW : SW_HIDE);
    ShowWindow(g_App.HwndConvCat,  isConv ? SW_SHOW : SW_HIDE);
    ShowWindow(g_App.HwndConvFrom, isConv ? SW_SHOW : SW_HIDE);
    ShowWindow(g_App.HwndConvTo,   isConv ? SW_SHOW : SW_HIDE);
    for (i = 0; i < CALC11_MAX_EQUATIONS; ++i)
        ShowWindow(g_App.HwndGraphEq[i], isGraph ? SW_SHOW : SW_HIDE);
}

static void RebuildLayout(void)
{
    RECT rc;
    int w, h, pad, gap, topBarH, sideW, mainW;

    if (!g_App.Hwnd)
        return;

    GetClientRect(g_App.Hwnd, &rc);
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;
    pad = Calc11_Scale(6);
    gap = Calc11_Scale(3);
    topBarH = Calc11_Scale(42);

    g_App.ButtonCount = 0;

    /* Docked History/Memory side panel when window width >= 560px (per MainPage.xaml DockVisible trigger) */
    sideW = (w >= Calc11_Scale(560) && g_App.Mode != MODE_GRAPHING && g_App.Mode != MODE_DATE) ? Calc11_Scale(240) : 0;
    mainW = w - sideW;

    if (sideW > 0)
    {
        SetRect(&g_App.RcSidePanel, mainW, 0, w, h);
        AddBtn(BID_TAB_HISTORY, L"History", BTN_SUBTLE, mainW + pad, pad, Calc11_Scale(80), Calc11_Scale(30), TRUE, !g_App.ShowMemoryTab);
        AddBtn(BID_TAB_MEMORY,  L"Memory",  BTN_SUBTLE, mainW + pad + Calc11_Scale(86), pad, Calc11_Scale(80), Calc11_Scale(30), TRUE, g_App.ShowMemoryTab);
    }
    else
    {
        SetRectEmpty(&g_App.RcSidePanel);
    }

    /* Hamburger & Keep-on-Top buttons (MainPage.xaml) */
    AddBtn(BID_HAMBURGER, L"\x2261", BTN_SUBTLE, pad, pad, Calc11_Scale(36), Calc11_Scale(32), TRUE, g_App.NavOpen);
    AddBtn(BID_AOT,       L"\x29C9", BTN_SUBTLE, mainW - pad - Calc11_Scale(36), pad, Calc11_Scale(36), Calc11_Scale(32), TRUE, g_App.AlwaysOnTop);

    /* Navigation drawer items when open */
    if (g_App.NavOpen)
    {
        int i;
        SetRect(&g_App.RcNavOverlay, 0, topBarH, min(mainW, Calc11_Scale(256)), h);
        for (i = 0; i < MODE_COUNT; ++i)
        {
            AddBtn(BID_NAV_BASE + i, g_ModeNames[i], BTN_SUBTLE,
                   Calc11_Scale(8), topBarH + Calc11_Scale(8) + i * Calc11_Scale(38),
                   (g_App.RcNavOverlay.right - g_App.RcNavOverlay.left) - Calc11_Scale(16),
                   Calc11_Scale(34), TRUE, g_App.Mode == (CALC11_MODE)i);
        }
    }
    else
    {
        SetRectEmpty(&g_App.RcNavOverlay);
    }

    ShowModeChildControls();

    if (g_App.Mode == MODE_STANDARD)
    {
        int dispH = max(Calc11_Scale(82), (h - topBarH) / 5);
        int memY = topBarH + dispH;
        int memH = Calc11_Scale(30);
        int memW = (mainW - pad * 2) / 5;
        int i;
        static const int memIds[5] = { BID_MEM_MC, BID_MEM_MR, BID_MEM_MPLUS, BID_MEM_MMINUS, BID_MEM_MS };
        static const PCWSTR memLbls[5] = { L"MC", L"MR", L"M+", L"M-", L"MS" };

        SetRect(&g_App.RcDisplay, pad, topBarH, mainW - pad, memY);
        for (i = 0; i < 5; ++i)
        {
            BOOL en = (i >= 2) || (g_App.MemoryCount > 0);
            AddBtn(memIds[i], memLbls[i], BTN_SUBTLE, pad + i * memW, memY, memW - gap, memH, en, FALSE);
        }

        static const int stdIds[24] = {
            BID_PERCENT, BID_CE,      BID_CLEAR,   BID_BACK,
            BID_INV,     BID_SQR,     BID_SQRT,    BID_DIV,
            BID_NUM_7,   BID_NUM_8,   BID_NUM_9,   BID_MUL,
            BID_NUM_4,   BID_NUM_5,   BID_NUM_6,   BID_SUB,
            BID_NUM_1,   BID_NUM_2,   BID_NUM_3,   BID_ADD,
            BID_NEGATE,  BID_NUM_0,   BID_DECIMAL, BID_EQUALS
        };
        static const PCWSTR stdLbls[24] = {
            L"%",    L"CE",   L"C",           L"\x232B",
            L"1/x",  L"x\x00B2", L"\x221A" L"x", L"\x00F7",
            L"7",    L"8",    L"9",           L"\x00D7",
            L"4",    L"5",    L"6",           L"-",
            L"1",    L"2",    L"3",           L"+",
            L"+/-",  L"0",    L".",           L"="
        };
        static const CALC11_BTN_KIND stdKinds[24] = {
            BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR,
            BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR,
            BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,   BTN_OPERATOR,
            BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,   BTN_OPERATOR,
            BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,   BTN_OPERATOR,
            BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,   BTN_ACCENT
        };
        RECT gridRc = { pad, memY + memH + gap, mainW - pad, h - pad };
        AddGridBtns(stdIds, stdLbls, stdKinds, 6, 4, gridRc, gap);
    }
    else if (g_App.Mode == MODE_SCIENTIFIC)
    {
        int dispH = max(Calc11_Scale(76), (h - topBarH) / 6);
        int barY = topBarH + dispH;
        int barH = Calc11_Scale(28);
        SetRect(&g_App.RcDisplay, pad, topBarH, mainW - pad, barY);

        AddBtn(BID_DEG_RAD, g_App.Radians ? L"RAD" : L"DEG", BTN_SUBTLE, pad, barY, Calc11_Scale(54), barH, TRUE, g_App.Radians);
        AddBtn(BID_HYP,     L"HYP", BTN_SUBTLE, pad + Calc11_Scale(58), barY, Calc11_Scale(54), barH, TRUE, g_App.HypFn);
        AddBtn(BID_MEM_MC,  L"MC",  BTN_SUBTLE, pad + Calc11_Scale(120), barY, Calc11_Scale(42), barH, g_App.MemoryCount > 0, FALSE);
        AddBtn(BID_MEM_MR,  L"MR",  BTN_SUBTLE, pad + Calc11_Scale(164), barY, Calc11_Scale(42), barH, g_App.MemoryCount > 0, FALSE);
        AddBtn(BID_MEM_MS,  L"MS",  BTN_SUBTLE, pad + Calc11_Scale(208), barY, Calc11_Scale(42), barH, TRUE, FALSE);

        static const int sciIds[35] = {
            BID_2ND,   BID_PI,    BID_E,     BID_CLEAR,   BID_BACK,
            BID_SQR,   BID_INV,   BID_ABS,   BID_EXP10,   BID_MOD,
            BID_SQRT,  BID_SIN,   BID_COS,   BID_TAN,     BID_FACT,
            BID_POW,   BID_NUM_7, BID_NUM_8, BID_NUM_9,   BID_DIV,
            BID_EXP10, BID_NUM_4, BID_NUM_5, BID_NUM_6,   BID_MUL,
            BID_LOG,   BID_NUM_1, BID_NUM_2, BID_NUM_3,   BID_SUB,
            BID_LN,    BID_NEGATE,BID_NUM_0, BID_DECIMAL, BID_EQUALS
        };
        static const PCWSTR sciLbls[35] = {
            L"2nd",      L"\x03C0", L"e",   L"C",     L"\x232B",
            L"x\x00B2",  L"1/x",    L"|x|", L"10\x02E3", L"mod",
            L"\x221A" L"x", L"sin", L"cos", L"tan",   L"n!",
            L"x\x02B8",  L"7",      L"8",   L"9",     L"\x00F7",
            L"x\x00B3",  L"4",      L"5",   L"6",     L"\x00D7",
            L"log",      L"1",      L"2",   L"3",     L"-",
            L"ln",       L"+/-",    L"0",   L".",     L"="
        };
        static const CALC11_BTN_KIND sciKinds[35] = {
            BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR,
            BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR,
            BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR,
            BTN_OPERATOR, BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,   BTN_OPERATOR,
            BTN_OPERATOR, BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,   BTN_OPERATOR,
            BTN_OPERATOR, BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,   BTN_OPERATOR,
            BTN_OPERATOR, BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,   BTN_ACCENT
        };
        RECT gridRc = { pad, barY + barH + gap, mainW - pad, h - pad };
        AddGridBtns(sciIds, sciLbls, sciKinds, 7, 5, gridRc, gap);
    }
    else if (g_App.Mode == MODE_PROGRAMMER)
    {
        int dispH = Calc11_Scale(62);
        int radY = topBarH + dispH;
        int radRowH = Calc11_Scale(22);
        int barY = radY + radRowH * 4 + gap;
        int barH = Calc11_Scale(28);
        PCWSTR wordLbl = (g_App.ProgBits == 64) ? L"QWORD" :
                         (g_App.ProgBits == 32) ? L"DWORD" :
                         (g_App.ProgBits == 16) ? L"WORD"  : L"BYTE";

        SetRect(&g_App.RcDisplay, pad, topBarH, mainW - pad, radY);

        AddBtn(BID_RADIX_HEX, L"HEX", BTN_SUBTLE, pad, radY + 0 * radRowH, mainW - pad * 2, radRowH - 1, TRUE, g_App.ProgRadix == 16);
        AddBtn(BID_RADIX_DEC, L"DEC", BTN_SUBTLE, pad, radY + 1 * radRowH, mainW - pad * 2, radRowH - 1, TRUE, g_App.ProgRadix == 10);
        AddBtn(BID_RADIX_OCT, L"OCT", BTN_SUBTLE, pad, radY + 2 * radRowH, mainW - pad * 2, radRowH - 1, TRUE, g_App.ProgRadix == 8);
        AddBtn(BID_RADIX_BIN, L"BIN", BTN_SUBTLE, pad, radY + 3 * radRowH, mainW - pad * 2, radRowH - 1, TRUE, g_App.ProgRadix == 2);

        AddBtn(BID_WORD_SIZE, wordLbl, BTN_SUBTLE, pad, barY, Calc11_Scale(76), barH, TRUE, FALSE);

        static const int progIds[30] = {
            BID_HEX_A, BID_BIT_LSH, BID_BIT_RSH, BID_CLEAR,   BID_BACK,
            BID_HEX_B, BID_BIT_AND, BID_BIT_OR,  BID_BIT_XOR, BID_BIT_NOT,
            BID_HEX_C, BID_NUM_7,   BID_NUM_8,   BID_NUM_9,   BID_DIV,
            BID_HEX_D, BID_NUM_4,   BID_NUM_5,   BID_NUM_6,   BID_MUL,
            BID_HEX_E, BID_NUM_1,   BID_NUM_2,   BID_NUM_3,   BID_SUB,
            BID_HEX_F, BID_NEGATE,  BID_NUM_0,   BID_ADD,     BID_EQUALS
        };
        static const PCWSTR progLbls[30] = {
            L"A", L"<<",  L">>", L"C",   L"\x232B",
            L"B", L"AND", L"OR", L"XOR", L"NOT",
            L"C", L"7",   L"8",  L"9",   L"\x00F7",
            L"D", L"4",   L"5",  L"6",   L"\x00D7",
            L"E", L"1",   L"2",  L"3",   L"-",
            L"F", L"+/-", L"0",  L"+",   L"="
        };
        static const CALC11_BTN_KIND progKinds[30] = {
            BTN_NUMBER, BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR,
            BTN_NUMBER, BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR,
            BTN_NUMBER, BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,   BTN_OPERATOR,
            BTN_NUMBER, BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,   BTN_OPERATOR,
            BTN_NUMBER, BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,   BTN_OPERATOR,
            BTN_NUMBER, BTN_NUMBER,   BTN_NUMBER,   BTN_OPERATOR, BTN_ACCENT
        };
        RECT gridRc = { pad, barY + barH + gap, mainW - pad, h - pad };
        AddGridBtns(progIds, progLbls, progKinds, 6, 5, gridRc, gap);
    }
    else if (g_App.Mode == MODE_GRAPHING)
    {
        int i;
        int eqTop = h - Calc11_Scale(136);
        int canvasBottom = eqTop - Calc11_Scale(36);
        int toolY = canvasBottom + Calc11_Scale(4);
        int toolH = Calc11_Scale(28);
        int bw = Calc11_Scale(44);

        SetRect(&g_App.RcGraphCanvas, pad, topBarH, w - pad, max(topBarH + Calc11_Scale(120), canvasBottom));

        AddBtn(BID_GRAPH_ZOOM_IN,  L"+",     BTN_OPERATOR, pad,                  toolY, bw, toolH, TRUE, FALSE);
        AddBtn(BID_GRAPH_ZOOM_OUT, L"-",     BTN_OPERATOR, pad + (bw + gap) * 1, toolY, bw, toolH, TRUE, FALSE);
        AddBtn(BID_GRAPH_RESET,    L"Reset", BTN_OPERATOR, pad + (bw + gap) * 2, toolY, Calc11_Scale(56), toolH, TRUE, FALSE);
        AddBtn(BID_GRAPH_LEFT,     L"\x2190",BTN_OPERATOR, pad + (bw + gap) * 3 + Calc11_Scale(14), toolY, bw, toolH, TRUE, FALSE);
        AddBtn(BID_GRAPH_RIGHT,    L"\x2192",BTN_OPERATOR, pad + (bw + gap) * 4 + Calc11_Scale(14), toolY, bw, toolH, TRUE, FALSE);
        AddBtn(BID_GRAPH_UP,       L"\x2191",BTN_OPERATOR, pad + (bw + gap) * 5 + Calc11_Scale(14), toolY, bw, toolH, TRUE, FALSE);
        AddBtn(BID_GRAPH_DOWN,     L"\x2193",BTN_OPERATOR, pad + (bw + gap) * 6 + Calc11_Scale(14), toolY, bw, toolH, TRUE, FALSE);
        AddBtn(BID_DEG_RAD, g_App.Radians ? L"RAD" : L"DEG", BTN_SUBTLE, w - pad - Calc11_Scale(56), toolY, Calc11_Scale(56), toolH, TRUE, g_App.Radians);

        for (i = 0; i < CALC11_MAX_EQUATIONS; ++i)
        {
            static const PCWSTR eqTags[4] = { L"f1(x)", L"f2(x)", L"f3(x)", L"f4(x)" };
            int ry = eqTop + i * Calc11_Scale(31);
            AddBtn(BID_GRAPH_TOGGLE_1 + i, eqTags[i], BTN_SUBTLE, pad, ry, Calc11_Scale(56), Calc11_Scale(26), TRUE, g_Graph.Enabled[i]);
            if (g_App.HwndGraphEq[i])
                MoveWindow(g_App.HwndGraphEq[i], pad + Calc11_Scale(62), ry + 1, w - pad * 2 - Calc11_Scale(64), Calc11_Scale(24), TRUE);
        }
    }
    else if (g_App.Mode == MODE_DATE)
    {
        int y = topBarH + Calc11_Scale(28);
        SetRectEmpty(&g_App.RcDisplay);
        if (g_App.HwndDateFrom)
            MoveWindow(g_App.HwndDateFrom, pad + Calc11_Scale(10), y + Calc11_Scale(24), Calc11_Scale(220), Calc11_Scale(28), TRUE);
        if (g_App.HwndDateTo)
            MoveWindow(g_App.HwndDateTo, pad + Calc11_Scale(10), y + Calc11_Scale(92), Calc11_Scale(220), Calc11_Scale(28), TRUE);
        UpdateDateDiff();
    }
    else if (g_App.Mode == MODE_CONVERTER)
    {
        int convTop = topBarH + Calc11_Scale(4);
        int gridTop = topBarH + Calc11_Scale(174);
        SetRect(&g_App.RcDisplay, pad, convTop, mainW - pad, gridTop - gap);

        if (g_App.HwndConvCat)
            MoveWindow(g_App.HwndConvCat, pad + Calc11_Scale(6), convTop + Calc11_Scale(4), mainW - pad * 2 - Calc11_Scale(12), Calc11_Scale(24), TRUE);
        if (g_App.HwndConvFrom)
            MoveWindow(g_App.HwndConvFrom, pad + Calc11_Scale(6), convTop + Calc11_Scale(68), mainW - pad * 2 - Calc11_Scale(12), Calc11_Scale(24), TRUE);
        if (g_App.HwndConvTo)
            MoveWindow(g_App.HwndConvTo, pad + Calc11_Scale(6), convTop + Calc11_Scale(136), mainW - pad * 2 - Calc11_Scale(12), Calc11_Scale(24), TRUE);

        static const int convIds[15] = {
            BID_NONE,   BID_CE,    BID_BACK,
            BID_NUM_7,  BID_NUM_8, BID_NUM_9,
            BID_NUM_4,  BID_NUM_5, BID_NUM_6,
            BID_NUM_1,  BID_NUM_2, BID_NUM_3,
            BID_NEGATE, BID_NUM_0, BID_DECIMAL
        };
        static const PCWSTR convLbls[15] = {
            L"",    L"CE", L"\x232B",
            L"7",   L"8",  L"9",
            L"4",   L"5",  L"6",
            L"1",   L"2",  L"3",
            L"+/-", L"0",  L"."
        };
        static const CALC11_BTN_KIND convKinds[15] = {
            BTN_OPERATOR, BTN_OPERATOR, BTN_OPERATOR,
            BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,
            BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,
            BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER,
            BTN_NUMBER,   BTN_NUMBER,   BTN_NUMBER
        };
        RECT gridRc = { pad, gridTop, mainW - pad, h - pad };
        AddGridBtns(convIds, convLbls, convKinds, 5, 3, gridRc, gap);
        UpdateConversion();
    }
}

/* ================================================================== */
/*  Calculator Operations                                              */
/* ================================================================== */

static double ApplyBinaryOp(int op, double a, double b)
{
    LONGLONG ia = (LONGLONG)a;
    LONGLONG ib = (LONGLONG)b;

    switch (op)
    {
    case BID_ADD: return a + b;
    case BID_SUB: return a - b;
    case BID_MUL: return a * b;
    case BID_DIV: return (b == 0.0) ? (0.0 / 0.0) : (a / b);
    case BID_MOD: return (b == 0.0) ? (0.0 / 0.0) : fmod(a, b);
    case BID_POW: return pow(a, b);
    case BID_BIT_AND: return (double)MaskProgVal(ia & ib);
    case BID_BIT_OR:  return (double)MaskProgVal(ia | ib);
    case BID_BIT_XOR: return (double)MaskProgVal(ia ^ ib);
    case BID_BIT_LSH: return (double)MaskProgVal(ia << (ib & 63));
    case BID_BIT_RSH: return (double)MaskProgVal(ia >> (ib & 63));
    default: return b;
    }
}

static PCWSTR OpSymbol(int op)
{
    switch (op)
    {
    case BID_ADD: return L"+";
    case BID_SUB: return L"-";
    case BID_MUL: return L"\x00D7";
    case BID_DIV: return L"\x00F7";
    case BID_MOD: return L"mod";
    case BID_POW: return L"^";
    case BID_BIT_AND: return L"AND";
    case BID_BIT_OR:  return L"OR";
    case BID_BIT_XOR: return L"XOR";
    case BID_BIT_LSH: return L"<<";
    case BID_BIT_RSH: return L">>";
    default: return L"";
    }
}

static void AppendDigit(WCHAR ch)
{
    if (g_App.ErrorState)
    {
        g_App.ErrorState = FALSE;
        StringCchCopyW(g_App.InputBuf, ARRAYSIZE(g_App.InputBuf), L"0");
        g_App.ExprText[0] = L'\0';
    }
    if (g_App.NewEntry)
    {
        g_App.InputBuf[0] = ch;
        g_App.InputBuf[1] = L'\0';
        g_App.NewEntry = FALSE;
    }
    else
    {
        if (wcscmp(g_App.InputBuf, L"0") == 0 && ch != L'.')
        {
            g_App.InputBuf[0] = ch;
            g_App.InputBuf[1] = L'\0';
        }
        else if (wcslen(g_App.InputBuf) < 32)
        {
            size_t len = wcslen(g_App.InputBuf);
            g_App.InputBuf[len] = ch;
            g_App.InputBuf[len + 1] = L'\0';
        }
    }

    if (g_App.Mode == MODE_PROGRAMMER)
    {
        g_App.ProgVal = MaskProgVal(_wcstoi64(g_App.InputBuf, NULL, g_App.ProgRadix));
    }
    else if (g_App.Mode == MODE_CONVERTER)
    {
        UpdateConversion();
    }
}

static void HandleButtonPress(int id)
{
    double cur;

    if (id == BID_HAMBURGER)
    {
        g_App.NavOpen = !g_App.NavOpen;
        RebuildLayout();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_AOT)
    {
        g_App.AlwaysOnTop = !g_App.AlwaysOnTop;
        SetWindowPos(g_App.Hwnd, g_App.AlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                     0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        RebuildLayout();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_TAB_HISTORY || id == BID_TAB_MEMORY)
    {
        g_App.ShowMemoryTab = (id == BID_TAB_MEMORY);
        RebuildLayout();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id >= BID_NAV_BASE && id < BID_NAV_BASE + MODE_COUNT)
    {
        g_App.Mode = (CALC11_MODE)(id - BID_NAV_BASE);
        g_App.NavOpen = FALSE;
        StringCchCopyW(g_App.InputBuf, ARRAYSIZE(g_App.InputBuf), L"0");
        g_App.ExprText[0] = L'\0';
        g_App.PendingOp = BID_NONE;
        g_App.NewEntry = TRUE;
        g_App.ProgVal = 0;
        RebuildLayout();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }

    /* Graphing actions */
    if (id == BID_GRAPH_ZOOM_IN)  { Graph_Zoom(&g_Graph, 0.75); InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_GRAPH_ZOOM_OUT) { Graph_Zoom(&g_Graph, 1.3333); InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_GRAPH_RESET)    { Graph_ResetView(&g_Graph); InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_GRAPH_LEFT)     { Graph_Pan(&g_Graph, -0.15, 0.0); InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_GRAPH_RIGHT)    { Graph_Pan(&g_Graph,  0.15, 0.0); InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_GRAPH_UP)       { Graph_Pan(&g_Graph,  0.0,  0.15); InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_GRAPH_DOWN)     { Graph_Pan(&g_Graph,  0.0, -0.15); InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id >= BID_GRAPH_TOGGLE_1 && id <= BID_GRAPH_TOGGLE_4)
    {
        int eq = id - BID_GRAPH_TOGGLE_1;
        g_Graph.Enabled[eq] = !g_Graph.Enabled[eq];
        RebuildLayout();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }

    /* Programmer radix & word size */
    if (id >= BID_RADIX_HEX && id <= BID_RADIX_BIN)
    {
        g_App.ProgRadix = (id == BID_RADIX_HEX) ? 16 :
                          (id == BID_RADIX_DEC) ? 10 :
                          (id == BID_RADIX_OCT) ? 8  : 2;
        FormatRadix(g_App.ProgVal, g_App.ProgRadix, g_App.InputBuf, ARRAYSIZE(g_App.InputBuf));
        RebuildLayout();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_WORD_SIZE)
    {
        g_App.ProgBits = (g_App.ProgBits == 64) ? 32 :
                         (g_App.ProgBits == 32) ? 16 :
                         (g_App.ProgBits == 16) ? 8  : 64;
        g_App.ProgVal = MaskProgVal(g_App.ProgVal);
        FormatRadix(g_App.ProgVal, g_App.ProgRadix, g_App.InputBuf, ARRAYSIZE(g_App.InputBuf));
        RebuildLayout();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }

    /* Scientific toggles */
    if (id == BID_DEG_RAD) { g_App.Radians = !g_App.Radians; RebuildLayout(); InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_HYP)     { g_App.HypFn   = !g_App.HypFn;   RebuildLayout(); InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_2ND)     { g_App.SecondFn = !g_App.SecondFn; RebuildLayout(); InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }

    /* Memory buttons */
    if (id == BID_MEM_MC)
    {
        g_App.MemoryCount = 0;
        RebuildLayout();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_MEM_MR && g_App.MemoryCount > 0)
    {
        SetCurrentVal(g_App.Memory[0]);
        g_App.NewEntry = TRUE;
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_MEM_MS)
    {
        if (g_App.MemoryCount < CALC11_MAX_MEMORY)
        {
            memmove(&g_App.Memory[1], &g_App.Memory[0], sizeof(double) * g_App.MemoryCount);
            g_App.MemoryCount++;
        }
        g_App.Memory[0] = GetCurrentVal();
        g_App.NewEntry = TRUE;
        RebuildLayout();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_MEM_MPLUS || id == BID_MEM_MMINUS)
    {
        double delta = (id == BID_MEM_MPLUS) ? GetCurrentVal() : -GetCurrentVal();
        if (g_App.MemoryCount == 0)
        {
            g_App.Memory[0] = delta;
            g_App.MemoryCount = 1;
        }
        else
        {
            g_App.Memory[0] += delta;
        }
        g_App.NewEntry = TRUE;
        RebuildLayout();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }

    /* Digit & Hex buttons */
    if (id >= BID_NUM_0 && id <= BID_NUM_9)
    {
        AppendDigit((WCHAR)(L'0' + (id - BID_NUM_0)));
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id >= BID_HEX_A && id <= BID_HEX_F)
    {
        AppendDigit((WCHAR)(L'A' + (id - BID_HEX_A)));
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_DECIMAL)
    {
        if (g_App.NewEntry)
        {
            StringCchCopyW(g_App.InputBuf, ARRAYSIZE(g_App.InputBuf), L"0.");
            g_App.NewEntry = FALSE;
        }
        else if (!wcschr(g_App.InputBuf, L'.'))
        {
            StringCchCatW(g_App.InputBuf, ARRAYSIZE(g_App.InputBuf), L".");
        }
        if (g_App.Mode == MODE_CONVERTER) UpdateConversion();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }

    /* Clear / CE / Backspace */
    if (id == BID_CLEAR)
    {
        StringCchCopyW(g_App.InputBuf, ARRAYSIZE(g_App.InputBuf), L"0");
        g_App.ExprText[0] = L'\0';
        g_App.AccVal = 0.0;
        g_App.PendingOp = BID_NONE;
        g_App.NewEntry = TRUE;
        g_App.ErrorState = FALSE;
        g_App.ProgVal = 0;
        if (g_App.Mode == MODE_CONVERTER) UpdateConversion();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_CE)
    {
        StringCchCopyW(g_App.InputBuf, ARRAYSIZE(g_App.InputBuf), L"0");
        g_App.NewEntry = TRUE;
        g_App.ErrorState = FALSE;
        g_App.ProgVal = 0;
        if (g_App.Mode == MODE_CONVERTER) UpdateConversion();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_BACK)
    {
        if (!g_App.NewEntry && !g_App.ErrorState)
        {
            size_t len = wcslen(g_App.InputBuf);
            if (len <= 1 || (len == 2 && g_App.InputBuf[0] == L'-'))
                StringCchCopyW(g_App.InputBuf, ARRAYSIZE(g_App.InputBuf), L"0");
            else
                g_App.InputBuf[len - 1] = L'\0';

            if (g_App.Mode == MODE_PROGRAMMER)
                g_App.ProgVal = MaskProgVal(_wcstoi64(g_App.InputBuf, NULL, g_App.ProgRadix));
            else if (g_App.Mode == MODE_CONVERTER)
                UpdateConversion();
        }
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }

    cur = GetCurrentVal();

    /* Unary operations */
    if (id == BID_NEGATE)
    {
        SetCurrentVal(-cur);
        if (g_App.Mode == MODE_CONVERTER) UpdateConversion();
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_PERCENT)
    {
        SetCurrentVal((g_App.PendingOp != BID_NONE) ? (g_App.AccVal * cur / 100.0) : (cur / 100.0));
        g_App.NewEntry = TRUE;
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_INV)  { SetCurrentVal(1.0 / cur); g_App.NewEntry = TRUE; InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_SQR)  { SetCurrentVal(cur * cur); g_App.NewEntry = TRUE; InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_SQRT) { SetCurrentVal(cur < 0.0 ? (0.0 / 0.0) : sqrt(cur)); g_App.NewEntry = TRUE; InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_ABS)  { SetCurrentVal(fabs(cur)); g_App.NewEntry = TRUE; InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_EXP10){ SetCurrentVal(g_App.SecondFn ? (cur * cur * cur) : pow(10.0, cur)); g_App.NewEntry = TRUE; InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_LOG)  { SetCurrentVal(cur <= 0.0 ? (0.0 / 0.0) : log10(cur)); g_App.NewEntry = TRUE; InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_LN)   { SetCurrentVal(cur <= 0.0 ? (0.0 / 0.0) : log(cur)); g_App.NewEntry = TRUE; InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_PI)   { SetCurrentVal(3.14159265358979323846); g_App.NewEntry = TRUE; InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_E)    { SetCurrentVal(2.71828182845904523536); g_App.NewEntry = TRUE; InvalidateRect(g_App.Hwnd, NULL, FALSE); return; }
    if (id == BID_BIT_NOT)
    {
        g_App.ProgVal = MaskProgVal(~g_App.ProgVal);
        FormatRadix(g_App.ProgVal, g_App.ProgRadix, g_App.InputBuf, ARRAYSIZE(g_App.InputBuf));
        g_App.NewEntry = TRUE;
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_FACT)
    {
        double f = 1.0;
        int n = (int)cur, k;
        if (n < 0 || n > 170) f = 0.0 / 0.0;
        else for (k = 2; k <= n; ++k) f *= k;
        SetCurrentVal(f);
        g_App.NewEntry = TRUE;
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
    if (id == BID_SIN || id == BID_COS || id == BID_TAN)
    {
        double a = g_App.Radians ? cur : (cur * 3.14159265358979323846 / 180.0);
        double r = 0.0;
        if (g_App.HypFn)
            r = (id == BID_SIN) ? sinh(cur) : (id == BID_COS) ? cosh(cur) : tanh(cur);
        else
            r = (id == BID_SIN) ? sin(a) : (id == BID_COS) ? cos(a) : tan(a);
        SetCurrentVal(r);
        g_App.NewEntry = TRUE;
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }

    /* Binary operators */
    if (id == BID_ADD || id == BID_SUB || id == BID_MUL || id == BID_DIV ||
        id == BID_MOD || id == BID_POW || id == BID_BIT_AND || id == BID_BIT_OR ||
        id == BID_BIT_XOR || id == BID_BIT_LSH || id == BID_BIT_RSH)
    {
        if (g_App.PendingOp != BID_NONE && !g_App.NewEntry)
        {
            g_App.AccVal = ApplyBinaryOp(g_App.PendingOp, g_App.AccVal, cur);
            SetCurrentVal(g_App.AccVal);
        }
        else
        {
            g_App.AccVal = cur;
        }
        g_App.PendingOp = id;
        g_App.NewEntry = TRUE;
        StringCchPrintfW(g_App.ExprText, ARRAYSIZE(g_App.ExprText), L"%s %s", g_App.InputBuf, OpSymbol(id));
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }

    /* Equals */
    if (id == BID_EQUALS)
    {
        if (g_App.PendingOp != BID_NONE)
        {
            WCHAR lhsBuf[64], rhsBuf[64], histExpr[128];
            FormatNumber(g_App.AccVal, lhsBuf, ARRAYSIZE(lhsBuf));
            StringCchCopyW(rhsBuf, ARRAYSIZE(rhsBuf), g_App.InputBuf);

            double res = ApplyBinaryOp(g_App.PendingOp, g_App.AccVal, cur);
            StringCchPrintfW(histExpr, ARRAYSIZE(histExpr), L"%s %s %s =", lhsBuf, OpSymbol(g_App.PendingOp), rhsBuf);
            StringCchCopyW(g_App.ExprText, ARRAYSIZE(g_App.ExprText), histExpr);
            SetCurrentVal(res);
            PushHistory(histExpr, g_App.InputBuf, res);
            g_App.AccVal = res;
            g_App.PendingOp = BID_NONE;
            g_App.NewEntry = TRUE;
        }
        InvalidateRect(g_App.Hwnd, NULL, FALSE);
        return;
    }
}

/* ================================================================== */
/*  Owner-Drawn Painting                                               */
/* ================================================================== */

static void PaintCalcButton(HDC hdc, const CALC_BTN *b)
{
    COLORREF fill, border, textCol;
    HFONT font = g_Theme.FontOpButton;
    int radius = Calc11_Scale(4);
    BOOL isHot = (b->Id == g_App.HotBtnId);
    BOOL isPressed = (b->Id == g_App.PressedBtnId);

    if (b->Kind == BTN_NUMBER)
    {
        font = g_Theme.FontNumButton;
        fill = isPressed ? g_Theme.NumFillPressed : (isHot ? g_Theme.NumFillHover : g_Theme.NumFillDefault);
        border = g_Theme.NumBorder;
        textCol = b->Enabled ? g_Theme.TextPrimary : g_Theme.TextDisabled;
    }
    else if (b->Kind == BTN_OPERATOR)
    {
        fill = isPressed ? g_Theme.AltFillPressed : (isHot ? g_Theme.AltFillHover : g_Theme.AltFillDefault);
        border = g_Theme.NumBorder;
        textCol = b->Enabled ? g_Theme.TextPrimary : g_Theme.TextDisabled;
    }
    else if (b->Kind == BTN_ACCENT)
    {
        font = g_Theme.FontNumButton;
        fill = isPressed ? g_Theme.AccentPressed : (isHot ? g_Theme.AccentHover : g_Theme.Accent);
        border = fill;
        textCol = g_Theme.AccentText;
    }
    else /* BTN_SUBTLE / BTN_TOGGLE */
    {
        font = g_Theme.FontBodyBold;
        fill = isPressed ? g_Theme.SubtlePressed : (isHot ? g_Theme.SubtleHover : g_Theme.AppBackground);
        if (g_App.NavOpen && b->Id >= BID_NAV_BASE && b->Id < BID_NAV_BASE + MODE_COUNT)
            fill = isPressed ? g_Theme.SubtlePressed : (isHot ? g_Theme.SubtleHover : g_Theme.NavPaneBackground);
        border = fill;
        textCol = b->Enabled ? g_Theme.TextPrimary : g_Theme.TextDisabled;
    }

    /* Programmer radix rows custom drawing (CalculatorProgrammerOperators.xaml ProgModeRadioButtonStyle) */
    if (b->Id >= BID_RADIX_HEX && b->Id <= BID_RADIX_BIN)
    {
        WCHAR valBuf[72];
        int rx = (b->Id == BID_RADIX_HEX) ? 16 : (b->Id == BID_RADIX_DEC) ? 10 : (b->Id == BID_RADIX_OCT) ? 8 : 2;
        RECT pill, lblRc, valRc;

        Calc11_DrawRoundRect(hdc, &b->Rc, radius, fill, border);
        if (b->Toggled)
        {
            SetRect(&pill, b->Rc.left + Calc11_Scale(3), b->Rc.top + Calc11_Scale(4),
                    b->Rc.left + Calc11_Scale(6), b->Rc.bottom - Calc11_Scale(4));
            Calc11_DrawRoundRect(hdc, &pill, 2, g_Theme.Accent, g_Theme.Accent);
        }
        SetRect(&lblRc, b->Rc.left + Calc11_Scale(12), b->Rc.top, b->Rc.left + Calc11_Scale(54), b->Rc.bottom);
        SetRect(&valRc, b->Rc.left + Calc11_Scale(58), b->Rc.top, b->Rc.right - Calc11_Scale(8), b->Rc.bottom);
        FormatRadix(g_App.ProgVal, rx, valBuf, ARRAYSIZE(valBuf));

        SelectObject(hdc, g_Theme.FontSmall);
        SetTextColor(hdc, b->Toggled ? g_Theme.Accent : g_Theme.TextSecondary);
        DrawTextW(hdc, b->Label, -1, &lblRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        SelectObject(hdc, g_Theme.FontMono);
        SetTextColor(hdc, g_Theme.TextPrimary);
        DrawTextW(hdc, valBuf, -1, &valRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        return;
    }

    /* Graphing equation color badge toggle */
    if (b->Id >= BID_GRAPH_TOGGLE_1 && b->Id <= BID_GRAPH_TOGGLE_4)
    {
        int eq = b->Id - BID_GRAPH_TOGGLE_1;
        COLORREF eqCol = g_Theme.EquationBrush[eq];
        Calc11_DrawRoundRect(hdc, &b->Rc, radius, b->Toggled ? eqCol : fill, eqCol);
        SelectObject(hdc, g_Theme.FontBodyBold);
        SetTextColor(hdc, b->Toggled ? RGB(0xFF, 0xFF, 0xFF) : g_Theme.TextSecondary);
        RECT trc = b->Rc;
        DrawTextW(hdc, b->Label, -1, &trc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        return;
    }

    Calc11_DrawRoundRect(hdc, &b->Rc, radius, fill, border);

    if (b->Toggled)
    {
        RECT bar;
        if (b->Id >= BID_NAV_BASE && b->Id < BID_NAV_BASE + MODE_COUNT)
            SetRect(&bar, b->Rc.left + Calc11_Scale(2), b->Rc.top + Calc11_Scale(7),
                    b->Rc.left + Calc11_Scale(5), b->Rc.bottom - Calc11_Scale(7));
        else
            SetRect(&bar, b->Rc.left + Calc11_Scale(8), b->Rc.bottom - Calc11_Scale(3),
                    b->Rc.right - Calc11_Scale(8), b->Rc.bottom - Calc11_Scale(1));
        Calc11_DrawRoundRect(hdc, &bar, 2, g_Theme.Accent, g_Theme.Accent);
    }

    SelectObject(hdc, font);
    SetTextColor(hdc, textCol);
    RECT textRc = b->Rc;
    UINT fmt = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX;
    if (b->Id >= BID_NAV_BASE && b->Id < BID_NAV_BASE + MODE_COUNT)
    {
        textRc.left += Calc11_Scale(14);
        fmt = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX;
    }
    DrawTextW(hdc, b->Label, -1, &textRc, fmt);
}

static void PaintWindow(HWND hwnd, HDC targetDc)
{
    RECT rc;
    HDC hdc;
    HBITMAP hBmp;
    HGDIOBJ oldBmp, oldFont;
    HBRUSH hBg;
    int i, mainW;

    GetClientRect(hwnd, &rc);
    hdc = CreateCompatibleDC(targetDc);
    hBmp = CreateCompatibleBitmap(targetDc, rc.right, rc.bottom);
    oldBmp = SelectObject(hdc, hBmp);
    oldFont = SelectObject(hdc, g_Theme.FontBody);
    SetBkMode(hdc, TRANSPARENT);

    hBg = CreateSolidBrush(g_Theme.AppBackground);
    FillRect(hdc, &rc, hBg);
    DeleteObject(hBg);

    mainW = (g_App.RcSidePanel.right > g_App.RcSidePanel.left) ? g_App.RcSidePanel.left : rc.right;

    /* Category Title Header (MainPage.xaml CategoryNameTextBlockStyle) */
    {
        RECT hdrRc = { Calc11_Scale(48), Calc11_Scale(6), mainW - Calc11_Scale(48), Calc11_Scale(38) };
        SelectObject(hdc, g_Theme.FontHeader);
        SetTextColor(hdc, g_Theme.TextPrimary);
        DrawTextW(hdc, g_ModeNames[g_App.Mode], -1, &hdrRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    /* Main Calculation Display (Calculator.xaml ResultsStyle / ExpressionContainer) */
    if (g_App.Mode == MODE_STANDARD || g_App.Mode == MODE_SCIENTIFIC || g_App.Mode == MODE_PROGRAMMER)
    {
        RECT exprRc = { g_App.RcDisplay.left + Calc11_Scale(8), g_App.RcDisplay.top + Calc11_Scale(2),
                        g_App.RcDisplay.right - Calc11_Scale(8), g_App.RcDisplay.top + Calc11_Scale(24) };
        RECT valRc  = { g_App.RcDisplay.left + Calc11_Scale(8), exprRc.bottom,
                        g_App.RcDisplay.right - Calc11_Scale(8), g_App.RcDisplay.bottom - Calc11_Scale(2) };

        SelectObject(hdc, g_Theme.FontDisplayExpr);
        SetTextColor(hdc, g_Theme.TextSecondary);
        DrawTextW(hdc, g_App.ExprText, -1, &exprRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

        SelectObject(hdc, g_Theme.FontDisplayLarge);
        SetTextColor(hdc, g_Theme.TextPrimary);
        DrawTextW(hdc, g_App.InputBuf, -1, &valRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    else if (g_App.Mode == MODE_GRAPHING)
    {
        Graph_PaintCanvas(hdc, &g_App.RcGraphCanvas, &g_Graph, g_App.Radians);
    }
    else if (g_App.Mode == MODE_DATE)
    {
        int y = Calc11_Scale(48);
        RECT r1 = { Calc11_Scale(16), y, mainW - Calc11_Scale(16), y + Calc11_Scale(22) };
        RECT r2 = { Calc11_Scale(16), y + Calc11_Scale(68), mainW - Calc11_Scale(16), y + Calc11_Scale(90) };
        RECT r3 = { Calc11_Scale(16), y + Calc11_Scale(142), mainW - Calc11_Scale(16), y + Calc11_Scale(164) };
        RECT r4 = { Calc11_Scale(16), y + Calc11_Scale(166), mainW - Calc11_Scale(16), y + Calc11_Scale(210) };

        SelectObject(hdc, g_Theme.FontBodyBold);
        SetTextColor(hdc, g_Theme.TextSecondary);
        DrawTextW(hdc, L"From", -1, &r1, DT_LEFT | DT_SINGLELINE);
        DrawTextW(hdc, L"To", -1, &r2, DT_LEFT | DT_SINGLELINE);
        DrawTextW(hdc, L"Difference", -1, &r3, DT_LEFT | DT_SINGLELINE);

        SelectObject(hdc, g_Theme.FontHeader);
        SetTextColor(hdc, g_Theme.TextPrimary);
        DrawTextW(hdc, g_App.DateDiffText, -1, &r4, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    else if (g_App.Mode == MODE_CONVERTER)
    {
        int top = g_App.RcDisplay.top;
        RECT v1 = { g_App.RcDisplay.left + Calc11_Scale(8), top + Calc11_Scale(30),
                    g_App.RcDisplay.right - Calc11_Scale(8), top + Calc11_Scale(66) };
        RECT v2 = { g_App.RcDisplay.left + Calc11_Scale(8), top + Calc11_Scale(96),
                    g_App.RcDisplay.right - Calc11_Scale(8), top + Calc11_Scale(134) };
        SelectObject(hdc, g_Theme.FontHeader);
        SetTextColor(hdc, g_Theme.TextPrimary);
        DrawTextW(hdc, g_App.InputBuf, -1, &v1, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SetTextColor(hdc, g_Theme.Accent);
        DrawTextW(hdc, g_App.ConvResultText, -1, &v2, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    /* Docked History / Memory side panel */
    if (g_App.RcSidePanel.right > g_App.RcSidePanel.left)
    {
        RECT div = { g_App.RcSidePanel.left, 0, g_App.RcSidePanel.left + 1, rc.bottom };
        HBRUSH hDiv = CreateSolidBrush(g_Theme.CardBorder);
        FillRect(hdc, &div, hDiv);
        DeleteObject(hDiv);

        int y = Calc11_Scale(46);
        if (!g_App.ShowMemoryTab)
        {
            if (g_App.HistoryCount == 0)
            {
                RECT emptyRc = { g_App.RcSidePanel.left + Calc11_Scale(12), y, g_App.RcSidePanel.right - Calc11_Scale(12), y + Calc11_Scale(40) };
                SelectObject(hdc, g_Theme.FontBody);
                SetTextColor(hdc, g_Theme.TextSecondary);
                DrawTextW(hdc, L"There's no history yet.", -1, &emptyRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            }
            for (i = 0; i < g_App.HistoryCount && y < rc.bottom - Calc11_Scale(48); ++i)
            {
                RECT er = { g_App.RcSidePanel.left + Calc11_Scale(12), y, g_App.RcSidePanel.right - Calc11_Scale(12), y + Calc11_Scale(18) };
                RECT rr = { g_App.RcSidePanel.left + Calc11_Scale(12), y + Calc11_Scale(18), g_App.RcSidePanel.right - Calc11_Scale(12), y + Calc11_Scale(42) };
                SelectObject(hdc, g_Theme.FontSmall);
                SetTextColor(hdc, g_Theme.TextSecondary);
                DrawTextW(hdc, g_App.History[i].Expr, -1, &er, DT_RIGHT | DT_SINGLELINE | DT_END_ELLIPSIS);
                SelectObject(hdc, g_Theme.FontHeader);
                SetTextColor(hdc, g_Theme.TextPrimary);
                DrawTextW(hdc, g_App.History[i].Result, -1, &rr, DT_RIGHT | DT_SINGLELINE | DT_END_ELLIPSIS);
                y += Calc11_Scale(50);
            }
        }
        else
        {
            if (g_App.MemoryCount == 0)
            {
                RECT emptyRc = { g_App.RcSidePanel.left + Calc11_Scale(12), y, g_App.RcSidePanel.right - Calc11_Scale(12), y + Calc11_Scale(40) };
                SelectObject(hdc, g_Theme.FontBody);
                SetTextColor(hdc, g_Theme.TextSecondary);
                DrawTextW(hdc, L"There's nothing saved in memory.", -1, &emptyRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            }
            for (i = 0; i < g_App.MemoryCount && y < rc.bottom - Calc11_Scale(36); ++i)
            {
                WCHAR mbuf[64];
                FormatNumber(g_App.Memory[i], mbuf, ARRAYSIZE(mbuf));
                RECT mr = { g_App.RcSidePanel.left + Calc11_Scale(12), y, g_App.RcSidePanel.right - Calc11_Scale(12), y + Calc11_Scale(28) };
                SelectObject(hdc, g_Theme.FontHeader);
                SetTextColor(hdc, g_Theme.TextPrimary);
                DrawTextW(hdc, mbuf, -1, &mr, DT_RIGHT | DT_SINGLELINE | DT_END_ELLIPSIS);
                y += Calc11_Scale(34);
            }
        }
    }

    /* Paint non-drawer buttons first */
    for (i = 0; i < g_App.ButtonCount; ++i)
    {
        if (g_App.Buttons[i].Id >= BID_NAV_BASE && g_App.Buttons[i].Id < BID_NAV_BASE + MODE_COUNT)
            continue;
        PaintCalcButton(hdc, &g_App.Buttons[i]);
    }

    /* Paint NavigationView acrylic/mica drawer overlay on top when open */
    if (g_App.NavOpen)
    {
        Calc11_DrawRoundRect(hdc, &g_App.RcNavOverlay, Calc11_Scale(6), g_Theme.NavPaneBackground, g_Theme.CardBorder);
        for (i = 0; i < g_App.ButtonCount; ++i)
        {
            if (g_App.Buttons[i].Id >= BID_NAV_BASE && g_App.Buttons[i].Id < BID_NAV_BASE + MODE_COUNT)
                PaintCalcButton(hdc, &g_App.Buttons[i]);
        }
    }

    BitBlt(targetDc, 0, 0, rc.right, rc.bottom, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, oldFont);
    SelectObject(hdc, oldBmp);
    DeleteObject(hBmp);
    DeleteDC(hdc);
}

static int HitTestButtons(POINT pt)
{
    int i;
    if (g_App.NavOpen)
    {
        for (i = 0; i < g_App.ButtonCount; ++i)
        {
            if ((g_App.Buttons[i].Id == BID_HAMBURGER ||
                 (g_App.Buttons[i].Id >= BID_NAV_BASE && g_App.Buttons[i].Id < BID_NAV_BASE + MODE_COUNT)) &&
                PtInRect(&g_App.Buttons[i].Rc, pt))
            {
                return g_App.Buttons[i].Id;
            }
        }
        return BID_NONE;
    }

    for (i = 0; i < g_App.ButtonCount; ++i)
    {
        if (g_App.Buttons[i].Enabled && PtInRect(&g_App.Buttons[i].Rc, pt))
            return g_App.Buttons[i].Id;
    }
    return BID_NONE;
}

static LRESULT CALLBACK Calc11WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    int i;

    switch (msg)
    {
    case WM_CREATE:
    {
        static const PCWSTR convCats[4] = { L"Length", L"Weight and Mass", L"Temperature", L"Data" };
        g_App.Hwnd = hwnd;
        Calc11_InitXamlTheme(hwnd);
        Graph_Init(&g_Graph);
        StringCchCopyW(g_App.InputBuf, ARRAYSIZE(g_App.InputBuf), L"0");
        g_App.NewEntry = TRUE;
        g_App.ProgRadix = 10;
        g_App.ProgBits = 64;

        /* Date Pickers (Win32 Common Controls SysDateTimePick32) */
        g_App.HwndDateFrom = CreateWindowExW(0, DATETIMEPICK_CLASSW, L"", WS_CHILD | DTS_LONGDATEFORMAT,
                                             0, 0, 100, 24, hwnd, (HMENU)(UINT_PTR)IDC_DATE_FROM, GetModuleHandleW(NULL), NULL);
        g_App.HwndDateTo   = CreateWindowExW(0, DATETIMEPICK_CLASSW, L"", WS_CHILD | DTS_LONGDATEFORMAT,
                                             0, 0, 100, 24, hwnd, (HMENU)(UINT_PTR)IDC_DATE_TO, GetModuleHandleW(NULL), NULL);
        SendMessageW(g_App.HwndDateFrom, WM_SETFONT, (WPARAM)g_Theme.FontBody, FALSE);
        SendMessageW(g_App.HwndDateTo,   WM_SETFONT, (WPARAM)g_Theme.FontBody, FALSE);

        /* Unit Converter Combos */
        g_App.HwndConvCat  = CreateWindowExW(0, WC_COMBOBOXW, L"", WS_CHILD | CBS_DROPDOWNLIST,
                                             0, 0, 100, 200, hwnd, (HMENU)(UINT_PTR)IDC_CONV_CATEGORY, GetModuleHandleW(NULL), NULL);
        g_App.HwndConvFrom = CreateWindowExW(0, WC_COMBOBOXW, L"", WS_CHILD | CBS_DROPDOWNLIST,
                                             0, 0, 100, 200, hwnd, (HMENU)(UINT_PTR)IDC_CONV_FROM, GetModuleHandleW(NULL), NULL);
        g_App.HwndConvTo   = CreateWindowExW(0, WC_COMBOBOXW, L"", WS_CHILD | CBS_DROPDOWNLIST,
                                             0, 0, 100, 200, hwnd, (HMENU)(UINT_PTR)IDC_CONV_TO, GetModuleHandleW(NULL), NULL);
        SendMessageW(g_App.HwndConvCat,  WM_SETFONT, (WPARAM)g_Theme.FontBodyBold, FALSE);
        SendMessageW(g_App.HwndConvFrom, WM_SETFONT, (WPARAM)g_Theme.FontBody, FALSE);
        SendMessageW(g_App.HwndConvTo,   WM_SETFONT, (WPARAM)g_Theme.FontBody, FALSE);
        for (i = 0; i < 4; ++i)
            SendMessageW(g_App.HwndConvCat, CB_ADDSTRING, 0, (LPARAM)convCats[i]);
        SendMessageW(g_App.HwndConvCat, CB_SETCURSEL, 0, 0);
        PopulateConverterCombos();

        /* Graphing Equation Edits */
        for (i = 0; i < CALC11_MAX_EQUATIONS; ++i)
        {
            g_App.HwndGraphEq[i] = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, g_Graph.Equations[i],
                                                   WS_CHILD | ES_AUTOHSCROLL,
                                                   0, 0, 100, 24, hwnd,
                                                   (HMENU)(UINT_PTR)(IDC_GRAPH_EQ1 + i), GetModuleHandleW(NULL), NULL);
            SendMessageW(g_App.HwndGraphEq[i], WM_SETFONT, (WPARAM)g_Theme.FontMono, FALSE);
        }

        RebuildLayout();
        return 0;
    }
    case WM_GETMINMAXINFO:
    {
        MINMAXINFO *mmi = (MINMAXINFO *)lParam;
        mmi->ptMinTrackSize.x = Calc11_Scale(320);
        mmi->ptMinTrackSize.y = Calc11_Scale(480);
        return 0;
    }
    case WM_SIZE:
        RebuildLayout();
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        PaintWindow(hwnd, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_COMMAND:
    {
        WORD id = LOWORD(wParam);
        WORD code = HIWORD(wParam);
        if (id >= IDC_GRAPH_EQ1 && id <= IDC_GRAPH_EQ4 && code == EN_CHANGE)
        {
            int eq = id - IDC_GRAPH_EQ1;
            GetWindowTextW(g_App.HwndGraphEq[eq], g_Graph.Equations[eq], ARRAYSIZE(g_Graph.Equations[eq]));
            InvalidateRect(hwnd, &g_App.RcGraphCanvas, FALSE);
        }
        else if (id == IDC_CONV_CATEGORY && code == CBN_SELCHANGE)
        {
            g_App.ConvCategory = (int)SendMessageW(g_App.HwndConvCat, CB_GETCURSEL, 0, 0);
            PopulateConverterCombos();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        else if ((id == IDC_CONV_FROM || id == IDC_CONV_TO) && code == CBN_SELCHANGE)
        {
            g_App.ConvUnitFrom = (int)SendMessageW(g_App.HwndConvFrom, CB_GETCURSEL, 0, 0);
            g_App.ConvUnitTo   = (int)SendMessageW(g_App.HwndConvTo,   CB_GETCURSEL, 0, 0);
            UpdateConversion();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    case WM_NOTIFY:
    {
        NMHDR *hdr = (NMHDR *)lParam;
        if ((hdr->idFrom == IDC_DATE_FROM || hdr->idFrom == IDC_DATE_TO) && hdr->code == DTN_DATETIMECHANGE)
        {
            UpdateDateDiff();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    case WM_MOUSEMOVE:
    {
        POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        if (!g_App.TrackingMouse)
        {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            g_App.TrackingMouse = TRUE;
        }
        if (g_App.Mode == MODE_GRAPHING && !g_App.NavOpen)
        {
            if (g_App.GraphDragging)
            {
                int cw = max(1, (int)(g_App.RcGraphCanvas.right - g_App.RcGraphCanvas.left));
                int ch = max(1, (int)(g_App.RcGraphCanvas.bottom - g_App.RcGraphCanvas.top));
                Graph_Pan(&g_Graph,
                          -(double)(pt.x - g_App.GraphDragStart.x) / (double)cw,
                           (double)(pt.y - g_App.GraphDragStart.y) / (double)ch);
                g_App.GraphDragStart = pt;
                InvalidateRect(hwnd, &g_App.RcGraphCanvas, FALSE);
                return 0;
            }
            if (PtInRect(&g_App.RcGraphCanvas, pt))
            {
                g_Graph.HasTrace = TRUE;
                g_Graph.TracePt = pt;
                InvalidateRect(hwnd, &g_App.RcGraphCanvas, FALSE);
            }
            else if (g_Graph.HasTrace)
            {
                g_Graph.HasTrace = FALSE;
                InvalidateRect(hwnd, &g_App.RcGraphCanvas, FALSE);
            }
        }
        {
            int hit = HitTestButtons(pt);
            if (hit != g_App.HotBtnId)
            {
                g_App.HotBtnId = hit;
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g_App.TrackingMouse = FALSE;
        g_App.HotBtnId = BID_NONE;
        g_Graph.HasTrace = FALSE;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_MOUSEWHEEL:
        if (g_App.Mode == MODE_GRAPHING && !g_App.NavOpen)
        {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            Graph_Zoom(&g_Graph, delta > 0 ? 0.85 : 1.18);
            InvalidateRect(hwnd, &g_App.RcGraphCanvas, FALSE);
            return 0;
        }
        break;
    case WM_LBUTTONDOWN:
    {
        POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        int hit = HitTestButtons(pt);
        if (g_App.NavOpen && hit == BID_NONE && !PtInRect(&g_App.RcNavOverlay, pt))
        {
            g_App.NavOpen = FALSE;
            RebuildLayout();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_App.Mode == MODE_GRAPHING && !g_App.NavOpen && hit == BID_NONE && PtInRect(&g_App.RcGraphCanvas, pt))
        {
            g_App.GraphDragging = TRUE;
            g_App.GraphDragStart = pt;
            SetCapture(hwnd);
            return 0;
        }
        g_App.PressedBtnId = hit;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_LBUTTONUP:
    {
        POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        int hit, pressed;
        if (g_App.GraphDragging)
        {
            g_App.GraphDragging = FALSE;
            ReleaseCapture();
            return 0;
        }
        hit = HitTestButtons(pt);
        pressed = g_App.PressedBtnId;
        g_App.PressedBtnId = BID_NONE;
        if (hit != BID_NONE && hit == pressed)
            HandleButtonPress(hit);
        else
            InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_CHAR:
    {
        WCHAR ch = (WCHAR)wParam;
        if (g_App.Mode == MODE_GRAPHING || g_App.Mode == MODE_DATE)
            break;
        if (ch >= L'0' && ch <= L'9') HandleButtonPress(BID_NUM_0 + (ch - L'0'));
        else if (g_App.Mode == MODE_PROGRAMMER && ch >= L'a' && ch <= L'f') HandleButtonPress(BID_HEX_A + (ch - L'a'));
        else if (g_App.Mode == MODE_PROGRAMMER && ch >= L'A' && ch <= L'F') HandleButtonPress(BID_HEX_A + (ch - L'A'));
        else if (ch == L'.' || ch == L',') HandleButtonPress(BID_DECIMAL);
        else if (ch == L'+') HandleButtonPress(BID_ADD);
        else if (ch == L'-') HandleButtonPress(BID_SUB);
        else if (ch == L'*') HandleButtonPress(BID_MUL);
        else if (ch == L'/') HandleButtonPress(BID_DIV);
        else if (ch == L'%') HandleButtonPress(BID_PERCENT);
        else if (ch == L'=' || ch == L'\r') HandleButtonPress(BID_EQUALS);
        else if (ch == L'\b') HandleButtonPress(BID_BACK);
        else if (ch == 27) HandleButtonPress(BID_CLEAR);
        return 0;
    }
    case WM_SETTINGCHANGE:
    case WM_THEMECHANGED:
        Calc11_InitXamlTheme(hwnd);
        RebuildLayout();
        InvalidateRect(hwnd, NULL, TRUE);
        return 0;
    case WM_DESTROY:
        Calc11_FreeXamlTheme();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, LPWSTR lpCmdLine, int nCmdShow)
{
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_DATE_CLASSES | ICC_STANDARD_CLASSES };
    WNDCLASSEXW wc;
    HWND hwnd;
    MSG msg;

    UNREFERENCED_PARAMETER(hPrev);
    UNREFERENCED_PARAMETER(lpCmdLine);

    InitCommonControlsEx(&icc);

    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = Calc11WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_CALC11));
    wc.hIconSm = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_CALC11), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    wc.lpszClassName = L"LiberNTCalc11Window";
    RegisterClassExW(&wc);

    hwnd = CreateWindowExW(0, wc.lpszClassName, L"Calculator",
                           WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                           CW_USEDEFAULT, CW_USEDEFAULT, 420, 620,
                           NULL, NULL, hInst, NULL);
    if (!hwnd)
        return 1;

    ShowWindow(hwnd, nCmdShow ? nCmdShow : SW_SHOWNORMAL);
    UpdateWindow(hwnd);

    while (GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
