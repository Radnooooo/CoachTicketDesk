#!/bin/bash
set -euo pipefail
cmake --build build --target coach_demo --parallel
mkdir -p out
QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=1 build/coach_demo |
    ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s 1240x892 -r 20 -i - \
           -c:v libx264 -preset fast -crf 17 -pix_fmt yuv420p -movflags +faststart out/CoachTicketDesk-demo.mp4
