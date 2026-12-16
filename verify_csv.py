import argparse
import csv
import math
from pathlib import Path


def read_props(path):
    values = {}

    for raw in path.read_text(encoding="utf-8-sig").splitlines():
        key, sep, value = raw.partition("#")[0].partition("=")

        if sep:
            values[key.strip()] = value.strip()

    return values

def rows(path, header):
    with path.open(encoding="utf-8-sig", newline="") as source:
        reader = csv.reader(source, strict=True)
        columns = header.split()

        if next(reader, None) != columns:
            raise ValueError(
                f"{path.name}: expected header {','.join(columns)}"
            )

        for row in reader:
            if len(row) != len(columns) or any(
                not cell.strip() for cell in row
            ):
                raise ValueError(
                    f"{path.name}, line {reader.line_num}: incomplete or extra fields"
                )

            yield row

def annual(path, header, years):
    table = list(rows(path, header))

    if [int(row[0]) for row in table] != list(years):
        raise ValueError(
            f"{path.name}: missing, repeated or out-of-order year"
        )

    return table

def check_close(actual, expected, label):
    if not (
        math.isfinite(actual)
        and math.isfinite(expected)
        and math.isclose(
            actual,
            expected,
            rel_tol=1e-7,
            abs_tol=1e-9
        )
    ):
        raise ValueError(
            f"{label}: found {actual}, expected {expected}"
        )

