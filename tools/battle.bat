@echo off
rem Starts the game's diagnostic build, opens Game Master on Arland, and makes AI squads fight each other.
rem Usage: battle.bat [scene 1-3 or 0 for all] [vanilla]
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

set "SCENE=%~1"
set "MODE=%~2"
if not "%SCENE%"=="" goto :start

echo Which battle do you want to watch?
echo   1  Attack: two US squads attack a USSR squad holding some buildings
echo   2  Meeting: two squads on each side walk into each other
echo   3  Gun truck: two US squads attack a disabled USSR gun truck
echo   0  All of them, one after another
set /p "SCENE=Type a number and press Enter [0]: "
set /p "MODE=Type v to run WITHOUT the mod, or just press Enter: "

:start
set "MODARGS=-addons 6B2E8D41A7C35F90"
if /i "%MODE%"=="v" set "MODARGS="
if /i "%MODE%"=="vanilla" set "MODARGS="

pushd "%GAME%"
start "" "%GAME%\ArmaReforgerSteamDiag.exe" -gproj "%REPO%\demo\addon.gproj" -addonsDir "%GAME%\addons,%REPO%" %MODARGS% -world "worlds/GameMaster/GM_Arland.ent" -skmdBattle "-skmdScene=%SCENE%"
popd
exit /b 0

:notfound
echo Arma Reforger was not found at:
echo   "%GAME%"
echo Set SKM_GAME_DIR to the game folder and run this file again.
pause
exit /b 1
