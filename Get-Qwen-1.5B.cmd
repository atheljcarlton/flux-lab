@echo off
setlocal
cd /d "%~dp0"
set "folder=Qwen2.5-1.5B"
set "url=https://huggingface.co/Qwen/%folder%/resolve/main"
if not exist "%folder%" mkdir "%folder%" || goto failed
cd "%folder%" || goto failed
if exist model.safetensors goto verify
curl.exe --retry 2 -fL "%url%/model.safetensors?download=true" -o model.part || goto failed
powershell.exe -NoProfile -Command "if ((Get-FileHash -LiteralPath 'model.part' -Algorithm SHA256).Hash -ne 'a961db72e75d52b18e6b0c9d379e51a26973b233385e0e127fdda7d648aec796') {exit 1}" || goto failed
ren model.part model.safetensors || goto failed
goto vocab
:verify
powershell.exe -NoProfile -Command "if ((Get-FileHash -LiteralPath 'model.safetensors' -Algorithm SHA256).Hash -ne 'a961db72e75d52b18e6b0c9d379e51a26973b233385e0e127fdda7d648aec796') {exit 1}" || goto failed
:vocab
curl.exe --retry 2 -fL "%url%/vocab.json" -o vocab.json || goto failed
echo Ready. In Flux choose Larger models, Open checkpoint and select %folder%\model.safetensors.
pause
exit /b 0
:failed
echo Download or verification failed. Check your connection, available space and checkpoint version.
pause
exit /b 1
