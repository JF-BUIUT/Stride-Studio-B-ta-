"""Turn sentences into one motion with NVIDIA's Kimodo, in the form of sports.bin: deps/kimodo/env/Scripts/python kimodo_motion.py out.bin < request.json
Runs offline on an NVIDIA card (about 3 GB). See CREDITS.md for the authors and licences.
The sentence is read by Qwen3-Embedding-0.6B with ubaada's adapter, in place of the 16 GB Llama 3 of the original."""
import sys,os,json,struct,re
from pathlib import Path
home=Path(__file__).resolve().parent/"deps"/"kimodo";models=home/"models"
os.environ.update(HF_HUB_OFFLINE="1",TRANSFORMERS_OFFLINE="1",TQDM_DISABLE="1",CHECKPOINT_DIR=str(models))
sys.path.insert(0,str(home/"src"))
# Stride's joints and Kimodo's, root first. sports.hpp has the same order.
joints=["Hips","Spine1","Spine2","Chest","Neck1","Head"]+[s+j for s in("Left","Right") for j in("Shoulder","Arm","ForeArm","Hand","Leg","Shin","Foot","ToeBase")]

def pack(turns,hips,rest,name,phases,hand):
    """The bytes Stride reads. turns: frames x 22 x xyzw, hips and rest in cm."""
    import numpy as np
    clip=dict(key="made",sport="Kimodo",name=name,made="generated",frames=len(turns),at=0,hands=[hand,hand],phases=phases)
    head=json.dumps(dict(source="Made with NVIDIA Kimodo",rest=np.round(rest,3).tolist(),clips=[clip])).encode()
    data=np.concatenate([np.round(hips*10),np.round(turns*32767).reshape(len(turns),88)],1)
    assert np.isfinite(data).all() and abs(data).max()<=32767,"The motion goes further than 32 m"
    return b"SPO1"+struct.pack("<I",len(head))+head+data.astype("<i2").tobytes()

def reader(torch):
    """The sentence as the vector Kimodo expects from its own text model."""
    from peft import LoraConfig,get_peft_model,set_peft_model_state_dict
    from safetensors.torch import load_file
    from transformers import AutoModel,AutoTokenizer
    nn=torch.nn;conf=json.loads((models/"adapter"/"config.json").read_text());p=conf["projector"]
    state=load_file(str(models/"adapter"/"adapter.safetensors"));part=lambda n:{k[len(n)+1:]:v for k,v in state.items() if k.startswith(n+".")}
    body=get_peft_model(AutoModel.from_pretrained(str(models/"qwen"),dtype=torch.bfloat16),LoraConfig(**conf["lora"]))
    set_peft_model_state_dict(body,part("lora"));body=body.merge_and_unload().cuda().eval()
    a,b,c=p["in_dim"],p["hidden_dim"],p["out_dim"]
    last=nn.Sequential(nn.Linear(a,b),nn.LayerNorm(b),nn.GELU(),nn.Dropout(),nn.Linear(b,b),nn.LayerNorm(b),nn.GELU(),nn.Dropout(),nn.Linear(b,c))
    last.load_state_dict({k.removeprefix("net."):v.float() for k,v in part("projector").items()});last.cuda().eval()
    words=AutoTokenizer.from_pretrained(str(models/"qwen"),padding_side="left")
    @torch.no_grad()
    def read(texts):
        x=words(texts,padding=True,truncation=True,max_length=conf["max_length"],return_tensors="pt").to("cuda")
        x=nn.functional.normalize(body(**x).last_hidden_state[:,-1].float(),dim=-1)
        return last(x)[:,None],[1]*len(texts)
    return read

def load():
    import torch
    if not torch.cuda.is_available():sys.exit("Kimodo needs an NVIDIA card with about 3 GB free")
    from kimodo.model.load_model import load_model
    model=load_model("Kimodo-SOMA-RP-v1.2",device="cuda",text_encoder=lambda t:read(t));read=reader(torch);return model

def make(model,texts,seconds,seed,hand):
    import numpy as np,torch
    from scipy.spatial.transform import Rotation
    torch.manual_seed(seed);frames=[round(s*30) for s in seconds]
    out=model(texts,frames,100,multi_prompt=True,num_samples=1,post_processing=True,return_numpy=True,progress_bar=lambda x:x)
    skeleton=model.output_skeleton;pick=[skeleton.bone_order_names.index(j) for j in joints]
    turns=Rotation.from_matrix(out["global_rot_mats"][0][:,pick].reshape(-1,3,3)).as_quat().reshape(-1,22,4)
    rest=skeleton.neutral_joints.cpu().numpy()[pick]*100;rest[:,1]+=2-rest[:,1].min() # Its toe joints stand 2 cm above the floor.
    starts=np.cumsum([0]+frames[:-1]).tolist();short=lambda t:re.sub(r"[^A-Za-z0-9 ,'-]","",t).strip()
    return pack(turns,out["root_positions"][0]*100,rest,re.sub(r"^(A|An|The) (person|man|woman) ","",short(texts[0])).strip().capitalize(),[[short(t),s] for t,s in zip(texts,starts)],hand)

if __name__=="__main__":
    q=json.load(sys.stdin);Path(sys.argv[1]).write_bytes(make(load(),q["texts"],q["seconds"],q["seed"],q["hands"]))
