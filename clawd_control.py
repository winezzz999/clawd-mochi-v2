#!/usr/bin/env python3
"""
Clawd Mochi 电脑端控制脚本
用法：
  python clawd_control.py idle        切换到待机状态
  python clawd_control.py thinking    Clawd 思考中
  python clawd_control.py happy       开心
  python clawd_control.py heart       爱心眼
  python clawd_control.py surprised   惊讶
  python clawd_control.py sleepy      困了
  python clawd_control.py loading     加载中
  python clawd_control.py sad         难过
  python clawd_control.py love        脸红
  python clawd_control.py normal      经典方块眼
  python clawd_control.py squish      眯眯眼
  python clawd_control.py demo        轮流展示全部表情一遍
  python clawd_control.py backlight on/off   开关屏幕
  python clawd_control.py watch       监听模式（自动检测 Claude Code 状态）

配置：
  改下面 CLAWD_IP 为你的 Clawd Mochi 的 IP 地址
  - AP 模式默认：192.168.4.1
  - STA 模式：连家里 WiFi 后，屏幕会显示内网 IP
"""

import requests
import sys
import time
import subprocess
import os

# ===== 配置：改成你的 Clawd Mochi IP 地址 =====
CLAWD_IP = "192.168.1.104"  # 家里 WiFi 分配的 LAN IP
# =============================================

BASE_URL = f"http://{CLAWD_IP}"

MOODS = {
    "idle":      "/mood?m=idle",
    "thinking":  "/mood?m=thinking",
    "happy":     "/mood?m=happy",
    "heart":     "/mood?m=heart",
    "surprised": "/mood?m=surprised",
    "sleepy":    "/mood?m=sleepy",
    "loading":   "/mood?m=loading",
    "sad":       "/mood?m=sad",
    "love":      "/mood?m=love",
    "normal":    "/mood?m=normal",
    "squish":    "/cmd?k=s",
    "demo":      "/demo",
}


def send_command(endpoint):
    """发送 HTTP 请求到 Clawd Mochi"""
    url = f"{BASE_URL}{endpoint}"
    try:
        r = requests.get(url, timeout=5)
        if r.status_code == 200:
            return True
        else:
            print(f"  Error: HTTP {r.status_code}")
            return False
    except requests.exceptions.ConnectTimeout:
        print(f"  连接超时：无法连接到 {CLAWD_IP}")
        print(f"  请确保电脑已连上 ClaWD-Mochi WiFi 热点")
        return False
    except requests.exceptions.ConnectionError:
        print(f"  连接失败：{CLAWD_IP} 不可达")
        print(f"  检查 WiFi 连接或 IP 地址是否正确")
        return False
    except Exception as e:
        print(f"  错误: {e}")
        return False


def set_mood(mood):
    """设置表情"""
    if mood not in MOODS:
        print(f"未知表情: {mood}")
        print(f"可用: {', '.join(MOODS.keys())}")
        return
    print(f"Clawd → {mood} ... ", end="", flush=True)
    if send_command(MOODS[mood]):
        print("✓")
    else:
        print("✗")


def set_backlight(on: bool):
    """开关屏幕"""
    val = "1" if on else "0"
    print(f"屏幕 {'开' if on else '关'} ... ", end="", flush=True)
    if send_command(f"/backlight?on={val}"):
        print("✓")
    else:
        print("✗")


def is_claude_running():
    """检测 Claude Code 是否在运行（快速版，仅 tasklist）"""
    try:
        if sys.platform == "win32":
            r = subprocess.run(
                ["tasklist", "/FI", "IMAGENAME eq claude.exe"],
                capture_output=True, text=True, timeout=2
            )
            return "claude.exe" in r.stdout.lower()
        else:
            r = subprocess.run(
                ["pgrep", "-f", "claude"],
                capture_output=True, text=True, timeout=2
            )
            return r.returncode == 0
    except Exception:
        return False


