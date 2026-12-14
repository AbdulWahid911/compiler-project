@echo off
setlocal EnableExtensions EnableDelayedExpansion

set /a PASS=0
set /a FAIL=0
set EXE=..\citu.exe

if not exist "%EXE%" (
  echo citu.exe not found. Run build.bat from the repo root first.
  exit /b 1
)

call :run_expect_zero valid\*.citu "PARSER VALID"
call :run_expect_one invalid\*.citu "PARSER INVALID"
call :run_expect_zero semantic\valid\*.citu "SEMANTIC VALID"
call :run_semantic_invalid
call :run_semantic_warnings
call :run_tac_tests
call :run_opt1_tests
call :run_opt2_tests
call :run_exec_tests

echo.
echo Results: !PASS! passed, !FAIL! failed
if not !FAIL! EQU 0 exit /b 1
exit /b 0

:run_expect_zero
echo.
echo === %~2 (expect exit 0) ===
for %%F in (%~1) do (
  "%EXE%" "%%F" >nul 2>&1
  set EC=!ERRORLEVEL!
  if !EC! EQU 0 (
    echo PASS  %%F
    set /a PASS=!PASS!+1
  ) else (
    echo FAIL  %%F  ^(expected 0, got !EC!^)
    set /a FAIL=!FAIL!+1
  )
)
exit /b 0

:run_expect_one
echo.
echo === %~2 (expect exit 1) ===
for %%F in (%~1) do (
  "%EXE%" "%%F" >nul 2>&1
  set EC=!ERRORLEVEL!
  if !EC! EQU 1 (
    echo PASS  %%F
    set /a PASS=!PASS!+1
  ) else (
    echo FAIL  %%F  ^(expected 1, got !EC!^)
    set /a FAIL=!FAIL!+1
  )
)
exit /b 0

:run_semantic_invalid
echo.
echo === SEMANTIC INVALID (expect exit 1 + message) ===
for %%F in (semantic\invalid\*.citu) do (
  set "EXPECT="
  for /f "usebackq delims=" %%E in (`powershell -NoProfile -Command "$l=(Get-Content -LiteralPath '%%F' -TotalCount 1); if ($l -match 'expect:\s*(.+?)\s*\*/') { $matches[1].Trim() }"`) do set "EXPECT=%%E"
  "%EXE%" "%%F" >nul 2> "%TEMP%\citu_sem_err.txt"
  set EC=!ERRORLEVEL!
  set FOUND=0
  findstr /i /c:"!EXPECT!" "%TEMP%\citu_sem_err.txt" >nul 2>&1 && set FOUND=1
  if !EC! EQU 1 if !FOUND! EQU 1 (
    echo PASS  %%F
    set /a PASS=!PASS!+1
  ) else (
    echo FAIL  %%F  ^(ec=!EC! expect='!EXPECT!' found=!FOUND!^)
    type "%TEMP%\citu_sem_err.txt"
    set /a FAIL=!FAIL!+1
  )
)
exit /b 0

:run_semantic_warnings
echo.
echo === SEMANTIC WARNINGS (expect exit 0 + warning) ===
for %%F in (semantic\warnings\*.citu) do (
  "%EXE%" "%%F" >nul 2> "%TEMP%\citu_sem_warn.txt"
  set EC=!ERRORLEVEL!
  set FOUND=0
  findstr /i /c:"warning:" "%TEMP%\citu_sem_warn.txt" >nul 2>&1 && set FOUND=1
  if !EC! EQU 0 if !FOUND! EQU 1 (
    echo PASS  %%F
    set /a PASS=!PASS!+1
  ) else (
    echo FAIL  %%F  ^(ec=!EC! warning-found=!FOUND!^)
    type "%TEMP%\citu_sem_warn.txt"
    set /a FAIL=!FAIL!+1
  )
)
exit /b 0

:run_tac_tests
echo.
echo === TAC (generate and compare) ===
if not exist tac\out mkdir tac\out
for %%F in (tac\cases\*.citu) do (
  "%EXE%" "%%F" --emit-tac --out-dir tac\out >nul 2>&1
  set EC=!ERRORLEVEL!
  if not !EC! EQU 0 (
    echo FAIL  %%F  ^(compile exit !EC!^)
    set /a FAIL=!FAIL!+1
  ) else (
    fc /b "tac\out\%%~nF.tac" "tac\expected\%%~nF.tac" >nul 2>&1
    if !ERRORLEVEL! EQU 0 (
      echo PASS  %%F
      set /a PASS=!PASS!+1
    ) else (
      echo FAIL  %%F  ^(TAC mismatch^)
      set /a FAIL=!FAIL!+1
    )
  )
)
exit /b 0

