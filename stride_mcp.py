"""Local stdio adapter for the running Stride editor."""
import base64
import re
import json
import time
import uuid
import subprocess
import shutil
from pathlib import Path
from typing import Literal
from pydantic import BaseModel
from mcp.server.mcpserver import Image, MCPServer
from mcp.server.mcpserver.exceptions import ToolError

server = MCPServer("Stride Studio")
bridge = Path(__file__).resolve().parent / ".bridge-player"
_follow = None
_last_sample = None
_readonly = {"outfit","goals","critique","find","image","film","sample","inspect","observe","live","check","save","export","locate","cloth_info","cursor","tell"}

def _compare(snapshot):
    global _last_sample
    old, _last_sample = _last_sample, snapshot
    if not old or "unavailable" in snapshot or "unavailable" in old:
        return snapshot
    if all(snapshot.get(k)==old.get(k) for k in ("actor","focus","range")):
        snapshot["delta"]={k:round(snapshot[k]-old[k],3) for k in
            ("peak_cm_s","max_slide_cm","slide_total_cm","floor_depth_cm","jolt_cm","closest_cm","end_error_cm","reported")
            if k in snapshot and k in old}
        snapshot["from_revision"]=old["revision"]
    return snapshot

# The SDK only forwards ToolError messages to the client. A tool whose arguments go to Stride unchanged passes **locals().
def call(op, **args):
    global _follow, _last_sample
    if _follow and op not in _readonly and op not in {"load","new","retarget"}:
        args["_follow"]=_follow
    bridge.mkdir(exist_ok=True)
    job = bridge / uuid.uuid4().hex
    tmp, req, run, out = (job.with_suffix(s) for s in (".writing", ".req", ".run", ".out"))
    tmp.write_text(json.dumps(dict(op=op, **args), allow_nan=False), encoding="utf8")
    tmp.replace(req)
    limit = time.monotonic()+8
    while time.monotonic()<limit or run.exists() or out.exists(): # Stride keeps .run while it works.
        try:
            answer = json.loads(out.read_text(encoding="utf8"))
            out.unlink()
        except (FileNotFoundError, PermissionError):
            time.sleep(.01)
            continue
        if "error" in answer:
            raise ToolError(answer["error"])
        if op in {"load","new","retarget"}:
            _follow=_last_sample=None
        elif "_follow" in args and "observation" in answer:
            _compare(answer["observation"])
        return answer
    req.unlink(missing_ok=True)
    raise ToolError("Ouvrir une instance de Stride.exe et vérifier son état avant de réessayer.")

class Key(BaseModel):
    bone: str
    frame: int
    values: tuple[float | None, float | None, float | None, float | None, float | None, float | None]

@server.tool()
def new_scene(rig: Literal["fortnite","mannequin"] | None=None) -> dict:
    """Start a scene. Defaults to the 23-bone demo run, or the player if its optional profile is installed. Pass mannequin or fortnite explicitly to choose. Undoable."""
    if rig is None: rig="fortnite" if (bridge.parent/"FortnitePlayer.rig").exists() else "mannequin"
    if rig=="fortnite" and not (bridge.parent/"FortnitePlayer.rig").exists():
        raise ToolError("Fortnite profile unavailable. Use rig=mannequin or load_rig for your own character.")
    return call("new", rig=rig)

@server.tool()
def auto_rig(path: str, fingers: bool=True, load: bool=True, binding: Literal["auto","soft","rigid"]="auto", split_clothing: bool=True) -> dict:
    """Bind a trusted unrigged standing humanoid, arms out (T-pose) or half lowered (A-pose), in FBX, GLB or OBJ, with Blender. Auto detects segmented robots like Nova. Use soft for continuous skin, rigid for separate mechanical parts. Save edits before loading. Soft rigs split clothing by named material boundaries or overlapping disconnected shells unless split_clothing=False. fingers_found is [left, right], 5 each on a good mesh."""
    root=bridge.parent
    src=Path(path)
    if not src.is_absolute() or src.drive.startswith("\\\\") or not src.is_file() or src.suffix.lower() not in {".fbx",".glb",".obj"}:
        raise ToolError("Expected a local absolute FBX, GLB or OBJ path")
    config=root/"blender.path"
    blender=config.read_text(encoding="utf-8-sig").strip() if config.exists() else shutil.which("blender")
    if not blender or not Path(blender).is_file():
        raise ToolError("Set blender.path to the full path of blender.exe")
    dest=root/"exports"/("Rig_"+uuid.uuid4().hex[:10]+".fbx")
    dest.parent.mkdir(exist_ok=True)
    cmd=[blender,"-b","--factory-startup","--disable-autoexec","--python-exit-code","1","--python",str(root/"auto_rig.py"),"--",str(src),str(dest)]
    if binding!="auto": cmd.append("--"+binding)
    if not split_clothing: cmd.append("--keep-merged")
    proc=subprocess.run(cmd+([] if fingers else ["--simple"]),capture_output=True,timeout=600)
    if proc.returncode or not dest.exists():
        raise ToolError((proc.stdout+proc.stderr).decode(errors="replace")[-800:])
    count=re.search(rb"Stride rig (\d+) bones",proc.stdout)
    hands=re.search(rb"Stride hands (\d+) (\d+)",proc.stdout)
    splits=[line.split("Stride split ",1)[1] for line in proc.stdout.decode(errors="replace").splitlines() if line.startswith("Stride split ")]
    return {"path":str(dest),"garment_splits":splits,"bones":int(count[1]) if count else None,"fingers_found":[int(hands[1]),int(hands[2])] if hands else None,"binding":"rigid" if b"Binding rigid" in proc.stdout else "soft","loaded":load_rig(str(dest)) if load else False}

@server.tool()
def scan_mesh_contacts(start:int=0,end:int|None=None)->dict:
    """Save a snapshot and test the selected skinned actor's triangle crossings after cloth simulation. Compare raw and projected surfaces regardless of preview switch. Counts triangle pairs per frame, not penetration depth. Returns worst frames and a CSV. No changes to the timeline."""
    import csv
    if start<0 or (end is not None and end<start):
        raise ToolError("Invalid frame range")
    project=Path(save_project()["path"])
    report=project.with_suffix(".contacts.csv")
    root=bridge.parent
    proc=subprocess.run([root/"Stride.exe","--mesh-scan",project,str(start),str(end if end is not None else -1),"0","2",report],cwd=root,creationflags=subprocess.CREATE_NO_WINDOW)
    if proc.returncode:
        raise ToolError("Surface scan failed. Select an imported skinned mesh and check the interval.")
    with report.open() as f:
        rows=[{k:int(v) for k,v in row.items()} for row in csv.DictReader(f)]
    if not rows:raise ToolError("No scanned frames")
    metrics={k:sum(r[k] for r in rows) for k in ("before","after","cloth_before","cloth_after")}
    worst=sorted(rows,key=lambda r:-r["after"])[:5]
    return dict(snapshot=str(project),csv=str(report),frames=len(rows),pair_frame_totals=metrics,remaining=[r for r in worst if r["after"]])


