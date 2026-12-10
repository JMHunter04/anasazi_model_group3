#!/usr/bin/env python3
import csv, os, re, shutil, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SKIP = {"run_id", "point", "seed", "group", "varied"}

def with_values(text, values):
    for k, v in values.items():
        text, n = re.subn(rf"^{re.escape(k)}\s*=.*$", f"{k} = {v}", text, flags=re.M)
        if n == 0:
            text += f"\n{k} = {v}\n"
    return text

def main(design):
    rows = list(csv.DictReader(open(design)))
    res = os.path.join(HERE, "results", os.path.basename(design)[:-4]); tmp = os.path.join(HERE, "tmp")
    os.makedirs(res, exist_ok=True); os.makedirs(tmp, exist_ok=True)
    base_model = open(os.path.join(ROOT, "props", "model.props")).read()
    base_cfg = open(os.path.join(ROOT, "props", "config.props")).read()
    t0 = time.time(); done = 0
    for i, r in enumerate(rows, 1):
        dest = os.path.join(res, r["run_id"] + ".csv")
        if os.path.exists(dest):
            continue
        params = {k: v for k, v in r.items() if k not in SKIP and v != ""}
        params["result.file"] = os.path.join(tmp, "out.csv")
        params["migration.result.file"] = os.path.join(tmp, "mig.csv")
        mp, cp = os.path.join(tmp, "model.props"), os.path.join(tmp, "config.props")
        open(mp, "w").write(with_values(base_model, params))
        open(cp, "w").write(with_values(base_cfg, {"random.seed": r["seed"]}))
        if os.path.exists(params["result.file"]):
            os.remove(params["result.file"])
        p = subprocess.run(["mpirun", "-bind-to", "none", "-n", "1", "./bin/main.exe", cp, mp],
                           cwd=ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
        if p.returncode != 0 or not os.path.exists(params["result.file"]):
            print(f"[{i}/{len(rows)}] {r['run_id']} FAILED\n{p.stderr[-400:]}")
            continue
        shutil.copy(params["result.file"], dest)
        done += 1
        eta = (time.time() - t0) / done * (len(rows) - i)
        print(f"[{i}/{len(rows)}] {r['run_id']} done, about {eta/60:.0f} min left")
    print("Finished.")

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "design_oat.csv"))
