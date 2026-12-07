@echo off
setlocal
rem Resolve assets and build paths relative to this script, even from another folder.
cd /d "%~dp0"
if errorlevel 1 exit /b 1
rem Refresh cached absolute paths so moving the project does not break the build.
cmake --fresh -S . -B build -G "MinGW Makefiles"
if errorlevel 1 goto build_failed
cmake --build build
if errorlevel 1 goto build_failed
rem Close any previous GPT server instance (by pid file)
powershell -NoProfile -Command "if (Test-Path gpt_server.pid) { $pidVal = Get-Content gpt_server.pid; if ($pidVal) { Stop-Process -Id $pidVal -Force -ErrorAction SilentlyContinue }; Remove-Item gpt_server.pid -ErrorAction SilentlyContinue }"
rem Start GPT server and store PID
powershell -NoProfile -Command "$proc = Start-Process python -ArgumentList 'gpt_server.py' -PassThru -WindowStyle Hidden; $proc.Id | Out-File -Encoding ascii gpt_server.pid"
rem Wait for GPT server to be ready (up to ~4s)
powershell -NoProfile -Command "for ($i=0; $i -lt 20; $i++) { try { $r = Invoke-WebRequest -UseBasicParsing http://127.0.0.1:8000/health; if ($r.StatusCode -eq 200) { break } } catch {} Start-Sleep -Milliseconds 200 }"
build\game.exe
set "game_exit=%errorlevel%"
rem Stop GPT server after game exits
powershell -NoProfile -Command "if (Test-Path gpt_server.pid) { $pidVal = Get-Content gpt_server.pid; if ($pidVal) { Stop-Process -Id $pidVal -Force -ErrorAction SilentlyContinue }; Remove-Item gpt_server.pid -ErrorAction SilentlyContinue }"
exit /b %game_exit%

:build_failed
echo.
echo Nie udalo sie zbudowac gry. Sprawdz komunikaty powyzej.
pause
exit /b 1
