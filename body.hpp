// Bake against the unmodified input motion, at the same 30 Hz used by FBX.
// Solver positions are in actor-local world centimetres, Y up.
namespace body {
struct Aim{V point;optional<V> pole;};
struct Request{
 int start,end;bool dynamic=false,feet=true,holdHands=false;
 float strength=1,hz=3,damping=.72f,limit=22;
 V impulse{};map<int,Aim> targets;
 float organic=.8f;bool polish=false,preserve=false,details=true;
 string partner;
 // Optional moving wrist, sampled once per frame in actor coordinates.
 vector<V> path;
 vector<float> effort;
 string gesture;
 V point(int i,int t) const{return path.empty()?targets.at(i).point:path.at(t-start);}
};
V bounded(V v,float radius){
 float size=Vector3Length(v);
 return size>radius?v*(radius/size):v;
}
#include "organic.hpp"
struct LimbGoal{
 int tip;V point,pole;Q rotation;bool pin,leg;
};
struct Spring{
 V shift{},velocity{},previous{},speed{};
 V step(V hip,V load,const Request& q,int t){
    // Relative dynamics in the moving reference frame of the authored hips.
    // Impulse is an initial change in velocity, not a per-frame force.
    if(t==q.start){previous=hip;velocity=q.impulse;}
    V travel=(hip-previous)*30.f;
    if(t>q.start+1)velocity=velocity-bounded(travel-speed,180);
    speed=travel;previous=hip;
    float w=2*PI*q.hz;
    for(int k=0;k<8;k++){
       constexpr float dt=1.f/240;
       V acceleration=(load-shift)*(w*w)-velocity*(2*q.damping*w)+V{0,-981,0};
       velocity=velocity+acceleration*dt;
       shift=bounded(shift+velocity*dt,q.limit);
    }
    return shift*q.strength;
 }
};
J bakeMotion(const Request& q){
 validTime(q.start);validTime(q.end);
 if(q.end<q.start||(!q.dynamic&&!q.polish&&q.targets.empty()))fail("Choose a frame range and at least one IK target");
 auto check=[](float f,float lo,float hi){if(!isfinite(f)||f<lo||f>hi)fail("Invalid body solver setting");};
 check(q.organic,0,1);check(q.limit,0,60);check(q.hz,1,8);check(q.damping,.15f,2);check(q.strength,0,1);
 check(Vector3Length(q.impulse),0,1000);
 int hip=findBone("pelvis"),spine=findBone("spine_01");
 auto index=boneIndex();
 set<int> legs={findBone("foot_l"),findBone("foot_r")};
 auto arm=[&](int i){return bones[i].name=="hand_l"||bones[i].name=="hand_r";};
 for(auto& [i,a]:q.targets){
    if(!legs.count(i)&&!arm(i))fail("Choose hand_l, hand_r, foot_l or foot_r");
    if(a.pole&&Vector3Length(*a.pole)<.0001f)fail("Zero IK pole");
 }
 auto parentOf=[](int parent,int child){
    for(int j=child;j>=0;j=bones[j].parent)if(j==parent)return true;
    return false;
 };
 if(!parentOf(hip,spine))fail("Expected a humanoid pelvis and spine");
 update(0,true);
 map<int,float> floor;
 for(int i:legs)floor[i]=worldPos(i).y;
 OrganicPlan plan;plan.prepare(q);
 auto name=freeName(!q.gesture.empty()?q.gesture:q.polish?"Organic":q.dynamic?"Body physics":"Body IK",layers);
 // Keep exact contact frames. A high shelf costs more preparation and
 // release time than a few centimetres of wrist adjustment.
 auto fade=[&](int t,int space){
    if(q.dynamic||q.polish||!q.organic||!space)return 5;
    update(t);float travel=0;
    for(auto& [tip,g]:q.targets)
       travel=max(travel,Vector3Distance(worldPos(tip),q.point(tip,t)));
    int extra=int(roundf(clamp((travel/plan.size-14.f)*.14f,0.f,12.f)*q.organic));
    return min(space,5+extra);
 };
 putLayer({name,q.start,q.end,q.dynamic?0:fade(q.start,q.start),fade(q.end,last-q.end)});
 auto& layer=layers[active];
 Spring spring;
 map<int,V> previousPole;
 float peak=0,maxError=0,footError=0;
 J residual=J::object();
 for(int t=q.start;t<=q.end;t++){
    // Never sample the keys produced by the previous integration step.
    layer.on=false;update(t);
    V home=worldPos(hip),support{};float sum=0;
    vector<LimbGoal> goals;
    for(int i=0;i<len(bones);i++){
       bool leg=legs.count(i);
       auto pin=activePin(i,t);
       auto it=q.targets.find(i);
       if(pin&&it!=q.targets.end())fail("Release the target lock before moving it");
       if(!pin&&it==q.targets.end()&&!(leg&&q.feet)&&!(arm(i)&&q.preserve))continue;
       auto [a,b,c]=chain(i);
       if(!parentOf(hip,a)||shorter(i)<.001f)fail("Incompatible limb chain");
       V p=pin?pin->at(t):worldPos(i);
       V pole=pin?pin->bend:bendOf(i);
       if(it!=q.targets.end()){
          p=q.point(i,t);
          if(it->second.pole)pole=*it->second.pole;
       }else if(leg&&!pin&&q.dynamic){
          p.y=max(p.y,floor[i]);
       }
       if(leg){
          float weight=pin?1.f:clamp(1-(p.y-floor[i])/9.f,0.f,1.f);
          support=support+p*weight;sum+=weight;
       }
       goals.push_back({i,p,pole,pin?pin->rotation:bones[i].orientation,pin!=nullptr,leg});
    }
    V shift{},tilt{};
    set<int> changed={hip,spine};
    if(q.dynamic){
       // Approximate upper-body mass and bias the hips toward the stance.
       V center=home*.5f;float mass=.5f;
       for(auto [bone,w]:{pair{"spine_03",.25f},{"head",.15f},{"hand_l",.05f},{"hand_r",.05f}}){
          if(index.count(bone)){center=center+worldPos(index[bone])*w;mass+=w;}
       }
       V load=sum>0?(support*(1/sum)-center*(1/mass))*.32f:V{};
       load.y=0;load=bounded(load,6);
       shift=spring.step(home,load,q,t);
       tilt=bounded(V{shift.z,0,-shift.x}*.9f,12);
    }else if(!q.polish){
       // Lean toward the unreachable part of a hand request before shifting
       // the hips. Opposing requests share a bounded spine correction.
       V pull{};int count=0;
       for(auto& g:goals)if(arm(g.tip)&&!g.pin){
          auto [a,b,c]=chain(g.tip);V d=g.point-worldPos(a);
          float r=.95f*(Vector3Distance(worldPos(a),worldPos(b))+Vector3Distance(worldPos(b),worldPos(c)));
          pull=pull+d-bounded(d,r);count++;
       }
       if(count)tilt=bounded(V{pull.z,0,-pull.x}*(.85f/count),15);
    }
    plan.apply(q,t,shift,changed);
    if(!q.effort.empty()){
       float side=q.targets.count(index.at("hand_r"))?1.f:-1.f;
       float drive=q.effort[t-q.start]*q.organic;
       float twist=(q.gesture=="Jab"?16.f:q.gesture=="Strike"?24.f:6.f)*side*drive;
       setWorld(spine,mul(turn({0,1,0},twist),bones[spine].orientation));forward();
    }
    if(Vector3Length(tilt)>.0001f){
       setWorld(spine,mul(turn(unit(tilt),Vector3Length(tilt)),bones[spine].orientation));forward();
    }
    // A long reach starts at the collarbone. Protract the shoulder before
    // borrowing travel from the hips, with a smooth onset near full reach.
    if(!q.dynamic)for(auto& g:goals)if(arm(g.tip)&&q.targets.count(g.tip)&&!g.pin){
       auto [a,b,c]=chain(g.tip);int collar=bones[a].parent;
       if(collar<0||bones[collar].name.rfind("clavicle_",0)!=0)continue;
       V reach=g.point-worldPos(a),lever=worldPos(a)-worldPos(collar);
       float length=Vector3Distance(worldPos(a),worldPos(b))+Vector3Distance(worldPos(b),worldPos(c));
       float u=clamp((Vector3Length(reach)/length-.74f)/.32f,0.f,1.f);
       V axis=Vector3CrossProduct(unit(lever),unit(reach));
       float angle=14.f*u*u*(3-2*u)*Vector3Length(axis);
       if(angle>.001f){
          setWorld(collar,mul(turn(unit(axis),angle),bones[collar].orientation));
          forward();
       }
       changed.insert(collar);
    }
    // Project the pelvis into the intersection of limb reach shells.
    // Foot contacts and explicit pins have priority over a distant hand.
    for(int pass=0;pass<14;pass++)for(int priority=0;priority<=2;priority++)for(auto& g:goals){
       if(priority!=(g.pin?2:g.leg?1:0))continue;
       auto [a,b,c]=chain(g.tip);
       float u=Vector3Distance(worldPos(a),worldPos(b)),v=Vector3Distance(worldPos(b),worldPos(c));
       V d=g.point-worldPos(a)-shift;float l=Vector3Length(d);
       if(l<1e-5f){d=unit(worldPos(b)-worldPos(a));l=0;}
       // Reserve a little elbow flexion so arms do not snap straight on the approach.
       float reach=u+v;
       if(!g.leg&&!g.pin&&q.targets.count(g.tip))reach-=.075f*min(u,v);
       float error=l-clamp(l,abs(u-v),reach);
       shift=bounded(shift+unit(d)*error,q.limit);
    }
    // On an existing clip the input pose is a known feasible solution.
    // If long opposing reaches cannot coexist with the new torso turn,
    // reduce just that turn and the hip displacement before solving limbs.
    if(q.polish){
       vector<pair<int,Q>> turns;
       for(int i:changed)if(bones[i].name.rfind("spine_",0)==0)
          turns.push_back({i,bones[i].local.rotation});
       auto fits=[&](float w){
          for(auto [i,r]:turns)bones[i].local.rotation=ufbx_quat_slerp(pose(bones[i],t).rotation,r,w);
          forward();
          for(auto& g:goals){
             auto [a,b,c]=chain(g.tip);
             float u=Vector3Distance(worldPos(a),worldPos(b)),v=Vector3Distance(worldPos(b),worldPos(c));
             float d=Vector3Distance(worldPos(a)+shift*w,g.point);
             if(d>u+v+.001f||d<abs(u-v)-.001f)return false;
          }
          return true;
       };
       if(!fits(1)){
          float lo=0,hi=1;
          for(int k=0;k<10;k++){float m=(lo+hi)/2;if(fits(m))lo=m;else hi=m;}
          fits(lo);shift=shift*lo;
       }
    }
    setPoint(hip,home+shift);forward();
    peak=max(peak,Vector3Length(shift));
    for(auto& g:goals){
       if(!g.pin){
          for(int k:chain(g.tip)){
             if(holder(k,t)>=0||!changed.insert(k).second)fail("Overlapping IK chains");
          }
       }
       if(!g.pin&&arm(g.tip)&&q.targets.count(g.tip)&&!q.targets.at(g.tip).pole){
          int shoulder=chain(g.tip)[0];
          V aim=unit(g.point-worldPos(shoulder));
          V anatomical=rotateV(bones[hip].orientation,rotateV(invQ(restQ(hip)),V{bones[g.tip].name=="hand_l"?.5f:-.5f,-1,-.38f}));
          V pole=perpendicularTo(anatomical,aim);
          if(Vector3Length(pole)<.05f)pole=perpendicularTo(g.pole,aim);
          if(previousPole.count(g.tip)){
             V prior=perpendicularTo(previousPole[g.tip],aim);
             if(Vector3Length(prior)>.1f)pole=Vector3Lerp(unit(prior),unit(pole),.32f);
          }
          if(Vector3Length(pole)>.001f)g.pole=unit(pole);
          previousPole[g.tip]=g.pole;
       }
       Q local=bones[g.tip].local.rotation;
       solve(g.tip,g.point,g.pole,g.rotation,arm(g.tip)&&!g.pin);
       if(arm(g.tip)&&!g.pin&&q.targets.count(g.tip)&&!q.holdHands){
          bones[g.tip].local.rotation=local;
          forward();
       }
    }
    layer.on=true;
    for(int i:changed)poseKey(bones[i],t,shownPose(i,sample(bones[i],t)));
    update(t);
    for(auto& g:goals){
       float e=Vector3Distance(worldPos(g.tip),g.point);
       if(!isfinite(e))fail("Non-finite IK result");
       if(g.leg)footError=max(footError,e);
       maxError=max(maxError,e);
       auto& r=residual[bones[g.tip].name];if(r.is_null()||r.get<float>()<e)r=e;
    }
 }
 frame=q.start;update(frame);
 return {{"layer",name},{"organic",q.organic},{"fade_in",layer.in},{"fade_out",layer.out},
         {"frames",q.end-q.start+1},{"max_shift_cm",peak},{"max_error_cm",maxError},
         {"foot_error_cm",footError},{"errors_cm",residual}};
}
}
