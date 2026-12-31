// Transfer the current clip onto the local Fortnite player reference.
// Sample solved motion first so source constraints and tangents survive the transfer.
struct JointPose{V pos;Q q;};
using SamplePose=map<string,JointPose>;
string normalizedBone(string n){
 auto split=n.find_last_of(":|");if(split!=string::npos)n=n.substr(split+1);
 string out;for(unsigned char ch:n)if(isalnum(ch))out+=tolower(ch);
 return out;
}
map<string,int> sourceMap(){
 map<string,vector<int>> lookup;
 for(int i=0;i<len(bones);i++)lookup[normalizedBone(bones[i].name)].push_back(i);
 map<string,int> out;
 auto bind=[&](string name,vector<string> aliases,bool optional=false){
 aliases.insert(aliases.begin(),name);
 for(auto alias:aliases){
 auto& found=lookup[normalizedBone(alias)];
 if(found.size()>1)fail("Os ambigu : "+name);
 if(found.size()==1){out[name]=found[0];return;}
 }
 if(!optional)fail("Os source manquant : "+name);
 };
 bind("root",{},true);bind("pelvis",{"hips"});bind("head",{});
 bind("neck_01",{"neck"});bind("neck_02",{},true);
 bool mix=lookup.count("spine")&&lookup.count("spine1");
 for(int k=1;k<=5;k++){
 string dest="spine_0"+to_string(k);
 if(mix&&k<=3)bind(dest,{k==1?"spine":"spine"+to_string(k-1)});
 else bind(dest,{"spine"+to_string(k)},k>3);
 }
 for(string d:{"l","r"}){
 string side=d=="l"?"Left":"Right";
 bind("clavicle_"+d,{side+"Shoulder"},true);
 bind("upperarm_"+d,{side+"Arm"});bind("lowerarm_"+d,{side+"ForeArm"});
 bind("hand_"+d,{side+"Hand"});bind("thigh_"+d,{side+"UpLeg"});
 bind("calf_"+d,{side+"Leg"});bind("foot_"+d,{side+"Foot"});bind("ball_"+d,{side+"ToeBase"},true);
 for(string f:{"Thumb","Index","Middle","Ring","Pinky"}){
 string n=normalizedBone(f);
 if(f!="Thumb")bind(n+"_metacarpal_"+d,{},true);
 for(string k:{"1","2","3"})bind(n+"_0"+k+"_"+d,{side+"Hand"+f+k},true);
 }
 }
 set<int> seen;for(auto& [name,i]:out)if(!seen.insert(i).second)fail("Correspondance multiple : "+name);
 return out;
}
SamplePose capturePose(const map<string,int>& refs){
 SamplePose p;for(auto& [name,i]:refs)p[name]={worldPos(i),bones[i].orientation};return p;
}
// Puts the pose of another skeleton on the selected character: the same directions of trunk and limbs, path and feet at its own scale.
struct Transfer{
 SamplePose rest,ref;map<string,int> dest;vector<string> called;map<string,Q> correction;Q basis;float scale;int spineCount,spines=3;
 V spatial(V v)const{return rotateV(basis,v)*scale;}
 // Build it while the character is at rest.
 Transfer(SamplePose from):rest(move(from)),dest(boneIndex()),called(bones.size()){
 if(!dest.count("pelvis")||!dest.count("foot_l"))dest=sourceMap();
 for(auto& [n,i]:dest)called[i]=n;ref=capturePose(dest);
 auto length=[](const SamplePose& p){
 float sum=0;for(string d:{"l","r"}){
 auto mid=p.at("calf_"+d).pos;
 sum+=Vector3Distance(mid,p.at("thigh_"+d).pos)+Vector3Distance(mid,p.at("foot_"+d).pos);
 }return sum*.5f;
 };
 scale=length(ref)/length(rest);
 if(!isfinite(scale)||scale<.001f||scale>1000)fail("Proportions invalides");
 auto across=[](const SamplePose& p){auto v=p.at("thigh_l").pos-p.at("thigh_r").pos;v.y=0;return unit(v);};
 basis=alignV(across(rest),across(ref));
 for(string d:{"l","r"}){
 for(auto [a,b]:{pair{"upperarm_","lowerarm_"},{"lowerarm_","hand_"},{"thigh_","calf_"},{"calf_","foot_"}})
 correction[a+d]=alignV(ref[b+d].pos-ref[a+d].pos,spatial(rest[b+d].pos-rest[a+d].pos));
 Q palm=correction["hand_"+d]=correction["lowerarm_"+d];
 for(string f:{"thumb","index","middle","ring","pinky"}){
 correction[f+"_metacarpal_"+d]=palm;Q q=palm;
 for(int k:{1,2,3}){ // The last joint has no child to aim at: keep the previous correction.
 string a=f+"_0"+to_string(k)+"_"+d,b=f+"_0"+to_string(k+1)+"_"+d;
 if(k<3&&rest.count(a)&&rest.count(b))q=mul(alignV(rotateV(palm,ref[b].pos-ref[a].pos),spatial(rest[b].pos-rest[a].pos)),palm);
 correction[a]=q;
 }}}
 auto count=[](auto& m){return m.count("spine_05")?5:m.count("spine_04")?4:3;};spineCount=count(rest);spines=count(dest);
 }
 // Returns how far the ankles stay from their place.
 float pose(const SamplePose& s)const{
 float worst=0;
 auto delta=[&](const string& n){return mul(mul(basis,mul(s.at(n).q,invQ(rest.at(n).q))),invQ(basis));};
 auto displacement=[&](const string& n){return spatial(s.at(n).pos-rest.at(n).pos);};
 for(int i=0;i<len(bones);i++){
 auto& b=bones[i];const string& n=called[i];b.local=b.rest;
 if(n.rfind("spine_0",0)==0){
 double level=(n.back()-'0')*spineCount/double(spines);
 int low=int(level);
 Q q1=delta(low?"spine_0"+to_string(low):"pelvis");
 Q q2=delta("spine_0"+to_string(min(low+1,spineCount)));
 setWorld(i,mul(ufbx_quat_slerp(q1,q2,level-low),ref.at(n).q));
 }else if(rest.count(n)){
 auto rot=delta(n);
 if(correction.count(n))rot=mul(rot,correction.at(n));
 setWorld(i,mul(rot,ref.at(n).q));
 if(n=="root"||n=="pelvis")setPoint(i,ref.at(n).pos+displacement(n));
 }
 refresh(i);
 }
 // Absolute ankle trajectories prevent sliding through changes in hip width.
 for(string d:{"l","r"}){
 string foot="foot_"+d,hip="thigh_"+d;
 int i=dest.at(foot);
 V goal=ref.at(hip).pos+spatial(s.at(foot).pos-rest.at(hip).pos);
 goal.y=ref.at(foot).pos.y+displacement(foot).y;
 const V bend=bendOf(i);
 worst=max(worst,solve(i,goal,bend,bones[i].orientation));
 }
 // The toes of another shoe may press further down: here they bend at the floor.
 for(string d:{"l","r"})if(rest.count("ball_"+d)&&dest.count("ball_"+d)){
 const int i=dest.at("ball_"+d);const auto& home=ref.at("ball_"+d);V ahead=home.pos-ref.at("foot_"+d).pos;ahead.y=0;
 const V now=rotateV(mul(bones[i].orientation,invQ(home.q)),unit(ahead));const float low=-max(0.f,worldPos(i).y-home.pos.y)/(.65f*Vector3Length(ahead));
 if(now.y<low){V flat{now.x,0,now.z};setWorld(i,mul(alignV(now,unit(unit(flat)*sqrtf(max(0.f,1-low*low))+V{0,low,0})),bones[i].orientation));refresh(i);}
 }
 follow();return worst;
 }
};
J transferPlayer(){
 if(source==playerProfile)fail("Squelette joueur deja actif");
 auto src=sourceMap();int duration=last,at=frame;
 update(0,true);auto rest=capturePose(src);
 vector<SamplePose> motion;
 for(int t=0;t<=duration;t++){update(t);motion.push_back(capturePose(src));}
 loadPlayer();last=duration;frame=at;sel=findBone("pelvis");
 const Transfer to(rest);
 float worst=0;
 for(int t=0;t<=last;t++){
 worst=max(worst,to.pose(motion[t]));
 for(int i=0;i<len(bones);i++){
 auto& b=bones[i];P p=shownPose(i,t?b.keys.at(t-1):P{});
 for(double x:p)if(!isfinite(x))fail("Pose invalide");
 b.keys[t]=p;
 }
 }
 for(auto& b:bones)if(b.name!="root")dropStill(b);
 update(frame);
 return {{"mapped",src.size()},{"bones",bones.size()},{"scale",to.scale},{"max_ankle_error_cm",worst},{"end",last}};
}
