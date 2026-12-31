"""Run a private Stride MCP session. No screenshots, external services or proprietary rigs."""
import asyncio, json, shutil, subprocess, sys, tempfile
from pathlib import Path
from mcp import ClientSession, StdioServerParameters, stdio_client

async def run(folder):
    config=StdioServerParameters(command=sys.executable,args=[str(folder/"stride_mcp.py")])
    async with stdio_client(config) as streams, ClientSession(*streams) as mcp:
        await mcp.initialize()
        tools={t.name for t in (await mcp.list_tools()).tools}
        assert {"observe_motion","live_motion","animate_gesture","repair_footwork"} <= tools
        async def call(name,**args):
            r=await mcp.call_tool(name,args)
            if r.is_error:raise RuntimeError(r.content[0].text)
            return json.loads(r.content[0].text)
        await call("new_scene",rig="mannequin")
        target=[32,124,39]
        seen=await call("observe_motion",follow=True,focus="hand_l",target=target)
        req=dict(start=0,arrive=20,end=46,hand="hand_l",actor=seen["actor"],revision=seen["revision"])
        miss=await call("animate_gesture",target=[500,150,300],**req)
        assert not miss["committed"] and miss["revision"]==seen["revision"]
        preview=await call("animate_gesture",target=target,preview=True,**req)
        assert not preview["committed"] and preview["satisfied"]
        motion=await call("animate_gesture",target=target,**req)
        assert motion["committed"] and motion["target_error_cm"]<.05
        assert motion["observation"]["closest_cm"]<.05
        live=await call("live_motion",wait_ms=500)
        await call("seek",frame=25,play=True)
        await asyncio.sleep(.35)
        tick=await call("live_motion",after=live["seq"],wait_ms=600)
        assert tick["samples"] and "tips" in tick
        await call("seek",frame=20)
        undo=await call("undo")
        assert undo["observation"]["revision"]==seen["revision"]
        print(json.dumps(dict(tool_count=len(tools),unreachable_rolled_back=True,
            peak_cm_s=motion["motion"]["peak_cm_s"],error_cm=motion["target_error_cm"],
            ankle_error_cm=motion["foot_error_cm"],live=tick,undo=True),indent=2))

if __name__=="__main__":
    root=Path(__file__).resolve().parent
    with tempfile.TemporaryDirectory(dir=root) as tmp:
        folder=Path(tmp)
        for f in ["Stride.exe","stride_mcp.py"]:shutil.copy(root/f,folder)
        proc=subprocess.Popen([folder/"Stride.exe","--rpc-test"],cwd=folder)
        try:asyncio.run(run(folder))
        finally:proc.terminate();proc.wait()

