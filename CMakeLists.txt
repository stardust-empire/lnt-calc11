
list(APPEND SOURCE
    calc11.c
    graph.c
    calc11.h)

add_rc_deps(calc11.rc ${CMAKE_CURRENT_SOURCE_DIR}/../calc/res/calc.ico)
add_executable(calc11 ${SOURCE} calc11.rc)
set_module_type(calc11 win32gui UNICODE)
add_importlibs(calc11 advapi32 comctl32 user32 shell32 gdi32 uxtheme dwmapi msvcrt kernel32)
add_cd_file(TARGET calc11 DESTINATION reactos/system32 FOR all)
