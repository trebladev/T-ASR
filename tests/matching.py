"""Build the production matcher probe and score labeled previews (Python 3.10+)."""
import argparse
import csv
import hashlib
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
HEADER = "id split scenario preview topic hints".split()


def build():
    cmake = shutil.which("cmake")
    if not cmake and os.name == "nt":
        cmake = (Path(os.environ["ProgramFiles"]) / "Microsoft Visual Studio/2022/"
                 "Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe")
    if not cmake or not Path(cmake).exists():
        raise SystemExit("Install CMake or pass --probe PATH")
    build_dir = Path("build/matching")
    subprocess.run([cmake, "-S", ".", "-B", build_dir, "-DTASR_BUILD_APP=OFF",
                    "-DBUILD_TESTING=ON"], check=True)
    subprocess.run([cmake, "--build", build_dir, "--config", "Release",
                    "--target", "match_probe", "--parallel", "1"], check=True)
    return Path("out/match_probe.exe") if os.name == "nt" else build_dir / "match_probe"


def load(path):
    with path.open(encoding="utf-8-sig", newline="") as f:
        reader = csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE)
        if reader.fieldnames != HEADER:
            raise ValueError(f"Expected columns {HEADER}")
        rows = list(reader)
    if not rows:
        raise ValueError("Empty evaluation set")
    ids, seen = set(), set()
    for r in rows:
        if None in r or any(not r[k] or r[k] != r[k].strip() for k in HEADER if k != "preview"):
            raise ValueError(f"Invalid row: {r}")
        if r["split"] not in ("dev", "test") or r["topic"] == r["hints"] == "*":
            raise ValueError(f"Invalid labels: {r}")
        key = " ".join(r["preview"].lower().split())
        if key in seen or r["id"] in ids:
            raise ValueError(f"Duplicate id or normalized preview: {r}")
        ids.add(r["id"])
        seen.add(key)
        labels = r["hints"].split("|")
        if (len(set(labels)) != len(labels) or any(not h or h.strip() != h for h in labels)
                or len(labels) > 1 and {"-", "*"} & set(labels)):
            raise ValueError(f"Invalid hints: {r}")
    return rows


def predict(probe, rows):
    # The production prompt separates candidates by comma-space.
    for line in Path("config/hints.tsv").read_text(encoding="utf-8-sig").splitlines():
        if line and not line.startswith("#") and ", " in line.partition("\t")[2]:
            raise ValueError(f"Ambiguous hint delimiter: {line}")
    data = "".join(r["preview"] + "\n" for r in rows)
    output = subprocess.run([probe.resolve()], input=data, stdout=subprocess.PIPE,
                            encoding="utf-8", check=True).stdout
    for r, line in zip(rows, output.splitlines(), strict=True):
        topic, hints = line.split("\t")
        r["pred_topic"] = topic or "-"
        r["pred_hints"] = hints.replace(", ", "|") or "-"


def score(r):
    gold = [] if r["hints"] in ("-", "*") else r["hints"].split("|")
    pred = [] if r["pred_hints"] == "-" else r["pred_hints"].split("|")
    rank = (pred.index(gold[0]) + 1) if gold and gold[0] in pred else 0
    errors = []
    if r["topic"] != "*" and r["topic"] != r["pred_topic"]:
        errors.append("L2_false" if r["topic"] == "-" else
                      "L2_miss" if r["pred_topic"] == "-" else "L2_wrong")
    if r["hints"] != "*":
        if not gold and pred:
            errors.append("L3_false")
        if gold and rank != 1:
            errors.append("L3_rank" if rank else "L3_miss")
        if gold and set(gold[1:]) - set(pred):
            errors.append("L3_secondary_miss")
        if gold and set(pred) - set(gold):
            errors.append("L3_extra")
    r.update(rank=rank, targets=len(gold), retrieved=len(pred),
             matched=len(set(gold) & set(pred)), errors="|".join(errors))


