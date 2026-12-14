# LiberNT Calculator 11 (`calc11`)

A lightweight, pure-C Win32 calculator inspired by the modern Windows 11 Calculator, built for **LiberNT**. It recreates the modern Fluent-style layout, light/dark theming, and interactive graphing mode using standard Win32 and GDI APIs—with zero UWP, WinUI, or C++/WinRT runtime dependencies.

## Features

### Modes
* **Standard:** Basic arithmetic, percentage (`%`), reciprocal (`1/x`), square (`x²`), square root (`√x`), sign toggle (`+/-`), `CE` / `C` / backspace, and memory operations (`MC`, `MR`, `M+`, `M-`, `MS`).
* **Scientific:** `DEG`/`RAD` angle toggle, `HYP` and `2nd` modifiers, trigonometric and hyperbolic functions (`sin`, `cos`, `tan`, `sinh`, `cosh`, `tanh`), constants (`π`, `e`), powers (`x²`, `x³`, `10ˣ`, `xʸ`), roots (`√x`), absolute value (`|x|`), modulo (`mod`), logarithms (`log`, `ln`), and factorial (`n!`, up to `170!`).
* **Graphing:**
  * Plots up to 4 simultaneous functions (`f1(x)`–`f4(x)`) with per-equation color badges and toggles.
  * Built-in recursive-descent expression parser supporting `sin`, `cos`, `tan`, `sinh`, `cosh`, `tanh`, `asin`, `acos`, `atan`, `sqrt`, `cbrt`, `abs` (and `|...|`), `ln`, `log`, `exp`, `floor`, `ceil`, `pi`/`π`, `e`, optional `y =` / `f(x) =` prefixes, and implicit multiplication (e.g., `2x`, `3sin(x)`, `2(x+1)`).
  * Interactive zoom (mouse wheel or `+`/`-` buttons), panning (click-and-drag or arrow buttons), view reset, `DEG`/`RAD` toggle, and hover crosshair coordinate tracing.
* **Programmer:** Live simultaneous `HEX`, `DEC`, `OCT`, and `BIN` readouts; selectable word sizes (`QWORD`, `DWORD`, `WORD`, `BYTE`); bitwise operators (`AND`, `OR`, `XOR`, `NOT`, `<<`, `>>`); and automatic disabling of out-of-radix keys.
* **Date Calculation:** Computes the difference between two dates (total days, plus weeks and remaining days) using native Win32 date pickers (`SysDateTimePick32`).
* **Unit Converter (Offline):** Converts across **Length**, **Weight and Mass**, **Temperature**, and **Data** without requiring network access.

### UI & System Integration
* **Runtime-Parsed XAML Theme Dictionary:** Embeds Light and Dark color/opacity definitions parsed at startup, automatically reading system theme (`AppsUseLightTheme`), DWM accent color (`AccentColor`), High Contrast state, and `DWMWA_USE_IMMERSIVE_DARK_MODE`.
* **Owner-Drawn Win32/GDI UI:** Double-buffered rounded buttons, DPI scaling, collapsible navigation drawer, **Always on Top** toggle, and keyboard input support.
* **Responsive Side Panel:** Automatically docks a **History / Memory** panel when the window width is at least 560 px (at 96 DPI) in supported modes.

## Project Structure

| File | Purpose |
| :--- | :--- |
| `calc11.c` | Application entry point (`wWinMain`), XAML theme parser, layout engine, owner-drawn UI, and calculator logic |
| `calc11.h` | Shared types, theme/graph state structs, and function declarations |
| `graph.c` | Mathematical expression parser (`Graph_EvalExpression`) and GDI graph canvas renderer |
| `calc11.rc` | Win32 resource script, LiberNT version/manifest includes, and application icon reference |
| `resource.h` | Control and icon resource identifiers |
| `CMakeLists.txt` | LiberNT / ReactOS CMake build configuration |

## Building

### Inside the LiberNT Source Tree
1. Place this directory alongside the existing `calc` application (so `../calc/res/calc.ico` resolves properly).
2. Register the directory in the parent `CMakeLists.txt`:
   ```cmake
   add_subdirectory(calc11)
