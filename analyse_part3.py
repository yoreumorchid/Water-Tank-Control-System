"""Part 3 analysis: compare the FIFO and urgent-first runs.

Usage: python analyse_part3.py logs/part3_fifo.txt logs/part3_urgent_first.txt

For each run it matches sender records (GEN) to link records (TX) and receiver
records (RX) by message ID, checks the run is valid, then prints the delivery
order, end-to-end response times and urgent deadline misses.
"""
import argparse
import csv
import re

# Case A = messages 1-3 (brief example), case B = messages 4-21 (long backlog).
CASES = {"A": range(1, 4), "B": range(4, 22)}
# Independent check against part3_test_plan.md, including the 17-message burst.
EXPECTED = ([("Routine", 100), ("Routine", 102), ("HighWater", 104)]
            + [("Routine", 300)] * 17 + [("HighWater", 304)])


def load(path):
    gen, tx, rx, done = {}, {}, {}, None
    # Map each record to its destination, expected field count and ID column.
    formats = {"GEN": (gen, 6, 1), "TX": (tx, 8, 2), "RX": (rx, 10, 2)}
    with open(path, encoding="utf-8", errors="replace") as f:
        for line_no, line in enumerate(f, 1):
            p = line.strip().split(",")
            tag = p[0]
            if tag == "PART3_DONE":
                if done is not None:
                    raise SystemExit(f"{path}: more than one run in log")
                done = dict(re.findall(r"(\w+)=(\w+)", line))
            if tag not in formats:
                continue
            records, width, column = formats[tag]
            if len(p) != width:
                raise SystemExit(f"{path}:{line_no}: malformed {tag} record")
            try:
                i = int(p[column])
                if i in records:
                    raise SystemExit(f"{path}:{line_no}: duplicate {tag} ID {i}")
                if tag == "GEN":
                    gen[i] = dict(type=p[2], planned=int(p[3]), event=int(p[4]), status=p[5])
                elif tag == "TX":
                    tx[i] = dict(type=p[3], event=int(p[5]), start=int(p[6]), arrival=int(p[7]))
                else:
                    rx[i] = dict(type=p[3], event=int(p[4]), finish=int(p[5]), e2e=int(p[6]))
            except ValueError:
                raise SystemExit(f"{path}:{line_no}: invalid number in {tag} record")
    if done is None:
        raise SystemExit(f"{path}: no PART3_DONE line, so the log is incomplete")
    return dict(gen=gen, tx=tx, rx=rx, order=list(rx), tx_order=list(tx), done=done)


def validate(path, run):
    gen, tx, rx, done = run["gen"], run["tx"], run["rx"], run["done"]
    problems = []
    ids = list(range(1, len(EXPECTED) + 1))
    if list(gen) != ids or done.get("messages") != str(len(ids)):
        problems.append(f"expected GEN IDs 1-{len(ids)} in generation order")
    if tx.keys() != gen.keys() or rx.keys() != gen.keys():
        problems.append("GEN, TX and RX must contain the same message IDs")
    if run["order"] != run["tx_order"]:
        problems.append("receiver order differs from link order")
    if done.get("policy") not in ("FIFO", "URGENT_FIRST"):
        problems.append("unknown or missing policy")
    if done.get("link_ms") != "10" or done.get("urgent_deadline_ms") != "200":
        problems.append("expected a 10 ms link and a 200 ms urgent deadline")
    if problems:
        raise SystemExit(f"{path}: INVALID RUN\n  " + "\n  ".join(problems))

    link_us = int(done["link_ms"]) * 1000
    for i, expected in enumerate(EXPECTED, 1):
        g = gen[i]
        if (g["type"], g["planned"]) != expected:
            problems.append(f"message {i}: expected {expected[0]} at {expected[1]} ms")
        if g["status"] != "OK":
            problems.append(f"message {i} was not queued")
        if g["event"] < g["planned"] * 1000 or (i > 1 and g["event"] < gen[i - 1]["event"]):
            problems.append(f"message {i}: event before target or previous event")
        if not g["type"] == tx[i]["type"] == rx[i]["type"]:
            problems.append(f"message {i}: type changed in transit")
        if not g["event"] == tx[i]["event"] == rx[i]["event"]:
            problems.append(f"message {i}: event timestamp changed in transit")
        if not g["event"] <= tx[i]["start"] <= tx[i]["arrival"] <= rx[i]["finish"]:
            problems.append(f"message {i}: timestamps out of order")
        if rx[i]["e2e"] != rx[i]["finish"] - g["event"]:
            problems.append(f"message {i}: incorrect end-to-end time")
        if tx[i]["arrival"] - tx[i]["start"] < link_us:
            problems.append(f"message {i}: link delay shorter than {link_us} us")
    for a, b in zip(run["order"], run["order"][1:]):
        if tx[b]["start"] < tx[a]["arrival"]:
            problems.append(f"transmissions {a} and {b} overlap")
    # Each alarm must occur while the first routine is in flight, after the
    # other routines were generated. Otherwise the intended contention is lost.
    for case, ids in CASES.items():
        first = tx[ids[0]]
        if not first["start"] <= gen[ids[-1]]["event"] < first["arrival"]:
            problems.append(f"case {case}: alarm outside first routine transmission")
    if problems:
        raise SystemExit(f"{path}: INVALID RUN\n  " + "\n  ".join(problems))