def summary(rows):
    a = [r for r in rows if r["topic"] != "*"]
    b = [r for r in rows if r["hints"] != "*"]
    ap = [r for r in a if r["topic"] != "-"]
    bp = [r for r in b if r["targets"]]
    an = [r for r in a if r["topic"] == "-"]
    bn = [r for r in b if not r["targets"]]
    hit = sum(r["matched"] for r in b)

    def pct(n, d):
        return f"{100*n/d:.1f}% ({n}/{d})" if d else "—"

    return [len(rows), pct(sum(r["topic"] == r["pred_topic"] for r in a), len(a)),
            pct(sum(r["topic"] == r["pred_topic"] for r in ap), len(ap)),
            pct(sum(r["pred_topic"] != "-" for r in an), len(an)),
            pct(sum(r["rank"] == 1 for r in bp), len(bp)),
            pct(sum(0 < r["rank"] <= 8 for r in bp), len(bp)),
            pct(sum(r["retrieved"] > 0 for r in bn), len(bn)),
            pct(hit, sum(r["targets"] for r in bp)),
            pct(hit, sum(r["retrieved"] for r in b)),
            f"{sum(1/r['rank'] for r in bp if r['rank']) / len(bp):.3f}" if bp else "—"]


def table(groups):
    labels = ["分组", "条数", "L2 准确率", "L2 正例召回", "L2 误触", "L3 首选@1",
              "L3 首选@8", "L3 误触", "L3 词召回", "L3 词精度", "L3 MRR"]
    lines = [labels, ["---"] * len(labels)]
    for key, rows in groups:
        lines.append([key, *summary(rows)])
    return "\n".join("| " + " | ".join(map(str, row)) + " |" for row in lines)


def report(rows, dataset):
    lines = ["# 词库匹配评测", "", "仅评估文本预览到动态提示。指标定义见 docs/matching.md。", ""]
    for split in ("dev", "test"):
        subset = [r for r in rows if r["split"] == split]
        if not subset:
            continue
        lines.extend([f"## {split}", ""])
        for field in ("scenario", "topic"):
            groups = [(key, [r for r in subset if r[field] == key])
                      for key in sorted({r[field] for r in subset})]
            if field == "scenario":
                groups.insert(0, ("总体", subset))
            else:
                lines.extend(["### 按标注话题分组", ""])
            lines.extend([table(groups), ""])
    lines.extend(["## 输入指纹", "", "SHA-256 统一按 LF 换行计算。", ""])
    for path in [dataset, *map(Path, ("config/terms.txt", "config/infra.txt", "config/hints.tsv",
                                      "src/text/terms.h", "src/text/hints.h", "src/text/vocabulary.h",
                                      "tests/match_probe.cpp", "tests/matching.py"))]:
        digest = hashlib.sha256(path.read_bytes().replace(b"\r\n", b"\n")).hexdigest()
        lines.append(f"- `{path.as_posix()}`  `{digest}`")
    return "\n".join(lines) + "\n"


def main():
    os.chdir(ROOT)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data", type=Path, default=Path("tests/data/matching.tsv"))
    parser.add_argument("--probe", type=Path, help="Use existing binary and skip build")
    parser.add_argument("--out", type=Path, default=Path("out/matching"))
    parser.add_argument("--split", choices=["dev", "test"])
    args = parser.parse_args()
    rows = load(args.data)
    if args.split:
        rows = [r for r in rows if r["split"] == args.split]
        if not rows:
            raise ValueError("No rows in requested split")
    predict(args.probe or build(), rows)
    for r in rows:
        score(r)
    args.out.mkdir(parents=True, exist_ok=True)
    for name in ("all", "errors"):
        with (args.out / f"{name}.tsv").open("w", encoding="utf-8", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=list(rows[0]), delimiter="\t",
                                    quoting=csv.QUOTE_NONE, quotechar=None, lineterminator="\n")
            writer.writeheader()
            writer.writerows(r for r in rows if name == "all" or r["errors"])
    result = report(rows, args.data)
    (args.out / "report.md").write_text(result, encoding="utf-8", newline="\n")
    print("\n".join(line for line in result.splitlines() if line.startswith(("## ", "| 总体"))))
    print(args.out / "report.md")


if __name__ == "__main__":
    main()
