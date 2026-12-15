#!/usr/bin/env python3
"""Shift the GPS records of a RINEX 3 navigation file by whole GPS weeks.

Used to build test files for a chosen day from archived data: shifting by
whole weeks keeps every time of week (toe, toc, transmission time) valid.
Only the header and the GPS records are written.

    shift_rinex_weeks.py IN.rnx[.gz] OUT.rnx[.gz] WEEKS
"""
import datetime as dt
import gzip
import sys


def open_any(path, mode):
    return gzip.open(path, mode + "t") if path.endswith(".gz") else open(path, mode)


def main():
    src, dst, weeks = sys.argv[1], sys.argv[2], int(sys.argv[3])
    days = 7 * weeks
    with open_any(src, "r") as f:
        lines = f.read().splitlines()
    out = []
    i = 0
    while i < len(lines):
        line = lines[i]
        out.append(line)
        i += 1
        if line[60:73] == "END OF HEADER":
            break
        if line[60:76] == "TIME SYSTEM CORR" and line.startswith("GPUT"):
            w = int(line[45:50]) + weeks
            out[-1] = line[:45] + f"{w:5d}" + line[50:]
    while i < len(lines):
        line = lines[i]
        if line[:1] == "G" and line[1:3].isdigit():
            t = dt.datetime(int(line[4:8]), int(line[9:11]), int(line[12:14]),
                            int(line[15:17]), int(line[18:20]), int(line[21:23]))
            t += dt.timedelta(days=days)
            head = f"{line[:3]} {t:%Y %m %d %H %M %S}"
            rec = [head + line[23:]] + lines[i + 1:i + 8]
            # broadcast orbit 5: third value is the GPS week
            b5 = rec[5]
            week = float(b5[42:61].replace("D", "E")) + weeks
            rec[5] = b5[:42] + f"{week:19.12e}" + b5[61:]
            out.extend(rec)
            i += 8
        else:
            i += 1
    with open_any(dst, "w") as f:
        f.write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
