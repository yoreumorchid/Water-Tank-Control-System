"""Part 3 analysis: compare the FIFO and urgent-first runs.

Usage: python analyse_part3.py logs/part3_fifo.txt logs/part3_urgent_first.txt

For each run it matches sender records (GEN) to link records (TX) and receiver
records (RX) by message ID, checks the run is valid, then prints the delivery
order, end-to-end response times and urgent deadline misses.
"""
import re
import sys

# Case A = messages 1-3 (brief example), case B = messages 4-21 (long backlog).
CASES = {"A": range(1, 4), "B": range(4, 22)}


def load(path):
    gen, tx, rx, order, tx_order, done = {}, {}, {}, [], [], None
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            p = line.strip().split(",")
            if p[0] == "GEN" and len(p) == 6:
                gen[int(p[1])] = dict(type=p[2], planned=int(p[3]), event=int(p[4]), status=p[5])
            elif p[0] == "TX" and len(p) == 8:
                tx[int(p[2])] = dict(start=int(p[6]), arrival=int(p[7]))
                tx_order.append(int(p[2]))
            elif p[0] == "RX" and len(p) == 10:
                rx[int(p[2])] = dict(event=int(p[4]), finish=int(p[5]), e2e=int(p[6]))
                order.append(int(p[2]))
            elif p[0] == "PART3_DONE":
                done = dict(re.findall(r"(\w+)=(\w+)", line))
    if done is None:
        raise SystemExit(f"{path}: no PART3_DONE line, so the log is incomplete")
    return dict(gen=gen, tx=tx, rx=rx, order=order, tx_order=tx_order, done=done)


def validate(path, run):
    gen, tx, rx, done = run["gen"], run["tx"], run["rx"], run["done"]
    problems = []
    if len(gen) != int(done["messages"]):
        problems.append(f"{len(gen)} GEN records, expected {done['messages']}")
    problems += [f"message {i} was not queued" for i, g in gen.items() if g["status"] != "OK"]
    problems += [f"message {i} has no completion" for i in gen if i not in rx]
    if len(run["order"]) != len(set(run["order"])):
        problems.append("a message was delivered twice")
    if run["order"] != run["tx_order"]:
        problems.append("receiver order differs from link order")
    link_us = int(done["link_ms"]) * 1000
    for i in rx:
        if rx[i]["event"] != gen[i]["event"] or rx[i]["e2e"] != rx[i]["finish"] - gen[i]["event"]:
            problems.append(f"message {i}: timestamps do not match")
        if tx[i]["arrival"] - tx[i]["start"] < link_us:
            problems.append(f"message {i}: link delay shorter than {link_us} us")
    for a, b in zip(run["order"], run["order"][1:]):
        if tx[b]["start"] < tx[a]["arrival"]:
            problems.append(f"transmissions {a} and {b} overlap")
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


def main(paths):
    runs = []
    for path in paths:
        run = load(path)
        validate(path, run)
        runs.append(run)
        print(f"{path}: valid, policy {run['done']['policy']}, {len(run['rx'])} messages")

    if len(runs) == 2:
        a, b = runs
        same = [(g["type"], g["planned"]) for _, g in sorted(a["gen"].items())] == \
               [(g["type"], g["planned"]) for _, g in sorted(b["gen"].items())]
        same &= all(a["done"][k] == b["done"][k] for k in ("link_ms", "urgent_deadline_ms"))
        if not same or a["done"]["policy"] == b["done"]["policy"]:
            raise SystemExit("The two runs are not a valid FIFO / urgent-first pair")
        shift = max(abs(a["gen"][i]["event"] - b["gen"][i]["event"]) for i in a["gen"])
        print(f"Same workload in both runs; largest event-time difference {shift} us")

    for case, ids in CASES.items():
        print(f"\nCase {case}")
        for run in runs:
            s = summarise(run, ids)
            print(f"  {run['done']['policy']}")
            print(f"    order          {' '.join(s['order'])}")
            print(f"    urgent         {s['urgent']:.3f} ms, misses {s['misses']}/{s['total']}")
            print(f"    routine        mean {s['routine_mean']:.3f} ms, max {s['routine_max']:.3f} ms")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    main(sys.argv[1:])