@server.tool()
def garment_settings(preset:Literal["off","light","standard","stiff"]|None=None,gap_cm:float|None=None,layers:bool|None=None,triangles:bool|None=None,highlight:bool|None=None)->dict:
    """Read selected actor clothing and mesh ranks with no arguments. triangles=true (default) lays each garment over the layer below, smooths folds that turned inside out, draws covered skin back under its garment and lets flesh give way where a limb presses. highlight=true draws remaining crossing faces in red. Preview only, not baked in FBX. Set fabric preset, layer contacts or 0.1-1.5 cm clearance. Saved in .stride."""
    fields={k:v for k,v in locals().items() if v is not None}
    return call("cloth",**fields) if fields else call("cloth_info")

@server.tool()
def face_key(expression: Literal["blink","blink_l","blink_r","smile","brows","press","neutral"],frame:int,strength:float=1.0)->dict:
    """Key a Stride Face_ expression at 0..1 on compatible characters. blink closes both eyes then reopens over six frames. blink_l/r set individual eyelid poses. Set neutral to release all expressions."""
    return call("face",**locals())

@server.tool()
def inspect_rig(keys: bool=False, bones: list[str]=[]) -> dict:
    """Get the selected character at the current frame: pose (local values as in set_keys), turn (the same in body axes, for set_keys space=body), solved_pose, world_cm (Y up), world_xyzw, parent indices, foot locks, layers, selected layer, timeline and the list of characters. bones limits the list and keeps the answer short. keys adds keyframes and custom curves. To follow joints over time use sample_motion."""
    return call("inspect", **locals())

@server.tool()
def sample_motion(bones: list[str], start: int=0, end: int | None=None, step: int=1) -> dict:
    """World positions (cm) of a few joints of the selected character over a range, to read arcs, speeds and spacing."""
    return call("sample", **locals())

@server.tool()
def set_keys(keys: list[Key], clear: bool=False, space: Literal["local","body"]="local", relative: bool=False) -> dict:
    """Batch upsert keys atomically. values are [rx,ry,rz,tx,ty,tz] in degrees and cm; null keeps the current value.
    space=body is the easy way to pose any rig: rotations are around the character's own axes, as if its parents stood at rest, tilt z first, then pitch x, then turn y: x+ pitches forward (bows; a hanging arm or leg swings back), y+ turns to its left, z+ tilts to its right (raises a hanging left arm; use z- for the right arm). Translations are x to its left, y up, z forward: move the pelvis with it. space=local uses the raw bone axes, relative to the local rest.
    relative adds to the pose seen at that frame instead of replacing it.
    Motion flows through intermediate keys and rests at peaks, repeated values and both ends (or flows across the seam with set_duration loop). For fluid motion, key only the main poses and offset children by 2-4 frames (hips, then spine, arms, hands) instead of putting every bone on the same frame. clear removes all keys, curves, locks and layers first. With a layer selected, writes to that layer and clear only empties it. held_by_lock lists bones whose change stays hidden under a foot lock."""
    return call("keys", keys=[k.model_dump() for k in keys], clear=clear, space=space, relative=relative)

@server.tool()
def delete_keys(start: int, end: int, bones: list[str]=[]) -> dict:
    """Delete the keys of these bones (default: all) from start to end inclusive, in the edited layer or the base."""
    return call("delete_keys", **locals())

@server.tool()
def idle_pose(frames: list[int]) -> dict:
    """Key the pose of Fortnite's own standing idle at these frames. Put it at the first and last frame of an emote or an attack so the game blends in and out without a jump."""
    return call("idle", frames=frames)

@server.tool()
def seek(frame: int, bone: str="", play: bool=False) -> dict:
    """Preview a frame, optionally select a bone and play in a loop."""
    return call("seek", **locals())

View = Literal["front","side","back","three_quarter"]
@server.tool()
def view_pose(frame: int | None=None, bone: str="", view: View | Literal["front_side"]="front_side", solo: bool=False) -> Image:
    """See one frame (default: current) as an image, without moving the editor. front_side puts the front beside the left profile; the character's left is on the right of the front view and it faces left in the profile. bone frames that joint closely, for example hand_l to check fingers. solo hides the other characters; for a contact between two characters, side or three_quarter show it best. Look at key poses after editing: numeric checks miss clipping, bad bends and stiff silhouettes."""
    return Image(data=base64.b64decode(call("image", **locals())["png"]), format="png")

@server.tool()
def view_motion(start: int=0, end: int | None=None, count: int=8, view: View | Literal["side_front"]="side", frames: list[int]=[]) -> Image:
    """See 2-12 evenly spaced frames of a range, or exactly these frames, as one contact sheet, every character included. side_front shows both rows at once. Views are relative to the selected character; side shows two facing characters in profile. Use it to judge timing, weight and contacts of an interaction, then view_pose on the doubtful frames."""
    return Image(data=base64.b64decode(call("film", **locals())["png"]), format="png")

@server.tool()
def observe_motion(start:int=0,end:int|None=None,focus:str="hand_r",
                   target:tuple[float,float,float]|None=None,diagnose:bool=False,
                   ground_velocity:tuple[float,float]=(0,0),follow:bool|None=None)->dict:
    """Observe solved motion without images. Set follow=true once to include an observation and changes in subsequent edit/seek/undo replies on this MCP session. New/load/retarget reset it. follow=false disables it. Read pose, floor support changes, peak speed, foot slide, abruptness and closest approach to target in local cm, Y up. Supply [x,z] floor travel in cm/frame for treadmill clips. diagnose adds the top three scene issues. Cycle comparisons use a few CMU examples, not human limits. Use view_motion(frames=review_frames) once for appearance, silhouettes and cloth."""
    global _follow,_last_sample
    config=dict(start=start,end=end,focus=focus,target=target,diagnose=diagnose,ground_velocity=ground_velocity)
    if follow is False:
        _follow=_last_sample=None
    result=call("observe",**config)
    if follow is True:
        if _follow!=config:_last_sample=None
        _follow=config
    if config==_follow:_compare(result)
    result["following"]=_follow is not None
    return result

