// Solver coordinates are in centimetres, before viewport centering and zoom.
using Triplet=array<float,3>;
Triplet xyz(V v){return {v.x,v.y,v.z};}
V vec(ufbx_vec3 v){return {float(v.x),float(v.y),float(v.z)};}
V readVec(const J& j){
 if(!j.is_array()||j.size()!=3)fail("Vecteur XYZ attendu");
 Triplet a=j;for(float x:a)if(!isfinite(x)||abs(x)>1e7)fail("Coordonnee invalide");
 return {a[0],a[1],a[2]};
}
void validTime(int t){if(t<0||t>last)fail("Image "+to_string(t)+" hors plage (0 à "+to_string(last)+")");}
V part(const P& p,int at){return {float(p[at]),float(p[at+1]),float(p[at+2])};} // Rotation at 0, position at 3.
Q mul(Q a,Q b){return ufbx_quat_normalize(ufbx_quat_mul(a,b));}
V rotateV(Q q,V v){return vec(ufbx_quat_rotate_vec3(q,{v.x,v.y,v.z}));}
V unit(V a){return Vector3Normalize(a);}
V axisV(int i){return i==0?V{1,0,0}:i==1?V{0,1,0}:V{0,0,1};}
Q turn(V axis,double degrees){
 double angle=degrees*DEG2RAD*.5;
 return {axis.x*sin(angle),axis.y*sin(angle),axis.z*sin(angle),cos(angle)};
}
Q alignV(V a,V b){
 a=unit(a);b=unit(b);V n=Vector3CrossProduct(a,b);
 double dot=Vector3DotProduct(a,b),len=Vector3Length(n);
 if(len<1e-7)return dot<0?turn(unit(Vector3Perpendicular(a)),180):Q{0,0,0,1};
 return turn(unit(n),atan2(len,dot)*RAD2DEG);
}
V worldPos(int i){return vec(bones[i].world.cols[3]);}
Q parentQ(int i){int p=bones[i].parent;return p<0?Q{0,0,0,1}:bones[p].orientation;}
// The game gives a clip to an outfit joint by joint: its angles, on the outfit's own bone lengths (Unreal's Orient and Scale).
ufbx_vec3 fitted(ufbx_vec3 v,Q q,double size){v=ufbx_quat_rotate_vec3(q,v);return {v.x*size,v.y*size,v.z*size};}
struct Usual{bool was=worn;Usual(){worn=false;}~Usual(){worn=was;}}; // Work on the usual player for a while.
void refresh(int i){
 auto& b=bones[i];auto t=b.local;if(worn&&b.fit)t.translation=fitted(t.translation,b.fitTurn,b.fit);
 auto m=ufbx_transform_to_matrix(&t);
 b.world=b.parent<0?m:ufbx_matrix_mul(&bones[b.parent].world,&m);
 b.orientation=mul(parentQ(i),b.local.rotation);
 b.pos=display(b.world.cols[3]);
}
void forward(){for(int i=0;i<len(bones);i++)refresh(i);}
void setWorld(int i,Q q){bones[i].local.rotation=mul(invQ(parentQ(i)),q);}
void setPoint(int i,V point){
 int parent=bones[i].parent;
 ufbx_vec3 p={point.x,point.y,point.z};
 if(parent>=0){
    auto& m=bones[parent].world;
    if(abs(ufbx_matrix_determinant(&m))<1e-14)fail("Singular parent transform");
    auto inverse=ufbx_matrix_invert(&m);
    p=ufbx_transform_position(&inverse,p);
 }
 auto& b=bones[i];b.local.translation=worn&&b.fit?fitted(p,invQ(b.fitTurn),1/b.fit):p;
}
// Fortnite reads hands and feet from helper bones: on the player rig they always follow the real joints.
struct Helper{int bone,joint;Q q;V at;};
vector<Helper> helpers;
// Skin turns gradually along a limb: near the shoulder it does not follow the arm's own turn, near the wrist it follows the hand.
struct Twisted{int bone,child;bool upper;float most;}; // most: the part of the turn that is spread.
struct TwistBone{int bone,limb;float share;};
vector<TwistBone> twists;vector<Twisted> twistLimbs;
optional<Twisted> limbOf(int i){
 static const tuple<string,string,bool,float> kinds[]={{"upperarm","lowerarm",true,.95f},{"lowerarm","hand",false,.95f},{"thigh","calf",true,.5f},{"calf","foot",false,.7f}};
 for(auto& [name,next,upper,most]:kinds)for(string side:{"_l","_r"})if(bones[i].name==name+side)
 for(int j=0;j<len(bones);j++)if(bones[j].name==next+side&&bones[j].parent==i)return Twisted{i,j,upper,most};
 return {};
}
V limbAxis(const Twisted& l){return unit(vec(bones[l.child].rest.translation));}
// Degrees the skin turns about the limb, at a place from 0 (its joint) to 1 (the next joint).
double limbTwist(const Twisted& l,float place){
 auto& b=bones[l.upper?l.bone:l.child];const Q back=invQ(b.rest.rotation),q=l.upper?mul(back,b.local.rotation):mul(b.local.rotation,back);const V a=limbAxis(l);
 return remainder(2*atan2(q.x*a.x+q.y*a.y+q.z*a.z,q.w)*RAD2DEG,360)*l.most*(l.upper?place-1:place);
}
extern const string playerProfile;
void findHelpers(){
 helpers.clear();for(int i=0;i<len(bones);i++)bones[i].local=bones[i].rest;
 forward();
 for(auto [a,b]:{pair{"ik_foot_l","foot_l"},{"ik_foot_r","foot_r"},{"ik_hand_gun","hand_r"},{"ik_hand_l","hand_l"},{"ik_hand_r","hand_r"}}){
 int i=findBone(a),j=findBone(b);Q back=invQ(bones[j].orientation);
 helpers.push_back({i,j,mul(back,bones[i].orientation),rotateV(back,worldPos(i)-worldPos(j))});
 }
 twists.clear();twistLimbs.clear();
 for(int i=0;i<len(bones);i++)if(bones[i].name.find("_twist_")!=string::npos)if(auto l=limbOf(bones[i].parent)){
 const V a=vec(bones[l->child].rest.translation);twists.push_back({i,len(twistLimbs),clamp(Vector3DotProduct(vec(bones[i].rest.translation),a)/Vector3LengthSqr(a),0.f,1.f)});twistLimbs.push_back(*l);
 }
}
void follow(){
 if(source==playerProfile)for(auto& h:helpers){
 auto& joint=bones[h.joint];setPoint(h.bone,worldPos(h.joint)+rotateV(joint.orientation,h.at));
 setWorld(h.bone,mul(joint.orientation,h.q));refresh(h.bone);
 }
 if(source==playerProfile)for(auto& t:twists){
 auto& l=twistLimbs[t.limb];bones[t.bone].local=bones[t.bone].rest;
 bones[t.bone].local.rotation=mul(turn(limbAxis(l),limbTwist(l,t.share)),bones[t.bone].rest.rotation);refresh(t.bone);
 }
}
P offsets(int i,Q local,P base){
 return nearEuler(mul(invQ(bones[i].rest.rotation),local),base);
}
// The solved local pose of bone i as offsets from rest, its angles turning the short way from base.
P shownPose(int i,const P& base){
 auto& b=bones[i];P p=offsets(i,b.local.rotation,base);
 for(int j=0;j<3;j++)p[3+j]=b.local.translation.v[j]-b.rest.translation.v[j];
 return p;
}
Q restQ(int i){Q q{0,0,0,1};for(;i>=0;i=bones[i].parent)q=mul(bones[i].rest.rotation,q);return q;}
array<int,3> chain(int end){
 int mid=bones.at(end).parent;
 if(mid<0||bones[mid].parent<0)fail("Choisir une main ou un pied");
 return {bones[mid].parent,mid,end};
}
V perpendicularTo(V p,V axis){return p-axis*Vector3DotProduct(p,axis);}
// Takes the frame of an axis and a direction across it to another one.
Q onto(V axis,V side,V toAxis,V toSide){
 const Q q=alignV(axis,toAxis);const V from=rotateV(q,perpendicularTo(side,unit(axis)));
 return mul(turn(unit(toAxis),atan2(Vector3DotProduct(Vector3CrossProduct(from,toSide),unit(toAxis)),Vector3DotProduct(from,toSide))*RAD2DEG),q);
}
// The axis an elbow or a knee turns around, in the character's space at rest. Other joints have none.
optional<V> hingeOf(int mid){
 const auto l=limbOf(mid);if(!l||l->upper)return {};
 const V down=rotateV(restQ(bones[mid].parent),unit(vec(bones[mid].rest.translation))),fore=rotateV(restQ(mid),limbAxis(*l)),axis=Vector3CrossProduct(down,fore);
 // Nearly straight at rest, it says nothing: a forearm folds forward and a calf backward.
 return unit(Vector3Length(axis)>.17f?axis:Vector3CrossProduct(down,{0,0,bones[mid].name.rfind("calf",0)==0?-1.f:1.f}));
}
// The way the elbow or knee points now.
V bendOf(int end){
 auto [a,b,c]=chain(end);
 V d=unit(worldPos(c)-worldPos(a));
 V bend=perpendicularTo(worldPos(b)-worldPos(a),d);
 // A straight limb shows no side: its own turn tells.
 if(auto hinge=hingeOf(b)){
 const float seen=clamp(Vector3Length(bend)/max(.0001f,Vector3Distance(worldPos(a),worldPos(b)))/.1f-.3f,0.f,1.f);
 const V side=unit(perpendicularTo(Vector3CrossProduct(d,rotateV(mul(bones[a].orientation,invQ(restQ(a))),*hinge)),d)),mix=Vector3Lerp(side,unit(bend),seen);
 if(Vector3Length(mix)>.01f)return unit(mix);
 }
 if(Vector3Length(bend)<.01f)bend=perpendicularTo({0,0,1},d);
 if(Vector3Length(bend)<.01f)bend=Vector3Perpendicular(d);
 return unit(bend);
}
const Pin* activePin(int i,double t){
 if(bones[i].pins.empty())return nullptr;
 for(auto& l:layers)if(l.releasePins&&l.on&&t>=l.start&&t<=l.end)return nullptr;
 for(auto& p:bones[i].pins)if(t>=p.start&&t<=p.end)return &p;
 return nullptr;
}
// The pinned bone whose limb includes bone i, or -1.
int holder(int i,double t){
 for(int j=0;j<len(bones);j++)if(activePin(j,t))for(int k:chain(j))if(k==i)return j;
 return -1;
}
void notHeld(int i,int t){
 const int j=holder(i,t);if(j<0)return;
 auto p=activePin(j,t);fail(bones[j].name+" est fixé (images "+to_string(p->start)+" à "+to_string(p->end)+") : libère d'abord cet appui");
}
// Analytic two-link solution. Clamp the goal to the reachable annulus.
// With hinged both bones turn with their joint, or a forearm sent from pose to pose ends up spinning on itself.
// Without it they keep their own turn: right for a small correction of a pose already made.
float solve(int end,V target,V way,Q orientation,bool hinged=false){
 auto [a,b,c]=chain(end);
 V root=worldPos(a),knee=worldPos(b),foot=worldPos(c);
 float l=Vector3Distance(root,knee),r=Vector3Distance(knee,foot);
 if(min(l,r)<.0001f)return Vector3Distance(foot,target);
 V d=target-root;
 if(Vector3Length(d)<.0001f)d=knee-root;
 d=unit(d);
 float len=clamp(Vector3Distance(target,root),max(.0001f,abs(l-r)),l+r);
 float along=(len*len+l*l-r*r)/(2*len);
 V bend=perpendicularTo(way,d);
 if(Vector3Length(bend)<.001f)bend=Vector3Perpendicular(d);
 V mid=d*along+unit(bend)*sqrtf(max(0.f,l*l-along*along));
 V lower=d*len-mid;
 Q qa,qb;
 if(auto hinge=hinged?hingeOf(b):nullopt){
 const V now=unit(Vector3CrossProduct(bend,d));
 auto aim=[&](int i,V from,V to){const V rest=rotateV(invQ(restQ(i)),*hinge);return mul(onto(from,rotateV(bones[i].orientation,rest),to,now),bones[i].orientation);};
 qa=aim(a,knee-root,mid);qb=aim(b,foot-knee,lower);
 }else qa=mul(alignV(knee-root,mid),bones[a].orientation),qb=mul(alignV(foot-knee,lower),bones[b].orientation);
 setWorld(a,qa);bones[b].local.rotation=mul(invQ(qa),qb);
 bones[c].local.rotation=mul(invQ(qb),orientation);
 forward();
 return Vector3Distance(worldPos(c),target);
}
void update(double t,bool rest=false){
 for(auto& b:bones)b.local=rest?b.rest:pose(b,t);
 { Usual player; // Foot locks reach the game already solved, on the usual player.
 forward();
 if(!rest)for(int i=0;i<len(bones);i++)if(auto p=activePin(i,t))
 solve(i,p->at(t),p->bend,p->rotation);
 follow();
 }
 if(worn&&!outfit.empty())forward();
}
void rotateBone(int i,int t,int axis,double degrees,bool global){
 validTime(t);
 if(axis<0||axis>2||!isfinite(degrees)||abs(degrees)>36000)fail("Rotation invalide");
 editable(t);
 notHeld(i,t);
 update(t);
 auto& b=bones[i];Q q=turn(axisV(axis),degrees);
 Q local=global?mul(invQ(parentQ(i)),mul(q,b.orientation)):mul(b.local.rotation,q);
 poseKey(b,t,offsets(i,local,sample(b,t)));update(t);
}
// Length of the shorter of the two bones that carry this end.
float shorter(int end){
 auto [a,b,c]=chain(end);return min(Vector3Distance(worldPos(a),worldPos(b)),Vector3Distance(worldPos(b),worldPos(c)));
}
// The end keeps its direction in space, takes aim, or with loose turns along with its limb.
float reach(int end,int t,V target,optional<V> bend={},optional<Q> aim={},bool loose=false){
 validTime(t);editable(t);auto path=chain(end);
 for(int i:path)notHeld(i,t);
 update(t);
 if(shorter(end)<.0001f)fail("Segment IK de longueur nulle");
 const Q held=bones[end].local.rotation;solve(end,target,bend.value_or(bendOf(end)),aim.value_or(bones[end].orientation),true);
 if(loose)bones[end].local.rotation=held;
 for(int i:path)poseKey(bones[i],t,offsets(i,bones[i].local.rotation,sample(bones[i],t)));
 update(t);return Vector3Distance(worldPos(end),target);
}
void unpin(int i,int start,int end,bool strict=true){
 validTime(start);validTime(end);if(end<start)fail("Plage invalide");
 vector<Pin> keep;bool found=false;
 for(auto p:bones[i].pins){
 if(p.end<start||p.start>end){keep.push_back(p);continue;}
 found=true;
 if(p.start<start){auto left=p;left.end=start-1;keep.push_back(left);}
 if(p.end>end)keep.push_back(p.from(end+1));
 }
 if(strict&&!found)fail("Aucun appui de "+bones[i].name+" entre ces images");
 bones[i].pins=move(keep);
}
void addPin(int i,Pin pin){
 auto path=chain(i);
 for(int k=0;k<len(bones);k++)if(k!=i)for(auto& other:bones[k].pins)
 if(pin.start<=other.end&&pin.end>=other.start)
 for(int a:path)for(int b:chain(k))if(a==b)fail("Un autre appui tient déjà ce membre");
 unpin(i,pin.start,pin.end,false);
 bones[i].pins.push_back(pin);
}
// Rotation from rest in the character's axes: pitch x, heading y, tilt z.
Q heading(V a){return mul(turn({0,1,0},a.y),mul(turn({1,0,0},a.x),turn({0,0,1},a.z)));}
// Only the turn around the vertical.
Q level(Q q){q.x=q.z=0;return abs(q.y)+abs(q.w)<1e-6?Q{0,0,0,1}:ufbx_quat_normalize(q);}
// Body-space translations are centimetres even if the importer put a
// metre-to-centimetre conversion on a parent of the pelvis.
V bodyOffset(int i,V delta,bool toLocal){
 if(bones[i].parent<0||Vector3LengthSqr(delta)==0)return delta;
 auto world=ufbx_transform_to_matrix(&bones[bones[i].parent].rest);
 for(int j=bones[bones[i].parent].parent;j>=0;j=bones[j].parent){
    auto local=ufbx_transform_to_matrix(&bones[j].rest);
    world=ufbx_matrix_mul(&local,&world);
 }
 if(toLocal){
    if(abs(ufbx_matrix_determinant(&world))<1e-14)fail("Singular parent transform");
    world=ufbx_matrix_invert(&world);
 }
 return vec(ufbx_transform_direction(&world,{delta.x,delta.y,delta.z}));
}
P fromBody(int i,const P& a){
 const Q w=restQ(i),q=mul(mul(invQ(w),heading(part(a,0))),w);
 auto e=eulerOf(q);V v=bodyOffset(i,part(a,3),true);
 return {e.x,e.y,e.z,v.x,v.y,v.z};
}
P toBody(int i,const P& p){
 const Q w=restQ(i);auto e=ufbx_quat_to_euler(mul(mul(w,quatOf(p)),invQ(w)),UFBX_ROTATION_ORDER_ZXY);
 V v=bodyOffset(i,part(p,3),false);
 return {e.x,e.y,e.z,v.x,v.y,v.z};
}
int firstChild(int bone){
 for(int i=0;i<len(bones);i++)if(bones[i].parent==bone)return i;
 return -1;
}
// Where a foot touches the ground, relative to its ankle, for the rest pose shown now.
V footPoint(int foot,const string& name){
 V ankle=worldPos(foot);if(name=="ankle")return {};
 const int toe=firstChild(foot);
 if(toe<0||(name!="ball"&&name!="heel"&&name!="toe"))fail("Point d'appui inconnu : "+name);
 V ball=worldPos(toe),way=ball-ankle;way.y=0;way=unit(way);ball.y=0;
 return (name=="ball"?ball:name=="toe"?ball+way*7:V{ankle.x,0,ankle.z}-way*4)-ankle;
}
void plant(int i,int start,int end,optional<float> height={},optional<V> bend={},V drift={}){
 {Usual player;update(start,true);
 float y=height.value_or(worldPos(i).y);
 const Q rest=bones[i].orientation;
 if(!isfinite(y)||abs(y)>1e6)fail("Hauteur invalide");
 update(start);
 if(shorter(i)<.001f)fail("Segment de longueur nulle");
 V goal=worldPos(i);goal.y=y;
 // Flat on the ground, but still pointing where it was: keep only the turn around the vertical.
 const Q flat=level(mul(bones[i].orientation,invQ(rest)));
 addPin(i,{start,end,goal,bend.value_or(bendOf(i)),mul(flat,rest),drift});}
 update(start);
}
const array<string,6> channels={"rx","ry","rz","tx","ty","tz"};
int channelIndex(string name){
 for(int i=0;i<6;i++)if(channels[i]==name)return i;
 fail("Canal invalide");
}
void setCurve(Bone& b,int t,int ch,Tangent tan){
 validTime(t);
 if(!b.keys.count(t))fail("Cle absente");
 if(tan.mode!="linear"&&tan.mode!="smooth"&&tan.mode!="step"&&tan.mode!="cubic")fail("Mode inconnu");
 for(double x:{tan.in,tan.out})if(!isfinite(x)||abs(x)>1e5)fail("Pente invalide");
 b.curves[t][ch]=tan;
}
J motionData(bool layerKeys=true){
 J locks=J::array(),curves=J::array();
 for(auto& b:bones){
 for(auto& p:b.pins){
 auto q=p.rotation;
 locks.push_back({{"bone",b.name},{"start",p.start},{"end",p.end},{"target",xyz(p.target)},{"bend",xyz(p.bend)},{"rotation",{q.x,q.y,q.z,q.w}},{"drift",xyz(p.drift)}});
 }
 for(auto& [t,arr]:b.curves)for(int j=0;j<6;j++){
 auto& c=arr[j];if(c.mode=="smooth")continue;
 curves.push_back({{"bone",b.name},{"frame",t},{"channel",channels[j]},{"mode",c.mode},{"in_slope",c.in},{"out_slope",c.out}});
 }}
 J stack=J::array();
 for(auto& l:layers){
 stack.push_back({{"name",l.name},{"start",l.start},{"end",l.end},{"fade_in",l.in},{"fade_out",l.out},{"visible",l.on},{"release_pins",l.releasePins}});
 if(!layerKeys)continue;
 J& keys=stack.back()["keys"]=J::array();
 for(auto& b:bones)if(auto it=b.over.find(l.name);it!=b.over.end())for(auto& [t,p]:it->second)keys.push_back({{"bone",b.name},{"frame",t},{"values",p}});
 }
 return {{"locks",locks},{"curves",curves},{"layers",stack}};
}
void loadMotion(const J& data){
 for(auto& p:data.value("locks",J::array())){
 array<double,4> q=p.at("rotation");
 double norm=0;for(auto x:q)norm+=x*x;
 if(abs(norm-1)>.001)fail("Quaternion invalide");
 const int i=findBone(p.at("bone")),start=p.at("start");V bend{};
 if(p.contains("bend"))bend=readVec(p["bend"]);else{validTime(start);update(start);bend=readVec(p.at("pole"))-worldPos(chain(i)[0]);} // Older files aimed the knee at a fixed point.
 addPin(i,{start,p.at("end"),readVec(p.at("target")),bend,{q[0],q[1],q[2],q[3]},readVec(p.value("drift",J{0,0,0}))});
 }
 for(auto& c:data.value("curves",J::array()))
 setCurve(bones[findBone(c.at("bone"))],c.at("frame"),channelIndex(c.at("channel")),{c.at("mode"),c.at("in_slope"),c.at("out_slope")});
 dropLayers();for(auto& b:bones)b.over.clear();
 for(auto& l:data.value("layers",J::array())){
 size_t count=layers.size();
 putLayer({l.at("name"),l.at("start"),l.at("end"),l.at("fade_in"),l.at("fade_out"),l.at("visible"),l.value("release_pins",false)});
 if(layers.size()==count)fail("Calque en double");
 for(auto& k:readKeys(l.at("keys")))bones[k.bone].over[layers.back().name][k.frame]=k.values;
 }
 active=-1;
}
int minDuration(){
 int end=1;for(auto& b:bones){
 if(!b.keys.empty())end=max(end,b.keys.rbegin()->first);
 for(auto& [name,keys]:b.over)if(!keys.empty())end=max(end,keys.rbegin()->first);
 for(auto& p:b.pins)end=max(end,p.end);}
 for(auto& l:layers)end=max(end,l.end);
 return end;
}
