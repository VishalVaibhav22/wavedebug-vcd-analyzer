#!/bin/bash
set -e
cd "$(dirname "$0")/.."
mkdir -p data
iverilog -o data/big.vvp examples/tb_big.v examples/counter.v
cd data
vvp big.vvp
cd ..
ls -lh data/big.vcd
wc -l data/big.vcd
