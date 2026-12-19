"""Recompute the tables from the supplied data. Python 3, standard library only."""
import csv
from pathlib import Path
from statistics import mean, median


def rows(name):
    with (Path(__file__).parent / name).open(newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def report(label, before, after, fn=mean):
    a, b = fn(before), fn(after)
    print(f"{label:34} {a:9.4f} -> {b:9.4f}   {100*(b/a-1):+6.2f}%  n={len(before)}/{len(after)}")


for col in ("read_ms", "gui_ms"):
    report(col, *[[float(r[col]) for r in rows("doa2.csv") if r["build"] == k]
                  for k in ("baseline", "final")], fn=median)

report("Synthetic whole read, ms",
       *[[int(r["read_us"])/1000 for r in rows("read.csv")
          if r["build"] == k and int(r["iteration"]) >= 2]
         for k in ("base", "patch")], fn=median)

for series in ("0.1.3", "0.1.4"):
    rates = [int(x["frames"])*1000/int(x["elapsed_ms"]) for x in rows("early-aba.csv")
             if x["series"] == series]
    report(series, rates[::2], rates[1:2])

data = rows("handheld.csv")
assert len(data) == 24
for r in data:
    r["rate"] = int(r["present_ends"]) * 1e9 / int(r["duration_ns"])
    assert abs(r["rate"] - float(r["presents_per_s"])) < 0.000001


def group(prefix, scene="regular", config="1"):
    return [r for r in data if r["series"].startswith(prefix) and r["scene"] == scene
            and r["config_group"] == config]


def compare(label, items, is_control, key="rate"):
    a = [float(r[key]) for r in items if is_control(r["variant"])]
    b = [float(r[key]) for r in items if not is_control(r["variant"])]
    report(label, a, b)


compare("Presentation", group("timeline"), lambda tag: tag.startswith("sync"))
for config in ("1", "3"):
    compare("Audio config " + config, group("aica", config=config), lambda tag: tag.startswith("v015"))
for scene in ("regular", "heavy"):
    current = [r for r in group("idle", scene) if "v019" in r["variant"]]
    for key in ("rate", "emu_thread_pct"):
        compare(scene + " idle " + key, current, lambda tag: tag.endswith("noidle"), key)

for game in ("crazytaxi", "sonic2", "jsr"):
    sample = [r for r in rows("profiles.csv") if r["game"] == game]
    assert all(int(r["lost"]) == 0 for r in sample)
    print(game, "render samples (0.2.2 / 0.2.1 / 0.2.2):",
          [int(r["render_samples"]) for r in sample])