@server.tool()
def live_motion(after:int=0,wait_ms:int=150)->dict:
    """Read live solved poses during playback or manual edits, without images. Starts or renews 30 seconds of local recording, up to 240 displayed samples. Pass the last seq as after to get new samples and peak speeds for the current actor/revision. Waits up to 2000 ms for motion. No background messages are sent. Use observe_motion to audit every keyframe, including skipped playback frames."""
    if after<0 or after>2147483647 or not 0<=wait_ms<=2000:
        raise ToolError("Invalid sequence or wait time")
    deadline=time.monotonic()+wait_ms/1000
    while True:
        result=call("live",after=after)
        if result["samples"] or time.monotonic()>=deadline:
            return result
        time.sleep(.025)

@server.tool()
def animate_gesture(target:tuple[float,float,float],style:Literal["reach","jab","strike","lift"]="reach",
                    hand:Literal["hand_l","hand_r"]="hand_r",start:int=0,arrive:int|None=None,
                    end:int|None=None,recover:bool=True,organic:float=.8,tolerance_cm:float=.5,
                    preview:bool=False,revision:int|None=None,actor:str="")->dict:
    """Plan, solve and measure a wrist gesture in one call. Actor-local goal in cm (Y up), same frame of reference as sample_motion. reach uses minimum jerk. Other styles adapt recorded CMU paths to the current arm. Start in guard for punches. Set arrive for exact timing, recover=false to hold through end. Optional actor and revision from observe_motion prevent stale edits. preview or excess wrist/ankle error restores the original keys. Check committed, target_error_cm and motion before any visual check. One undo removes a committed gesture."""
    return call("gesture",**locals())

@server.tool()
def motion_library(details:bool=False)->dict:
    """List CMU motion matching counts. Set details for take IDs and sample counts (30 Hz)."""
    return call("library",**locals())

@server.tool()
def motion_match(action:Literal["walk","run","boxing","kick"],start:int=0,end:int|None=None,
                 speed_cm_s:float|None=None,in_place:bool=True,impact:int|None=None,
                 side:Literal["left","right"]="right",preview:bool=True,revision:int|None=None,actor:str="",self_collision:bool=True)->dict:
    """Solo self-collision correction is enabled by default on a separate layer. Set self_collision=false for intentional contact. Search human captures and bake an editable layer over 8..900 frames. Gait follows local +Z, defaults 130/300 cm/s, treadmill unless in_place=false. Combat seeks forward extension near impact (absolute frame, default midpoint), not guaranteed contact. Inspect segments, ankle IK error and motion. Repeat with preview=false and returned revision to commit, undo once to revert. Replaces limb pins inside the layer."""
    return call("match",**locals())

class SteerMove(BaseModel):
    actor: str=""
    frame: int=0
    speed_cm_s: float=140
    direction_deg: float=0
    to: tuple[float,float] | None=None
    facing_deg: float | None=None

class SteerBlow(BaseModel):
    actor: str=""
    frame: int
    limb: Literal["hand_l","hand_r","foot_l","foot_r"]="hand_r"
    at: Literal["head","body"]="head"
    answer: Literal["hit","block","dodge"]="hit"

@server.tool()
def steer_motion(moves:list[SteerMove]=[],blows:list[SteerBlow]=[],start:int=0,end:int|None=None,fight:bool=False)->dict:
    """Make characters walk, run, turn and fight, on one editable layer each (Direct or Combat). Walks and runs follow the project's own Marche and Course loops and turn with real steps, fights are matched over human captures. Planted feet are locked, the root bone travels. A move holds from its frame until the actor's next one: speed_cm_s (0 stops, 60..190 walks, 270..500 runs) with direction_deg in the scene (0 = +Z, 90 = +X), or to=[x,z] in scene cm to go there and stop. facing_deg keeps the body turned elsewhere. Any blow, or fight=true, puts the two nearest characters in guard, face to face, keeping striking distance by themselves. A blow lands exactly on its frame, first one at start+12 or later, 11 frames or more apart for a combination, and the other one is hit, blocks or dodges in time. Check gap_cm in the reply (room between the fist or foot and the other body at that frame, about -2 to 2 when it touches), not_thrown and max_slide_cm, then view_motion. Place the actors 100 to 300 cm apart first. One undo removes it. The animation is extended to end if needed. Live version for a person: F9 in the window."""
    return call("steer",moves=[m.model_dump() for m in moves],blows=[b.model_dump() for b in blows],start=start,end=end,fight=fight)

Place = Literal["side","forward","sideways","overhead","high_v","guard","wave","stop","offer","point","top_of_head","forehead","temple","eyes","ear","cheek","mouth","chin","nape","throat","other_shoulder","heart","chest","crossed","clasp","belly","hip","lower_back","knee"]
LegPose = Literal["knee_up","front","back","side","down"]
HandShape = Literal["relaxed","open","fist","point","grip"]

class Beat(BaseModel):
    frame: int
    left_hand: Place | tuple[float,float,float] | None=None
    right_hand: Place | tuple[float,float,float] | None=None
    left_leg: LegPose | None=None
    right_leg: LegPose | None=None
    look: str | tuple[float,float] | None=None
    crouch: float | None=None
    lean: float | None=None
    tilt: float | None=None
    twist: float | None=None
    left_shape: HandShape | None=None
    right_shape: HandShape | None=None
    travel: int | None=None

@server.tool()
def act(beats: list[Beat], end: int | None=None, layer: str="Acting") -> dict:
    """Start here to pose or animate a body: say where things go in words, no coordinates or angles needed. A beat is the moment (frame) a pose is reached; it then holds. Name only what changes, the rest keeps its last value. Parts never named keep the animation underneath, so right_hand="wave" alone waves over a walk. Example, a salute then a bow: [{"frame":15,"right_hand":"temple"},{"frame":40,"right_hand":"side"},{"frame":60,"right_hand":"belly","left_hand":"lower_back","lean":45,"look":"down"}].
    Hands go to a place on this very body, whatever its size, or to [x,y,z] cm like solve_ik; "free" gives a hand or the look back to the animation, "down" a leg. wave keeps waving until the next beat of that hand. crossed needs both hands, so does clasp. look: ahead, left, right, up, down, free, another character's name or [yaw left, pitch down] degrees. crouch 0..1, lean -45..90 forward, tilt -45..45 and twist -90..90 to the left. Fingers follow the place unless a shape is given. Elbows, balance, speed and arcs are worked out; travel sets how many frames the move takes.
    Writes one editable layer from the first move to end (default: the whole clip); calling again replaces the layer of that name. Read the answer: poses says in sentences what each beat really shows, out_of_reach what a hand could not touch, problems what looks wrong."""
    return call("act",beats=[b.model_dump(exclude_none=True) for b in beats],end=end,layer=layer)

