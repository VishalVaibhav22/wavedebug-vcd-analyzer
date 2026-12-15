#!/usr/bin/env python3
import argparse
import random

FIRST = ord("!")
COUNT = ord("~") - FIRST + 1


def idCode(n):
    code = ""
    while True:
        code += chr(FIRST + n % COUNT)
        n = n // COUNT
        if n == 0:
            return code
        n -= 1


def valueLine(width, value, code):
    if width == 1:
        return str(value) + code
    return "b" + format(value, "b") + " " + code


def writeHeader(out, widths, codes):
    out.write("$timescale 1ns $end\n")
    out.write("$scope module top $end\n")
    for i in range(len(widths)):
        if i % 10 == 0:
            if i > 0:
                out.write("$upscope $end\n")
            out.write("$scope module m%d $end\n" % (i // 10))
        out.write("$var wire %d %s s%d $end\n" % (widths[i], codes[i], i))
    out.write("$upscope $end\n")
    out.write("$upscope $end\n")
    out.write("$enddefinitions $end\n")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--signals", type=int, default=100)
    parser.add_argument("--changes", type=int, default=1000000)
    parser.add_argument("--out", required=True)
    parser.add_argument("--seed", type=int, default=1)
    args = parser.parse_args()

    rng = random.Random(args.seed)
    # every third signal is an 8 bit vector
    widths = [8 if i % 3 == 2 else 1 for i in range(args.signals)]
    codes = [idCode(i) for i in range(args.signals)]
    last = [0] * args.signals

    with open(args.out, "w") as out:
        writeHeader(out, widths, codes)
        lines = ["#0", "$dumpvars"]
        for i in range(args.signals):
            lines.append(valueLine(widths[i], 0, codes[i]))
        lines.append("$end")

        time = 0
        for n in range(args.changes):
            time += rng.randint(1, 10)
            lines.append("#%d" % time)
            s = rng.randrange(args.signals)
            # adding 1..max-1 and wrapping always gives a different value
            top = 1 << widths[s]
            last[s] = (last[s] + rng.randint(1, top - 1)) % top
            lines.append(valueLine(widths[s], last[s], codes[s]))
            if len(lines) >= 10000:
                out.write("\n".join(lines) + "\n")
                lines = []
        out.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
