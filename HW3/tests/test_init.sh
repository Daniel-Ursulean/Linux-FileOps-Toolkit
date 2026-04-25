#!/bin/bash

bash tools/fileops.sh init &> /dev/null
if [[ -d "bin" && -d "src" && -d "include" && -d "data" && -d "logs" && -d "reports" && -d "tmp" && -d "tests" && -d "doc" && -d "tools" ]]; then
    exit 0
else
    exit 1
fi