StrongPose = Literal["boxing_guard","punch","high_kick","kick","throw","sprint","jump","horse_stance","warrior","archer","palm_push","hero_landing","hero_stance","fist_raised","arabesque","jazz_hands","freeze","vogue","charleston","bow"]

@server.tool()
def strike_pose(pose: StrongPose, frame: int, mirror: bool=False, travel: int=10) -> dict:
    """Put the whole body in a strong ready-made pose, fingers included: the quickest way to a readable emote, hit or landing. The move takes the travel frames before frame, then the pose holds until the next one. Example, a hero entrance: hero_landing at 12 with travel 5, hero_stance at 40, fist_raised at 60.
    Fight: boxing_guard, punch (right arm), high_kick and kick (right leg, kick is a football shot), throw (arm cocked back), horse_stance, palm_push (lunge, right palm forward), archer (left arm to the side, drawing). Move: sprint and jump (both in the air), warrior (yoga lunge to the left, arms wide). Hero: hero_landing (low, right knee and right hand on the floor), hero_stance (fists on hips), fist_raised (right fist to the sky). Dance: arabesque (left foot, right leg back), jazz_hands, freeze (low, left leg out), vogue, charleston (right kick across), bow. mirror=True swaps left and right.
    Fits any humanoid by its own proportions, standing where the animation underneath stands and facing the same way. All poses share one editable layer, Poses: striking again at a frame replaces it, set_layer with an earlier end and a fade_out goes back to the animation underneath, delete_layer removes them all. To refine, use act, solve_ik or rotate_bone after. For something quick such as a punch, use travel 3 to 6 and add an anticipation pose before."""
    return call("strike",**locals())

@server.tool()
def describe_motion(start: int=0, end: int | None=None) -> dict:
    """Read a pose or a motion in sentences instead of looking at pictures: posture at both ends, then every notable event with its frames, distance and speed (steps, hands moving from one place of the body to another, turns, crouches, travel). Same place names as act. start=end describes one pose. Covers the selected character; check_motion finds the flaws."""
    return call("tell",**locals())

class Goal(BaseModel):
    check: Literal["touch","hold","avoid","on_floor","off_floor","look_at","pose","travel","still","fast"]
    part: Literal["left_hand","right_hand","left_foot","right_foot","left_elbow","right_elbow","left_knee","right_knee","head","hips"] | None=None
    target: str | tuple[float,float,float] | None=None
    frame: int | None=None
    start: int | None=None
    end: int | None=None
    amount: float | None=None
    actor: str | None=None

@server.tool()
def set_goals(goals: list[Goal] | None=None) -> dict:
    """Say what the animation must achieve before you animate. From then on every edit answers with goals: how many are reached, a sentence for each miss (how far, which way, what to call) and lost_by_this_change, so you know without a picture. A list replaces the old goals, [] clears them, no argument checks them again. They are not saved with the scene.
    touch (at frame, or at any moment of start-end), hold (all along), avoid: part and target. target is a place on its own body as in act (hands only), "floor", "Bot", "Bot/head", "Bot/torso", "Bot/left_hand", "Bot/hip" or [x,y,z] in cm. on_floor: both feet or one stay planted without sliding. off_floor: in the air. look_at: "Bot", [x,y,z] or a look word of act. pose: standing, crouched, leaning_forward, leaning_back, lying, in_the_air. travel: forward, back, left, right, up, down of the hips or part. still, fast: a part.
    frame is one moment, start and end a range (default the whole clip). amount is the tolerance: cm for touch 4, hold 5, avoid 0, on_floor 3 of slide, off_floor 5, travel 20, still 3; degrees for look_at 20; cm/s for fast 500."""
    return call("goals",goals=None if goals is None else [g.model_dump(exclude_none=True) for g in goals])

@server.tool()
def critique_motion(start: int=0, end: int | None=None) -> dict:
    """An animator's opinion on the selected character, by comparison with moves of the same size and length by filmed people: trunk that does not follow, no wind-up before a blow, hands that stop dead, robot speed or straight lines, both hands alike, everything starting together, statue-like holds. Each note gives the frames, the measure, what people do and what to call. hand_moves_like_people lists what already passes. An opinion, not a rule: about 1 real human motion in 7 gets a note, and most made by hand do. check_motion finds the faults, this the stiffness."""
    return call("critique",**locals())

@server.tool()
def find_motion(query: str="", most: int=10) -> dict:
    """Search 2129 ready motions of 411 sports: football, martial arts, gymnastics, dance, parkour, fitness, yoga... Give a sport or a move in English ("judo throw", "header", "handstand"); empty lists the sports. made tells captured (a filmed person), mixed or handmade. known_flaw is what its authors measured."""
    return call("find",**locals())

@server.tool()
def play_motion(motion: str, start: int=0, times: int=1, facing_deg: float=0, partner: str="", feet: Literal["original","plant","travel"]="original", self_collision: bool=True) -> dict:
    """Solo self-collision correction is enabled by default on a separate layer. Set self_collision=false for intentional contact. Use feet=plant for ground contacts on a solo clip, travel to advance a treadmill walk/run loop, original for skating, props or pairs. Check support.applied and support.before/after when present. Put a motion from find_motion on the selected character, from where its hips are at start, as one editable layer; the clip gets longer if needed. partner: another character who plays the second role of a motion for_two (a throw, a duel), placed around the first. times repeats one that loops. facing_deg turns its way, 0 is the character's +Z. Phases and contact come back in frames of the clip, with the problems seen on this body. Balls, tools and machines are not shown. Motions: Booca All Sports, booca.org, CC BY 4.0: credit them when you publish."""
    return call("play",**locals())

