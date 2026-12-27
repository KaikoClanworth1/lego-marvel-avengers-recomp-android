# Sourced by the build, test and emulator scripts. Keeps this shell and everything it starts on processor cores 0-7, because another project tests its games on 8-15.
powershell -NoProfile -Command "(Get-Process -Id $(cat /proc/$$/winpid)).ProcessorAffinity = 0xFF" 2>/dev/null || echo "cores: could not be limited"
# That project asks for quiet minutes with this file while it measures speed: wait, but never more than 20 minutes
QF="${QF:-E:/SvR2011 Work/hctp/QUIET.flag}"; QN=0; while [ -e "$QF" ] && [ $QN -lt ${QMAX:-240} ]; do [ $QN = 0 ] && echo "quiet flag is up, waiting"; sleep 5; QN=$((QN + 1)); done
