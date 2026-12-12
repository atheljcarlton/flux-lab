@echo off
setlocal
cd /d "%~dp0"
set "folder=Qwen2.5-0.5B"
set "url=https://huggingface.co/Qwen/%folder%/resolve/main"
if not exist "%folder%" mkdir "%folder%" || goto failed
cd "%folder%" || goto failed
if exist model.safetensors goto verify
curl.exe --retry 2 -fL "%url%/model.safetensors?download=true" -o model.part || goto failed
powershell.exe -NoProfile -Command "if ((Get-FileHash -LiteralPath 'model.part' -Algorithm SHA256).Hash -ne '88c142557820ccad55bb59756bfcfcf891de9cc6202816bd346445188a0ed342') {exit 1}" || goto failed
ren model.part model.safetensors || goto failed
goto vocab
:verify
powershell.exe -NoProfile -Command "if ((Get-FileHash -LiteralPath 'model.safetensors' -Algorithm SHA256).Hash -ne '88c142557820ccad55bb59756bfcfcf891de9cc6202816bd346445188a0ed342') {exit 1}" || goto failed
:vocab
curl.exe --retry 2 -fL "%url%/vocab.json" -o vocab.json || goto failed
echo Ready. In Flux choose Larger models, Open checkpoint and select %folder%\model.safetensors.
pause
exit /b 0
:failed
echo Download or verification failed. Check your connection, available space and checkpoint version.
pause
exit /b 1
