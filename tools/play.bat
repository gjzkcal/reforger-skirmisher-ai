@echo off
rem Starts the game's diagnostic build with this mod loaded and opens the Game Master world.
rem Messages are kept in ASCII: cmd.exe reads .bat files in the system code page, so Japanese text breaks.
rem
rem WARNING: do not expand %GAME% or %REPO% inside a parenthesised block. The default game folder is
rem under "Program Files (x86)", and the ")" in it closes the block early, so cmd fails with a syntax
rem error before running anything. Use goto instead of if ( ... ).
setlocal

set "GAME=%SKM_GAME_DIR%"
if "%GAME%"=="" set "GAME=C:\Program Files (x86)\Steam\steamapps\common\Arma Reforger"

if not exist "%GAME%\ArmaReforgerSteamDiag.exe" goto :notfound

for %%I in ("%~dp0..") do set "REPO=%%~fI"

pushd "%GAME%"
start "" "%GAME%\ArmaReforgerSteamDiag.exe" -gproj "%REPO%\addon\addon.gproj" -addonsDir "%GAME%\addons" -world "worlds/GameMaster/GM_Arland.ent"
popd
exit /b 0

:notfound
echo Arma Reforger was not found at:
echo   "%GAME%"
echo Set SKM_GAME_DIR to the game folder and run this file again.
pause
exit /b 1
