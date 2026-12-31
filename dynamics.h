#pragma once
#include <string>
#include <vector>
#include <array>
#include <functional>
namespace dynamics{
// Keep the neural controller at 360 Hz. Resolve each command over smaller
// contact intervals without multiplying either the force or its duration.
inline constexpr int slices=4, ticks=12, hz=30*ticks*slices;
using Three=std::array<double,3>;
using Four=std::array<double,4>; // w x y z
struct Sample{Three p;Four q;};
struct Result{
 std::vector<std::vector<Sample>> poses;
 int ground=-1,obstacle=-1;
 double worst=0,headHit=0; // Deepest overlap in cm, hardest head contact in newtons.
};
// One muscle: turn a body relative to its parent toward a target, with a bounded torque.
struct Motor{Four target{1,0,0,0};Three velocity{};double stiffness=0,damping=0,limit=0;};
// What a controller reads and answers at every step of an active ragdoll.
struct Step{
 double time;std::vector<Sample> bodies;std::vector<char> touching;Three com,velocity;double mass;
 std::vector<Motor> motors;
 double tilt=0,tiltDamping=0,tiltLimit=0;Four upright{1,0,0,0}; // Balance torque toward this pelvis orientation.
 Three push{}; // Balance force on the pelvis, newtons.
 std::vector<Three> blows; // Extra force on each body, newtons.
 std::vector<char> solid;  // Which movers are obstacles right now.
 bool done=false;
};
// A limb of another character: a capsule along its own Z that follows the animation, one pose per frame.
struct Mover{double radius,half;std::vector<Sample> path;};
using Controller=std::function<void(Step&)>;
Result simulate(const std::string& xml,int frames,int count,int hit,std::array<float,3> speed,std::array<float,3> impulse,const std::vector<std::array<float,3>>& spin,int head=-1,const Controller& control={},const std::vector<Mover>& movers={},bool muscles=true);
}
