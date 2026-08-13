@echo off
echo Building Texas Holdem visual demo...
g++ -std=c++17 -O2 -static -mwindows -municode -Wall -Wextra -Wpedantic ^
    -Wformat=2 -Wformat-security -D_FORTIFY_SOURCE=2 ^
    -Wl,--dynamicbase -Wl,--nxcompat -Wl,--high-entropy-va ^
    gui_main.cpp GuiGame.cpp Card.cpp HandEvaluator.cpp ^
    -lgdi32 -luser32 -lbcrypt -o texas_holdem_gui.exe
if %ERRORLEVEL% EQU 0 (
    echo Build successful: texas_holdem_gui.exe
) else (
    echo Build failed!
    pause
)
