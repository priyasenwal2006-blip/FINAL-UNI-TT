#!/bin/bash
# UniPlan Pro - University Timetable Management System
# Pure C Backend + SQLite + DSA Bitmask Collision Engine

echo "======================================================="
echo "   Starting UniPlan Pro University Timetable System    "
echo "   Pure C Backend + SQLite + DSA Bitmask Engine        "
echo "======================================================="

make

if [ $? -eq 0 ]; then
    echo "Compiled successfully!"
    echo "Opening http://localhost:8080 in default browser..."
    open http://localhost:8080 2>/dev/null || xdg-open http://localhost:8080 2>/dev/null || true
    ./timetable --server 8080
else
    echo "Build failed. Please check compiler output."
fi