@server.tool()
def create_motion(text: str | list[str], seconds: float | list[float]=4, start: int=0, hands: Literal["relaxed","open","fist","grip"]="relaxed", facing_deg: float=0, seed: int=0, feet: Literal["original","plant"]="plant", self_collision: bool=True) -> dict:
    """Solo self-collision correction is enabled by default on a separate layer. Set self_collision=false for intentional contact. Foot stabilization is on by default. Choose feet=original for deliberate sliding. Inspect support.applied and support.before/after. Invent a motion from an English sentence with NVIDIA's Kimodo, on this PC, and put it on the selected character as one editable layer, like play_motion. For what find_motion does not have. Start with "A person", say one or two actions and the manner: "A person walks forward slowly, tired, then looks over the left shoulder". Good at walking, gestures, everyday actions, dance, game combat and moods (old, drunk, scared, stealthy). Poor at sports and at touching an exact spot: correct with solve_ik. A list makes a sequence joined smoothly: each sentence must make sense alone, with its own seconds (1 to 10 each, 60 in all). Another seed gives another take of the same sentence. hands: how the fingers live, fist for a fight. Allow about a minute. Look at the result with view_motion before keeping it."""
    texts=[text] if isinstance(text,str) else text
    lengths=seconds if isinstance(seconds,list) else [seconds]*len(texts)
    if not texts or len(texts)!=len(lengths) or not all(t.strip() and len(t)<=600 for t in texts) or not all(1<=s<=10 for s in lengths) or sum(lengths)>60:
        raise ToolError("Expected sentences of 1 to 600 letters, with 1 to 10 seconds for each and 60 in all")
    root=Path(__file__).resolve().parent
    python=root/"deps"/"kimodo"/"env"/"Scripts"/"python.exe"
    if not python.is_file():
        raise ToolError("Kimodo is not installed in deps/kimodo: see GUIDE.md. find_motion and act work without it")
    if start<0 or start+sum(round(s*30) for s in lengths)>3601:
        raise ToolError("Generated motion must fit in frames 0 to 3600")
    selected=call("cursor")
    made=bridge/(uuid.uuid4().hex+".made")
    bridge.mkdir(exist_ok=True)
    try:
        proc=subprocess.run([python,root/"kimodo_motion.py",made],input=json.dumps(dict(texts=texts,seconds=lengths,seed=seed,hands=hands)).encode(),capture_output=True,timeout=600)
        if proc.returncode or not made.exists():
            raise ToolError("Kimodo: "+proc.stderr.decode(errors="replace").strip()[-600:])
        return call("play",file=str(made),motion="",start=start,times=1,facing_deg=facing_deg,partner="",
                    actor=selected["actor"],revision=selected["revision"],feet=feet,self_collision=self_collision)
    finally:
        made.unlink(missing_ok=True)

@server.tool()
def repair_footwork(start:int=0,end:int|None=None,preview:bool=True,revision:int|None=None,actor:str="")->dict:
    """Try lifting a travelling foot on a level stationary floor while the other supports the body. For deliberate steps only, never skating or treadmill motion. Keeps horizontal targets, hips and pins. Default is dry run. Set preview=false to commit one editable layer only when total sliding decreases without more air frames or significant new floor penetration. Compare before and after. Recheck intentional contacts with check_motion."""
    return call("footwork",**locals())

@server.tool()
def check_motion(start: int=0, end: int | None=None, ground_velocity: tuple[float, float]=(0,0)) -> dict:
    """Find what looks wrong over a range, for all characters. Read problems first: up to 25 sentences, worst first (score 1 is the limit, 3 is glaring), each with its frames, bone and a fix that names the tool to call. They cover knees and elbows bent the wrong way or folded too far, a thigh behind the pelvis, broken wrists, limbs that jump in one frame, a hand or foot that goes past someone's body, bodies that cross, sliding or sunken feet and still poses that would fall. Fix the worst, check again, and stop when only meant ones remain: a fall, a hug or a sharp hit can trigger some. Style and timing are not judged. The rest is the measures. contacts lists body parts that cross (depth_cm, deepest_frame), between characters and, within one body, hands against head, torso and thighs or one lower leg against the other. nearest gives the smallest gap between two characters and its frame. sliding_feet and below_floor concern heel, ball and toe tip; a foot counts as on the ground below 1.5 cm, and on_ground lists those frames, so a run must show gaps shared by both feet. straightest_leg near 100 percent means a knee about to snap. jolts are the most abrupt changes of speed; a hit or a landing is expected there, a pop is not. loop_gap_cm compares the first and last pose. For a walk or run in place, ground_velocity [x,z] in cm per frame is the floor sliding under the body, for example [0,-4]. Bodies are approximated by capsules, about 1-2 cm accurate. A hit should touch: gap near 0 or depth of 1-4 cm for a few frames; more is clipping, a positive gap is a miss. A palm-to-palm grip reads 1-6 cm deep."""
    return call("check", **locals())

@server.tool()
def set_character(name: str, x: float | None=None, z: float | None=None, yaw: float | None=None, copy: bool=False) -> dict:
    """Add a character (up to 8) or move an existing one, then select it: every other tool edits the selected character. An unknown name (case-sensitive) creates a character on the selected skeleton, at rest or with the same animation with copy=true, by default 120 cm in front of the selected one and facing it. x and z are cm, yaw degrees around Y; yaw 0 faces +Z. Each character's animation, IK targets and world_cm stay in its own space, unaffected by this placement. The timeline is shared; export_fbx writes only the selected character."""
    return call("actor", **locals())

@server.tool()
def select_character(name: str) -> dict:
    """Choose the character that receives edits and exports."""
    return call("select_actor", name=name)

@server.tool()
def delete_character(name: str) -> dict:
    """Remove a character from the scene. Undoable."""
    return call("delete_actor", name=name)

@server.tool()
def locate_character(name: str, frame: int) -> dict:
    """Joint positions of a character at a frame, in the selected character's own space (cm, Y up). To reach or hold another's joint, solve_ik and solve_ik_track can also follow it directly with near."""
    return call("locate", **locals())

@server.tool()
def copy_pose(source: int, target: int, mirror: bool=False) -> dict:
    """Key the whole body seen at frame source onto frame target, optionally swapping left and right. For a walk or dance, pose one side then mirror it half a cycle later. Bones in locked keep their foot lock at target."""
    return call("copy_pose", **locals())

@server.tool()
def hand_pose(pose: Literal["relaxed","open","fist","point","grip"], frame: int,
              side: Literal["both","left","right"]="both", blend: int=6) -> dict:
    """Shape the fingers of a body that has them, still and exact; hand_motion makes them live. The change happens over the blend frames before frame, then holds until the next hand pose. The first pose of a hand covers the whole clip when its fingers have no key yet; a clip that starts in idle_pose already has them. Add poses in time order. In a layer, the layer fades do the blending. Finger bones can still be rotated one by one with rotate_bone: local z bends toward the palm."""
    return call("hand", **locals())

