"""Rebuild only the managed ECDICT block in config/hints.tsv (Python 3.10+)."""
import csv
import hashlib
import re
from collections import defaultdict
from pathlib import Path

root = Path(__file__).resolve().parents[1]
source = root / "vendor/ecdict.csv"
target = root / "config/hints.tsv"
if hashlib.sha256(source.read_bytes()).hexdigest() != "d1ecbdf9ee2b920afb6f430ca6b6bb9f559588cf0dff86e04bd255f9390843cc":
    raise SystemExit("Unexpected ECDICT version or incomplete download")

terms = defaultdict(set)
with source.open(encoding="utf-8", newline="") as f:
    for count, row in enumerate(csv.DictReader(f), 1):
        word = row["word"]
        if not re.fullmatch(r"[A-Za-z][A-Za-z0-9 -]{1,43}", word) or len(word.split()) > 5:
            continue
        for line in row["translation"].split(r"\n"):
            if not line.startswith("[计]"):
                continue
            cue = re.split("[,，;；]", line[3:])[0].strip()
            if re.fullmatch(r"[一-鿿]{4,16}|[一-鿿]{2}[器库码栈帧卡盘核网端键位]", cue):
                terms[cue].add(word)

start, end = "# BEGIN ECDICT", "# END ECDICT"
text = target.read_text(encoding="utf-8")
if start in text:
    before, after = text.split(start)
    _, after = after.split(end)
else:
    before, after = text.rstrip() + "\n", "\n"
custom = {line.split("\t")[0] for line in (before + after).splitlines()}
pairs = []
for cue, words in sorted(terms.items()):
    if len(words) == 1 and cue not in custom:
        pairs.append(f"{cue}\t{next(iter(words))}")
block = "\n".join([start, "# skywind3000/ECDICT · MIT · see docs/ECDICT-LICENSE.txt", *pairs, end])
target.write_text(before + block + after, encoding="utf-8", newline="\n")
print(f"{count} source rows, {len(pairs)} hints")
