@echo off
:: clawd.bat — 一键启动 Claude Code + 自动管理 Clawd Mochi 表情
:: 用法: clawd [你的问题]
:: 例:   clawd
::       clawd 帮我写一段Python代码

set CLAWD_IP=192.168.1.106

:: 1. 发送 thinking 表情
curl -s "http://%CLAWD_IP%/mood?m=thinking" > nul 2>&1

:: 2. 启动 Claude Code（传递所有参数）
claude %*

:: 3. Claude 退出后，根据退出码切换表情
if %ERRORLEVEL% EQU 0 (
    curl -s "http://%CLAWD_IP%/mood?m=happy" > nul 2>&1
) else (
    curl -s "http://%CLAWD_IP%/mood?m=idle" > nul 2>&1
)