@server.tool()
def hand_motion(motion: str="alive", start: int=0, end: int | None=None, side: Literal["both","left","right"]="both", shape: Literal["relaxed","open","fist","point","grip"]="relaxed") -> dict:
    """Give the hands life, as one new layer over what the arms do. "alive": the fingers keep to shape but never hold still, each its own way; they tighten when the arm is thrown or stopped and trail behind the palm (act, play_motion and steer_motion already do it; use it on your own keys, relaxed at rest, fist in a fight). Or one of 64 finger and wrist animations, for a hand the arm already holds in place: Rest Stretch Fatigue Chill Flinch Hesitate Fidget Resolve | Point Halt Beckon Wave Two Circle Approve Easy | Oppose Ripple Gather Countdown Quotation Articulate Fan Flick | Tap DoubleTap Press Swipe ZoomIn ZoomOut Drum ThumbSlide | Rail Handle Loop Line Cup Pinch Card Case | Dial Token Stylus Feed Catch Toss Cover RollGrip | TakeHold BearWeight Slip Recover LeaveHold Crimp Sloper Nub | OfferRing ReceiveRing CarryBar HelpLift AdvanceLine FollowLine SteadyTube TwistCap. end left out: its own length. Needs a body with fingers. Motions: Handcraft by kevintngo, MIT."""
    return call("hand_motion", **locals())

@server.tool()
def set_layer(name: str, start: int | None=None, end: int | None=None, fade_in: int | None=None, fade_out: int | None=None, visible: bool | None=None) -> dict:
    """Create or update an additive layer and edit it; settings left out keep their value. A new layer needs start and end, and fades over 10 frames by default. Until select_layer, set_keys, rotate_bone, solve_ik, solve_ik_track, hand_pose and copy_pose write their final pose into this layer, leaving the base animation intact. Best way to correct dense or retargeted clips. The layer has full effect from start to end inclusive, where keys are allowed, and fades over fade_in frames before and fade_out frames after. edit_curve and foot locks always belong to the base."""
    return call("layer", **locals())

@server.tool()
def select_layer(name: str="") -> dict:
    """Choose the layer that receives edits. Empty name selects the base animation."""
    return call("select_layer", name=name)

@server.tool()
def delete_layer(name: str) -> dict:
    """Delete a layer and its keys, then select the base animation. Undoable."""
    return call("delete_layer", name=name)

@server.tool()
def set_duration(end: int, loop: bool | None=None) -> dict:
    """Set the last frame at 30 fps (1..3600); refuses to drop keys, see trim. loop=true makes motion flow across the seam for walks, runs and idles: the last frame repeats the first, tracks need no key there, and a track keyed at 5 and 20 only is interpolated around the end."""
    return call("duration", **locals())

@server.tool()
def trim(start: int, end: int) -> dict:
    """Keep only frames start to end, for every character; they become 0 to end-start."""
    return call("trim", **locals())

@server.tool()
def load_rig(path: str, clip: bool=False) -> dict:
    """Load a trusted local FBX or .stride project into the active window. Save first. A .stride replaces the whole scene, an FBX only the selected character. An FBX loads its rest pose only unless clip=true, which also reads its first animation at 30 fps. fbx_clips counts the animations in the FBX."""
    p = Path(path)
    if not p.is_absolute() or p.drive.startswith("\\") or p.suffix.lower() not in {".stride",".fbx"} or not p.is_file():
        raise ToolError("Absolute local FBX or .stride path required")
    return call("load", path=str(p), clip=clip)

@server.tool()
def save_project(name: str="") -> dict:
    """Save a new .stride file under exports, never over an existing one, and return its path."""
    return call("save", name=name)

@server.tool()
def export_fbx(name: str="") -> dict:
    """Write a new animation-only FBX of the selected character under exports and return its path."""
    return call("export", name=name)

@server.tool()
def undo() -> dict:
    """Undo one edit in the shared editor, up to 60 steps. selected in the answer is the character selected back then."""
    return call("undo")

@server.tool()
def redo() -> dict:
    """Redo the last undone edit."""
    return call("redo")

Vec3 = tuple[float, float, float]
class CollisionBox(BaseModel):
    center: Vec3
    size: Vec3

@server.tool()
def set_environment(boxes:list[CollisionBox])->dict:
    """Replace the selected actor's static collision boxes shared by all ragdolls. Actor-relative display cm, Y up. Use full extents, e.g. center=[0,25,-95], size=[180,50,45]. Empty list clears this actor's boxes. Ground is always y=0. Re-bake after edits."""
    return call("environment",boxes=[b.model_dump() for b in boxes])

@server.tool()
def bake_ragdoll(start:int,end:int,bone:str="spine_03",impulse:Vec3=(0,0,0),velocity:Vec3=(0,0,0),
                  attacker:str="",hand:Literal["hand_l","hand_r","foot_l","foot_r","any"]="any",gain:float=1,
                  active:bool=False,balance:float=1,get_up:bool=True,organic:float=.8,correct_contact:bool=True,attacker_reacts:bool=True)->dict:
    """Bake an articulated fall at 1440 Hz (muscles at 360 Hz) to a 30 fps layer. The other characters are solid for the ragdoll. correct_contact also gives each of them a Contacts layer that keeps arms and raised legs out of the result, see separate_bodies. peak_overlap_cm measures environment proxies. mesh_lift_cm is the floor adjustment on a skinned character. start and end inclusive. Use the end of the clip to avoid snapping back. Initial velocity in display cm/s, impulse in N.s at a segment's center of mass, e.g. [0,5,-75]. With attacker set, start at the first fist or foot of that actor that arrives (hand picks a limb, any takes all), and turn each arrival up to end into an impulse, scaled by gain 0..3. blows lists them. Fails on a miss. attacker_reacts also changes the attacker: a Recul layer gives its trunk and hips what each blow sends back, then, after a last kick or when the other goes down, a Ragdoll layer makes it catch its balance and return to the stance it had before the first blow, instead of striking the air. attacker in the result names these layers and frames; False leaves its animation alone. Contact frames -1 mean none. Hides pins only during the visible ragdoll. Requires MuJoCo DLL and standard humanoid names. With active=True, organic (0 to 1, default 0.8) adjusts recovery steps, fatigue, gaze and bracing against walls. Zero disables organic response shaping. active=True gives the body muscles: it follows the animation, balances, takes recovery steps, reaches for walls, protects itself with its arms when it falls, then gets up (get_up) and goes back to the animation. balance 0..1 is how hard it tries to stay up, 0 falls at once. When end is the last frame, the clip is lengthened as far as needed to stand still again, see clip_end. Check steps, falls, stood_up, standing_at_end and head_impact_n in the reply. balance_help_of_weight and getup_help_of_weight are the outside forces that assist it."""
    return call("ragdoll",**locals())

