# Motion matching in Stride

Keep motions.bin beside Stride.exe. Restart Stride and reconnect your MCP client after an update. Select a humanoid with Stride bone names and toe joints. The character faces local +Z, distances are centimetres and the timeline runs at 30 Hz.

1. Call motion_library with details set to true to see available takes and frame counts.
2. Call motion_match with {"action":"walk","start":0,"end":60,"speed_cm_s":130}. Check motion.floor_depth_cm, motion.max_slide_cm, motion.air_frames and segments. The default preview rolls back the edit.
3. Repeat with preview set to false and revision copied from the preview. Use in_place=false to move forward. Hide the Motion Match layer or undo once to recover the input.
4. For a strike try {"action":"boxing","side":"right","impact":20,"start":0,"end":50}. A kick uses action "kick". Impact is the requested frame of forward extension. Check the actual wrist or ankle path with sample_motion. There is no opponent contact constraint. Set the fingers separately with hand_pose.

The engine scores limb positions, velocities and future displacement every eight frames, penalizes discontinuities and blends transitions over five frames. It fits normalized limbs using IK and corrects stance drift with a bounded offset. Combat uses a local time warp. Segment indices describe the search before this warp. The layer can override pinned limbs. The engine bakes an interval of 8 to 900 frames per call. motion_match itself does not steer a character, see Steering and fights. Only straight gait and four action categories are included. Speed targets are soft. Check support on your character, especially for fast running, kicks and unusual proportions.

## Steering and fights

steer.hpp searches poses every six frames while a character is being driven: from the keyboard (F9) or from a list of moves and blows (steer_motion). Fights use the boxing and kick captures, mirrored too. Walks and runs use the loops of Animations/Marche and Course, stored in gaits.hpp: strides stretch or shorten to the speed asked for. Transitions fade as offsets, planted feet are locked in the scene and the hips turn over them by 40 degrees at most: beyond, the body waits for the next step. A runner who turns back comes round on the walking loop. A blow is a captured strike shifted so that it lands on the asked frame; the limb stops on the volumes of the other body. Editing the Marche or Course clip does not change gaits.hpp. Two kicks only are available.

## Data

The data used in this project was obtained from the [CMU Graphics Lab Motion Capture Database](https://mocap.cs.cmu.edu/). The database was created with funding from NSF EIA-0196217. The [BVH conversions](https://github.com/una-dinosauria/cmu-mocap/tree/master/data) are credited to Bruce Hahne / cgspeed. The MIT license applies to Stride code. Motion data retains its original terms.

The supplied SMM1 file contains 20,331 derived pose samples from 123 takes across 29 subject IDs. To rebuild with Python, place cmu-mocap-index-text.txt and the BVH files identified in library.json in one directory and run `python research/build_library.py path/to/directory` from the repository root. The builder reads 120 Hz captures, skips the calibration sample and evaluates every fourth frame. The binary stores a little-endian clip count after SMM1, then per clip a five-byte ID, one category byte, a uint32 frame count and 36 float32 features per sample. See build_library.py for field order.