def watch_mode():
    """
    智能监听模式：自动检测 Claude Code 行为，切换表情。

    状态机:
      IDLE ──→ 检测到Claude ──→ loading(2s) ──→ THINKING
      THINKING ──→ Claude退出 ──→ happy(3s) ──→ IDLE    (正常退出)
      THINKING ──→ Claude退出 ──→ sad(3s)   ──→ IDLE    (异常退出，暂用此逻辑)

    按 Ctrl+C 退出。
    """
    print("┌──────────────────────────────────┐")
    print("│   Clawd Mochi 智能监听 v2        │")
    print(f"│   目标: {CLAWD_IP}               │")
    print("│   自动检测 Claude Code 状态      │")
    print("│   按 Ctrl+C 退出                 │")
    print("└──────────────────────────────────┘\n")

    # 状态机
    STATE_IDLE = "idle"
    STATE_LOADING = "loading"
    STATE_THINKING = "thinking"
    STATE_HAPPY = "happy"
    STATE_SAD = "sad"

    state = STATE_IDLE        # 当前状态
    state_start = time.time() # 状态开始时间
    current_mood = None       # 当前已发送的表情
    was_running = False       # 上一轮 Claude 是否在运行

    # 先把 Clawd 切到 idle
    send_command("/mood?m=idle")
    current_mood = "idle"

    try:
        while True:
            now = time.time()
            claude_running = is_claude_running()

            # ── 状态机逻辑 ──────────────────────────────────

            if state == STATE_IDLE:
                if claude_running and not was_running:
                    # Claude 刚启动 → 进入 loading
                    state = STATE_LOADING
                    state_start = now
                    print(f"[{time.strftime('%H:%M:%S')}] 🚀 Claude 启动了！")

            elif state == STATE_LOADING:
                elapsed = now - state_start
                if elapsed < 0.3:
                    if current_mood != "loading":
                        send_command("/mood?m=loading")
                        current_mood = "loading"
                else:
                    state = STATE_THINKING
                    state_start = now
                    print(f"[{time.strftime('%H:%M:%S')}] 🤔 思考中...")

            elif state == STATE_THINKING:
                if current_mood != "thinking":
                    send_command("/mood?m=thinking")
                    current_mood = "thinking"
                if not claude_running and was_running:
                    # Claude 退出了 → happy
                    state = STATE_HAPPY
                    state_start = now
                    print(f"[{time.strftime('%H:%M:%S')}] ✅ Claude 完成！")

            elif state == STATE_HAPPY:
                elapsed = now - state_start
                if current_mood != "happy":
                    send_command("/mood?m=happy")
                    current_mood = "happy"
                if elapsed > 3.0:
                    # 开心 3 秒 → 回 idle
                    state = STATE_IDLE
                    state_start = now
                    print(f"[{time.strftime('%H:%M:%S')}] 💤 回到待机")

            elif state == STATE_SAD:
                elapsed = now - state_start
                if current_mood != "sad":
                    send_command("/mood?m=sad")
                    current_mood = "sad"
                if elapsed > 3.0:
                    state = STATE_IDLE
                    state_start = now
                    print(f"[{time.strftime('%H:%M:%S')}] 💤 回到待机")

            # ── 更新上一轮状态 ───────────────────────────────
            was_running = claude_running
            time.sleep(0.8)  # 0.8 秒检测一次，更快响应

    except KeyboardInterrupt:
        print("\n监听已停止 → idle")
        send_command("/mood?m=idle")


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        print("可用表情:")
        for m in MOODS:
            print(f"  {m}")
        print("  backlight on/off")
        print("  watch")
        return

    cmd = sys.argv[1].lower()

    if cmd == "watch":
        watch_mode()
    elif cmd == "backlight":
        if len(sys.argv) >= 3:
            on = sys.argv[2].lower() in ("on", "1", "true")
            set_backlight(on)
        else:
            print("用法: python clawd_control.py backlight on|off")
    elif cmd in MOODS:
        set_mood(cmd)
    else:
        print(f"未知命令: {cmd}")
        print(f"可用: {', '.join(MOODS.keys())} backlight watch")


if __name__ == "__main__":
    main()
