#!/bin/bash
# Starts desk_bridge.py now and at every login (launchd). Run again after moving the folder.
set -e
DIR="$(cd "$(dirname "$0")" && pwd)"
PY="$(command -v python3)"
PLIST="$HOME/Library/LaunchAgents/com.cyd.deskbridge.plist"
mkdir -p "$HOME/.desk-bridge" "$HOME/Library/LaunchAgents"
cat > "$PLIST" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>Label</key><string>com.cyd.deskbridge</string>
  <key>ProgramArguments</key><array><string>$PY</string><string>$DIR/desk_bridge.py</string></array>
  <key>RunAtLoad</key><true/>
  <key>KeepAlive</key><true/>
  <key>StandardOutPath</key><string>$HOME/.desk-bridge/bridge.log</string>
  <key>StandardErrorPath</key><string>$HOME/.desk-bridge/bridge.log</string>
</dict></plist>
PL
launchctl bootout "gui/$(id -u)" "$PLIST" 2>/dev/null || true
launchctl bootstrap "gui/$(id -u)" "$PLIST"
sleep 2
echo "Desk bridge started. Status page: http://localhost:8765"
open "http://localhost:8765" 2>/dev/null || true
