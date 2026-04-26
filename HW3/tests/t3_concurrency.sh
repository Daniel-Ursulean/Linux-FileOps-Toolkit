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

rm -f data/index.db data/proc.db
rm -f data/index_vechi.db data/proc_vechi.db
rm -f reports/T3_filediff.txt reports/T3_procdiff.txt
mkdir -p data reports

echo "--- fileops_indexer concurent ---"

bash tools/fileops.sh run -- fileops_indexer --root ./src --db data/index.db &
bash tools/fileops.sh run -- fileops_indexer --root ./include --db data/index.db &
bash tools/fileops.sh run -- fileops_indexer --root ./tests --db data/index.db &
wait

check "data/index.db creat si nevid" $([ -s data/index.db ] && echo 1 || echo 0)

stare=$(od -An -j16 -N1 -tu1 data/index.db | tr -d ' ')
check "index.db este SEALED" $([ "$stare" -eq 1 ] && echo 1 || echo 0)

echo "--- proc_snapshot concurent ---"

bash tools/fileops.sh run -- proc_snapshot --db data/proc.db &
bash tools/fileops.sh run -- proc_snapshot --db data/proc.db &
bash tools/fileops.sh run -- proc_snapshot --db data/proc.db &
wait

check "data/proc.db creat si nevid" $([ -s data/proc.db ] && echo 1 || echo 0)

stare=$(od -An -j16 -N1 -tu1 data/proc.db | tr -d ' ')
check "proc.db este SEALED" $([ "$stare" -eq 1 ] && echo 1 || echo 0)

echo "--- db_diff fisiere ---"

cp data/index.db data/index_vechi.db
rm -f data/index.db
bash tools/fileops.sh run -- fileops_indexer --root ./src --db data/index.db
bash tools/fileops.sh run -- db_diff --old data/index_vechi.db --new data/index.db --out reports/T3_filediff.txt

check "T3_filediff.txt creat" $([ -s reports/T3_filediff.txt ] && echo 1 || echo 0)

echo "--- db_diff procese ---"

cp data/proc.db data/proc_vechi.db
rm -f data/proc.db
bash tools/fileops.sh run -- proc_snapshot --db data/proc.db
bash tools/fileops.sh run -- db_diff --old data/proc_vechi.db --new data/proc.db --out reports/T3_procdiff.txt

check "T3_procdiff.txt creat" $([ -s reports/T3_procdiff.txt ] && echo 1 || echo 0)

echo ""
echo "TOTAL: $PASS PASS, $FAIL FAIL"

[ "$FAIL" -eq 0 ] && exit 0 || exit 1