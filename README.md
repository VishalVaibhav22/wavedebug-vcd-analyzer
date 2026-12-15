# WaveDebug

WaveDebug is a command line tool that reads a Verilog VCD (Value Change Dump) file. It keeps every signal's changes in memory as sorted arrays. You can then search signals, look at the hierarchy, and ask for the value of a signal at any time, quickly.

## Build and run

You need `g++` with C++17, `cmake` and `make`. GoogleTest is downloaded by CMake. To make test traces you also need `iverilog` and `python3`.

```bash
cmake -S . -B build
cmake --build build
./build/wavedebug_cli
```

The tool reads one command per line:

| Command | What it does |
|---|---|
| `load <file>` | load a VCD file |
| `list` | print the scope hierarchy with each signal's width |
| `find <text>` | print the paths of signals that contain the text |
| `value <path> <time>` | print the value of a signal at a time |
| `range <path> <t1> <t2>` | print every change with `t1 <= time <= t2` |
| `next <path> <time>` | print the first change after a time |
| `stats` | print scopes, signals, changes, last time, load time and memory |
| `quit` | exit |

Values are printed in binary, most significant bit first. An unknown bit (`x` or `z`) is printed as `x`.

## Example session

This uses `examples/sample.vcd`, an 8 bit counter.

```
$ ./build/wavedebug_cli
load examples/sample.vcd
loaded 6 signals, 128 changes in 0.6 ms
list
tb
  count [8]
  clk [1]
  rst [1]
  dut
    clk [1]
    rst [1]
    count [8]
find count
tb.count
tb.dut.count
value tb.dut.count 55
00000101
range tb.dut.count 20 40
25  00000010
35  00000011
next tb.clk 12
15  1
stats
scopes: 2
signals: 6
changes: 128
last time: 200
load time: 0.6 ms
memory (estimate): 3072 bytes
quit
```

## Viewer (Qt)

There is also a small window to look at a waveform. On the left is the scope hierarchy as a tree. Each signal has a checkbox. A checked signal gets a row in the timeline on the right. Single bit signals are drawn as high and low lines. Wider signals are drawn as boxes with the value inside when it fits. Unknown values are red.

To zoom, drag with the left mouse button across the timeline and let go. The toolbar also has Zoom in, Zoom out and Reset view buttons, and Open to load another file. The status bar shows the visible time range and how many signals are selected.

Install Qt, then build as usual:

```bash
sudo apt install qt6-base-dev
cmake -S . -B build
cmake --build build
./build/wavedebug_gui examples/sample.vcd
```

The viewer can also save a picture of itself and exit. It checks the first few signals in the file and can zoom to a time range first:

```bash
QT_QPA_PLATFORM=offscreen ./build/wavedebug_gui examples/sample.vcd --screenshot docs/viewer_full.png
QT_QPA_PLATFORM=offscreen ./build/wavedebug_gui examples/sample.vcd --range 20 100 --screenshot docs/viewer_zoomed.png
```

The viewer is optional. The engine, the CLI, the tests and the benchmark do not need Qt. If Qt is not installed, CMake skips the viewer. You can also skip it yourself:

```bash
cmake -S . -B build -DBUILD_GUI=OFF
```

When the view changes, each row only reads the changes inside the visible time range. It uses the same range query as the `range` command in the CLI, plus one value at time query for the value at the left edge. When many changes fall on the same pixel column, the viewer draws one filled bar there, so a zoomed out view of a big trace stays quick.

![Full view](docs/viewer_full.png)

The whole sample trace, with the counter, the clock and the reset.

![Zoomed view](docs/viewer_zoomed.png)

The same trace zoomed in, where the counter values can be read.

Limitations of the viewer:

- Values are shown in binary only.
- There are no cursors and no signal search.
- Signals wider than 64 bits are not loaded, so they are not shown.

## How the data is stored

The file is read once. Each signal keeps three arrays of the same length: `times`, `values` and `unknownMask`. The times come out of the file in order, so `times` is already sorted. A change is only stored when the value really changes.

A hash map goes from the full path (like `tb.dut.count`) to the signal. A second hash map goes from the VCD id code to its signals and is used while reading the file.

