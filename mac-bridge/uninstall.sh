#!/bin/bash
PLIST="$HOME/Library/LaunchAgents/com.cyd.deskbridge.plist"
launchctl bootout "gui/$(id -u)" "$PLIST" 2>/dev/null || true
rm -f "$PLIST"
echo "Desk bridge stopped and removed from login items."