@server.tool()
def resolve_self_collisions(start:int=0,end:int|None=None,tolerance_cm:float=.4,
                            preserve:list[Literal["hand_l","hand_r","foot_l","foot_r"]]=[],
                            preview:bool=True,revision:int|None=None,actor:str="")->dict:
    """Preview or reduce the selected body's self intersections. Points of the arms, hands and legs are tested against the triangles of the skin and clothes; a body without a mesh uses fitted capsules. Hands that hold each other or a club keep their grip. Depth is excess over rest overlap and tolerance (0..5 display cm). Preserve a limb for an intentional touch. Locked chains stay fixed. Inspect before/after, resolved and committed. Repeat with preview=false and the preview revision to bake one removable layer. Remaining overlap can require hand edits. Separate characters use separate_bodies."""
    return call("self_contact",**locals())

@server.tool()
def separate_bodies(start:int=0,end:int|None=None)->dict:
    """Keep the selected actor's arms and raised legs out of every other character, on a new Contacts layer, from start through end (defaults to clip end). A limb stops where it arrives, between two poses of its own animation, so a kick with no room stays folded. Planted feet, the trunk and pinned limbs stay where they are: when crossed_after_cm is still high, move the actors apart with set_character. bake_ragdoll already does this for the others."""
    return call("separate",**locals())

@server.tool()
def humanize_motion(start:int=0,end:int|None=None,organic:float=.8,preserve_hands:bool=True,
                    details:bool=True,partner:str="",limit:float=8)->dict:
    """Add an editable Organic layer to the selected humanoid from start through end (defaults to clip end). Analyse reaches and support to shift weight, turn the torso and lead with the head. organic is 0..1. Partner is another actor's name for gaze only. Stationary foot pins stay live. Preserve sampled ankle positions and by default both wrist positions and orientations where reachable. Set preserve_hands=False for arm follow-through. details adds blinks and relaxed fingers only on unkeyed controls. Limit caps hip travel in cm. Check errors_cm and hide a previous pass before repeating."""
    return call("humanize",**locals())

class BodyTarget(BaseModel):
    bone: Literal["hand_l","hand_r","foot_l","foot_r"]
    point: Vec3
    pole: Vec3 | None=None

@server.tool()
def solve_body_ik(targets: list[BodyTarget], start: int, end: int | None=None,
                  feet: bool=True, limit: float=22, hold_hands: bool=False, organic: float=.8) -> dict:
    """Use organic=0..1 to add weight transfer, shoulder and gaze movement before the limb solve (0 disables). Reach several fixed world points together by leaning the spine, moving the pelvis and solving limbs on a new layer. Use actor-space cm, Y up. pole is an optional elbow/knee bend direction. Preserve sampled foot paths by default. Existing locks take priority, release before targeting a locked limb. limit caps pelvis shift in cm (0..60). Range inclusive, default one frame. A long reach gets a longer fade outside this range (5 to 17 frames when space allows). Hands follow the forearm unless hold_hands=True keeps the authored world orientations. Check errors_cm for unreachable goals."""
    return call("body_ik",targets=[g.model_dump() for g in targets], start=start,end=start if end is None else end,feet=feet,limit=limit,hold_hands=hold_hands,organic=organic)

@server.tool()
def bake_body_physics(start:int, end:int, impulse: Vec3=(0,0,0), strength:float=1,
                      hz:float=3, damping:float=.72, limit:float=22, feet:bool=True, organic:float=.8)->dict:
    """organic=0..1 controls balance, arm lag and gaze, 0 disables these corrections. Bake a gravity-driven damped pelvis spring, stance balance and torso lean onto a new animation layer, inclusive frames at 30 fps. impulse is the initial velocity change in actor cm/s, Y up (length <=1000). strength 0..1, spring hz 1..8, damping ratio 0.15..2, limit 0..60 cm. feet preserves animated ankle paths with a rest-height floor. Explicit pins always apply. Example: start=10, end=50, impulse=[150,-180,0]. Undo or hide the layer to compare. Requires pelvis, spine_01 and foot_l/r."""
    return call("body_physics",**locals())

class Goal(BaseModel):
    frame: int
    target: Vec3
    bend: Vec3 | None=None
    turn: Vec3 | None=None
    pivot: Literal["ankle","heel","ball","toe"]="ankle"
    near: str=""
    near_turns: bool=False

@server.tool()
def solve_ik_track(bone: str, goals: list[Goal], every: int=0, velocity: tuple[float, float]=(0,0), organic: float=.8) -> dict:
    """organic=0..1 adds a shallow arc between sampled free hand targets (every=1 recommended) and a continuous elbow direction when bend is omitted. Leave at 0 for literal paths. Key a hand or foot through several goals in one undoable operation, with the options of solve_ik for each. every=1 also keys each frame between goals along a smooth path: use it for planted or rolling feet, for a fast arm while the torso turns, and with near to keep a hand on a moving head, hip or partner's hand. pivot may change between goals of the same planted foot. velocity [x,z] in cm per frame is the floor sliding under a walk or run in place: targets are then places on that floor, as if the character moved forward. Example of a step, z- floor: heel strike (pivot heel, pitch -20), flat (ball, 0), push-off (ball, 35), then the next heel strike one stride further. missed_goals lists the goals out of reach. max_stray_cm tells how far the path between two goals leaves the straight line: when it is large without reason, use every=1. max_extension_percent is how straight the limb gets: above 99 the knee or elbow snaps, so lower the hips or shorten the reach."""
    return call("ik_track", bone=bone, goals=[g.model_dump() for g in goals], every=every, velocity=velocity, organic=organic)

