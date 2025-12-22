#!/bin/bash
cd /Users/julien/Documents/GIT/Halloween3D/distrib
./halloween 2>&1 | tee /tmp/halloween_log.txt &
GAME_PID=$!
sleep 10
kill $GAME_PID 2>/dev/null
echo "=== LOG OUTPUT ==="
cat /tmp/halloween_log.txt
