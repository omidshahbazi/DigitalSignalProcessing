@echo off
setlocal

rem Installs Python and the libraries that train.py needs

call :FindPython
if not defined PYTHON (
	echo Installing Python 3.12...
	winget install --id Python.Python.3.12 --exact --scope user
	call :FindPython
)
if not defined PYTHON (
	echo Python 3.12 could not be installed.
	goto Failed
)

rem The default PyTorch package for Windows doesn't use the graphics card
set "TORCH_SOURCE=https://download.pytorch.org/whl/cpu"
where nvidia-smi >nul 2>&1 && set "TORCH_SOURCE=https://download.pytorch.org/whl/cu128"

echo Installing PyTorch from %TORCH_SOURCE%...
%PYTHON% -m pip install torch --index-url %TORCH_SOURCE% || goto Failed

echo Installing the other libraries...
%PYTHON% -m pip install -r "%~dp0requirements.txt" || goto Failed

echo.
%PYTHON% -c "import torch, scipy; print('PyTorch', torch.__version__, '- graphics card:', torch.cuda.is_available())" || goto Failed

echo Installation is complete.
pause
exit /b 0

:Failed
echo.
echo Installation failed, see the messages above.
pause
exit /b 1

rem Python is not in PATH of this window right after it is installed, so its folder is checked too
:FindPython
set "PYTHON="
set "PYTHON_FILE=%LOCALAPPDATA%\Programs\Python\Python312\python.exe"
if exist "%PYTHON_FILE%" set PYTHON="%PYTHON_FILE%"
py -3.12 -c "" >nul 2>&1 && set "PYTHON=py -3.12"
exit /b 0
