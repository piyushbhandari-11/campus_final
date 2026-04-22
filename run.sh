#!/bin/bash
# Campus Navigation System – one-click start
set -e
cd "$(dirname "${BASH_SOURCE[0]}")"

echo "🔨 Compiling..."
g++ -std=c++17 -O2 -Isrc \
    src/server.cpp src/graph.cpp src/dfs.cpp \
    src/auth.cpp src/campus.cpp src/attendance.cpp \
    -o campus_server

echo ""
echo "✅ Build done!"
echo ""

# Detect LAN IP so users know what to share with students
LAN_IP=$(hostname -I 2>/dev/null | awk '{print $1}')
if [ -z "$LAN_IP" ]; then
  LAN_IP=$(ipconfig getifaddr en0 2>/dev/null || echo "YOUR_IP")
fi

echo "════════════════════════════════════════════"
echo "  🚀  Server starting on port 8080"
echo ""
echo "  💻  Your browser   →  http://localhost:8080"
echo "  📱  Students/WiFi  →  http://${LAN_IP}:8080"
echo ""
echo "  Default login:  admin / admin123"
echo "  Ctrl+C to stop"
echo "════════════════════════════════════════════"
echo ""

./campus_server
