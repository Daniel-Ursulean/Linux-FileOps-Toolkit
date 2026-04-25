#!/bin/bash

mkdir -p tmp/scenariu_test_src/app tmp/scenariu_test_src/lib/include

touch tmp/scenariu_test_src/app/main_demo.c
touch tmp/scenariu_test_src/lib/util.c
touch tmp/scenariu_test_src/lib/include/util.h

echo "int util_add(int a, int b);" > tmp/scenariu_test_src/lib/include/util.h
echo "int util_add(int a, int b){ return a+b;}" > tmp/scenariu_test_src/lib/util.c

echo "#include \"util.h\"
#include <stdio.h>
int main() { printf(\"%d\", util_add(2, 3)); return 0; }" > tmp/scenariu_test_src/app/main_demo.c

export CFLAGS="-Itmp/scenariu_test_src/lib/include -std=c11 -Wall -Wextra"
bash tools/fileops.sh build --src tmp/scenariu_test_src

if [ -x "bin/demo" ]; then
    ./bin/demo > tmp/demo_out.txt
    exit_code=$?
    rezultat=$(cat tmp/demo_out.txt)
    if [ $exit_code -eq 0 ] && [ "$rezultat" == "5" ]; then
        exit 0
    else
        exit 1
    fi
else
    exit 1
fi