:run_opt1_tests
echo.
echo === OPT1 (generate and compare) ===
if not exist opt1\out mkdir opt1\out
for %%F in (opt1\cases\*.citu) do (
  "%EXE%" "%%F" --emit-opt1 --out-dir opt1\out >nul 2>&1
  set EC=!ERRORLEVEL!
  if not !EC! EQU 0 (
    echo FAIL  %%F  ^(compile exit !EC!^)
    set /a FAIL=!FAIL!+1
  ) else (
    fc /b "opt1\out\%%~nF.opt1.tac" "opt1\expected\%%~nF.opt1.tac" >nul 2>&1
    if !ERRORLEVEL! EQU 0 (
      echo PASS  %%F
      set /a PASS=!PASS!+1
    ) else (
      echo FAIL  %%F  ^(opt1 TAC mismatch^)
      set /a FAIL=!FAIL!+1
    )
  )
)
exit /b 0

:run_opt2_tests
echo.
echo === OPT2 (generate and compare) ===
if not exist opt2\out mkdir opt2\out
for %%F in (opt2\cases\*.citu) do (
  "%EXE%" "%%F" --emit-opt2 --out-dir opt2\out >nul 2>&1
  set EC=!ERRORLEVEL!
  if not !EC! EQU 0 (
    echo FAIL  %%F  ^(compile exit !EC!^)
    set /a FAIL=!FAIL!+1
  ) else (
    fc /b "opt2\out\%%~nF.opt2.tac" "opt2\expected\%%~nF.opt2.tac" >nul 2>&1
    if !ERRORLEVEL! EQU 0 (
      echo PASS  %%F
      set /a PASS=!PASS!+1
    ) else (
      echo FAIL  %%F  ^(opt2 TAC mismatch^)
      set /a FAIL=!FAIL!+1
    )
  )
)
exit /b 0

:run_exec_tests
echo.
echo === RUN (build and execute, no-opt / -O1 / -O2) ===
if not exist run\out mkdir run\out
for %%F in (run\cases\*.citu) do (
  call :run_one_opt "%%F" noopt
  call :run_one_opt "%%F" O1 -O1
  call :run_one_opt "%%F" O2 -O2
)
exit /b 0

:run_one_opt
set "SRC=%~1"
set "OLABEL=%~2"
set "OFLAG=%~3"
for %%S in ("!SRC!") do set "BASE=%%~nS"
set "EXEOUT=run\out\!BASE!_!OLABEL!.exe"
if "!OFLAG!"=="" (
  "%EXE%" "!SRC!" --build -o "!EXEOUT!" --out-dir run\out >nul 2>&1
) else (
  "%EXE%" "!SRC!" --build !OFLAG! -o "!EXEOUT!" --out-dir run\out >nul 2>&1
)
set EC=!ERRORLEVEL!
if not !EC! EQU 0 (
  echo FAIL  !SRC! !OLABEL! ^(build exit !EC!^)
  set /a FAIL=!FAIL!+1
  exit /b 0
)
set "OUTFILE=run\out\!BASE!_!OLABEL!.stdout"
if exist "run\expected\!BASE!.in" (
  type "run\expected\!BASE!.in" | "!EXEOUT!" > "!OUTFILE!" 2>nul
  set REC=!ERRORLEVEL!
) else (
  "!EXEOUT!" > "!OUTFILE!" 2>nul
  set REC=!ERRORLEVEL!
)
set OK=1
if exist "run\expected\!BASE!.ec" (
  set /p WANT_EC=<"run\expected\!BASE!.ec"
  if not "!REC!"=="!WANT_EC!" set OK=0
)
fc /b "!OUTFILE!" "run\expected\!BASE!.out" >nul 2>&1
if not !ERRORLEVEL! EQU 0 set OK=0
if !OK! EQU 1 (
  echo PASS  !SRC! !OLABEL!
  set /a PASS=!PASS!+1
) else (
  echo FAIL  !SRC! !OLABEL! ^(stdout/exit mismatch^)
  type "!OUTFILE!"
  set /a FAIL=!FAIL!+1
)
exit /b 0
