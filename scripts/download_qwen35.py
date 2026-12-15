"""Download both pinned Qwen3.5-2B GGUFs from ModelScope. Python 3.11+, requests."""
import concurrent.futures as cf
import hashlib
from pathlib import Path
import sys
import threading
import time
from urllib.parse import urlparse

OUTPUT = Path(__file__).resolve().parents[1] / "models/Qwen3.5-2B"
SOURCE = "https://www.modelscope.cn/models/unsloth/Qwen3.5-2B-GGUF/resolve/90057e31161eb95cc0bc1413c4f53b44de9b49c8/"
FILES = {
    "Qwen3.5-2B-Q8_0.gguf": (2012012800, "1b04acba824817554f4ce23639bc8495ff70453b8fcb047900c731521021f2c1"),
    "Qwen3.5-2B-BF16.gguf": (3775709216, "dc11be2ca4519954a3e4b013ef59497b5522209987d67891851113eda89619f1"),
}
CHUNK = 8 * 1024**2
local = threading.local()


def verify(path, size, digest):
    with path.open("rb") as f:
        if path.stat().st_size != size or f.read(4) != b"GGUF":
            raise ValueError(f"Invalid size or magic: {path}")
        f.seek(0)
        actual = hashlib.file_digest(f, "sha256").hexdigest()
        if actual != digest:
            raise ValueError(f"SHA256 mismatch {path}: {actual}")
    print("Verified", path.name, size, digest, flush=True)


def download(name, size, digest):
    import requests
    dst = OUTPUT / name
    part = OUTPUT / (name + ".part")
    journal = OUTPUT / (name + ".ranges")
    if not part.exists() or part.stat().st_size != size:
        journal.write_text("")
        with part.open("wb") as f:
            f.truncate(size)
    done = {int(x) for x in journal.read_text().split()} if journal.exists() else set()
    with requests.get(SOURCE + name, stream=True, allow_redirects=False, timeout=30) as r:
        r.raise_for_status()
        url = r.headers.get("Location", SOURCE + name)
        if urlparse(url).scheme != "https" or not urlparse(url).hostname.endswith(".modelscope.cn"):
            raise ValueError("Unexpected ModelScope redirect")
    start = time.monotonic()
    print("Downloading", name, "from", urlparse(url).hostname, flush=True)

    def fetch(i):
        if not hasattr(local, "session"):
            local.session = requests.Session()
        first, last = i * CHUNK, min((i+1)*CHUNK, size)-1
        for trial in range(8):
            try:
                headers = {"Range": f"bytes={first}-{last}", "Accept-Encoding": "identity"}
                with local.session.get(url, headers=headers, stream=True, timeout=40, allow_redirects=False) as r:
                    if r.status_code != 206 or r.headers.get("Content-Range") != f"bytes {first}-{last}/{size}":
                        raise ValueError(f"Bad range: {r.status_code} {r.headers.get('Content-Range')}")
                    data = r.content
                    if len(data) != last-first+1:
                        raise ValueError("Short read")
                with part.open("r+b") as f:
                    f.seek(first)
                    f.write(data)
                return i
            except (requests.RequestException, ValueError) as e:
                print("retry", i, type(e).__name__, str(e) if isinstance(e,ValueError) else "", flush=True)
                if trial == 7:
                    raise RuntimeError(f"Failed range {i}") from None
                time.sleep(trial+1)

    count = (size+CHUNK-1)//CHUNK
    with cf.ThreadPoolExecutor(8) as pool, journal.open("a") as log:
        tasks = [pool.submit(fetch, i) for i in range(count) if i not in done]
        for j, future in enumerate(cf.as_completed(tasks), 1):
            print(future.result(), file=log, flush=True)
            if j % 10 == 0 or j == len(tasks):
                print(f"{len(done)+j}/{count} chunks, {j*CHUNK/1e6/(time.monotonic()-start):.1f} MB/s", flush=True)
    verify(part, size, digest)
    part.rename(dst)
    journal.unlink()


if __name__ == "__main__":
    OUTPUT.mkdir(parents=True, exist_ok=True)
    for name, (size, digest) in FILES.items():
        if (OUTPUT / name).exists() or "--verify" in sys.argv:
            verify(OUTPUT / name, size, digest)
        else:
            download(name, size, digest)
