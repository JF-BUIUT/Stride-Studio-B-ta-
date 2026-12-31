"""Exercise body tools and a ragdoll on the included Wave project using a private editor."""
import asyncio
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from mcp import ClientSession, StdioServerParameters, stdio_client

root = Path(__file__).resolve().parent

async def run(folder):
    config = StdioServerParameters(command=sys.executable, args=[str(folder / "stride_mcp.py")])
    async with stdio_client(config) as streams, ClientSession(*streams) as client:
        await client.initialize()
        async def call(tool, **params):
            result = await client.call_tool(tool, params)
            if result.is_error:
                raise RuntimeError(result.content[0].text)
            return json.loads(result.content[0].text)

        await call("load_rig", path=str(folder / "examples/Wave.stride"))
        hit = await call("bake_body_physics", start=6, end=60, impulse=[125,-175,0])
        print(hit)
        assert hit["max_shift_cm"] > 1
        await call("seek", frame=32)
        pose = await call("inspect_rig", bones=["hand_l", "hand_r"])
        targets = []
        for hand in pose["bones"]:
            x, y, z = hand["world_cm"]
            targets.append(dict(bone=hand["name"], point=[x, y, z+5]))
        reach = await call("solve_body_ik", start=32, targets=targets)
        print(reach)
        assert reach["max_error_cm"] < .05
        await call("undo")
        await call("redo")
        saved = await call("save_project", name="Body")
        await call("load_rig", path=saved["path"])
        exported = await call("export_fbx", name="Body")
        subprocess.run([folder/"Stride.exe", "--verify", saved["path"], exported["path"]],
                       cwd=folder, check=True)
        print("Body layer round trip passed")
        await call("load_rig", path=str(folder / "examples/Wave.stride"))
        await call("set_environment", boxes=[dict(center=[0,18,-135],size=[142,36,132])])
        fall = await call("bake_ragdoll", start=12, end=60, impulse=[9,0,-44], velocity=[0,6,-74])
        print(fall)
        assert fall["parts"] == 20 and fall["box_frame"] >= 12
        saved = await call("save_project", name="Fall")
        await call("load_rig", path=saved["path"])
        exported = await call("export_fbx", name="Fall")
        subprocess.run([folder/"Stride.exe", "--verify", saved["path"], exported["path"]],
                       cwd=folder, check=True)
        print("Ragdoll round trip passed")

if __name__ == "__main__":
    with tempfile.TemporaryDirectory(dir=root) as tmp:
        folder = Path(tmp)
        for f in ["Stride.exe","stride_mcp.py"]:
            shutil.copy(root/f, folder/f)
        dll = Path("deps/physics/mujoco/mujoco.dll")
        (folder/dll).parent.mkdir(parents=True)
        shutil.copy(root/dll,folder/dll)
        (folder/"examples").mkdir()
        for f in ["Wave.stride","NovaRig.fbx"]:
            shutil.copy(root/"examples"/f, folder/"examples"/f)
        app = subprocess.Popen([folder/"Stride.exe","--rpc-test"], cwd=folder)
        try:
            asyncio.run(run(folder))
        finally:
            app.terminate()
            app.wait()
