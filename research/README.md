# How Stride measures a move

## Sources and scope

The data used in this project was obtained from [CMU Graphics Lab Motion Capture Database](https://mocap.cs.cmu.edu/). The database was created with funding from NSF EIA-0196217. The [BVH conversions](https://github.com/una-dinosauria/cmu-mocap/tree/master/data) are credited to Bruce Hahne / cgspeed. Stride includes a small table of computed features. Download the original files separately to reproduce the measurements.

| Trial | Feature used |
|---|---|
| 02_01, 02_02 | Two walking takes. Median cadence near 109 and 124 steps per minute |
| 02_03 | Running take near 157 steps per minute |
| 02_04 | Jump and balance. Pelvis height excursion around 0.88 leg lengths |
| 02_05 | Right wrist strike, samples 265 through 343 |
| 02_06 | Right wrist lifting phase of a scoop, samples 141 through 275 |
| 13_17 | Left wrist punching phase, samples 341 through 365 |

The 120 Hz files contain a calibration pose. Drop it before measuring velocity. Frame zero in this table is the first remaining sample. Seven trials yield 10,226 motion samples. Samples come from two subjects. These examples do not define normal anatomy or athletic ability.

To reproduce the table, put the seven named BVH files in a folder and run `python research/profiles.py FOLDER motiondata.hpp` from the repository root. Only the Python standard library is needed. The parser targets this conversion's channel layout and sampling rate.

## Geometry

1. Compose each joint's rotation channels in file order. Rotate its offset by its parent's global orientation and add the parent's position. Compute knee flexion from the angle between the hip-to-knee and knee-to-ankle vectors. Zero represents a straight limb.
2. For each recorded reach, project wrist displacement on the start-to-end direction and the perpendicular component of up. Divide both by travel distance. Resample to 17 pairs. Stride remaps these dimensionless profiles to a requested wrist goal, limits overshoot and solves the shoulder, spine and hips against the original foot targets. This transfers rhythm and curvature. It does not replay the source character.
3. For an unconstrained reach, use the rest-to-rest minimum-jerk time law `10u³ − 15u⁴ + 6u⁵` for normalized time u. The first two derivatives vanish at both ends. See [Flash and Hogan, 1985](https://graphics.cs.cmu.edu/nsp/course/15-464/Fall05/papers/flashHogan.pdf). The secondary arc, elbow and balance controls are Stride heuristics. The full body is not a minimum-jerk optimum.
4. For alternating knee peaks, compare the observed cadence and flexion against the three example cycles. At 30 fps the estimated cadence is 3600 divided by the number of frames between peaks of the same leg. A nearest example is a rough comparison, not a classifier. A single high knee, a jump or a partial cycle may have no useful match.

## Contacts and validation

The [gait simulation video from PLOS Computational Biology](https://doi.org/10.1371/journal.pcbi.1006993.s008) shows different heel and forefoot strategies. Around 84–86 seconds a heel rises while toes remain in contact. The [two](https://commons.wikimedia.org/wiki/File:Skeleton_walk02.gif) [skeleton animations](https://commons.wikimedia.org/wiki/File:Skeleton_walk04.gif) by Nevit provide contrasting viewpoints. The [knee motion device video](https://commons.wikimedia.org/wiki/File:Continuous_Passive_Motion_device_for_the_knee_in_action_A.webm) shows controlled flexion. It is not a gait reference. These videos guided inspection only. No video frames are embedded in Stride.

Stride tracks heel, ball and toe separately. Among sites near the floor on consecutive frames, it takes the smallest horizontal displacement after subtracting floor travel. For upright poses it accumulates increments over 0.08 cm per frame, scaled by leg length relative to 87 cm. Contact height is 1.5 cm at that scale. The total sums both feet and the maximum covers one uninterrupted episode. These estimates differ from check_motion, which uses its own reporting thresholds. The reported jolt is an unscaled third difference of position in cm per frame cubed.

The repair pass targets long sliding steps when the other foot has support. A quartic lift `16u²(1−u)²` preserves height and vertical velocity at the ends. IK keeps the horizontal goal and foot orientation. The candidate must reduce the measured total by over 0.5 cm, avoid increasing airborne frame count and limit extra floor depth to 0.1 cm. Foot geometry, surface constraints and out-of-plane twisting can still cause visual artifacts. Use visual review for clothing, intentional contacts and pose quality. Tests are animation measurements only.

