#!/usr/bin/env bash

TARGET="build/linterp"
ATTEMPTS=100
GDB_CMDS="run --all"

if [ ! -f "$TARGET" ]; then
    echo "[-] Error: Executable $TARGET not found. Run make first."
    exit 1
fi

echo "[+] Starting automated stress-test trap ($ATTEMPTS loops)..."

for ((i=1; i<=ATTEMPTS; i++)); do
    output=$(gdb -ex "$GDB_CMDS" -ex "bt" -ex "quit" --batch "$TARGET" <<< "q" 2>&1)
    
    if echo "$output" | grep -qE "c0000374|Segmentation fault|SIGSEGV|SIGTRAP|ntdll"; then
        echo -e "\n❌ CRASH DETECTED ON ATTEMPT #$i!"
        echo "=================================================="
        echo "$output"
        echo "=================================================="
        exit 0
    fi
    
    if (( i % 50 == 0 )); then
        echo -n "."
    fi
done

echo -e "\n[+] Finished. 0 crashes encountered in $ATTEMPTS attempts."
exit 0
