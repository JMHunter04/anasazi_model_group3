#!/usr/bin/env python3
import csv, os, sys
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
METRICS = ["mae", "peak", "early", "empty", "jumps"]
LABEL = {"mae": "Error vs data (households)", "peak": "Peak households",
         "early": "Mean households 850-1050", "empty": "Year valley empties",
         "jumps": "Mean yearly change"}
plt.rcParams.update({"font.size": 13, "axes.titlesize": 14, "axes.labelsize": 13})

def series(path):
    d = {}
    for row in csv.reader(open(path)):
        try: d[int(row[0])] = float(row[1])
        except (ValueError, IndexError): pass
    return d

TARGET = series(os.path.join(ROOT, "data", "target_data.csv"))

def metrics(s):
    yrs = sorted(y for y in s if 800 <= y <= 1350)
    v = np.array([s[y] for y in yrs])
    t = np.array([TARGET.get(y, np.nan) for y in yrs])
    empty = next((y for y in yrs if y >= 1250 and s[y] == 0), 1351)
    early = [s[y] for y in yrs if 850 <= y <= 1050]
    return dict(mae=np.nanmean(np.abs(v - t)), peak=v.max(), early=np.mean(early),
                empty=empty, jumps=np.mean(np.abs(np.diff(v))))

def rank(x):
    r = np.empty(len(x)); r[np.argsort(x, kind="stable")] = np.arange(len(x)); return r

def spearman(x, y):
    if np.std(x) == 0 or np.std(y) == 0: return 0.0
    return float(np.corrcoef(rank(x), rank(y))[0, 1])

def main(design):
    rows = list(csv.DictReader(open(design)))
    mode = os.path.basename(design).replace("design_", "").replace(".csv", "")
    kind = "oat" if mode.startswith("oat") else "lhs"
    figs = os.path.join(HERE, "figures"); os.makedirs(figs, exist_ok=True)
    pnames = [k for k in rows[0] if k not in {"run_id", "point", "seed", "group", "varied"}]
    curves, per_run = {}, []
    for r in rows:
        f = os.path.join(HERE, "results", os.path.basename(design)[:-4], r["run_id"] + ".csv")
        if not os.path.exists(f): continue
        s = series(f); curves[r["run_id"]] = s
        per_run.append({**r, **metrics(s)})
    print(f"{len(per_run)} of {len(rows)} runs found")

    pts = {}
    for r in per_run: pts.setdefault(r["point"], []).append(r)
    summary = []
    for pid, rs in pts.items():
        row = {k: rs[0][k] for k in ["point", "group", "varied"] + pnames}
        for m in METRICS:
            vals = [x[m] for x in rs]
            row[m], row[m + "_sd"] = np.mean(vals), np.std(vals)
        row["runs"] = [x["run_id"] for x in rs]
        summary.append(row)
    with open(os.path.join(HERE, f"summary_{mode}.csv"), "w", newline="") as f:
        cols = ["point", "group", "varied"] + pnames + [c for m in METRICS for c in (m, m + "_sd")]
        w = csv.DictWriter(f, cols, extrasaction="ignore"); w.writeheader(); w.writerows(summary)
    ty = sorted(TARGET)
    if kind == "oat":
        default = [s for s in summary if s["group"] == "default"]
        for p in pnames:
            sub = sorted([s for s in summary if s["varied"] == p], key=lambda s: float(s[p]))
            if not sub: continue
            x = [float(s[p]) for s in sub]
            fig, ax = plt.subplots(1, 2, figsize=(15, 5.5))
            cmap = plt.cm.viridis(np.linspace(0, 1, len(sub)))
            for c, s in zip(cmap, sub):
                yrs = sorted(curves[s["runs"][0]])
                mean = np.mean([[curves[r].get(y, 0) for y in yrs] for r in s["runs"]], axis=0)
                ax[0].plot(yrs, mean, color=c, lw=2, label=f"{p} = {s[p]}")
            ax[0].plot(ty, [TARGET[y] for y in ty], "k", lw=3, label="Historical data")
            ax[0].set(xlabel="Year", ylabel="Households", title=f"Population curve as {p} changes")
            ax[0].legend(fontsize=11)
            for m, col in (("mae", "#B5562B"), ("peak", "#1F3A5F"), ("early", "#2C7A7B")):
                ax[1].errorbar(x, [s[m] for s in sub], [s[m + "_sd"] for s in sub], marker="o",
                               lw=2, capsize=4, color=col, label=LABEL[m])
            ax[1].set(xlabel=p, ylabel="Households", title="Effect on objectives (mean ± 1 SD over seeds)")
            ax[1].legend(fontsize=11); ax[1].grid(alpha=.3)
            fig.tight_layout(); fig.savefig(os.path.join(figs, f"{mode}_{p}.png"), dpi=150); plt.close(fig)
        print("Saved one figure per parameter in sampling/figures/oat_*.png")
    else:
        X = np.array([[float(s[p]) for p in pnames] for s in summary])
        R = np.array([[spearman(X[:, i], np.array([s[m] for s in summary])) for m in METRICS]
                      for i in range(len(pnames))])
        fig, ax = plt.subplots(figsize=(10, 0.55 * len(pnames) + 2))
        im = ax.imshow(R, cmap="RdBu_r", vmin=-1, vmax=1, aspect="auto")
        ax.set_xticks(range(len(METRICS)), [LABEL[m] for m in METRICS], rotation=20, ha="right")
        ax.set_yticks(range(len(pnames)), pnames)
        for i in range(len(pnames)):
            for j in range(len(METRICS)):
                ax.text(j, i, f"{R[i, j]:+.2f}", ha="center", va="center", fontsize=12,
                        color="white" if abs(R[i, j]) > .5 else "black")
        ax.set_title("Spearman rank correlation: parameter vs output")
        fig.colorbar(im); fig.tight_layout(); fig.savefig(os.path.join(figs, f"{mode}_correlation.png"), dpi=150); plt.close(fig)
        for m in METRICS:
            n = len(pnames); c = min(n, 5); rws = (n + c - 1) // c
            fig, axs = plt.subplots(rws, c, figsize=(4 * c, 3.6 * rws), squeeze=False)
            y = np.array([s[m] for s in summary])
            for k, p in enumerate(pnames):
                a = axs[k // c][k % c]; a.scatter(X[:, k], y, s=25, color="#1F3A5F")
                a.set(xlabel=p, ylabel=LABEL[m] if k % c == 0 else ""); a.set_title(f"ρ = {R[k, METRICS.index(m)]:+.2f}")
            for k in range(n, rws * c): axs[k // c][k % c].axis("off")
            fig.suptitle(LABEL[m]); fig.tight_layout(); fig.savefig(os.path.join(figs, f"{mode}_scatter_{m}.png"), dpi=130); plt.close(fig)
        print("Saved sampling/figures/lhs_correlation.png and lhs_scatter_*.png")

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "design_oat.csv"))
