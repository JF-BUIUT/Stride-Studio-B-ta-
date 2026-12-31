// Generated from CMU Graphics Lab trials by research/profiles.py. See research/README.md.
#pragma once
namespace motiondata {
struct Curve {const char* trial;float frames,along[17],up[17];};
inline constexpr Curve jab={"13_17",6.0f,{0.00000f,0.00627f,0.01474f,0.03592f,0.07287f,0.12224f,0.18755f,0.26937f,0.36390f,0.47108f,0.58654f,0.70834f,0.83110f,0.93625f,1.01046f,1.02530f,1.00000f},{0.00000f,-0.03145f,-0.06421f,-0.09192f,-0.11452f,-0.13819f,-0.15520f,-0.15923f,-0.15692f,-0.14845f,-0.13661f,-0.12069f,-0.10062f,-0.07081f,-0.03221f,-0.01155f,-0.00000f}};
inline constexpr Curve strike={"02_05",19.5f,{0.00000f,0.00506f,0.02193f,0.04964f,0.09328f,0.15151f,0.22437f,0.31032f,0.40756f,0.51891f,0.62602f,0.73042f,0.82909f,0.90533f,0.95664f,0.98808f,1.00000f},{0.00000f,-0.00332f,-0.00115f,-0.00398f,-0.00552f,-0.00597f,-0.00635f,-0.00823f,-0.00477f,-0.00686f,-0.00394f,-0.00350f,0.00198f,0.00612f,0.00725f,0.00414f,0.00000f}};
inline constexpr Curve lift={"02_06",33.5f,{0.00000f,0.00997f,0.04460f,0.09457f,0.15990f,0.23350f,0.31802f,0.40462f,0.49330f,0.58093f,0.66545f,0.74540f,0.81839f,0.87979f,0.92961f,0.96887f,1.00000f},{0.00000f,-0.00943f,-0.01787f,-0.02451f,-0.03152f,-0.03995f,-0.05127f,-0.06344f,-0.07599f,-0.08542f,-0.08690f,-0.08408f,-0.07509f,-0.06027f,-0.04196f,-0.02173f,-0.00000f}};
struct Cycle {const char* trial;float cadence,peak;};
inline constexpr Cycle walking={"02_01",109.091f,72.876f};
inline constexpr Cycle brisk={"02_02",124.138f,73.857f};
inline constexpr Cycle jogging={"02_03",156.522f,109.565f};
inline constexpr float jumpExcursion=0.8791f; // 02_04, leg lengths
}