Queries use binary search on `times`. Here n is the number of changes of one signal, k is the number of results and S is the number of signals.

| Query | How | Time |
|---|---|---|
| value at time | `upper_bound` for the time, then step back one | O(log n) |
| range | `lower_bound` for `t1`, then walk forward until `t2` | O(log n + k) |
| next change | `upper_bound` for the time | O(log n) |
| signal by path | hash map lookup | O(1) average |
| find by name | check every path for the text, then sort | O(S x path length) |

Each stored change takes about 24 bytes (time, value and mask, 8 bytes each).

## Making test traces

Small trace with Icarus Verilog. This is how `examples/sample.vcd` was made:

```bash
cd examples
iverilog -o sim.vvp tb.v counter.v
vvp sim.vvp
```

Big trace with more than 1,000,000 changes. The script runs the same counter for a long time and writes `data/big.vcd`:

```bash
./scripts/make_big_vcd.sh
```

Random trace without Icarus Verilog. It makes a nested hierarchy of 1 bit and 8 bit signals:

```bash
python3 tools/gen_vcd.py --signals 100 --changes 1000000 --out data/gen.vcd
```

The `data/` folder is not committed.

## Tests and benchmark

Run the tests:

```bash
./build/wavedebug_tests
```

Run the tests with address and undefined behaviour sanitizers:

```bash
cmake -S . -B build-asan -DUSE_SANITIZERS=ON
cmake --build build-asan
./build-asan/wavedebug_tests
```

Run the benchmark with a release build:

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
./build-release/wavedebug_bench data/big.vcd
```

The benchmark picks 1,000 random queries with a fixed seed. Each query is a signal that has changes and a time between its first and last change. Each query type is run with binary search and again with a plain scan from the start of the array. Range queries use a window of 1000 time units. All answers are compared, and the program stops with an error if any of them differ.

## Benchmark

Machine: AMD Ryzen 5 5625U (12 logical cores), 7.4 GB RAM available to WSL2, Ubuntu on Windows. Release build (`-DCMAKE_BUILD_TYPE=Release`).

The benchmark loads a VCD file, then runs 1,000 random queries of each type with a fixed seed. Each query is run with the index (binary search) and with a sequential scan that walks the signal's times from the start. The program checks that both give the same answer for every query.

### Large trace

File: `data/big.vcd`, made with Icarus Verilog from `examples/tb_big.v` (about 27 MB). It has 6 signals and 3,600,014 stored changes. Loading takes about 620 to 900 ms.

| Query | Indexed total (ms) | Sequential total (ms) | Speedup |
|---|---|---|---|
| value at time | 0.486 | 480.254 | 987.8x |
| range (1000 time units) | 1.578 | 579.924 | 367.6x |
| next change | 0.434 | 200.407 | 462.0x |

With 1,000 queries, the average per query in microseconds is the same number as the total in milliseconds. For example, 0.486 ms total is 0.486 us per query.

Timings change a little from run to run. Over 3 runs the speedup was 982 to 991x for value at time, 266 to 432x for range, and 440 to 462x for next change.

### Smaller random trace

File: `data/gen.vcd`, made with `tools/gen_vcd.py --signals 50 --changes 200000`. It has 50 signals and 200,050 changes.

| Query | Indexed total (ms) | Sequential total (ms) | Speedup |
|---|---|---|---|
| value at time | 0.305 | 3.061 | 10.0x |
| range (1000 time units) | 0.309 | 3.829 | 12.4x |
| next change | 0.183 | 1.134 | 6.2x |

### Why the speedup is different

The large trace has only 6 signals, so each signal has hundreds of thousands of changes and a sequential scan has a lot to walk through. The smaller trace spreads its changes over 50 signals, about 4,000 each, so a scan is already cheap. Binary search needs only a few steps in both cases, so the speedup grows with the number of changes per signal.

## Limitations

- Signals wider than 64 bits are skipped.
- Real values (`r` lines) are counted and ignored.
- `x` and `z` are both stored as unknown, they are not told apart.
- The whole file is read into memory, so very large files may not fit.
