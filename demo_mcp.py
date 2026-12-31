"""Replay the AI-authored wave through the actual MCP server, in a private copy."""
import asyncio, json, shutil, subprocess, sys
from pathlib import Path
from mcp import ClientSession,StdioServerParameters,stdio_client

root=Path(__file__).resolve().parent
lab=root/"exports"/"wave_demo"
async def run():
    config=StdioServerParameters(command=sys.executable,args=[str(lab/"stride_mcp.py")])
    async with stdio_client(config) as streams, ClientSession(*streams) as s:
        await s.initialize()
        async def call(tool,**params):
            res=await s.call_tool(tool,params)
            if res.is_error: raise RuntimeError(res.content[0].text)
            print(tool,flush=True)
            return json.loads(res.content[0].text)
        rig=await call("auto_rig",path=str(root/"Nova.fbx"))
        assert rig["binding"]=="rigid", "Nova should keep each mechanical part rigid"
        data=await call("inspect_rig")
        names={b['name'] for b in data['bones']}
        assert {'head','hand_l','pinky_03_r','foot_r'}<=names
        print(len(names),"nodes")
        keys=[]
        def track(bone,poses):
            for f,z in poses:
                keys.append(dict(bone=bone,frame=f,values=[0,0,z,0,0,0]))
        track("upperarm_l",[(0,-72),(15,13),(43,13),(60,-72)])
        track("lowerarm_l",[(0,6),(15,59),(21,88),(27,50),(33,88),(39,50),(44,62),(60,6)])
        track("hand_l",[(0,0),(17,8),(23,-10),(29,10),(35,-10),(41,10),(60,0)])
        track("head",[(0,0),(17,9),(42,5),(60,0)])
        track("upperarm_r",[(0,73),(30,78),(60,73)])
        track("lowerarm_r",[(0,-4),(60,-4)])
        await call("set_keys",keys=keys,clear=True,space="body")
        await call("seek",frame=21)
        posed=await call("inspect_rig")
        pos={b["name"]:b["world_cm"] for b in posed["bones"]}
        print(pos["hand_l"],pos["head"])
        assert pos["hand_l"][1]>pos["head"][1]
        await call("save_project",name="Wave")
        await call("export_fbx")
        print(await call("render_preview"))
        (lab/"commands.json").write_text(json.dumps(keys,indent=2))
if __name__=="__main__":
    lab.mkdir(parents=True,exist_ok=True)
    for f in ["Stride.exe","stride_mcp.py","auto_rig.py","blender.path"]:
        if (root/f).is_file(): shutil.copy(root/f,lab/f)
    (lab/"language.txt").write_text("en")
    app=subprocess.Popen([lab/"Stride.exe","--rpc-test"],cwd=lab)
    try: asyncio.run(run())
    finally:
        app.terminate()
        app.wait()