def summarise(run, ids):
    deadline = int(run["done"]["urgent_deadline_ms"]) * 1000
    ids = set(ids)
    urgent = [i for i in ids if run["gen"][i]["type"] == "HighWater"]
    routine = [i for i in ids if i not in urgent]
    e2e = lambda group: [run["rx"][i]["e2e"] / 1000 for i in group]
    return dict(
        order=[("U" if i in urgent else "R") + str(i) for i in run["order"] if i in ids],
        urgent=max(e2e(urgent)),
        routine_mean=sum(e2e(routine)) / len(routine),
        routine_max=max(e2e(routine)),
        misses=sum(run["rx"][i]["e2e"] > deadline for i in urgent),
        total=len(urgent),
    )


def compare_inputs(runs, csv_path=None):
    by_policy = {run["done"]["policy"]: run["gen"] for run in runs}
    if set(by_policy) != {"FIFO", "URGENT_FIRST"}:
        raise SystemExit("Expected one FIFO and one URGENT_FIRST run")
    fifo, urgent = by_policy["FIFO"], by_policy["URGENT_FIRST"]
    # Both runs have already passed the per-ID schedule and type checks.
    rows = []
    for i, g in fifo.items():
        a, b = g["event"], urgent[i]["event"]
        rows.append((i, g["type"], g["planned"], a, b, abs(a - b)))
    if csv_path:
        with open(csv_path, "x", newline="", encoding="utf-8") as f:
            writer = csv.writer(f)
            writer.writerow(["msg_id", "type", "planned_ms", "fifo_event_us",
                             "urgent_first_event_us", "abs_diff_us"])
            writer.writerows(rows)
    differences = [row for row in rows if row[-1]]
    same_ms = sum(a // 1000 == b // 1000 for _, _, _, a, b, _ in rows)
    print(f"IDs, types and planned times match the test plan: {len(rows)}/{len(EXPECTED)}")
    print(f"Events in the same 1 ms interval: {same_ms}/{len(rows)}")
    print(f"Exact event times: {len(rows) - len(differences)}/{len(rows)} match, "
          f"largest difference {max(row[-1] for row in rows)} us")
    for i, kind, _, a, b, delta in differences:
        print(f"  ID {i} {kind}: FIFO {a} us, URGENT_FIRST {b} us (difference {delta} us)")
    return not differences


def main(paths, csv_path=None, require_exact=False):
    if len(paths) > 2 or (len(paths) != 2 and (csv_path or require_exact)):
        raise SystemExit("Use one log for analysis or two logs for comparison")
    runs = []
    for path in paths:
        run = load(path)
        validate(path, run)
        runs.append(run)
        print(f"{path}: valid, policy {run['done']['policy']}, {len(run['rx'])} messages")

    if len(runs) == 2:
        if not compare_inputs(runs, csv_path) and require_exact:
            raise SystemExit("Recorded event times differ between policies")

    for case, ids in CASES.items():
        print(f"\nCase {case}")
        for run in runs:
            s = summarise(run, ids)
            print(f"  {run['done']['policy']}")
            print(f"    order          {' '.join(s['order'])}")
            print(f"    urgent         {s['urgent']:.3f} ms, misses {s['misses']}/{s['total']}")
            print(f"    routine        mean {s['routine_mean']:.3f} ms, max {s['routine_max']:.3f} ms")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+")
    parser.add_argument("--csv", help="write the per-message comparison to this CSV file")
    parser.add_argument("--require-exact", action="store_true",
                        help="fail if any measured event time differs, even by 1 us")
    args = parser.parse_args()
    try:
        main(args.logs, args.csv, args.require_exact)
    except OSError as error:
        parser.error(str(error))