def verify(folder, props_path):
    p = read_props(props_path)

    if int(p["proc.per.x"]) != 1 or int(p["proc.per.y"]) != 1:
        raise ValueError("Use a single MPI process for this checker.")

    years = range(
        int(p["start.year"]),
        int(p["end.year"]) + 1
    )

    if not years:
        raise ValueError("Invalid simulation years")

    pop = folder / Path(p["result.file"]).name
    mig = folder / Path(p["migration.result.file"]).name

    stem = pop.name[:-4] if pop.name.endswith(".csv") else pop.name

    counts = {}

    for year, count in annual(pop, "Year Number-of-Households", years):
        if int(count) < 0:
            raise ValueError(
                f"{pop.name}: negative household count in {year}"
            )

        counts[int(year)] = int(count)

    def households(name, fields):
        path = folder / f"{stem}-{name}.csv"

        for year, hid, *data in rows(
            path, "year household_id " + fields
        ):
            if int(year) not in years or int(hid) < 0:
                raise ValueError(
                    f"{path.name}: invalid year or household ID"
                )

            yield int(year), int(hid), data

    baseline = float(p["community.baseline"])
    strength = float(p["penalty.strength"])

    # Earlier runs accumulated the adjustment. The lifespan fix introduced
    # community.max.adjustment and a fixed base age for each household.
    max_adjustment = None
    if "community.max.adjustment" in p:
        max_adjustment = float(p["community.max.adjustment"])
        if not math.isfinite(max_adjustment) or max_adjustment < 0:
            raise ValueError("Invalid community.max.adjustment")

    base_age = {}
    last_threshold = {}
    community = {year: set() for year in years}

    for y, hid, data in households(
        "community",
        "proximity_score lifespan_adjustment threshold_before threshold_after"
    ):
        proximity, delta, before, after = map(float, data)

        if hid in community[y]:
            raise ValueError(
                f"Community: duplicate household {hid} in {y}"
            )

        community[y].add(hid)

        if not math.isfinite(proximity):
            raise ValueError(f"Community: invalid proximity at {y}/{hid}")
        if hid in last_threshold:
            check_close(
                before, last_threshold[hid], f"Community prior threshold {y}/{hid}"
            )

        adjustment = (proximity - baseline) * strength
        if max_adjustment is None:
            expected_after = before + adjustment
        else:
            # The first threshold_before is the initial death age.
            base = base_age.setdefault(hid, before)
            adjustment = max(-max_adjustment, min(max_adjustment, adjustment))
            expected_after = base + adjustment

        check_close(delta, adjustment, f"Community adjustment {y}/{hid}")
        check_close(after, expected_after, f"Community threshold {y}/{hid}")
        last_threshold[hid] = after

    for y in years:
        if len(community[y]) != counts[y]:
            raise ValueError(
                f"Community: household count differs from population in {y}"
            )

    print("Community verification: PASS")
    print("Community records:", sum(len(ids) for ids in community.values()))


    cw = float(p["community.weight"])
    ww = float(p["water.weight"])

    housing_count = 0

    for y, hid, data in households(
        "housing",
        "community_score water_distance housing_score"
    ):
        score, distance, total = map(float, data)

        if distance < 0:
            raise ValueError(
                f"Housing: negative water distance at {y}/{hid}"
            )

        check_close(
            total,
            cw * score - ww * distance,
            f"Housing score {y}/{hid}"
        )

        housing_count += 1

    print("Housing verification: PASS")
    print("Housing records:", housing_count)


        # Tension verification
    base_need = float(p["household.baseNeed"])
    tension_constant = float(p["tension.constant"])

    tension_count = 0
    formula_count = 0
    zero_count = 0

    for y, hid, data in households(
        "tension",
        "witness_score need_kg"
    ):
        witness, need = map(float, data)

        if not math.isfinite(witness) or witness < 0:
            raise ValueError(
                f"Tension: invalid witness score at {y}/{hid}"
            )

        if not math.isfinite(need) or need < 0:
            raise ValueError(
                f"Tension: invalid maize need at {y}/{hid}"
            )

        tension_count += 1

        if witness > 0:

            tension = tension_constant * math.exp(witness)

            min_need = base_need * (1 + tension * 0.5)
            max_need = base_need * (1 + tension * 1.0)

            tolerance = 1e-6 * max(1.0, abs(max_need))

            if not (
                min_need - tolerance
                <= need
                <= max_need + tolerance
            ):
                raise ValueError(
                    f"Tension: demand outside expected range "
                    f"at {y}/{hid}"
                )

            formula_count += 1

        else:
            zero_count += 1

    print("Tension range verification: PASS")
    print("Tension records:", tension_count)
    print("Tension formula bounds checked:", formula_count)
    print("Zero witness records:", zero_count)


    buffer_kg = int(p["migration.buffer"])
    limit = float(p["migration.max.witnessed"])

    reports = {year: set() for year in years}
    positive = dict.fromkeys(years, 0)

    fields = (
        "witness_score maize_kg positive_report "
        "last_harvest_kg current_harvest_kg"
    )

    for y, hid, data in households("reports", fields):
        witness, maize = map(float, data[:2])
        vote, last, current = map(int, data[2:])

        if (
            hid in reports[y]
            or not math.isfinite(witness)
            or witness < 0
            or not math.isfinite(maize)
        ):
            raise ValueError(
                f"Reports: duplicate or invalid record at {y}/{hid}"
            )

        expected = (
            last >= 0
            and current >= last
            and maize >= buffer_kg
            and witness < limit
        )

        if vote != int(expected):
            raise ValueError(
                f"Reports: wrong positive report at {y}/{hid}"
            )

        reports[y].add(hid)
        positive[y] += vote

    print("Reports verification: PASS")
    print("Reports records:", sum(len(ids) for ids in reports.values()))


    b0 = float(p["migration.beta0"])
    b1 = float(p["migration.beta1"])
    max_arrivals = int(p["migration.max.migrants"])

    header = "Year Reputation MigrationProbability Arrivals Settled"

    migration_count = 0

    for year, reputation, probability, arrivals, settled in annual(
        mig, header, years
    ):
        y = int(year)
        arrivals = int(arrivals)
        settled = int(settled)

        n = len(reports[y])

        if n > 0:
            ratio = positive[y] / n
            z = b0 + b1 * ratio
            expected_p = 1.0 / (1.0 + math.exp(-z))
        else:
            ratio = 0.0
            expected_p = 0.0

        check_close(
            float(reputation),
            ratio,
            f"Migration reputation {y}"
        )

        check_close(
            float(probability),
            expected_p,
            f"Migration probability {y}"
        )

        if not 0 <= settled <= arrivals <= max_arrivals:
            raise ValueError(
                f"Migration: invalid arrivals or settlements in {y}"
            )

        if n == 0 and arrivals != 0:
            raise ValueError(
                f"Migration: arrivals without households in {y}"
            )

        if y + 1 in counts:
            if n + settled != counts[y + 1]:
                raise ValueError(
                    f"Migration: population mismatch in {y + 1}"
                )

        migration_count += 1

    print("Migration verification: PASS")
    print("Migration years:", migration_count)

    deaths = set()

    for y, hid, data in households(
        "deaths",
        "age_at_death phase death_age_threshold"
    ):
        age = int(data[0])
        phase = data[1]
        threshold = float(data[2])

        if hid in deaths:
            raise ValueError(
                f"Deaths: duplicate death at {y}/{hid}"
            )

        if (
            age < 0
            or not math.isfinite(threshold)
            or age < threshold
        ):
            raise ValueError(
                f"Deaths: invalid death age at {y}/{hid}"
            )

        if phase not in ("annual", "initialization"):
            raise ValueError(
                f"Deaths: invalid phase at {y}/{hid}"
            )

        if phase == "initialization" and y != years.start:
            raise ValueError(
                f"Deaths: invalid initialization year at {y}/{hid}"
            )

        deaths.add(hid)

    print("Natural death records:", len(deaths))

    if deaths:
        print("Natural death verification: PASS")
    else:
        print("NOTE: No natural death events available to verify.")

def main():
    parser = argparse.ArgumentParser(
        description="Verify Anasazi model CSV output files."
    )

    parser.add_argument(
        "folder",
        nargs="?",
        type=Path,
        default=Path("results"),
        help="Folder containing the seven CSV files"
    )

    parser.add_argument(
        "--props",
        type=Path,
        help="Path to the model properties file"
    )

    args = parser.parse_args()

    try:
        verify(
            args.folder,
            args.props or args.folder / "model.props"
        )

        print("----------------------------------------")
        print("PASS: All applicable CSV checks passed.")
        print("----------------------------------------")

    except KeyError as exc:
        parser.exit(1, f"FAIL: Missing property {exc}\n")

    except (OSError, ValueError, csv.Error, OverflowError) as exc:
        parser.exit(1, f"FAIL: {exc}\n")


if __name__ == "__main__":
    main()
