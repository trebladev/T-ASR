"""Run in a VS x64 Native Tools prompt, from the repo root."""
from pathlib import Path
import os
import statistics
import subprocess

profiles = (0, 2, 4, 8, 16)
Path("out").mkdir(exist_ok=True)
env = os.environ.copy()
cuda = Path(env["CUDA_PATH"])
env["PATH"] = os.pathsep.join(map(str, [
    Path("vendor/libs").resolve(), cuda/"extras/CUPTI/lib64", cuda/"bin/x64", cuda/"bin", env["PATH"]
]))
model = env.get("TASR_MODEL") or Path.home()/".cache/modelscope/hub/models/Qwen/Qwen3-ASR-1___7B"
data = {}
for timing in (False, True):
    for n in (reversed(profiles) if timing else profiles):
        name = "time" if timing else "sweep"
        log = Path(f"out/{name}{n}.log")
        command = ["out/cuda_graph.exe", model, "test.pcm", str(n)]
        if timing:
            command.append("timing")
        elif n == 0:
            command = ["cmd.exe", "/c", "tests\\cuda_graph.cmd", "0"]
        print(log, flush=True)
        with log.open("wb") as f:
            subprocess.run(command, env=env, check=True, stdout=f, stderr=subprocess.STDOUT)
        lines = log.read_text(encoding="utf8", errors="replace").splitlines()
        warm = next(line.split() for line in lines if line.startswith("WARM "))
        rows = [line.split(" ", 9) for line in lines if line.startswith("ROW ")]
        if len(rows) != 56:
            raise RuntimeError(f"Incomplete results in {log}")
        data[timing, n] = warm, rows

print("sizes warm_ms free_drop_MiB p50_ms p95_ms captures_per_pass launches changed")
for n in profiles:
    warm, rows = data[True, n]
    trace = data[False, n][1]
    times = sorted(float(row[7]) for row in rows)
    before, after = map(int, warm[5].split("=")[1].split("->"))
    diff = sum(x[9] != y[9] for x, y in zip(rows, data[True, 0][1]))
    captures = [sum(int(x[5]) for x in trace if x[2] == str(j)) for j in range(4)]
    print(n, warm[2], before-after, round(statistics.median(times), 1), times[53],
          captures, sum(int(x[6]) for x in trace), diff)
