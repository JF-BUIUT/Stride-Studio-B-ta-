<div align="center">

# Stride Studio

**Animate 3D characters by hand or with an AI assistant.**

Windows x64 · C++17 · 64 MCP tools · English & French · MIT

[Quick start](#quick-start) · [Connect an AI assistant](#connect-an-ai-assistant) · [Watch the 40-second trailer](docs/Trailer.mp4) · [Character guide](docs/Characters.md)

![Ava waves as the forearm rotation curve plays in Stride Studio](docs/Editor.gif)

</div>

[Motion matching guide](research/MotionMatching.md) · 123 takes across 29 subject IDs · [Six comparisons](docs/Motion-Matching.mp4)

Stride Studio is a desktop editor for skeletal animation. Pose a character, pin its feet and edit the timing on a curve. An optional local Model Context Protocol (MCP) server lets an assistant inspect and edit the same scene. You can review each change in the editor and undo it.

## Direct a character in words

![The 20 ready poses on Nova](docs/Poses.png)

No coordinates or angles are needed. These tools work on any Stride humanoid and answer in sentences.

| Say it | Tool |
| --- | --- |
| "Right hand to the temple at frame 15, then a bow at 60" | `act` places hands, legs, trunk and look on 29 named spots of the body |
| "Hero landing at 12, fists on the hips at 40" | `strike_pose` holds 20 strong poses, also in **Pose → Poses** |
| "The fist must touch Bot's head at 40, both feet stay down" | `set_goals` checks every later edit and says what is missing, how far and which way |
| "What happens in this clip?" | `describe_motion` tells the poses and events with frames, distances and speeds |
| "Does it look human?" | `critique_motion` compares the moves with filmed people. It is an opinion, `check_motion` finds the faults |

## Start from a ready motion

- `find_motion` and `play_motion` search **2,129 motions of 411 sports** and put one on your character as an editable layer. A throw or a duel can take a second character. Motions: [Booca All Sports](https://booca.org), CC BY 4.0, modified. Credit them when you publish.
- `hand_motion` keeps the fingers alive, or plays one of 64 hand animations from [Handcraft](https://github.com/kevintngo/handcraft).
- `create_motion` invents a motion from an English sentence with [NVIDIA Kimodo](https://github.com/nv-tlabs/kimodo), offline. It is optional, needs an NVIDIA card and is **not included**. Install it in `deps/kimodo` as listed under Développement in [GUIDE.md](GUIDE.md). Everything else works without it.

## Play it live

Press **F9** and drive the character from the keyboard. Everything is recorded on the timeline.

| Key | Alone | With a second character |
| --- | --- | --- |
| Arrows or WASD | Walk and turn | Move around the opponent |
| Shift | Run | Faster |
| J, K, L | | Left, right, kick |
| U, I | | Block, dodge |

The nearest character takes a guard and answers by itself. `steer_motion` does the same from a list of moves and blows.

## Limbs that stay out of the body

**Actors → Self collisions** moves arms and legs out of the torso, on its own layer. **Cloth → Mesh collisions** corrects the displayed surface, and can show the crossing triangles in red. The matching tools are `resolve_self_collisions` and `scan_mesh_contacts`. **Actors → Separate bodies** does it between two characters.

## Give an assistant feedback without screenshots

[Watch the 33-second demo](docs/Stride-MCP.mp4) · [Read the measurement notes](research/README.md)

![Live knee and elbow angles displayed in Stride](docs/Live.png)

Press **F8** while posing or playing to see knee and elbow flexion. With a configured local MCP client, use this workflow on a standard Stride humanoid.

1. Call `observe_motion` with `follow=true`, a focus joint, an optional target in local centimetres and a frame range. The server attaches measured changes to subsequent edits in the same session. Use `diagnose=true` to include up to three priority issues from the scene. The full report remains in `check_motion`.
2. Call `animate_gesture` with a wrist target, optional timing, and a style of `reach`, `lift`, `jab` or `strike`. The two punches assume a guard pose. Use `hand_pose` for the fist. Supply the actor and revision from the observation to guard against a stale edit. An unreachable target outside tolerance leaves the clip untouched.
3. For deliberate steps on a stationary floor, try `repair_footwork`. It defaults to a simulation. Set `preview=false` to keep an improved candidate on a separate undoable layer. Avoid this on slides or a treadmill.
4. During manual editing or playback call `live_motion`. Pass the last `seq` as `after` to read new samples. The editor keeps up to 240 displayed poses in memory while F8 is active or for 30 seconds after each request. Responses are pulled by the client. A full-range observation is independent of playback speed.
5. Call `view_motion` with `review_frames` for a final visual check of mesh, fingers and clothing. Use `view_pose` for a single frame. Stop following with `follow=false`. Loading a project, retargeting or creating a new scene also resets follow mode.

Try `python demo_perception.py` after building the editor and installing the MCP dependencies. It runs in a private copy and checks an unreachable target, a preview, a successful edit, live playback and undo.

## Combat and falls

[Watch three paired tests with slow-motion impacts](docs/Combat.mp4). Both versions receive the same impulse on the same frame. Measurements include clothing vertices from the start of the response to the end of the simulation. The videos show the action through recovery.

Use `bake_ragdoll` with `attacker`, `hand` and `correct_contact=true` to add an editable **Impact IK** layer to the attacker. The editor enables this when the impact comes from another actor. Pinned arms are skipped. Compare `fist_before_cm` and `fist_after_cm` for the fist against the struck volume. This does not resolve every pair of limbs.

The solver reports `peak_overlap_cm` for simplified environment contacts and `mesh_lift_cm` for the maximum floor adjustment of the skeleton. Stride also resolves fabric against the floor at playback. Run `Stride.exe --contacts scene.stride floor.csv` to check the lowest visible vertex of each actor per frame. Relative paths start at the executable directory. The CSV counts vertices below the floor by more than 0.001 cm. Check fast motion between frames and in your target renderer separately.

## Quick start

This repository ships source code, motion libraries and a working example. Build the Windows executable once. **No Python, Blender or AI account is needed to play the example.**

1. Extract the repository into a writable folder on Windows x64.
2. Install a 64-bit MinGW-w64 toolchain with GCC and G++ on PATH. Alternatively, extract [w64devkit](https://github.com/skeeto/w64devkit/releases) so that `deps/w64devkit/bin/g++.exe` exists.
3. Open PowerShell in the folder containing `build.ps1` and run

```powershell
.\build.ps1
.\Stride.exe
```

4. Click **Open**, select [examples/Wave.stride](examples/Wave.stride) and press **Space**. Keep the companion [NovaRig.fbx](examples/NovaRig.fbx) in the examples folder. Use **FR** or **EN** in the toolbar to switch languages.

[Watch Nova wave](examples/Wave.mp4) · [English interface](examples/Editor.png) · [Interface en français](examples/Editeur.png)

| Action | Control |
| --- | --- |
| Select, rotate or move an IK target | Q, R, K |
| Insert a key or toggle the curve editor | I, G |
| Orbit, pan or zoom | Right drag, middle drag, wheel |
| Pin a foot or key a facial expression | Pose |
| Bake body physics or a coordinated reach | Pose → Body IK |
| Simulate a fall or fist impact | Pose → Ragdoll |
| Add a correction or another character | Layers, Actors |
| Adjust fabric stiffness and layer spacing | Cloth |

## Organic motion

[Compare the same six scenes at intensity 0 and 1](docs/Organic-MCP.mp4)

In **Pose → Body IK → Organic**, set intensity from 0 to 1. The session default is 0.8. The control affects new body bakes, active ragdolls and manual arm IK. Hold Alt to specify the elbow when dragging. For a loaded humanoid clip, choose **Apply to clip end**. This creates a separate **Organic** layer from the playhead. Hide the layer before trying another version. The wrist and face switches in this panel apply to that operation.

The MCP adapter exposes `humanize_motion` for existing animation. Provide `partner` to follow another actor with the head, or omit it to follow a reach. Keep `preserve_hands` enabled for precise wrist targets. Turn it off for free arm motion. The pass samples existing ankle paths, retains locks and adjusts torso motion when a wrist or ankle is at its reach limit. Unkeyed eyelids and fingers are optional. Inspect the reported errors and the actual mesh at contacts.

> Call humanize_motion on frames 0 through 60 with organic 0.7 and preserve_hands true. Report errors_cm and show me the middle frame.

The tools `solve_ik`, `solve_ik_track`, `solve_body_ik`, `bake_body_physics` and `bake_ragdoll` accept `organic` independently. Set it to 0 for the earlier response. For free hand arcs use a track with `every=1`. Explicit bend directions override the automatic elbow. Use `active=true` to enable ragdoll muscle control. The floor and mesh corrections also apply to passive falls. Reload the local MCP client after updating the adapter.

## Body physics and IK

[Compare the source, physics and two-hand reach on three characters](docs/Body-IK.mp4)

Open **Pose → Body IK** and choose a duration in frames from the playhead. Each bake creates an additive layer. Hide it in **Layers**, undo it, or save the project and export its solved motion as FBX. New bakes include visible layers, so hide a previous take before trying a replacement.

- **Bake physics** adds an initial impulse in cm/s, gravity, stance-dependent hip balance and a damped pelvis spring with spine tilt. Higher Hz gives a quicker response. Damping near 1 reduces bounce. Max cm caps pelvis travel. This is a motion correction for an animated skeleton, with foot constraints. Use Ragdoll below for a fall.
- **Bake reach** holds the selected hand or foot at an XYZ offset from its position at the start. Y is up. Enable **Hold hand angle** to retain the original orientation. The spine leans and the hips shift to help the limb reach. Long reaches use up to 17 frames for the transition on either side, leaving the specified target frames unchanged.
- **Keep feet** preserves sampled ankle trajectories. Use explicit foot locks for fixed contacts. Locks take priority during Body IK. Release a lock before directly targeting that foot. The physics floor uses ankle height in the rest pose. Check the reported residuals and inspect the rendered soles, especially on slopes.

For arm reaches, the clavicle turns as the hand approaches full extension. The solver reserves a little elbow bend and carries its direction across frames. Provide a pole to override the automatic bend direction.

The solver expects centimetres, a pelvis, spine_01, foot_l, foot_r and two-link limb chains. Use hand_l and hand_r for arms. For simultaneous targets, call the MCP tools with actor-space coordinates from inspect_rig. Example requests for an assistant:

> On the current actor, use bake_body_physics from frame 6 to 60 with impulse [125, -175, 0], hz 3 and damping 0.72. Show me the result and report foot_error_cm.

> Read both wrist positions at frame 32. Use solve_body_ik to reach five centimetres farther along Z with both hands together. Keep the feet in place and report errors_cm for each target.

After MCP setup, run `.\.venv\Scripts\python.exe demo_body.py` to test the body tools and a fall onto a bench in an isolated editor using Nova. It checks undo, redo, reload and FBX export.

## Ragdolls and collisions

[Watch three falls and three punches with slow-motion replays](docs/Ragdoll.mp4)

Select the character that will fall. Open **Pose → Ragdoll** and move the playhead to the release frame. Use **Manual** for a push to the chest. Try an impulse of [9, 0, -44] N·s and velocity [0, 6, -74] cm/s. Click **Bake to clip end**, rewind and play. Hide the layer to recover the original animation and foot locks.

- Add static boxes with center and full size in centimetres, relative to their owner at scene placement. Y points up. All actors share them. The floor is at Y = 0. For a bench try center [0, 18, -135] and size [142, 36, 132]. Re-bake after changing obstacles.
- For a punch, select another actor as the source, choose a fist, and start before contact. A swept sphere following the wrist and forearm detects the first approaching hit on the head or torso. Gain scales the estimated impulse. A miss produces no layer. The striker follows its existing animation. Only the receiver is simulated.
- MuJoCo runs at 1,440 Hz and receives muscle commands at 360 Hz. Stride stores 30 fps poses of the articulated body on a new layer. The 20 segments use simplified shapes, joint limits, friction and self-contact. Sleeves, hair and other mesh details can cross surfaces. Boxes stand in for scenery. Use Active and Get up to try to recover balance and return to standing. A recovery can lengthen the clip. This assisted controller uses external balance and lift forces. Arbitrary collision meshes are unsupported.
- Use a humanoid with Stride bone names, including pelvis, spine_01 through spine_03, neck_01, head and both arm and leg chains through hands, feet and ball joints. Keep `deps/physics/mujoco/mujoco.dll` in place to calculate new takes. Playback and FBX export use baked keys. Environment geometry and simulation settings do not travel with the FBX.

Try these prompts after connecting MCP.

> On the selected character call set_environment with one box centered at [0,18,-135] of size [142,36,132]. Call bake_ragdoll from frame 12 through the clip end with impulse [9,0,-44] and velocity [0,6,-74]. Report box_frame and peak_overlap_cm.

> With the receiver selected, use bake_ragdoll with attacker Noah, hand hand_r and gain 1. Start at frame 10 and end at the clip end. Seek to contact_frame and save the project.

Reported frames are zero-based, with -1 for no contact. ground_frame can be a foot contact. peak_overlap_cm measures overlap of physics shapes with the ground or boxes.

## From mesh to motion

**Already rigged?** Open a trusted FBX. Stride can read its first animation stack at 30 fps. Save an editable `.stride` project before exporting the selected actor's animation to FBX. Keep the source mesh with the project.

**Starting with a mesh?** Install [Blender](https://www.blender.org/download/) separately. Tested with Blender 5.3. Put the full path to `blender.exe` on the first line of `blender.path` beside Stride.exe, without quotes. If Blender is on PATH, use

```powershell
(Get-Command blender.exe).Source | Set-Content -Encoding utf8 blender.path
```

Click **Auto-rig** and choose [Nova.fbx](Nova.fbx) or an unrigged FBX, GLB or OBJ humanoid in an upright T-pose. Nova uses rigid parts. Soft characters use up to four weights per vertex. Check the shoulders, fingers and knees in motion.

<details>
<summary><strong>See the cloth solver before and after on three characters</strong></summary>

![Side-by-side armhole tests on Lea, Ava and Noah](docs/Cloth.png)

Auto-rig can separate named garment materials and detect overlapping disconnected panels on clothing meshes. A welded single-material surface without a clear boundary stays intact. The preview approximates cloth contacts. Inspect tight folds manually.

</details>

The [character guide](docs/Characters.md) covers facial shape keys, clothing names, collision tests and fixed cameras. Facial controls require compatible shapes. Preview cloth and mesh corrections are not baked into animation-only FBX exports.

## Connect an AI assistant

Use a trusted client that can launch a **local stdio MCP server**. The client supplies the AI model. The adapter runs beside Stride and communicates with it through the local `.bridge-player` folder. Tools can modify the active project and write files. Save first and keep one editor instance running per installation.

### 1. Install the adapter

Use Python 3.11 or newer. Install [FFmpeg](https://ffmpeg.org/download.html) on PATH for MP4 previews. Auto-rig also requires Blender.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe mcp_config.py
```

### 2. Register Stride

The last command prints JSON with absolute paths for your installation. Merge its **stride** entry into your client's existing **mcpServers** object. Keep other servers intact. See [mcp.example.json](mcp.example.json) for the layout.

For clients using TOML tables such as Codex, generate the equivalent snippet and add it once to the client's MCP configuration.

```powershell
.\.venv\Scripts\python.exe mcp_config.py --toml
```

Launch Stride, open **examples/Wave.stride**, then reload your MCP client. The client starts the Python adapter. To verify the connection, ask

> Use Stride's inspect_rig to list the active character and timeline length. Show me frame 21 with view_pose. Do not edit the project.

### 3. Direct a motion

> Inspect the left hand and forearm keys. Make the wave smaller while keeping the hand above the head. Show me a front and side preview, then save a new project called SmallWave.

| Workflow | Example tools |
| --- | --- |
| Import and inspect | `auto_rig`, `load_rig`, `inspect_rig` |
| Direct in words | `act`, `strike_pose`, `set_goals`, `describe_motion`, `critique_motion` |
| Ready motions | `find_motion`, `play_motion`, `hand_motion`, `create_motion`, `motion_match`, `steer_motion` |
| Existing animation | `humanize_motion` |
| Body dynamics and coordinated reach | `bake_body_physics`, `solve_body_ik` |
| Falls and scenery | `set_environment`, `bake_ragdoll` |
| Pose and animate | `set_keys`, `solve_ik_track`, `lock_foot`, `edit_curve` |
| Direct a character | `face_key`, `garment_settings`, `set_layer` |
| Read movement | `observe_motion`, `live_motion` |
| Plan and correct | `animate_gesture`, `repair_footwork`, `separate_bodies`, `resolve_self_collisions` |
| Check and deliver | `view_motion`, `check_motion`, `save_project`, `export_fbx`, `render_preview` |

### Reproduce the demo without an AI account

After configuring Blender and FFmpeg, run the following command. The script starts a separate hidden editor, rigs Nova, sends 28 authored keys over MCP, checks the raised hand and writes an FBX and MP4 to `exports/wave_demo/exports/`.

```powershell
.\.venv\Scripts\python.exe demo_mcp.py
```

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Missing or unreadable .bin file | Keep `motions.bin`, `sports.bin` and `hands.bin` beside Stride.exe. |
| Compiler missing | Run `gcc --version` and `g++ --version` or check the local w64devkit folder. |
| MCP timeout | Open Stride.exe from the same directory as the configured stride_mcp.py. Restart the client after moving the folder. |
| No MP4 preview | Run `ffmpeg -version` from the client environment. Restart the host after PATH changes. |
| Auto-rig fails | Check blender.path, mesh orientation and the absence of an existing armature. |

## Development

The source includes the raylib MinGW library, ufbx, MuJoCo and nlohmann/json. Run the core checks after building. Exit code 0 indicates success.

```powershell
$p = Start-Process .\Stride.exe -ArgumentList '--test' -Wait -PassThru
$p.ExitCode
```

`sports.bin` weighs 38 MB. GitHub refuses it when files are dropped on the web page (25 MB at most). Push it with Git or GitHub Desktop.

For bug reports, include the Windows version, reproduction steps and a small redistributable example. Remove personal file paths from projects before sharing.

## UEFN compatibility

Player retargeting requires your own compatible profile and setup. A generic auto-rig does not create a Fortnite player skeleton. The repository excludes Epic assets, profiles and private islands.

## License

Stride Studio source code is available under the [MIT License](LICENSE). See [third-party notices](THIRD_PARTY.md) for bundled dependencies and [CREDITS.md](CREDITS.md) for the authors of the motions. The motion libraries keep their own licenses. The full guide is available [in French](GUIDE.md).
