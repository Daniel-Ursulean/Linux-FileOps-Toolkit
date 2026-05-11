#!/bin/bash

PASS=0
FAIL=0

check() {
    local descriere=$1
    local conditie=$2
    if [ "$conditie" -eq 1 ]; then
        echo "[PASS] $descriere"
        PASS=$((PASS + 1))
    else
        echo "[FAIL] $descriere"
        FAIL=$((FAIL + 1))
    fi
}

rm -f data/ipc.mmap data/inventory.db
mkdir -p data reports

echo "--- rulam managerul cu 2 workeri ---"

bash tools/fileops.sh run -- fileops_manager --root ./src --workers 2 --ipc data/ipc.mmap --db data/inventory.db

check "data/inventory.db creat" $([ -f data/inventory.db ] && echo 1 || echo 0)
check "data/inventory.db nevid" $([ -s data/inventory.db ] && echo 1 || echo 0)

echo "--- verificam DB cu --verify ---"

bash tools/fileops.sh run -- fileops_manager --db data/inventory.db --verify

check "verify returneaza succes" $([ $? -eq 0 ] && echo 1 || echo 0)

echo "--- verificam DB cu --dump ---"

dump=$(bash tools/fileops.sh run -- fileops_manager --db data/inventory.db --dump)

check "magic=INV4" $(echo "$dump" | grep -q "magic=INV4" && echo 1 || echo 0)
check "complete=1" $(echo "$dump" | grep -q "complete=1" && echo 1 || echo 0)
check "worker_count=2" $(echo "$dump" | grep -q "worker_count=2" && echo 1 || echo 0)
check "file_record_count > 0" $(echo "$dump" | grep -q "file_record_count=[^0]" && echo 1 || echo 0)

echo ""
echo "TOTAL: $PASS PASS, $FAIL FAIL"

[ "$FAIL" -eq 0 ] && exit 0 || exit 1