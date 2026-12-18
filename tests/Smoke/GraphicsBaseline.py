"""Run in a Release CMake Makefiles build directory with OniTaiji assets."""
import hashlib
from pathlib import Path
import statistics
import subprocess
from VulkanCapture import commands, compilefile, compile_source, capture, link_capture

# Apple M4 Pro, KosmicKrisp 26.3.2, 1280x720 BGRA8
expected = {
    48: "50f139406c46087aa8657e9170a0caf0aacea959215baadeb22b4ce072ce1b98",
    98: "534b675dc769b43ecd9fc586d362b7641d330d154f80016d8dfd89a73e774ece",
    104: "796af414b4d8df59a2a466f75081ef86b50dd948947f4563f6dd5363c93fdc7f",
}
frames = list(expected)
capture(frames)
compilefile("Application.cpp", "FixedStep", [
    ("float deltaTime = frameSeconds;", "float deltaTime = 1.f / 60.f;")])
compilefile("VKRenderer_Draw.cpp", "TimedDraw", [
    ('#include <cstring>', '#include <cstring>\n#include <chrono>'),
    ('    DrawBucket_UI(mFrameQueue.buckets.ui);', r'''
    static int number = 0;
    auto begin = std::chrono::steady_clock::now();
    DrawBucket_UI(mFrameQueue.buckets.ui);
    auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now() - begin).count();
    fprintf(stderr, "ui %d %lld %u %u\n", ++number, (long long)ns, GetDrawCallCount(), GetRTTDrawCallCount());'''),
    ('    const auto pipeline = VKPipelineResolver::Resolve(mPipelines, it, pass);',
     '''    const auto pipeline = VKPipelineResolver::Resolve(mPipelines, it, pass);
    static int probes = 0;
    if (++probes <= 1200 && pipeline.pipe) fprintf(stderr, "pipe %s\\n", pipeline.name);''')])
main = next(x for x in commands if x["file"].endswith("/RegisterGame.cpp"))
compile_source(main, "PushMain", Path(__file__).with_suffix(".cpp").read_text())
link_capture()
for f in frames:
    Path(f"Push{f}.raw").unlink(missing_ok=True)
with open("graphics.log", "w") as log:
    subprocess.run(["./PushCapture"], stderr=log, check=True, timeout=90)
lines = Path("graphics.log").read_text().splitlines()
pipelines = {l.split()[1] for l in lines if l.startswith("pipe ")}
required = {"Mesh", "Ocean", "Particle", "RenderSurface", "ShadowMesh", "ShadowSkinned",
            "SkinnedMesh_Alpha", "Sprite", "UnlitQuad", "UnlitQuad_Add", "UnlitQuad_Mask"}
if required - pipelines:
    raise SystemExit(f"Missing pipelines: {required - pipelines}")
if any("Validation Error" in l or "SYNC-HAZARD" in l for l in lines):
    raise SystemExit("Check validation errors in graphics.log")
samples = [list(map(int,l.split()[1:])) for l in lines if l.startswith("ui ")]
for start in [11, 61]:
    values = sorted(ns for n,ns,*_ in samples if start <= n < start+40)
    if len(values) != 40:
        raise SystemExit("Missing UI samples")
    print(start, statistics.median(values), values[37])
counts = {n: (draws, rtt) for n, _, draws, rtt in samples}
for n, draws in [(48, 441), (98, 443), (104, 279)]:
    if counts.get(n) != (draws, 14):
        raise SystemExit(f"Unexpected draw counts at {n}: {counts.get(n)}")
for f in frames:
    data = Path(f"Push{f}.raw").read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    print(f, digest)
    if digest != expected[f]:
        raise SystemExit(f"Frame {f} differs from the M4 Pro reference")
