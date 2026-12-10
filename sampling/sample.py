#!/usr/bin/env python3
import argparse, csv, os, random

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

def load_params(features):
    props = open(os.path.join(ROOT, "props", "model.props")).read()
    keys = {l.split("=")[0].strip() for l in props.splitlines() if "=" in l and not l.lstrip().startswith("#")}
    out = []
    for p in csv.DictReader(open(os.path.join(HERE, "params.csv"))):
        if p["name"] not in keys:
            print(f"  skipped {p['name']} (not in model.props yet)")
            continue
        if features and p["feature"] not in features:
            continue
        p["min"], p["max"], p["default"] = float(p["min"]), float(p["max"]), float(p["default"])
        out.append(p)
    return out

def fmt(p, v):
    return str(int(round(v))) if p["type"] == "int" else f"{v:.4g}"

def oat(params, levels):
    rows = [dict(group="default", varied="none", **{p["name"]: fmt(p, p["default"]) for p in params})]
    for p in params:
        for k in range(levels):
            v = p["min"] + (p["max"] - p["min"]) * k / (levels - 1)
            r = {q["name"]: fmt(q, q["default"]) for q in params}
            r[p["name"]] = fmt(p, v)
            rows.append(dict(group="oat", varied=p["name"], **r))
    return rows

def lhs(params, n, rng):
    cols = {}
    for p in params:
        strata = list(range(n)); rng.shuffle(strata)
        cols[p["name"]] = [fmt(p, p["min"] + (p["max"] - p["min"]) * (s + rng.random()) / n) for s in strata]
    return [dict(group="lhs", varied="all", **{k: cols[k][i] for k in cols}) for i in range(n)]

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("mode", choices=["oat", "lhs"])
    ap.add_argument("--levels", type=int, default=5)
    ap.add_argument("--n", type=int, default=60)
    ap.add_argument("--seeds", type=int, default=5)
    ap.add_argument("--features", nargs="*")
    ap.add_argument("--rng", type=int, default=2026)
    ap.add_argument("--tag", default="", help="added to the file name, e.g. _test")
    a = ap.parse_args()
    params = load_params(a.features)
    rng = random.Random(a.rng)
    points = oat(params, a.levels) if a.mode == "oat" else lhs(params, a.n, rng)
    out = os.path.join(HERE, f"design_{a.mode}{a.tag}.csv")
    names = [p["name"] for p in params]
    with open(out, "w", newline="") as f:
        w = csv.DictWriter(f, ["run_id", "point", "seed", "group", "varied"] + names)
        w.writeheader()
        rid = 0
        for i, pt in enumerate(points):
            for s in range(1, a.seeds + 1):
                rid += 1
                w.writerow(dict(run_id=f"{a.mode}_{rid:04d}", point=i, seed=s, **pt))
    print(f"{rid} runs ({len(points)} points x {a.seeds} seeds) written to {out}")
