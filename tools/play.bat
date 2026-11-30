@echo off
rem Starts the game's diagnostic build with this mod loaded and opens the Game Master world.
rem Messages are kept in ASCII: cmd.exe reads .bat files in the system code page, so Japanese text breaks.
setlocal

set "GAME=%SKM_GAME_DIR%"
if "%GAME%"=="" set "GAME=C:\Program Files (x86)\Steam\steamapps\common\Arma Reforger"

if not exist "%GAME%\ArmaReforgerSteamDiag.exe" (
  echo Arma Reforger was not found at:
  echo   %GAME%
  echo Set SKM_GAME_DIR to the game folder and run this file again.
  pause
  exit /b 1
)

for %%I in ("%~dp0..") do set "REPO=%%~fI"

pushd "%GAME%"
start "" "%GAME%\ArmaReforgerSteamDiag.exe" -gproj "%REPO%\addon\addon.gproj" -addonsDir "%GAME%\addons" -world "worlds/GameMaster/GM_Arland.ent"
popd
