#!/bin/bash
# Vulkan run plus the lines that matter from its log
bash test.sh "$@" 2>&1; grep -vE 'saved frame|-> missing| open ' "${OUT:-build/run}.log" | cut -c1-700 | grep -nE 'VK|ulkan|UNHANDLED|note|SHADER|FIRST|fps|crash|fault|!!!|FATAL|QueryInterface|at boot' | head -${LINES_MAX:-40}; tail -3 "${OUT:-build/run}.log" | cut -c1-300
