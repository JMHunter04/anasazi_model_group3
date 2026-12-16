# Sampling plan (Component 4, model analysis)

## Aim
Identify how the parameters of the three new features (Tension, Community, Migration)
affect the population curve, measured against the Component 3 objectives.

## Outputs measured for every run
| Metric | Definition | Objective |
|---|---|---|
| mae | Mean absolute error against `data/target_data.csv`, 800-1350 | Overall fit |
| empty | First year after 1250 with zero households (1351 = never) | O1 |
| peak | Highest number of households | O2 |
| jumps | Mean absolute year-to-year change in households | O3 |
| early | Mean households 850-1050 | O4 |

## Parameters and ranges
See `params.csv` (feature, name, min, max, default, reason). Ranges span roughly
0.25x to 2.5x of each default so that both weak and strong versions of every
mechanism are tested. Newcomer age and maize ranges are fixed from the literature
and are not sampled.

## Design
1. **One-at-a-time (OAT) sweep**: 5 evenly spaced levels per parameter, all others
   at default, 5 random seeds per point. Shows the direction and size of each
   parameter's effect in isolation.
2. **Latin Hypercube Sampling (LHS)**: 60 points spread across all ranges at once,
   5 seeds per point. Each range is split into 60 strata and every stratum is
   used exactly once, so the whole space is covered with far fewer runs than a
   full grid. Spearman rank correlation between each parameter and each output
   identifies which parameters drive which behaviour, including interactions
   that OAT cannot show.

Seeds are repeated because the model is stochastic; results are reported as the
mean and standard deviation over seeds.

## How to run
```
python3 sampling/sample.py oat --levels 5 --seeds 5
python3 sampling/run.py sampling/design_oat.csv
python3 sampling/analyse.py sampling/design_oat.csv

python3 sampling/sample.py lhs --n 60 --seeds 5
python3 sampling/run.py sampling/design_lhs.csv
python3 sampling/analyse.py sampling/design_lhs.csv
```
Only parameters present in `props/model.props` are sampled, so the same scripts
cover Community and Migration automatically once those branches are merged.
Figures are saved in `sampling/figures/`, per-point averages in `sampling/summary_*.csv`.
