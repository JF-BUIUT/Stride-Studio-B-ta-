#include "dynamics.h"
#include "balance.hpp"
#include <sstream>
namespace rag {
struct Part{
 int bone;V at;Q rotation;V axis{};
};
struct Options{
 int start,end;string bone="spine_03",attacker="",hand="hand_r";
 V kick{},speed{};float gain=1;
 bool active=false,rise=true,correctContact=true,react=true,probe=false;float balance=1,organic=.8f; int guard=-1,calm=-1,held=-1; // Active: muscles, steps, protective arms and get-ups.
};
string v3(V p){return to_string(p.x*.01)+" "+to_string(p.y*.01)+" "+to_string(p.z*.01);}
struct Shape{int part,bone;V a,b;float r;}; // Ends in the axes of the bone, display cm.
struct Model{
 ostringstream xml;
 vector<Part> parts;vector<Shape> shapes; // The same volumes, for contacts between characters.
 V origin{};
 float scale;
 bool active=false;map<string,vector<V>> soles; // Points under each foot at release, for flat contact.
 map<int,vector<V>> pads;
 vector<pair<int,array<V,2>>> skin;vector<float> thick; // This body as the others feel it: part, ends at release, radius.
 vector<vector<Shape>> guests; // Capsules of the other characters, moved by their animation.
 V p(string name){return bones[findBone(name)].pos;}
 // A rig without collarbones gets stiff ones that no bone shows.
 static bool collarless(const string& k){for(auto& b:bones)if(b.name=="clavicle"+k)return false;return true;}
 void open(string name,string joint){
    const bool missing=name.rfind("clavicle",0)==0&&collarless(name.substr(8));
    int i=findBone(missing?"spine_03":name);V a=missing?Vector3Lerp(origin,p("upperarm"+name.substr(8)),.3f):bones[i].pos;
    parts.push_back({i,a,bones[i].orientation});
    xml<<"<body name='"<<name<<"' pos='"<<v3(a-origin)<<"'>"<<joint;
    // Skin-fitted back and shoulder pads contact only the environment.
    for(V p:pads[i])xml<<"<geom type='sphere' pos='"<<v3(p-a)<<"' size='.052' mass='0' contype='2' conaffinity='0'/>";
    origin=a;
    for(int i=0;i<len(skin);i++)if(skin[i].first==len(parts)-1){
       auto& e=skin[i].second;const bool ball=Vector3Distance(e[0],e[1])<.1f;
       xml<<"<geom type='"<<(ball?"sphere' pos='":"capsule' fromto='")<<v3(e[0]-a);if(!ball)xml<<" "<<v3(e[1]-a);
       xml<<"' size='"<<thick[i]*.01f<<"' mass='0' contype='4' conaffinity='0'/>";
    }
 }
 void close(V back){xml<<"</body>";origin=back;}
 void shape(V a,V b,float radius){
    const Part& p=parts.back();const Q back=invQ(p.rotation);shapes.push_back({len(parts)-1,p.bone,rotateV(back,a-p.at),rotateV(back,b-p.at),radius*scale});
 }
 void capsule(V a,V b,float radius,float mass){
    shape(a,b,radius);
    xml<<"<geom type='capsule' fromto='"<<v3(a-origin)<<" "<<v3(b-origin)
       <<"' size='"<<radius*scale*.01f<<"' mass='"<<mass<<"'/>";
 }
 void sphere(V a,float radius,float mass){
    shape(a,a,radius);
    xml<<"<geom type='sphere' pos='"<<v3(a-origin)<<"' size='"<<radius*scale*.01f<<"' mass='"<<mass<<"'/>";
 }
 // Muscles hold an active body: joints open further and springs leave. These stops count from the release pose, the human ones are in balance.hpp.
 string ball(int limit,double drag,double spring){
    if(active){limit=limit<20?32:limit<39?90:179;spring=0;}
    return "<joint type='ball' range='0 "+to_string(limit)+"' damping='"+to_string(drag)+"' stiffness='"+to_string(spring)+"'/>";
 }
 string hinge(V axis,float low,float high,float damp){
    return "<joint type='hinge' axis='"+v3(axis*100)+"' range='"+to_string(low)+" "+to_string(high)+"' damping='"+to_string(damp)+"'/>";
 }
 string build(){
    scale=clamp(Vector3Distance(p("pelvis"),p("spine_03"))/46.f,.78f,1.22f);
    xml.precision(13);
    xml<<"<mujoco><compiler angle='degree' autolimits='true'/><option timestep='"<<1./dynamics::hz<<"' gravity='0 -9.81 0' integrator='implicitfast' cone='elliptic' iterations='40'/>"
       <<"<default><geom friction='.82 .015 .003' solref='.006 1' solimp='.94 .99 .001' margin='.002'/><joint armature='.006' solreflimit='.012 1'/></default>"
       <<"<worldbody><geom type='plane' conaffinity='3' solmix='100' solref='.00255 1' size='0 0 .1' quat='.70710678 -.70710678 0 0'/>";
    for(auto& a:cast)for(auto& b:a.solids){
       V c=across(a,cast[who],b.center);
       xml<<"<geom type='box' conaffinity='3' solmix='100' solref='.00255 1' pos='"<<v3(c)<<"' size='"<<v3(b.size*.5f)<<"' euler='0 "<<a.yaw-cast[who].yaw<<" 0'/>";
    }
    open("pelvis","<freejoint/>");
    V home=origin;
    // Segment masses after de Leva 1996, averaged over women and men, for 73.7 kg.
    capsule(Vector3Lerp(home,p("thigh_l"),.64f),Vector3Lerp(home,p("thigh_r"),.64f),10,8.7);
    for(string k:{"_l","_r"}){
       V hip=p("thigh"+k),knee=p("calf"+k),ankle=p("foot"+k),toe=p("ball"+k);
       V up=unit(knee-hip),down=unit(ankle-knee),axis=Vector3CrossProduct(up,down);
       V lateral=unit(p("thigh_l")-p("thigh_r"));
       float bend=acosf(clamp(Vector3DotProduct(up,down),-1.f,1.f))*RAD2DEG;
       if(Vector3Length(axis)<.06f||Vector3DotProduct(axis,lateral)<0)axis=lateral;
       open("thigh"+k,ball(99,2.1,3));
       capsule(Vector3Lerp(hip,knee,.16f),Vector3Lerp(hip,knee,.88f),7.3,10.7);
       open("calf"+k,hinge(unit(axis),-bend-2,max(4.f,142-bend),1.2));parts.back().axis=unit(axis);
       capsule(Vector3Lerp(knee,ankle,.06f),Vector3Lerp(knee,ankle,.91f),5.1,3.35);
       open("foot"+k,ball(38,.55,2));
       V front=unit(toe-ankle);
       if(active)for(V v:soles["foot"+k])xml<<"<geom type='sphere' pos='"<<v3(v-origin)<<"' size='.02' mass='.196' friction='1.1 .02 .003'/>";
       else{
          // Extending a sloped metatarsal past the toe can start a passive
          // fall inside the floor. Round the sole up at a planted toe.
          V heel=ankle-front*3.f,tip=toe+front*2.f;
          if(ankle.y>=4*scale&&toe.y>=0){
             tip.y=max(tip.y,4*scale+.001f);heel.y=max(heel.y,4*scale+.001f);
          }
          capsule(heel,tip,4.0,.98);
       }
       close(knee);close(hip);close(home);
    }
    open("spine_01",ball(19,3.5,12));sphere(origin,10.3,5);
    open("spine_02",ball(19,3.5,12));sphere(origin,11.3,6.4);
    open("spine_03",ball(18,3.3,11));
    V chest=origin;
    capsule(Vector3Lerp(chest,p("upperarm_l"),.44f),Vector3Lerp(chest,p("upperarm_r"),.44f),10.2,9.2);
    open("neck_01",ball(29,.72,3));sphere(origin,5.1,1);
    open("head",ball(34,.68,2));
    V headDir=unit(origin-p("neck_01"));
    V forwardFace=unit(Vector3CrossProduct(unit(p("upperarm_l")-p("upperarm_r")),headDir));
    capsule(origin+headDir*2+forwardFace*1.6f,origin+headDir*9,10.7,4);
    close(p("neck_01"));close(chest);
    for(string k:{"_l","_r"}){
       V shoulder=p("upperarm"+k),elbow=p("lowerarm"+k),wrist=p("hand"+k);
       V a=unit(elbow-shoulder),b=unit(wrist-elbow),axis=Vector3CrossProduct(a,b);
       float bend=acosf(clamp(Vector3DotProduct(a,b),-1.f,1.f))*RAD2DEG;
       if(Vector3Length(axis)<.06f)axis=Vector3CrossProduct(a,V{0,0,1});
       if(Vector3Length(axis)<.01f)axis=Vector3Perpendicular(a);
       open("clavicle"+k,collarless(k)?"<joint type='ball' range='0 2' damping='20'/>":ball(19,2.5,40));capsule(Vector3Lerp(origin,shoulder,.35f),Vector3Lerp(origin,shoulder,.8f),5,1.2);
       V collar=origin;open("upperarm"+k,ball(118,.95,1.1));
       capsule(Vector3Lerp(shoulder,elbow,.07f),Vector3Lerp(shoulder,elbow,.88f),5.3,1.94);
       open("lowerarm"+k,hinge(unit(axis),-bend-2,max(3.f,145-bend),.55));parts.back().axis=unit(axis);
       capsule(elbow,Vector3Lerp(elbow,wrist,.95f),4.15,1.1);
       open("hand"+k,ball(43,.18,.5));capsule(wrist+b*2,wrist+b*10,4.2,.43);
       close(elbow);close(shoulder);close(collar);close(chest);
    }
    xml<<"</body></body></body></body>";
    for(auto& guest:guests)for(auto& g:guest)xml<<"<body mocap='true'><geom type='capsule' size='"<<g.r*.01f<<" "<<max(.0005f,Vector3Distance(g.a,g.b)*.005f)<<"' contype='0' conaffinity='4' solref='.012 1' friction='.6 .01 .001'/></body>";
    xml<<"</worldbody><contact><exclude body1='spine_03' body2='head'/><exclude body1='pelvis' body2='spine_02'/><exclude body1='spine_01' body2='spine_03'/>"; // The jaw rests on the collar; the belly folds.
    for(string k:{"_l","_r"}){xml<<"<exclude body1='spine_03' body2='upperarm"<<k<<"'/>";for(string n:{"neck_01","head","spine_02"})xml<<"<exclude body1='"<<n<<"' body2='clavicle"<<k<<"'/>";}
    xml<<"<exclude body1='clavicle_l' body2='clavicle_r'/></contact></mujoco>";
    return xml.str();
 }
};
#include "contact.hpp"
// Fingers are not simulated: at rest they curl as a loose hand does, and they open to meet the ground.
struct Fingers{
 struct Joint:Finger{float bent;bool idle;};vector<Joint> all;vector<Q> rest;
 Fingers(int start){
    for(auto& f:fingersOf(rest))all.push_back({f,0,!animated(bones[f.bone])});
    update(start);
    for(auto& f:all){const int p=bones[f.bone].parent;const Q q=mul(mul(invQ(mul(bones[p].orientation,invQ(rest[p]))),bones[f.bone].orientation),invQ(rest[f.bone]));f.bent=remainderf(2*atan2f(float(q.x*f.axis.x+q.y*f.axis.y+q.z*f.axis.z),float(q.w))*RAD2DEG,360);}
 }
 // Over the animation's own fingers, as far as reflexes took over; a hand it never poses stays relaxed. They never move as one: the index leads, the little finger ends.
 void pose(const vector<array<float,3>>& hands,int t){
    static const float loose[5][3]={{12,18,8},{19,26,13},{27,34,18},{34,40,22},{6,14,14}},open[5][3]={{3,5,3},{2,4,3},{3,5,4},{5,7,5},{-8,2,0}},fan[]={7,1,-5,-11,12};
    for(auto& f:all){
       auto& now=hands[clamp(t-(f.finger==4?0:f.finger),0,len(hands)-1)];const float spread=now[f.side],in=max(hands[clamp(t,0,len(hands)-1)][2],f.idle?ease(t/12.f):0.f);const Q own=bones[f.bone].local.rotation;
       float calm=loose[f.finger][f.rank];if(f.bent>calm)calm+=(f.bent-calm)*.35f; // A fist loosens, but not at once to an empty hand.
       const float want=calm+(open[f.finger][f.rank]-calm)*spread+1.8f*sinf(t*.055f+f.finger*1.3f+f.side*2)*(1-spread);const int p=bones[f.bone].parent;
       const Q reflex=mul(turn(f.fan,f.rank?0:fan[f.finger]*(.15f+.85f*spread)),turn(f.axis,want));
       setWorld(f.bone,mul(mul(bones[p].orientation,invQ(rest[p])),mul(reflex,rest[f.bone])));
       bones[f.bone].local.rotation=ufbx_quat_slerp(own,bones[f.bone].local.rotation,in);refresh(f.bone); // Ranks in order: a parent is placed first.
    }
 }
};
// First frame at which the attacker's fist or foot arrives on the animation, before anything reacts.
int firstBlow(const Options& q){
 const int home=who,other=findActor(q.attacker);if(other==home)fail("Select a different actor");
 if(q.hand!="any"&&!count(begin(strikers),end(strikers),q.hand))fail("Unknown striking limb");
 const auto mine=shapesOf();const auto own=tracked(mine,q.start,q.end-q.start+1,home);
 for(auto& foe:rivals(q.start,q.end-q.start+1))if(foe.actor==other)for(int f=0;f<len(own)-1;f++)for(int i=0;i<len(foe.shapes);i++){
    if(strikes(foe.names[i],q.hand)<0)continue;
    for(float u:{0.f,.25f,.5f,.75f,1.f})for(int j=0;j<len(mine);j++){
       auto mix=[&](const Span& a,const Span& b){return Span{Vector3Lerp(a[0],b[0],u),Vector3Lerp(a[1],b[1],u)};};
       const Near n=nearest(mix(foe.at[f][i],foe.at[f+1][i]),foe.shapes[i].r,mix(own[f][j],own[f+1][j]),mine[j].r);
       const auto &a=foe.at[f],&b=foe.at[f+1];const V v0=(b[i][0]-a[i][0])*30,v1=(b[i][1]-a[i][1])*30,v=Vector3Length(v0)>Vector3Length(v1)?v0:v1;
       if(n.gap<=0&&Blows::arrives(v,Vector3DotProduct(v-(own[f+1][j][1]-own[f][j][1])*30,unit(n.q-n.p)),n.p,a[0]))return q.start+f;
    }
 }
 fail("No approaching blow in the selected range");
}
J simulated(Options q){
 validTime(q.start);validTime(q.end);
 if(q.end<=q.start||!isfinite(q.gain)||q.gain<0||q.gain>3||Vector3Length(q.speed)>1200||Vector3Length(q.kick)>500)
    fail("Invalid ragdoll interval or impulse");
 if(!q.attacker.empty()){q.start=firstBlow(q);q.kick={};}
 int hip=findBone("pelvis");
 update(max(0,q.start-1));V prev=bones[hip].pos;
 vector<Q> previous;for(auto& b:bones)previous.push_back(b.orientation);
 update(q.start);
 q.speed=q.speed+body::bounded((bones[hip].pos-prev)*30,700);
 Model model;Fighter mind;model.active=q.active;
 // The clip may be too short to stand up again: simulate further and lengthen it by what is needed.
 const bool grow=!q.probe&&q.active&&q.rise&&q.end==last;
 const int frames=grow?max(q.end-q.start+1,min(420,3600-q.start)):q.end-q.start+1;
 if(q.active){
    if(!isfinite(q.balance)||q.balance<0||q.balance>1)fail("balance must be 0..1");
    static const char* names[Parts]={"pelvis","thigh_l","calf_l","foot_l","thigh_r","calf_r","foot_r","spine_01","spine_02","spine_03","neck_01","head","clavicle_l","upperarm_l","lowerarm_l","hand_l","clavicle_r","upperarm_r","lowerarm_r","hand_r"};
    array<int,Parts> at;for(int j=0;j<Parts;j++)at[j]=findBone((j==ClavL||j==ClavR)&&Model::collarless(j==ClavL?"_l":"_r")?"spine_03":names[j]);
    array<Q,Parts> release,rest;for(int j=0;j<Parts;j++)release[j]=bones[at[j]].orientation;
    const V feet[2]={bones[at[FootL]].pos,bones[at[FootR]].pos}; // Scene units, like the model.
    array<V,Parts> released;for(int j=0;j<Parts;j++)released[j]=bones[at[j]].pos;
    update(0,true);
    for(int j=0;j<Parts;j++)rest[j]=bones[at[j]].orientation;
    vector<V> shown,normals;const Skin* skin=scene?&sceneSkin():source==playerProfile?playerSkin():nullptr;if(skin&&!skin->binds.empty())placeSkin(*skin,shown,normals);
    mind.ankle=bones[at[FootL]].pos.y*.01f;
    if(!shown.empty())for(int j:{Hips,Spine1,Spine2,Chest}){
       const V center=bones[at[j]].pos;
       const float span=Vector3Distance(bones[at[ArmL]].pos,bones[at[ArmR]].pos);
       for(float sign:{-1.f,1.f}){
          const float x=span*sign*(j==Chest?.31f:.16f);
          float rear=0;
          for(size_t i=0;i<shown.size();i++){
             const V d=shown[i]-center;
             if(abs(d.x-x)>5||abs(d.y)>8||d.z>=0||d.z< -21)continue;
             int b=skin->slots[skin->binds[skin->verts[i].first].slot].bone;
             if(b==at[j]||b==at[ClavL]||b==at[ClavR])rear=max(rear,-d.z);
          }
          if(rear>8)model.pads[at[j]].push_back(released[j]+rotateV(mul(release[j],invQ(rest[j])),V{x,0,5.2f-rear}));
       }
    }
    // Knees kneel on what they wear: a knee pad or thick trousers keep the bone off the floor.
    if(!shown.empty())for(int j:{CalfL,CalfR}){
       float front=0;for(size_t i=0;i<shown.size();i++){const V d=shown[i]-bones[at[j]].pos;if(abs(d.x)<5&&d.y<4&&d.y>-10&&skin->slots[skin->binds[skin->verts[i].first].slot].bone==at[j])front=max(front,d.z);}
       if(front>5.6f){for(float y:{-1.f,-7.f})model.pads[at[j]].push_back(released[j]+rotateV(mul(release[j],invQ(rest[j])),V{0,y,front-5.2f}));mind.kneecap=max(mind.kneecap,front*.01f);}
    }
    Moment still{bones[at[Hips]].pos*.01f,{bones[at[FootL]].pos*.01f,bones[at[FootR]].pos*.01f},{}};still.pose.fill({0,0,0,1});
    for(int k=0;k<2;k++){
       const int foot=at[k?FootR:FootL],h=at[k?HandR:HandL];const Q now=mul(release[k?FootR:FootL],invQ(rest[k?FootR:FootL]));
       V ball=footPoint(foot,"ball")*factor,heel=footPoint(foot,"heel")*factor,toe=footPoint(foot,"toe")*factor;const V ahead=unit(flat(ball-heel)),side=unit(Vector3CrossProduct({0,1,0},ahead));
       // The foot is as long as its shoe, wherever the skeleton puts the ankle.
       float front=0,back=0;for(size_t i=0;i<shown.size();i++){const int b=skin->slots[skin->binds[skin->verts[i].first].slot].bone;if(b==foot||(b>=0&&bones[b].parent==foot)){const float d=Vector3DotProduct(shown[i]-bones[foot].pos,ahead);front=max(front,d);back=min(back,d);}}
       if(front-back>12){auto along=[&](V v,float d){return v+ahead*(d-Vector3DotProduct(v,ahead));};heel=along(heel,back+2);toe=along(toe,front-2);ball=along(ball,min(Vector3DotProduct(ball,ahead),front-6));}
       for(V v:{heel+side*2,heel-side*2,ball+side*3.5f,ball-side*3.5f,toe})model.soles[names[k?FootR:FootL]].push_back(feet[k]+rotateV(now,v+V{0,2,0}));
       mind.restHand[k]=unit(worldPos(h)-worldPos(h==at[HandL]?at[ForeL]:at[ForeR]));mind.idleHand[k]=!animated(bones[h]);mind.restArm[k]=unit(worldPos(at[k?ForeR:ForeL])-worldPos(at[k?ArmR:ArmL]));
    }
    for(int t=0;t<frames;t++){
       const int f=q.start+t;if(f>last&&!looping){mind.plan.push_back(mind.plan.back());continue;}
       update(looping?f%last:f);Moment m{bones[at[Hips]].pos*.01f,{bones[at[FootL]].pos*.01f,bones[at[FootR]].pos*.01f},{}};
       for(int j=0;j<Parts;j++)m.pose[j]=mul(bones[at[j]].orientation,invQ(rest[j]));
       mind.plan.push_back(m);
    }
    // A looping walk or run gives no place to stand: aim for its average posture on resting legs.
    float travel=0;for(auto& m:mind.plan)for(int k=0;k<2;k++)travel=max(travel,Vector3Distance(m.feet[k],mind.plan[0].feet[k]));
    if(looping&&travel>.12f){
       for(int j=0;j<Parts;j++){Q& q=still.pose[j];if(j>=ThighL&&j<=FootR)continue;q={};for(int t=0;t<min(last,frames);t++){Q p=mind.plan[t].pose[j];const double way=p.x*q.x+p.y*q.y+p.z*q.z+p.w*q.w<0?-1:1;q.x+=p.x*way;q.y+=p.y*way;q.z+=p.z*way;q.w+=p.w*way;}q=ufbx_quat_normalize(q);}
       still.hips.y-=.015f;for(auto& m:mind.plan)m=still;
    }
    for(int j=0;j<Parts;j++)mind.neutral[j]=mul(rest[j],invQ(release[j]));
    mind.organic=organicLevel(q.organic);mind.will=q.balance;mind.rises=q.rise;mind.held=looping?0:(q.held<0?last:q.held)-q.start;
    // The fight is over: back to the stance of the guard frame, from the calm frame on.
    if(q.guard>=0){
       update(q.guard);Moment g{bones[at[Hips]].pos*.01f,{bones[at[FootL]].pos*.01f,bones[at[FootR]].pos*.01f},{}};for(int j=0;j<Parts;j++)g.pose[j]=mul(bones[at[j]].orientation,invQ(rest[j]));
       for(int t=0;t<frames;t++){auto& m=mind.plan[t];const float u=ease((q.start+t-q.calm)/9.f);m.hips=Vector3Lerp(m.hips,g.hips,u);for(int k:{0,1})m.feet[k]=Vector3Lerp(m.feet[k],g.feet[k],u);for(int j=0;j<Parts;j++)m.pose[j]=blend(m.pose[j],g.pose[j],u);}
    }
    for(auto& a:cast)for(auto& b:a.solids)mind.walls.push_back({across(a,cast[who],b.center)*.01f,rotateV(turn({0,1,0},a.yaw-cast[who].yaw),b.size)*.01f});
    for(auto& w:mind.walls)w.size={abs(w.size.x),w.size.y,abs(w.size.z)};
    update(q.start);
 }
 auto foes=rivals(q.start,frames);Blows blows;vector<dynamics::Mover> movers;
 if(!foes.empty()){
    blows.foes=&foes;blows.self=&model;blows.shapes=shapesOf();blows.with=q.hand;blows.gain=q.gain;if(!q.attacker.empty())blows.attacker=findActor(q.attacker);
    update(q.start);for(auto& s:blows.shapes){blows.release.push_back(spanOf(s));model.skin.push_back({s.part,blows.release.back()});model.thick.push_back(s.r);}
    for(auto& foe:foes)model.guests.push_back(foe.shapes);
 }
 string xml=model.build();
 if(q.active)for(int j=0;j<Parts;j++){mind.origin[j]=model.parts[j].at*.01f;mind.hinge[j]=model.parts[j].axis;}
 int target=-1;map<int,int> indices;
 for(int j=0;j<len(model.parts);j++){
    int i=model.parts[j].bone;indices.emplace(i,j);
    if(bones[i].name==q.bone)target=j+1;
 }
 if(target<0)fail("Unknown impact bone");
 vector<Triplet> spin;
 for(auto& part:model.parts){
    Q dq=mul(part.rotation,invQ(previous[part.bone]));
    V axis={float(dq.x),float(dq.y),float(dq.z)};
    float angle=2*atan2(Vector3Length(axis),abs(dq.w));
    spin.push_back(xyz(unit(axis)*min(12.f,angle*30)*(dq.w<0?-1.f:1.f)));
 }
 for(auto& foe:foes)for(int i=0;i<len(foe.shapes);i++){
    dynamics::Mover m{foe.shapes[i].r*.01,Vector3Distance(foe.shapes[i].a,foe.shapes[i].b)*.005,{}};
    for(auto& at:foe.at){const V mid=(at[i][0]+at[i][1])*.005f;const Q r=alignV({0,0,1},m.half>1e-5?unit(at[i][1]-at[i][0]):V{0,0,1});m.path.push_back({{mid.x,mid.y,mid.z},{r.w,r.x,r.y,r.z}});}
    movers.push_back(move(m));
 }
 dynamics::Controller control;if(q.active||!foes.empty())control=[&](dynamics::Step& s){
    if(q.active){mind(s);s.done=grow&&mind.settled>=0&&mind.frameNow>=max(q.end-q.start,mind.settled+12);if(q.probe&&!mind.falls.empty())s.done=mind.frameNow>mind.falls[0]+6;}
    if(!foes.empty())blows(s);
 };
 auto result=dynamics::simulate(xml,frames,len(model.parts),target,xyz(q.speed),xyz(q.kick),spin,indices.at(findBone("head"))+1,control,movers,q.active);
 if(q.probe){J r={{"blows",J::array()},{"falls",J::array()}};for(int f:mind.falls)r["falls"].push_back(q.start+f);for(auto& b:blows.landed)r["blows"].push_back({{"frame",q.start+b.frame},{"limb",b.limb},{"on",b.bone},{"impulse_ns",xyz(b.impulse)}});frame=clamp(frame,0,last);update(frame);return r;}
 if(grow&&len(result.poses)>q.end-q.start+1){
    const int old=last;last=q.end=q.start+len(result.poses)-1;
    // What lasted to the end of the clip still does.
    everyone([&](int){for(auto& l:layers)if(l.end==old)l.end=last;for(auto& b:bones)for(auto& p:b.pins)if(p.end==old)p.end=last;});
 }
 // Preserve the release pose for unsimulated connectors and fingers.
 vector<ufbx_transform> initial;
 vector<int> affected;
 for(int i=0;i<len(bones);i++){
    initial.push_back(bones[i].local);
    int p=i;while(p>=0&&p!=hip)p=bones[p].parent;
    if(p==hip&&bones[i].name.rfind("Face_",0)!=0)affected.push_back(i);
 }
 unique_ptr<Fingers> fingers;if(q.active)fingers=make_unique<Fingers>(q.start);
 string name=freeName("Ragdoll",layers);
 putLayer({name,q.start,q.end,0,0,true,true});
 const Skin* surface=scene?&sceneSkin():source==playerProfile?playerSkin():nullptr;
 if(surface&&surface->binds.empty())surface=nullptr;
 vector<V> verts,normals;vector<float> lift;
 array<int,2> wrists{findBone("hand_l"),findBone("hand_r")};
 array<vector<int>,2> palm;
 if(surface)for(int i=0;i<len(surface->verts);i++){
    int b=surface->slots[surface->binds[surface->verts[i].first].slot].bone;
    for(;b>=0;b=bones[b].parent)if(b==wrists[0]||b==wrists[1]){palm[b==wrists[1]].push_back(i);break;}
 }
 float liftMax=0;string lowest;
 vector<char> fabric;
 if(surface){
    fabric.resize(surface->verts.size());
    if(cast[who].cloth.preset!="off")for(int v:surface->fabric)fabric[v]=1;
 }
 for(int t=q.start;t<=q.end;t++){
    auto& pose=result.poses[t-q.start];
    layers[active].on=false;
    for(auto& b:bones)b.local=::pose(b,t);
    layers[active].on=true;
    vector<ufbx_transform> own;if(fingers)for(auto& f:fingers->all)own.push_back(bones[f.bone].local); // The animation's fingers come back once standing.
    for(int i:affected)bones[i].local=initial[i];
    for(int i=0;i<len(own);i++)bones[fingers->all[i].bone].local=own[i];
    for(int i=0;i<len(bones);i++){
       if(i==hip){
          auto p=pose[0].p;
          setPoint(i,(V{float(p[0]*100),float(p[1]*100),float(p[2]*100)}+center)*(1/factor));
       }
       if(indices.count(i)){
          int j=indices[i];auto r=pose[j].q;
          setWorld(i,mul(Q{r[1],r[2],r[3],r[0]},model.parts[j].rotation));
       }
       refresh(i);
    }
    if(fingers)fingers->pose(mind.fingers,t-q.start);
    // Capsules do not see fingertips, hair or soles. Measure the actual
    // deformed mesh before cloth and keep the correction in the FBX keys.
    if(surface){
       placeSkin(*surface,verts,normals);
       bool changed=false;
       for(int k=0;k<2;k++){
          const int h=wrists[k];const V origin=bones[h].pos;
          if(origin.y>28||origin.y<1)continue;
          Q delta{0,0,0,1};float budget=34;
          for(int pass=0;pass<4&&budget>.01f;pass++){
             V low{};float ymin=-.005f;
             for(int i:palm[k]){
                V offset=rotateV(delta,verts[i]-origin);
                if(origin.y+offset.y<ymin){low=offset;ymin=origin.y+offset.y;}
             }
             if(ymin>=-.005f)break;
             const float r=Vector3Length(low);V axis=Vector3CrossProduct(low,{0,1,0});
             if(Vector3Length(axis)<.01f)break;
             float angle=min(budget,(asinf(clamp((.02f-origin.y)/r,-1.f,1.f))-asinf(clamp(low.y/r,-1.f,1.f)))*RAD2DEG);
             delta=mul(turn(unit(axis),angle),delta);budget-=angle;
          }
          if(budget<34){setWorld(h,mul(delta,bones[h].orientation));changed=true;}
       }
       if(changed){forward();placeSkin(*surface,verts,normals);}
       float depth=0;
       for(int v=0;v<len(verts);v++){
          // Cloth has its own floor constraint. Let it compress against
          // the ground instead of making a loose sleeve lift the body.
          if(fabric[v]||verts[v].y>=-depth)continue;
          depth=-verts[v].y;
          int b=surface->slots[surface->binds[surface->verts[v].first].slot].bone;
          if(depth>liftMax){liftMax=depth;lowest=b<0?"?":bones[b].name;}
       }
       lift.push_back(depth>0?depth+.015f:0);
    }
    for(int i:affected){
       poseKey(bones[i],t,shownPose(i,baseSample(bones[i],t)));
    }
 }
 // A unilateral temporal filter anticipates contact without averaging a
 // peak back below the ground. Do not accumulate offsets across frames.
 for(int i=1;i<len(lift);i++)lift[i]=max(lift[i],lift[i-1]*.55f-.04f);
 for(int i=len(lift)-2;i>=0;i--)lift[i]=max(lift[i],lift[i+1]*.48f-.04f);
 for(int i=0;i<len(lift);i++)if(lift[i]>0){
    const int t=q.start+i;update(t);
    setPoint(hip,worldPos(hip)+V{0,lift[i]/factor,0});refresh(hip);
    poseKey(bones[hip],t,shownPose(hip,baseSample(bones[hip],t)));
    liftMax=max(liftMax,lift[i]);
 }
 frame=q.start;update(frame);
 auto absolute=[&](int f){return f<0?-1:q.start+f;};
 J report={{"layer",name},{"start",q.start},{"end",q.end},{"parts",len(model.parts)},{"bone",q.bone},
    {"physics_hz",dynamics::hz},{"mesh_lift_cm",liftMax},{"mesh_checked",bool(surface)},{"deepest_bone",lowest},
    {"impulse_ns",xyz(blows.landed.empty()?q.kick:blows.landed[0].impulse)},{"ground_frame",absolute(result.ground)},
    {"box_frame",absolute(result.obstacle)},{"peak_overlap_cm",result.worst},{"head_impact_n",result.headHit}};
 if(q.active){
    auto times=[&](const vector<int>& v){J a=J::array();for(int f:v)if(q.start+f<=q.end)a.push_back(q.start+f);return a;};
    report["organic"]=q.organic;report["wall_braces"]=mind.wallBraces;
    report["steps"]=times(mind.steps);report["falls"]=times(mind.falls);report["stood_up"]=times(mind.rose);
    report["standing_at_end"]=mind.phase==Fighter::Stand;report["settled_frame"]=mind.settled<0?-1:q.start+mind.settled;
    report["balance_help_of_weight"]=mind.help;report["getup_help_of_weight"]=mind.lift;report["clip_end"]=last;
 }
 for(auto& b:blows.landed)report["blows"].push_back({{"frame",q.start+b.frame},{"limb",b.limb},{"on",b.bone},{"impulse_ns",xyz(b.impulse)}});
 // The others are carried by their animation: their arms and raised legs now stop on this body.
 if(!foes.empty()&&q.correctContact){J kept;others([&](int i){for(auto& foe:foes)if(foe.actor==i)kept[cast[i].name]=separate(0,last);});report["contacts"]=kept;}
 return report;
}
// What a blow gives, the one who strikes gets back: the trunk turns away and the hips yield over planted feet. blows: frame, bone, impulse in this actor's axes.
struct Answered{int frame;string limb;V impulse;};
// landing: the frame where the foot of the last kick comes down again; until then the hips keep some of the speed it gave them.
string recoil(const vector<Answered>& blows,int landing=-1){
 const int start=blows[0].frame+1,end=landing<0?min(last,blows.back().frame+30):landing;if(start>=end)return "";
 vector<int> trunk;for(auto n:{"spine_01","spine_02","spine_03","neck_01","head"})trunk.push_back(findBone(n));
 static const float follows[]={.4f,.75f,1,.7f,.3f}; // The eyes stay on the target.
 const int hip=findBone("pelvis"),feet[]={findBone("foot_l"),findBone("foot_r")};float ground[2];
 update(0,true);for(int k:{0,1})ground[k]=bones[feet[k]].pos.y;
 struct Kick{float t;V push,turn;bool drifts;};vector<Kick> kicks;
 for(auto& b:blows){
    update(b.frame+1);const V r=(bones[findBone(b.limb)].pos-bones[trunk[0]].pos)*.01f,back=b.impulse*-1.f;const bool foot=b.limb[0]=='f';
    // 70 kg of body over the feet, 5 kg m2 of trunk and arms about the waist.
    kicks.push_back({float(b.frame+1),flat(back)*(100/70.f),foot?V{}:body::bounded(Vector3CrossProduct(r,back)*(1/5.f),6),landing>=0&&foot&&b.frame>=blows.back().frame-2});
 }
 vector<int> moved{hip};for(int i:trunk)moved.push_back(i);for(int f:feet)for(int i:chain(f))moved.push_back(i);
 vector<vector<ufbx_transform>> solved;
 for(int t=start;t<=end;t++){
    V push{},spin{};for(auto& k:kicks)if(t>k.t){const float s=(t-k.t)/30,fade=1-ease((t-k.t-21)/8);push=push+(k.drifts?k.push*(.07f*(1-expf(-5*s))):k.push*(s*expf(-9*s)*fade));spin=spin+k.turn*(s*expf(-11*s)*fade);} // Given back like a damped spring.
    push=body::bounded(push,landing<0?8.f:15.f);spin=body::bounded(spin,.4f);
    spin=spin+Vector3CrossProduct({0,1,0},body::bounded(push,8)*-.012f); // The shoulders lag behind the hips.
    update(t);vector<Q> was;for(int i:trunk)was.push_back(bones[i].orientation);
    V at[2],pole[2];Q flatFoot[2];for(int k:{0,1})at[k]=worldPos(feet[k]),pole[k]=bendOf(feet[k]),flatFoot[k]=bones[feet[k]].orientation;
    const bool planted[]={bones[feet[0]].pos.y<ground[0]+5,bones[feet[1]].pos.y<ground[1]+5};
    setPoint(hip,worldPos(hip)+push*(1/factor));forward();
    for(int i=0;i<len(trunk);i++){setWorld(trunk[i],mul(turn(unit(spin),Vector3Length(spin)*RAD2DEG*follows[i]),was[i]));forward();}
    for(int k:{0,1})if(planted[k])solve(feet[k],at[k],pole[k],flatFoot[k]);
    auto& f=solved.emplace_back();for(int i:moved)f.push_back(bones[i].local);
 }
 const string name=freeName("Recul",layers);const int before=active;putLayer({name,start,end,0,0,true,false});
 for(int t=start;t<=end;t++){update(t);for(int i=0;i<len(moved);i++){auto& b=bones[moved[i]];b.local=solved[t-start][i];poseKey(b,t,shownPose(moved[i],baseSample(b,t)));}}
 active=before;update(frame);return name;
}
// The last moment before a frame when this character stood ready: hands and feet nearly still, arms folded.
int readyBefore(int f){
 int best=max(0,f-1);float least=1e9f;
 for(int t=max(1,f-45);t<f;t++){
    float speed=0;update(t-1);V was[4];for(int k=0;k<4;k++)was[k]=worldPos(findBone(strikers[k]));update(t);
    for(int k=0;k<4;k++)speed+=Vector3Distance(was[k],worldPos(findBone(strikers[k])));
    for(int k=0;k<2;k++)speed+=max(0.f,extension(findBone(strikers[k]))-65); // An arm out in a punch is still too, and pulls the body over.
    if(speed<least-.05f)least=speed,best=t;
 }
 update(frame);return best;
}
J bake(Options q){
 if(q.attacker.empty()||!q.react)return simulated(q);
 const int victim=who,striker=findActor(q.attacker),end=last;
 // One blow at a time: what the attacker gets back from it only changes what comes after, so the blows already found stay as they are.
 vector<Answered> blows;string layer;int fall=-1;
 auto guards=[](const string& bone){for(auto n:{"hand","lowerarm","upperarm","clavicle"})if(bone.rfind(n,0)==0)return true;return false;};
 for(;;){
    Options probe=q;probe.probe=true;const J seen=simulated(probe);
    fall=seen["falls"].empty()?-1:seen["falls"][0].get<int>();const auto& all=seen["blows"];const int known=len(blows);
    for(int i=known;i<len(all)&&(i==known||all[i]["frame"]==all[known]["frame"]);i++)if(fall<0||all[i]["frame"].get<int>()<fall+6)
       blows.push_back({all[i]["frame"],all[i]["limb"],rotateV(turn({0,1,0},cast[victim].yaw-cast[striker].yaw),readVec(all[i]["impulse_ns"])*(guards(all[i]["on"])?.35f:1.f))}); // An arm in the way gives.
    if(len(blows)==known)break;
    selectActor(striker);if(!layer.empty())dropLayer(findLayer(layer));layer=recoil(blows);selectActor(victim);
 }
 // Both feet are down again.
 int landing=last;auto takeoff=[&]{selectActor(striker);const int l=findBone("foot_l"),r=findBone("foot_r");update(0,true);const float a=bones[l].pos.y+4,b=bones[r].pos.y+4;for(landing=blows.back().frame+1;landing<last;landing++){update(landing);if(bones[l].pos.y<a&&bones[r].pos.y<b)break;}selectActor(victim);return landing;};
 J told;if(!layer.empty())told["recoil_layer"]=layer;
 // After the last blow the attacker is a body too: a kick that meets someone has to be caught, and one stops striking when the other goes down.
 if(q.active&&!blows.empty()&&(fall>=0||blows.back().limb[0]=='f')&&takeoff()+2<last){
    Options first=q;first.correctContact=false;const J seen=simulated(first);
    selectActor(striker);dropLayer(findLayer(layer));layer=recoil(blows,landing);
    Options a{};a.start=landing;a.end=last;a.active=true;a.organic=q.organic;a.correctContact=false;a.held=end;
    a.guard=readyBefore(blows[0].frame);a.calm=fall<0?end:max(a.start+3,fall+6); // It takes a fifth of a second to see the other go down.
    const J r=simulated(a);told["physics_layer"]=r["layer"];told["physics_from"]=a.start;for(auto k:{"steps","falls","settled_frame","standing_at_end"})told[k]=r[k];
    if(fall>=0)told["guard_from"]=a.calm;
    selectActor(victim);dropLayer(findLayer(seen["layer"]));q.held=end;if(q.end==end)q.end=last;
 }
 J r=simulated(q);if(!told.is_null())r["attacker"]=told;return r;
}
}
