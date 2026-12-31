"""Run in the same Python environment as stride_mcp.py, beside a built Stride."""
import asyncio, json, shutil, subprocess, sys, tempfile
from pathlib import Path
from mcp import ClientSession, StdioServerParameters, stdio_client

async def smoke(root):
    server=StdioServerParameters(command=sys.executable,args=[str(root/'stride_mcp.py')])
    async with stdio_client(server) as streams, ClientSession(*streams) as s:
        await s.initialize()
        async def call(tool,**opts):
            reply=await s.call_tool(tool,opts)
            assert not reply.is_error,reply.content[0].text
            return json.loads(reply.content[0].text)
        await call('new_scene',rig='mannequin')
        lib=await call('motion_library',details=True)
        assert lib['frames']==sum(sum(v.values()) for v in lib['takes'].values())
        async def sample():
            return (await call('sample_motion',bones=['pelvis','hand_r','foot_l']))['world_cm']
        original=await sample()
        for action in ['walk','run','boxing','kick']:
            args=dict(action=action,start=0,end=55)
            preview=await call('motion_match',**args)
            assert not preview['committed'] and await sample()==original
            applied=await call('motion_match',**args,revision=preview['revision'],preview=False)
            assert applied['committed'] and applied['segments']==preview['segments']
            assert await sample()!=original
            if action=='walk':assert applied['motion']['air_frames']==0
            print(action,applied['motion']['max_slide_cm'],applied['motion']['floor_depth_cm'])
            await call('undo')
            assert await sample()==original

if __name__=='__main__':
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(dir=root) as folder:
        tmp=Path(folder)
        for f in ('Stride.exe','stride_mcp.py','motions.bin'):shutil.copyfile(root/f,tmp/f)
        app=subprocess.Popen([tmp/'Stride.exe','--rpc-test'],cwd=tmp)
        try:asyncio.run(smoke(tmp))
        finally:app.terminate();app.wait()