@server.tool()
def solve_ik(bone: str, frame: int, target: Vec3, bend: Vec3 | None=None, turn: Vec3 | None=None,
             pivot: Literal["ankle","heel","ball","toe"]="ankle", near: str="", near_turns: bool=False, organic:float=.8) -> dict:
    """Key a hand_* or foot_* and its two parents. target is a world point in cm, Y up. bend is the direction the elbow or knee points, from the shoulder or hip in body axes, for example [0.5,-1,-0.3] for a left elbow kept low or [0,0,1] for a knee; without it organic=0..1 blends arm bend toward an anatomical elbow direction. Set organic=0 to keep the current bend. turn sets the direction of the hand or foot as [pitch,yaw,tilt] degrees from rest in body axes, applied tilt first, then pitch, then yaw: pitch+ puts toes down and heel up, yaw+ points to the character's left; without it the current direction in space is kept. A hand at rest hangs with fingers down, palm to the thigh and thumb forward: pitch -67 points the fingers level forward, -157 straight up. Right hand recipes (negate yaw and tilt for the left): handshake [-72,0,0], raised palm forward as in a high five or a stop [-157,-90,17], punch with the palm down [0,67,-90], uppercut [-157,90,0]. For a foot, pivot makes target the point of the sole on the ground (y=0), so a heel strike is pivot=heel with pitch -20 and a push-off pivot=ball with pitch 35: the toes then stay flat by themselves. near makes target an offset from a joint: "head", or "Bot/hand_r" for another character; near_turns also makes offset and turn follow that joint's rotation, for a hand on a hip, a chest or a held object. Check error_cm for unreachable goals and extension_percent, above 99 the joint snaps."""
    return call("ik", **locals())

@server.tool()
def lock_foot(bone: str, start: int, end: int, height: float | None=None, bend: Vec3 | None=None,
              velocity: tuple[float, float]=(0,0)) -> dict:
    """Pin an ankle through the inclusive range, foot flat on the ground: XZ and heading are those of the start frame, height is the rest ankle unless given (world cm). velocity [x,z] in cm per frame slides it with the floor, for a walk or run in place. bend is the direction of the knee, as in solve_ik. To move the foot during a lock use step_foot. Check max_error_cm."""
    return call("pin", bone=bone, frame=start, end=end, height=height, bend=bend, velocity=velocity)

@server.tool()
def step_foot(bone: str, start: int, end: int, to: tuple[float, float], turn: float | None=None, height: float=9) -> dict:
    """Make a planted foot step to another place in one call: heel up, over an arc, then flat with the ball of the foot at to [x,z] (world cm). turn is the final heading in degrees, 0 faces forward. 8-12 frames for a normal step. Easiest way to walk around: lock_foot both feet over the whole clip, then add the steps in time order; each step frees its own frames and locks the foot again where it lands. Move the pelvis over the supporting foot meanwhile."""
    return call("step", bone=bone, start=start, end=end, to=to, turn=turn, height=height)

@server.tool()
def unlock_foot(bone: str, start: int, end: int) -> dict:
    """Remove only the inclusive range from this ankle's locks, restoring original animation."""
    return call("unpin", bone=bone, frame=start, end=end)

@server.tool()
def rotate_bone(bone: str, frame: int, axis: Literal["x","y","z"], degrees: float,
                space: Literal["local","world"]="local") -> dict:
    """Add a rotation about the bone's local axis or a fixed world axis to the pose seen at that frame. A key holds until the next one: 10 degrees at frames 0, 10 and 20 gives 10, 20 then 30. For several bones or frames use set_keys with relative."""
    return call("rotate", bone=bone, frame=frame, axis="xyz".index(axis), degrees=degrees, world=space=="world")

@server.tool()
def edit_curve(bone: str, frame: int, channel: Literal["rx","ry","rz","tx","ty","tz"],
               mode: Literal["smooth","linear","step","cubic"], value: float | None=None,
               in_slope: float=0, out_slope: float=0) -> dict:
    """Edit one channel at a shared pose key, creating it if needed. Degrees or cm. Mode controls the outgoing segment. smooth flows through the key without overshoot; cubic with zero slopes stops on it. Cubic slopes are units per frame. Linear/step override the following incoming tangent."""
    return call("curve", **locals())

@server.tool()
def retarget_fortnite() -> dict:
    """Bake the active Stride/UE humanoid clip onto the 105-bone Fortnite male player skeleton. Undoable. Fingers follow when the source has them; otherwise add hand_pose afterwards. Check max_ankle_error_cm, then call export_fbx."""
    return call("retarget")

@server.tool()
def set_outfit(name: str | None=None) -> dict:
    """Show the selected Fortnite player in another outfit, on its own bone lengths as the game does. Lists the available ones when name is omitted; "usual" is the default player. Views and checks then use that body. The clip and export_fbx never change."""
    return call("outfit",name=name)

@server.tool()
def check_outfits(start: int=0, end: int | None=None, fix: bool=False, preview: bool=False) -> dict:
    """Play the clip on every installed Fortnite outfit and say, outfit by outfit, which limbs sink into the body, shoes under the floor, planted feet that slide and hands that no longer meet. The game plays one clip on everybody, so run it before export_fbx. fix=true turns the limbs out on editable layers that suit all outfits together and keeps them only if the total improves; read deeper_on for outfits that got worse. Feet and joined hands are only reported: they come from other body proportions. Takes up to a minute."""
    return call("check_outfits",**locals())

@server.tool()
def render_preview(follow: bool=False, yaw_deg: float=-62) -> dict:
    """Save the current animation and render one silent 720p loop in exports at 30 fps. Use follow=true to track the selected pelvis over a stationary floor grid. yaw_deg sets the viewing angle in this mode. Returns project and MP4 paths. Requires ffmpeg."""
    ffmpeg=shutil.which("ffmpeg")
    if not ffmpeg:
        raise ToolError("FFmpeg absent du PATH")
    project=Path(save_project()["path"])
    output=project.with_suffix(".mp4")
    root=bridge.parent
    args=["--review-follow",project,str(yaw_deg),"245","91"] if follow else ["--render",project]
    with subprocess.Popen([root/"Stride.exe",*args],cwd=root,
                          stdout=subprocess.PIPE,creationflags=subprocess.CREATE_NO_WINDOW) as renderer:
        try:
            encoder=subprocess.run([ffmpeg,"-nostdin","-loglevel","error","-n","-f","rawvideo",
                            "-pixel_format","rgba","-video_size","1280x720","-framerate","30","-i","pipe:0",
                            "-an","-c:v","libx264","-preset","veryfast","-crf","16",
                            "-pix_fmt","yuv420p","-movflags","+faststart",output],
                           stdin=renderer.stdout,creationflags=subprocess.CREATE_NO_WINDOW)
        finally:
            renderer.stdout.close()
        if renderer.wait()!=0 or encoder.returncode!=0:
            raise ToolError(f"Rendu échoué (Stride {renderer.returncode}, FFmpeg {encoder.returncode})")
    return {"project":str(project),"video":str(output)}

if __name__ == "__main__":
    server.run(transport="stdio")
