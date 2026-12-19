"""Run after building MaterialSmoke in a dual-backend CMake Makefiles build."""
import os
from pathlib import Path
import shlex
import subprocess
from VulkanCapture import capture, commands, compilefile, objects

# Build-local copies need no PCH. The application keeps its usual clear alpha.
for entry in commands:
    args = shlex.split(entry["command"])
    if "-include-pch" in args:
        i = args.index("-include-pch") - 1
        del args[i:i+4]
        entry["command"] = shlex.join(args)

capture([3])
compilefile("VKRenderer_Draw.cpp", "BlendVK", [
    ("mClearColor.z, 1.0f", 'mClearColor.z, std::getenv("TEST_TRANSPARENT") ? 0.f : 1.f')])
compilefile("GLRenderer_DrawPass.cpp", "BlendGL", [
    ("    if (output == render::Image::Scene) mSceneRT->Bind();", '''
    glClearColor(mClearColor.x, mClearColor.y, mClearColor.z, std::getenv("TEST_TRANSPARENT") ? 0.f : 1.f);
    if (output == render::Image::Scene) mSceneRT->Bind();'''),
    ("    SDL_GL_SwapWindow(mWindow);", '''
    static int frame = 0;
    if (++frame == 3) {
        std::vector<unsigned char> pixels(1280*720*4);
        glReadPixels(0,0,1280,720,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        FILE* fp = fopen("BlendGL.raw","wb");
        if (!fp || fwrite(pixels.data(),1,pixels.size(),fp) != pixels.size()) std::abort();
        fclose(fp);
    }
    SDL_GL_SwapWindow(mWindow);''')])
link = shlex.split(Path("CMakeFiles/MaterialSmoke.dir/link.txt").read_text())
i = link.index("-o")
subprocess.run(link[:i] + objects + ["-o", "MaterialBlend"] + link[i+2:], check=True)

def render(api, transparent):
    env = os.environ.copy()
    env.pop("TEST_TRANSPARENT", None)
    if transparent:
        env["TEST_TRANSPARENT"] = "1"
    path = Path("BlendGL.raw" if api == "GL" else "Push3.raw")
    path.unlink(missing_ok=True)
    subprocess.run(["./MaterialBlend", api], env=env, check=True)
    data = path.read_bytes()
    if len(data) != 1280*720*4:
        raise RuntimeError("Expected 1280x720 BGRA8")
    if api == "GL":
        row = 1280*4
        data = b"".join(data[y*row:(y+1)*row] for y in reversed(range(720)))
    return data

for transparent in (False, True):
    gl = render("GL", transparent)
    vk = render("VK", transparent)
    print("transparent", transparent, "GL alpha", sorted(set(gl[3::4])),
          "VK alpha", sorted(set(vk[3::4])))
    if any(gl[c::4] != vk[c::4] for c in range(3)):
        raise RuntimeError("RGB mismatch")
    if gl[3::4] != vk[3::4]:
        raise RuntimeError("Alpha mismatch")
    if transparent:
        if 0 not in gl[3::4] or 128 not in gl[3::4]:
            raise RuntimeError("Missing transparent background or translucent mesh")
    elif min(gl[3::4]) != 255:
        raise RuntimeError("Opaque background lost coverage")
