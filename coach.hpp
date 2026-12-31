// What an AI cannot see for itself: did it reach what it wanted, what did its last change really change,
// and does the motion move like the people of motions.bin.
namespace coach{
using words::cm;using words::listed;
using matching::Row;
const V up{0,1,0};
string whole(float x){return to_string(int(roundf(x)));}
// "10 cm forward and 6 cm to its left", from a way in the character's own axes.
string toward(V d,float least=2){
 least=min(least,.55f*Vector3Length(d));
 vector<pair<float,string>> s;for(auto& [x,plus,minus]:{tuple<float,const char*,const char*>{d.x," to its left"," to its right"},{d.y," up"," down"},{d.z," forward"," back"}})if(abs(x)>=least)s.push_back({abs(x),cm(abs(x))+(x>0?plus:minus)});
 sort(s.begin(),s.end(),[](auto& a,auto& b){return a.first>b.first;});vector<string> v;for(auto& x:s)v.push_back(x.second);return listed(v);
}
string span(int a,int b){return a==b?"frame "+to_string(a):"frames "+to_string(a)+"-"+to_string(b);}
// --- Goals ---
const vector<string> checks={"touch","hold","avoid","on_floor","off_floor","look_at","pose","travel","still","fast"};
const map<string,string> partBones={{"left_hand","hand_l"},{"right_hand","hand_r"},{"left_foot","foot_l"},{"right_foot","foot_r"},{"left_elbow","lowerarm_l"},{"right_elbow","lowerarm_r"},{"left_knee","calf_l"},{"right_knee","calf_r"},{"head","head"},{"hips","pelvis"}};
const map<string,string> poses={{"standing","standing"},{"crouched","crouch"},{"leaning_forward","degrees forward"},{"leaning_back","degrees back"},{"lying","lying"},{"in_the_air","in the air"}};
const map<string,V> ways={{"forward",{0,0,1}},{"back",{0,0,-1}},{"left",{1,0,0}},{"right",{-1,0,0}},{"up",{0,1,0}},{"down",{0,-1,0}}};
struct Aim{string check,part,actor,on,target;optional<V> point;int start=0,end=0;float amount=0;bool met=false;};
vector<Aim> aims;
string label(const Aim& a){
 string s=(a.actor.empty()||cast.size()<2?"":a.actor+" ")+a.part;replace(s.begin(),s.end(),'_',' ');const string to=a.point?"the point":(a.on.empty()?"":a.on+(a.target.empty()?"":"/"))+a.target;
 if(a.part=="feet")return s+(a.check=="on_floor"?" stay planted":" are off the floor")+(a.start==a.end?" at "+to_string(a.start):" "+to_string(a.start)+"-"+to_string(a.end));
 static const map<string,string> verb={{"touch"," touches "},{"hold"," stays on "},{"avoid"," keeps away from "},{"on_floor"," stays planted"},{"off_floor"," is off the floor"},{"look_at"," looks at "},{"pose"," is "},{"travel"," travels "},{"still"," stays still"},{"fast"," is fast"}};
 return s+verb.at(a.check)+words::placeName(to)+(a.start==a.end?" at "+to_string(a.start):" "+to_string(a.start)+"-"+to_string(a.end));
}
Aim readAim(const J& j){
 Aim a;auto text=[&](const char* k){return j.contains(k)&&!j.at(k).is_null()?j.at(k).get<string>():string();};
 auto one=[&](const string& s,auto& known,const string& what){if(!known.count(s)){vector<string> v;for(auto& [k,_]:known)v.push_back(k);fail(what+" "+s+": expected "+listed(v," or "));}};
 a.check=text("check");if(find(checks.begin(),checks.end(),a.check)==checks.end())fail("Unknown check "+a.check+": expected "+listed(checks," or "));
 a.actor=text("actor");if(a.actor.empty())a.actor=cast[who].name;else findActor(a.actor);
 const bool body=a.check=="look_at"||a.check=="pose"||a.check=="travel",feet=a.check=="on_floor"||a.check=="off_floor";
 a.part=text("part");if(a.part.empty()){if(a.check=="look_at")a.part="head";else if(body)a.part="hips";else if(feet)a.part="feet";else fail(a.check+" needs a part");}
 if(feet?a.part!="feet"&&a.part!="left_foot"&&a.part!="right_foot":!partBones.count(a.part))one(a.part,partBones,"part");
 if(a.check=="pose")a.part="body";
 const J& to=j.contains("target")?j.at("target"):J();if(to.is_array())a.point=readVec(to);else if(to.is_string())a.target=to;
 if(const auto cut=a.target.find('/');cut!=string::npos){a.on=a.target.substr(0,cut);a.target=a.target.substr(cut+1);findActor(a.on);}
 else for(auto& c:cast)if(c.name==a.target){a.on=a.target;a.target="";}
 if(a.check=="pose")one(a.target,poses,"pose");
 else if(a.check=="travel")one(a.target,ways,"way");
 else if(a.check=="look_at"){if(!a.point&&a.on.empty())one(a.target,words::gazes,"look");}
 else if(a.check=="touch"||a.check=="hold"||a.check=="avoid"){
  if(!a.point&&a.on.empty()&&a.target!="floor"){if(a.target.empty())fail(a.check+" needs a target");if(a.part.find("hand")==string::npos)fail(a.target+" on its own body is a place for a hand");}
  if(!a.point&&!a.target.empty()&&a.target!="floor"&&a.target!="torso"&&!partBones.count(a.target)&&(!words::places.count(a.target)||words::places.at(a.target).bone.empty()))fail("Unknown target "+a.target+": a place on the body as in act, a part, torso, floor, a character or [x,y,z]");
 }
 const bool range=a.check=="on_floor"||a.check=="travel"||a.check=="still"||a.check=="fast"||a.check=="avoid"||a.check=="hold";
 auto number=[&](const char* k,int other){return j.contains(k)&&!j.at(k).is_null()?j.at(k).get<int>():other;};
 const int at=number("frame",-1);a.start=number("start",at>=0?at:0);a.end=number("end",at>=0?at:last);validTime(a.start);validTime(a.end);
 if(a.end<a.start||(range&&a.end==a.start))fail(a.check+" needs a range: start before end");
 static const map<string,float> usual={{"touch",4},{"hold",5},{"avoid",0},{"on_floor",3},{"off_floor",5},{"look_at",20},{"pose",0},{"travel",20},{"still",3},{"fast",500}};
 a.amount=j.contains("amount")&&!j.at("amount").is_null()?j.at("amount").get<float>():usual.at(a.check);if(!isfinite(a.amount)||a.amount<0||a.amount>1e4)fail("amount: 0 to 10000");
 return a;
}
// Where a limb and what it aims at are, frame by frame, as displayed.
struct Shape{V a,b;float r;};
struct Near{float gap=INFINITY;V way{};};
Near nearest(const vector<Shape>& A,const vector<Shape>& B){Near n;for(auto& p:A)for(auto& q:B){auto [a,b]=rag::closest(p.a,p.b,q.a,q.b);const V d=b-a;const float l=Vector3Length(d),g=l-p.r-q.r;if(g<n.gap)n={g,l>1e-3f?d*(max(0.f,g)/l):V{}};}return n;}
template<class F> void as(int i,F f){everyone([&](int k){if(k==i)f();});}
V shown(V p){return across(cast[who],Actor{},p*factor-center);}
// Returns whether the goal is met, and the sentence that says it or what is missing.
pair<bool,string> judge(const Aim& a){
 if(a.end>last)return {false,"the clip now ends at "+to_string(last)};
 int me=-1,other=-1;for(int i=0;i<len(cast);i++){if(cast[i].name==a.actor)me=i;if(cast[i].name==a.on)other=i;}
 if(me<0||(!a.on.empty()&&other<0))return {false,(me<0?a.actor:a.on)+" is no longer in the scene"};
 const int n=a.end-a.start+1;pair<bool,string> out;const string part=a.part=="feet"?"":words::placeName(a.part);
 struct Reset{~Reset(){update(frame);}} reset;
 if(a.check=="touch"||a.check=="hold"||a.check=="avoid"){
  // A few frames around tell a goal reached too early or too late.
  const int from=a.check=="touch"?max(0,a.start-15):a.start,to=a.check=="touch"?min(last,a.end+15):a.end;const bool hand=a.part.find("hand")!=string::npos;const int k=a.part[0]=='r';
  const bool place=!a.point&&!a.target.empty()&&words::places.count(a.target)&&!partBones.count(a.target),floor=a.target=="floor";
  vector<vector<Shape>> A(to-from+1),B(to-from+1);vector<V> joint(to-from+1),base(to-from+1);float arm=INFINITY;const bool tip=hand||a.part.find("foot")!=string::npos;string name=a.target;if(auto i=partBones.find(name);i!=partBones.end())name=i->second=="pelvis"?"torso":i->second;
  float size=1;const float along=place&&hand?words::places.at(a.target).along():.55f;
  as(me,[&]{words::Teller tell;size=factor;const auto limb=tip?chain(tell.body.id(partBones.at(a.part))):array<int,3>{};if(tip){update(0,true);arm=Vector3Distance(worldPos(limb[0]),worldPos(limb[1]))+Vector3Distance(worldPos(limb[1]),worldPos(limb[2]));}
   for(int t=from;t<=to;t++){update(t);if(tip)base[t-from]=worldPos(limb[0]);auto& s=A[t-from];joint[t-from]=worldPos(tell.body.id(partBones.at(a.part)));
   if(hand&&(a.point||place||floor))s.push_back({shown(tell.palmAt(k,along)),shown(tell.palmAt(k,along)),0});
   else{const string b=a.part=="hips"?"torso":partBones.at(a.part);auto at=tell.body.at;for(auto& p:volumes(at))if(p.name==b)s.push_back(b.rfind("lowerarm",0)==0||b.rfind("calf",0)==0?Shape{shown(p.a),shown(p.a),p.r*factor}:Shape{shown(p.a),shown(p.b),p.r*factor});}
   if(a.point){const V p=shown(*a.point);B[t-from]={{p,p,0}};}
   else if(floor)for(auto& p:s){const V low=p.a.y-p.r<p.b.y-p.r?p.a:p.b;B[t-from].push_back({{low.x,-1e3f,low.z},{low.x,0,low.z},0});}
   else if(a.on.empty()){const V p=shown(tell.body.spot(tell.body.marks.at(a.target)[k]));B[t-from]={{p,p,(words::places.at(a.target).tip?.05f:.13f)*tell.body.head*factor}};}
  }});
  if(!a.on.empty())as(other,[&]{optional<words::Body> body;if(place)body.emplace();auto at=boneIndex();if(!at.count("pelvis"))at=sourceMap();for(int t=from;t<=to;t++){update(t);
   if(place)for(int s:{0,1}){const V p=shown(body->spot(body->marks.at(a.target)[s]));B[t-from].push_back({p,p,(words::places.at(a.target).tip?.05f:.13f)*body->head*factor});}
   else for(auto& p:volumes(at))if(name.empty()||p.name==name)B[t-from].push_back({shown(p.a),shown(p.b),p.r*factor});}});
  int best=from,worst=a.start,inside=-1;vector<Near> d;for(int t=from;t<=to;t++){d.push_back(nearest(A[t-from],B[t-from]));if(d.back().gap<d[best-from].gap)best=t;if(t>=a.start&&t<=a.end&&(inside<0||d.back().gap<d[inside-from].gap))inside=t;if(t>=a.start&&t<=a.end&&d.back().gap>d[worst-from].gap)worst=t;}
  const int t=a.check=="hold"?worst:inside;const Near& now=d[t-from];const bool ok=a.check=="avoid"?now.gap>=a.amount:now.gap<=a.amount;
  if(a.check=="avoid")return {ok,now.gap<0?"it goes "+cm(-now.gap)+" inside at "+to_string(t):"nearest "+cm(now.gap)+" at "+to_string(t)};
  if(ok){int kept=1;for(int u=t-1;u>=from&&d[u-from].gap<=a.amount;u--)kept++;for(int u=t+1;u<=to&&d[u-from].gap<=a.amount;u++)kept++;
   return {true,"at "+to_string(t)+(now.gap<-1.5f?", "+cm(-now.gap)+" deep"+(now.gap<-5?", too much":""):"")+(a.check=="touch"&&kept<3?", on "+to_string(kept)+" frame"+(kept>1?"s":"")+" only: hold it 2-3 frames to be seen":"")};}
  const V way=rotateV(turn(up,-cast[me].yaw),now.way);const V aim=joint[t-from]+way*(1/size);
  string s=cm(now.gap)+" short at "+to_string(t);if(const string w=toward(way);!w.empty())s+=": it must go "+w;
  if(a.check=="touch"&&(best<a.start||best>a.end)&&d[best-from].gap<now.gap-3&&d[best-from].gap<30)s+=". It comes nearest at "+to_string(best)+" ("+cm(max(0.f,d[best-from].gap))+"), "+(best<a.start?"too early":"too late");
  if(a.check=="hold"){int away=0;for(int u=a.start;u<=a.end;u++)away+=d[u-from].gap>a.amount;s+=", away on "+to_string(away)+" of "+to_string(n)+" frames";}
  const V far=aim-base[t-from];const float over=(Vector3Length(far)-arm*.995f)*size;
  if(tip&&over>a.amount)return {false,s+". Out of reach by "+cm(over)+": first bring the body "+toward(unit(far)*over,1)+(hypotf(far.x,far.z)>abs(far.y)?[&]{const V go=rotateV(turn(up,cast[me].yaw),rag::flat(unit(far)*over));return ": set_character name="+cast[me].name+" x="+whole(cast[me].x+go.x)+" z="+whole(cast[me].z+go.z)+", or a step.";}():string(": crouch, lean or the pelvis."))};
  if(tip)s+=". solve_ik bone="+partBones.at(a.part)+" frame="+to_string(t)+" target=["+whole(aim.x)+","+whole(aim.y)+","+whole(aim.z)+"]"+(a.check=="hold"?", or solve_ik_track over the range. If act made this, say the place again in a beat at "+to_string(a.end)+" instead":"");
  return {false,s+"."};
 }
 if(a.check=="on_floor"||a.check=="off_floor"){
  as(me,[&]{words::Body body;update(0,true);vector<sense::Sole> soles;vector<int> side;for(int k:{0,1})if(a.part=="feet"||(a.part[0]=='r')==k){soles.emplace_back(body.id("foot",k));side.push_back(k);}
   float slide=0,high=0,low=INFINITY;int off=-1,down=-1,moved=-1,foot=0,lost=0;vector<float> run(2);vector<array<V,3>> was(2);
   for(int t=a.start;t<=a.end;t++){update(t);for(size_t i=0;i<soles.size();i++){
    auto now=soles[i].read();float y=INFINITY,step=INFINITY;for(int j=0;j<3;j++){y=min(y,now[j].y);if(t>a.start&&now[j].y*factor<1.5f&&was[i][j].y*factor<1.5f)step=min(step,Vector3Length(rag::flat(now[j]-was[i][j])));}
    y*=factor;if(y>1.5f){lost++;if(y>high)high=y,off=t,foot=side[i];}if(y<low)low=y,down=t;
    if(isfinite(step)&&step*factor>.1f&&(run[i]+=step*factor)>slide)slide=run[i],moved=t;was[i]=now;}}
   const string which=a.part=="feet"?words::sideName(foot)+" foot ":"";
   if(a.check=="off_floor")out={low>=a.amount,low>=a.amount?"at least "+cm(low)+" up":(low<1.5f?"on the floor":"only "+cm(low)+" up")+string(" at ")+to_string(down)+", asked "+cm(a.amount)};
   else if(high>3)out={false,which+"leaves the floor, "+cm(high)+" up at "+to_string(off)};
   else if(low<-2)out={false,"sinks "+cm(-low)+" under the floor at "+to_string(down)+". lock_foot or solve_ik brings it back up"};
   else out={slide<=a.amount,slide<=a.amount?"slides "+cm(slide)+" at most":"slides "+cm(slide)+" by "+to_string(moved)+". lock_foot holds it"};
  });return out;
 }
 if(a.check=="look_at"){
  vector<V> goal(n);if(!a.on.empty())as(other,[&]{const int h=boneIndex().count("head")?findBone("head"):sourceMap().at("head");for(int t=a.start;t<=a.end;t++){update(t);goal[t-a.start]=shown(worldPos(h));}});
  as(me,[&]{words::Body body;const int h=body.id("head");float worst=-1;string say;int bad=0,at=a.start;
   for(int t=a.start;t<=a.end;t++){update(t);const V f=rotateV(body.turned(h),{0,0,1});V g;
    if(a.point||!a.on.empty())g=rotateV(turn(up,-cast[who].yaw),(a.point?shown(*a.point):goal[t-a.start])-shown(worldPos(h)));
    else{auto w=words::gazes.at(a.target);g=rotateV(body.facing(),rotateV(turn(up,w[0]),rotateV(turn({1,0,0},w[1]),{0,0,1})));}
    g=unit(g);const float off=words::angle(f,g)-(a.on.empty()&&!a.point&&a.target!="ahead"?25:0);bad+=off>a.amount; // "left" is a side, not a precise angle.
    if(off>worst){worst=off;at=t;const float yaw=remainderf(atan2f(g.x,g.z)-atan2f(f.x,f.z),2*PI)*RAD2DEG,pitch=(asinf(clamp(g.y,-1.f,1.f))-asinf(clamp(f.y,-1.f,1.f)))*RAD2DEG;vector<string> v;if(abs(yaw)>8)v.push_back(whole(abs(yaw))+" degrees more to its "+(yaw>0?"left":"right"));if(abs(pitch)>8)v.push_back(whole(abs(pitch))+" degrees "+(pitch>0?"up":"down"));say=listed(v);}}
   out={!bad,!bad?"":"at "+to_string(at)+" the head must turn "+say+(n>1?", off on "+to_string(bad)+" of "+to_string(n)+" frames":"")};
  });return out;
 }
 as(me,[&]{
  words::Teller tell;
  if(a.check=="pose"){int bad=0;string first;for(int t=a.start;t<=a.end;t++){update(t);if(const string s=tell.stance();s.find(poses.at(a.target))==string::npos&&!bad++)first="at "+to_string(t)+" it is "+s;}
   out={!bad,first+(bad>1?", off on "+to_string(bad)+" of "+to_string(n)+" frames":"")};return;}
  const bool hand=a.part.find("hand")!=string::npos;const int k=a.part[0]=='r',i=tell.body.id(partBones.at(a.part));auto spot=[&]{return (hand?tell.palmAt(k):worldPos(i))*factor;};
  update(a.start);const V home=spot();const Q face=tell.body.facing();V was=home;float far=0,peak=0;int at=a.start,quick=a.start;
  for(int t=a.start+1;t<=a.end;t++){update(t);const V p=spot();if(const float d=Vector3Distance(p,home);d>far)far=d,at=t;if(const float v=Vector3Distance(p,was)*30;v>peak)peak=v,quick=t;was=p;}
  if(a.check=="still")out={far<=a.amount,"moves "+cm(far)+(far>a.amount?" by "+to_string(at):"")};
  if(a.check=="fast")out={peak>=a.amount,"peak "+whole(peak)+" cm/s at "+to_string(quick)+(peak<a.amount?", asked "+whole(a.amount):"")};
  if(a.check=="travel"){const V d=rotateV(invQ(face),was-home);const float gone=Vector3DotProduct(d,ways.at(a.target));out={gone>=a.amount,cm(max(0.f,gone))+" "+a.target+(gone<a.amount?", asked "+cm(a.amount)+(toward(d).empty()?"":" (it goes "+toward(d)+")"):"")};}
 });
 return out;
}
// All goals, checked now. full also lists the ones that are met.
J score(bool full){
 J met=J::array(),missed=J::array(),lost=J::array();int n=0;
 for(auto& a:aims){n++;pair<bool,string> r;try{r=judge(a);}catch(exception& e){r={false,e.what()};}
  const string s=to_string(n)+". "+label(a)+(r.second.empty()?"":r.first?" ("+r.second+")":": "+r.second);(r.first?met:missed).push_back(s);if(a.met&&!r.first)lost.push_back(n);a.met=r.first;}
 J out={{"reached",to_string(met.size())+" of "+to_string(n)},{"missed",missed}};if(full)out["met"]=met;if(!lost.empty())out["lost_by_this_change"]=lost;return out;
}
J goals(const J& list){
 if(!list.is_null()){if(!list.is_array()||list.size()>40)fail("goals: a list of at most 40");vector<Aim> v;for(size_t i=0;i<list.size();i++)try{v.push_back(readAim(list[i]));}catch(exception& e){fail("Goal "+to_string(i+1)+": "+e.what());}aims=move(v);}
 return score(true);
}
// --- What a change changed ---
const vector<string> watched={"hips","chest","head","left hand","right hand","left elbow","right elbow","left foot","right foot","left knee","right knee"};
// How far the fingers of the selected character are closed: 0 straight, above .3 a fist. Below 0 without fingers.
float folded(int k){
 const auto at=boneIndex();const string s=k?"_r":"_l";if(!at.count("middle_01"+s)||!at.count("middle_02"+s)||!at.count("middle_03"+s)||!at.count("hand"+s))return -1;
 auto p=[&](const char* n){return worldPos(at.at(n+s));};const V a=p("hand"),b=p("middle_01"),c=p("middle_02"),d=p("middle_03");
 return max(0.f,1-Vector3Distance(a,d)/(Vector3Distance(a,b)+Vector3Distance(b,c)+Vector3Distance(c,d)));
}
struct Film{
 struct Frame{array<V,11> at;float yaw,look[2];double sum;string on[2];bool up[2];float fold[2]={-1,-1};};
 struct Take{string name;float x,z,yaw;bool body;vector<Frame> frames;};
 vector<Take> takes;J flaws;int last;
};
Film watch(bool flaws){
 Film f;f.last=last;
 everyone([&](int i){
  Film::Take k{cast[i].name,cast[i].x,cast[i].z,cast[i].yaw,false,{}};optional<words::Teller> tell;try{tell.emplace();k.body=true;}catch(exception&){}
  for(int t=0;t<=last;t++){update(t);Film::Frame s{};
   for(size_t b=0;b<bones.size();b++){const Q& q=bones[b].orientation;const V p=worldPos(int(b));const double w=1+b*.37;s.sum+=w*(p.x+1.3*p.y+1.7*p.z)+40*w*abs(q.x+1.3*q.y+1.7*q.z+2.1*q.w);}
   if(tell){auto& body=tell->body;const Q face=body.facing();s.yaw=2*atan2f(float(face.y),float(face.w))*RAD2DEG;const V e=rotateV(invQ(face),rotateV(body.turned(body.id("head")),V{0,0,1}));s.look[0]=atan2f(e.x,e.z)*RAD2DEG;s.look[1]=asinf(clamp(e.y,-1.f,1.f))*RAD2DEG;
    int j=0;for(const char* n:{"pelvis","neck_01","head"})s.at[j++]=worldPos(body.id(n))*factor;
    for(int h:{0,1}){const int hand=body.id("hand",h);s.at[j++]=(tell->palmAt(h)+rotateV(body.turned(hand),body.palm[h].face)*(.3f*body.palm[h].length))*factor;s.on[h]=tell->hand(h);if(s.on[h].rfind("on the ",0)&&s.on[h].rfind("crossed",0))s.on[h]="";}
    for(int h:{0,1})s.at[j++]=worldPos(chain(body.id("hand",h))[1])*factor;for(int h:{0,1}){s.at[j++]=worldPos(body.id("foot",h))*factor;s.up[h]=worldPos(body.id("foot",h)).y-body.ankle>.06f*body.leg;}
    for(int h:{0,1})s.at[j++]=worldPos(chain(body.id("foot",h))[1])*factor;for(int h:{0,1})s.fold[h]=folded(h);}
   k.frames.push_back(move(s));}
  update(frame);f.takes.push_back(move(k));
 });
 if(flaws)f.flaws=checkMotion(0,last,{}).at("problems");
 return f;
}
J changes(const Film& a,const Film& b){
 J out={{"moved",J::array()}};auto& moved=out["moved"];auto say=[&](const string& s){moved.push_back(s);};
 if(a.last!=b.last)say("The clip now ends at "+to_string(b.last)+" instead of "+to_string(a.last));
 for(auto& k:a.takes)if(none_of(b.takes.begin(),b.takes.end(),[&](auto& x){return x.name==k.name;}))say(k.name+" left the scene");
 for(auto& k:b.takes){
  const string me=b.takes.size()>1?k.name+": ":"";auto old=find_if(a.takes.begin(),a.takes.end(),[&](auto& x){return x.name==k.name;});
  if(old==a.takes.end()){say(k.name+" is now in the scene at x "+whole(k.x)+", z "+whole(k.z)+", yaw "+whole(k.yaw));continue;}
  if(hypotf(k.x-old->x,k.z-old->z)>.5f||abs(k.yaw-old->yaw)>.5f)say(k.name+" now stands at x "+whole(k.x)+", z "+whole(k.z)+", yaw "+whole(k.yaw)+" (was "+whole(old->x)+", "+whole(old->z)+", "+whole(old->yaw)+")");
  const int n=min(len(k.frames),len(old->frames));
  // One line per part that moved by itself: a hand carried along by the hips is no news.
  struct Line{float size;int part;string text;};vector<Line> lines;array<float,11> most{};array<int,11> worst{};
  auto delta=[&](int t,int p){return k.frames[t].at[p]-old->frames[t].at[p];};
  if(k.body&&old->body){
   for(int p=0;p<11;p++){int first=-1,end=0;float least=INFINITY;for(int t=0;t<n;t++){const V d=delta(t,p)-(p?delta(t,p<3?0:p<7?1:0):V{});const float l=Vector3Length(d);least=min(least,l);if(l>1){if(first<0)first=t;end=t;if(l>most[p])most[p]=l,worst[p]=t;}}
    const int t=worst[p];if(first<0||most[p]<1.5f||Vector3Length(delta(t,p))<1)continue;
    lines.push_back({most[p],p,watched[p]+" "+toward(rotateV(turn(up,-old->frames[t].yaw),delta(t,p)),1)+(least>.9f*most[p]&&n>9?string(" on every frame, as one key alone does"):" at "+to_string(t)+(end>first?" ("+span(first,end)+")":""))});}
   // The hand speaks for its elbow and the foot for its knee, unless the joint moved more.
   lines.erase(remove_if(lines.begin(),lines.end(),[&](auto& l){return (l.part>4&&l.part<7&&most[l.part-2]*1.2f>l.size)||(l.part>8&&most[l.part-2]*1.2f>l.size)||(l.part==2&&most[1]>l.size);}),lines.end());
   // The lean of the trunk says why the head and the hands moved: it comes first.
   {float most=0;int at=0,way=0;for(int t=0;t<n;t++){auto lean=[&](const Film::Frame& f){const V d=rotateV(turn(up,-f.yaw),unit(f.at[1]-f.at[0]));return array<float,2>{asinf(clamp(d.z,-1.f,1.f))*RAD2DEG,asinf(clamp(d.x,-1.f,1.f))*RAD2DEG};};const auto a=lean(old->frames[t]),b=lean(k.frames[t]);for(int s:{0,1})if(abs(b[s]-a[s])>abs(most))most=b[s]-a[s],at=t,way=s;}
    if(abs(most)>7)lines.push_back({1e3f,21,"trunk leans "+whole(abs(most))+" degrees more "+(way?most>0?"to its left":"to its right":most>0?"forward":"back")+" at "+to_string(at)});}
   for(int h:{0,1}){float most=0;int first=-1,end=0;for(int t=0;t<n;t++)if(const float d=k.frames[t].fold[h]-old->frames[t].fold[h];abs(d)>.06f){if(first<0)first=t;end=t;if(abs(d)>abs(most))most=d;}if(first>=0)lines.push_back({abs(most)*60,22,words::sideName(h)+" hand "+(most>0?"closes":"opens")+" ("+span(first,end)+")"});}
   float look=0;int at=0,side=0;for(int t=0;t<n;t++)for(int s:{0,1})if(const float d=s?k.frames[t].look[1]-old->frames[t].look[1]:remainderf(k.frames[t].look[0]-old->frames[t].look[0],360);abs(d)>abs(look))look=d,at=t,side=s;
   if(abs(look)>8)lines.push_back({abs(look)*.4f,20,"head turns "+whole(abs(look))+" degrees more "+(side?look>0?"up":"down":look>0?"to its left":"to its right")+" at "+to_string(at)});
   sort(lines.begin(),lines.end(),[](auto& x,auto& y){return x.size>y.size;});const int left=len(lines)-5;if(left>0)lines.resize(5);
   for(auto& l:lines)say(me+l.text);if(left>0)say(me+to_string(left)+" smaller moves");
   // Contacts won or lost.
   struct Touch{int from,to;string text;};vector<Touch> touch;
   for(int h:{0,1})for(int kind:{0,1}){string open;int from=0;for(int t=0;t<=n;t++){string s;if(t<n){const auto &x=old->frames[t],&y=k.frames[t];
     if(!kind&&x.on[h]!=y.on[h])s=words::sideName(h)+" hand"+(x.on[h].empty()?"":" no longer "+x.on[h])+(y.on[h].empty()?"":string(x.on[h].empty()?"":",")+" now "+y.on[h]);
     if(kind&&x.up[h]!=y.up[h])s=words::sideName(h)+" foot "+(y.up[h]?"now leaves the floor":"now stays on the floor");}
     if(s!=open){if(!open.empty()&&t-from>=3)touch.push_back({from,t-1,open});open=s;from=t;}}}
   sort(touch.begin(),touch.end(),[](auto& x,auto& y){return x.to-x.from>y.to-y.from;});if(touch.size()>4)touch.resize(4);for(auto& t:touch)say(me+t.text+" ("+span(t.from,t.to)+")");
  }
  if(lines.empty()){int first=-1,end=0;for(int t=0;t<n;t++)if(abs(k.frames[t].sum-old->frames[t].sum)>.02){if(first<0)first=t;end=t;}
   if(first>=0)say(me+(k.body?"only small parts such as fingers or face, or a joint turning on itself":"the pose")+" changed ("+span(first,end)+")");}
 }
 if(moved.empty())say("Nothing moved on any frame. A foot lock, a hidden or faded layer, or the same value may hide the change");
 if(!a.flaws.is_null()&&!b.flaws.is_null()){
  auto same=[](const J& q,const J& p){return q["who"]==p["who"]&&q["kind"]==p["kind"]&&(p["kind"]=="floor"||(q["bone"]==p["bone"]&&q["start"]<=p["end"]&&q["end"]>=p["start"]));};
  auto known=[&](const J& list,const J& p){for(auto& q:list)if(same(q,p)&&p["score"].get<float>()<1.3f*q["score"].get<float>())return true;return false;};
  J fresh=J::array();int more=0,fixed=0;for(auto& p:b.flaws)if(!known(a.flaws,p)){if(fresh.size()<3)fresh.push_back(p.at("text").get<string>()+" "+p.value("fix",""));else more++;}
  for(auto& p:a.flaws){bool there=false;for(auto& q:b.flaws)there=there||same(q,p);fixed+=!there;}
  if(!fresh.empty())out["new_problems"]=fresh;if(more)out["more_new_problems"]=more;if(fixed)out["problems_gone"]=fixed;
 }
 return out;
}
// Every order of an AI comes through here: the answer says what really changed and where the goals stand.
J told(const J& req){
 static const set<string> quiet={"goals","outfit","check_outfits","critique","find","image","film","sample","inspect","observe","live","check","save","export","locate","cloth_info","cursor","library","tell","seek","select_actor","select_layer"};
 const string op=req.at("op");if(quiet.count(op))return command(req);
 if(op=="new"||op=="load"){J r=command(req);aims.clear();return r;}
 // act and steer describe their own result. Past a thousand frames only the goals are worth the wait.
 const bool tells=op=="act"||op=="play"||op=="steer"||last>1000||cast.size()>4;const long was=revision;
 static optional<Film> seen;static long at=-1;if(!tells&&(!seen||at!=was))seen=watch(true),at=was; // What the last order left is what this one starts from.
 J r=command(req);if(revision==was||!r.is_object())return r;
 if(!tells){Film now=watch(true);r["changed"]=changes(*seen,now);seen=move(now);at=revision;}
 if(!aims.empty())r["goals"]=score(false);
 return r;
}
// --- An animator's eye ---
// A motion in the measures of the captures, see research/build_library.py. arm becomes the length of an arm.
vector<Row> rowsOf(const SamplePose& rest,const vector<SamplePose>& poses,float& arm){
 auto length=[&](const string& a,const string& b,const string& c){return Vector3Distance(rest.at(a).pos,rest.at(b).pos)+Vector3Distance(rest.at(b).pos,rest.at(c).pos);};auto yaw=[](V x){return atan2f(-x.z,x.x);};
 const float leg=length("thigh_l","calf_l","foot_l");arm=length("upperarm_l","lowerarm_l","hand_l");vector<Row> rows;
 for(auto& p:poses){
  Row r{};auto at=[&](const char* n){return p.at(n).pos;};const V h=at("pelvis"),d=at("neck_01")-h;auto put=[&](int i,V v){r[i]=v.x;r[i+1]=v.y;r[i+2]=v.z;};
  put(0,(h-poses[0].at("pelvis").pos)*(1/leg));r[4]=atan2f(d.z,d.y);r[5]=yaw(at("upperarm_l")-at("upperarm_r"));r[6]=-atan2f(d.x,d.y);r[7]=yaw(at("thigh_l")-at("thigh_r"));
  put(8,(at("foot_l")-at("thigh_l"))*(1/leg));put(14,(at("hand_l")-at("upperarm_l"))*(1/arm));put(22,(at("foot_r")-at("thigh_r"))*(1/leg));put(28,(at("hand_r")-at("upperarm_r"))*(1/arm));
  rows.push_back(r);
 }
 return rows;
}
vector<Row> rowsOf(int start,int end,float& arm){
 auto at=boneIndex();if(!at.count("pelvis")||!at.count("foot_l"))at=sourceMap();
 update(0,true);const auto rest=capturePose(at);vector<SamplePose> poses;for(int t=start;t<=end;t++){update(t);poses.push_back(capturePose(at));}update(frame);
 const auto rows=rowsOf(rest,poses,arm);arm*=factor;return rows;
}
// The body as six parts that move: feet, hands, trunk, hips.
struct Track6{vector<array<V,6>> at;vector<V> trunk;};
Track6 parts(const vector<Row>& rows){
 Track6 p;float yaw=0,lean[3]{};
 for(size_t t=0;t<rows.size();t++){const Row& r=rows[t];auto follow=[&](float& was,float now){was=t?was+remainderf(now-was,2*PI):now;return was;};
  follow(yaw,r[7]);const V c{follow(lean[0],r[4]),follow(lean[1],r[5]),follow(lean[2],r[6])};auto own=[&](int b){return rotateV(turn(up,-yaw*RAD2DEG),matching::xyz(r,b));};
  p.at.push_back({own(8),own(22),own(14),own(28),c*.6f,matching::xyz(r,0)});p.trunk.push_back(c*RAD2DEG);}
 return p;
}
enum{Even,Stop,Go,Arc,Trunk,Settle,Traits};
struct Stroke{int a,e;float size,peak,forward,wind;array<float,Traits> v;}; // One move of a hand from rest to rest, in arm lengths.
vector<Stroke> strokes(const Track6& p,int part){
 const int n=len(p.at);vector<Stroke> out;if(n<6)return out;auto at=[&](int t){return p.at[t][part];};
 vector<float> v(n-1),s;for(int t=0;t+1<n;t++)v[t]=Vector3Distance(at(t),at(t+1))*30;s=v;for(int t=1;t+2<n;t++)s[t]=(v[t-1]+2*v[t]+v[t+1])/4;
 vector<int> order(n-1);for(int i=0;i<n-1;i++)order[i]=i;stable_sort(order.begin(),order.end(),[&](int a,int b){return s[a]>s[b];});vector<char> used(n-1);
 for(int i:order){
  if(s[i]<1)break;if(used[i])continue;int a=i,b=i;const float low=.12f*s[i],half=.5f*s[i];
  auto on=[&](int t){return Vector3DotProduct(at(t+1)-at(t),at(t+2)-at(t+1))>=0;}; // Out and back are two moves.
  while(a>0&&!used[a-1]&&on(a-1)&&s[a-1]>low&&!(s[a-1]>s[a]*1.02f&&s[a]<half))a--;while(b<n-2&&!used[b+1]&&on(b)&&s[b+1]>low&&!(s[b+1]>s[b]*1.02f&&s[b]<half))b++;
  for(int t=a;t<=b;t++)used[t]=1;const int e=b+1;const V d=at(e)-at(a);const float size=Vector3Length(d);if(e-a<2||size<.25f||a==0||e==n-1)continue;
  const V u=d*(1/size);Stroke k{a,e,size,0,u.z,0,{}};float path=0,off=0,settle=0,trunk=0,slow=0,quick=0;
  for(int t=a;t<e;t++)k.peak=max(k.peak,v[t]),path+=v[t]/30;
  for(int t=a;t<=e;t++){const V q=at(t)-at(a);off=max(off,Vector3Length(q-u*Vector3DotProduct(q,u)));const float dv=(t<n-1?v[t]:0)-v[t-1];slow=max(slow,-dv);quick=max(quick,dv);}
  for(int t=max(0,a-15);t<a;t++)k.wind=max(k.wind,Vector3DotProduct(at(t)-at(a),u)/size); // How far ahead the hand was before it drew back.
  for(int t=e;t<=min(n-1,e+8);t++)settle=max(settle,Vector3Distance(at(t),at(e)));const int from=max(0,a-3);for(int t=from;t<=min(n-1,e+3);t++)trunk=max(trunk,Vector3Distance(p.trunk[t],p.trunk[from]));
  k.v={k.peak*(e-a)/(path*30),slow/k.peak,quick/k.peak,off/size,trunk,settle/size};out.push_back(k);
 }
 sort(out.begin(),out.end(),[](auto& x,auto& y){return x.a<y.a;});return out;
}
const vector<Stroke>& people(){static const auto all=[]{vector<Stroke> v;auto add=[&](const vector<Row>& r){const auto p=parts(r);for(int h:{2,3})for(auto& s:strokes(p,h))v.push_back(s);};for(auto& c:matching::database())add(c.poses);
 float arm;if(fs::exists("sports.bin"))for(auto& c:sports::pack().clips)if(c.made=="captured")add(rowsOf(sports::pack().rest,sports::poses(sports::pack(),c),arm)); // Never the motions made by hand: 3 in 4 of them get notes.
 return v;}();return all;}
struct Note{string name,text,fix;float share;};
// Notes on one motion. Limits come from the captures: a trait counts when fewer than 1 in 100 comparable human moves go as far.
// resting: the frames where a hand lies on the body, the floor or a thing, so that it may well stop there.
vector<Note> notes(const vector<Row>& rows,bool loop,int start,float arm,const vector<Stroke>& human,int* moves=nullptr,set<string>* judged=nullptr,const vector<array<bool,2>>* resting=nullptr){
 const int n=len(rows),turnAt=n-1;vector<Row> r=rows;
 if(loop){const V gone=matching::xyz(rows.back(),0);r.clear();for(int k=0;k<3;k++)for(int t=0;t<turnAt;t++){Row x=rows[t];x[0]+=gone.x*k;x[1]+=gone.y*k;x[2]+=gone.z*k;r.push_back(x);}} // The middle round is judged.
 const auto p=parts(r);struct Mine:Stroke{int hand;Mine(Stroke s,int h):Stroke(s),hand(h){}};vector<Mine> mine;for(int h:{0,1})for(auto& s:strokes(p,2+h))if(!loop||(s.a>=turnAt&&s.a<2*turnAt))mine.push_back({s,h});
 if(moves)*moves=len(mine);set<string> ok={"alive holds"};if(!mine.empty())ok.insert({"trunk","settle","arcs","pace","soft stops","soft starts","natural speed"});if(any_of(mine.begin(),mine.end(),[](auto& s){return !s.hand;})&&any_of(mine.begin(),mine.end(),[](auto& s){return s.hand;}))ok.insert("hands differ");
 auto when=[&](const Mine& s){const int a=start+(loop?s.a%turnAt:s.a);return words::sideName(s.hand)+" hand "+to_string(a)+"-"+to_string(a+s.e-s.a);};
 auto where=[&](const vector<const Mine*>& v){vector<string> s;for(size_t i=0;i<v.size()&&i<3;i++)s.push_back(when(*v[i]));return to_string(v.size())+" of "+to_string(mine.size())+" hand moves, "+listed(s,", ")+(v.size()>3?"...":"");};
 auto laid=[&](const Mine& s,int t){return resting&&(*resting)[(loop?t%turnAt:min(t,n-1))][s.hand];};
 auto blow=[&](const Mine& s){return s.peak>5&&s.forward>.45f&&s.size>.45f&&p.at[s.e][2+s.hand].z>.55f;}; // Fast, forward, and ending well ahead of the shoulder.
 vector<Note> out;array<vector<const Mine*>,Traits> odd;array<vector<float>,Traits> usual;vector<const Mine*> hurried,sudden;
 for(auto& s:mine){
  vector<pair<float,const Stroke*>> near;for(auto& h:human)near.push_back({abs(logf(h.size/s.size))+abs(logf(float(h.e-h.a)/(s.e-s.a))),&h});
  const int k=min(200,len(near));if(k<50)break;nth_element(near.begin(),near.begin()+k-1,near.end());
  for(int j=0;j<Traits;j++){const float side=j==Stop||j==Go?1:-1;int as=0;vector<float> x;for(int i=0;i<k;i++){x.push_back(near[i].second->v[j]);as+=x.back()*side>=s.v[j]*side;}if(as<.01f*k){nth_element(x.begin(),x.begin()+k/2,x.end());odd[j].push_back(&s);usual[j].push_back(x[k/2]);}}
  if(laid(s,s.e+1))for(int j:{int(Settle),int(Stop)})if(!odd[j].empty()&&odd[j].back()==&s)odd[j].pop_back(),usual[j].pop_back();
  near.clear();for(auto& h:human)near.push_back({abs(logf(h.size/s.size)),&h});nth_element(near.begin(),near.begin()+k-1,near.end());int as=0;for(int i=0;i<k;i++)as+=near[i].second->e-near[i].second->a<=s.e-s.a;if(as<.005f*k)hurried.push_back(&s);
  if(blow(s)){ok.insert("wind-up");if(s.wind<.02f)sudden.push_back(&s);}
 }
 auto enough=[&](size_t c){return c&&c>=.2f*mine.size();};
 auto trait=[&](int j,const string& name,const string& text,const string& fix,function<string(const Mine&,float)> show){ // What follows an arrival in people is their next move, no measure of a settle.
 if(!enough(odd[j].size()))return;const Mine& s=*odd[j][0];
  out.push_back({name,text+" ("+where(odd[j])+"). Here "+show(s,s.v[j])+(j==Settle?"":", in people usually "+show(s,usual[j][0]))+".",fix,float(odd[j].size())/mine.size()});};
 auto percent=[](const Mine&,float x){return whole(x*100)+"%";};
 trait(Trunk,"trunk","Only the arm works, the trunk does not follow","Turn and lean the trunk a little toward the hand, starting 2-4 frames before it: twist and lean in act; or lock_foot on both feet, rotate_bone on pelvis, spine_01 and spine_03, then solve_ik to put the hand back on its goal.",[](const Mine&,float x){return whole(x)+" degrees of trunk";});
 if(!out.empty()&&none_of(odd[Trunk].begin(),odd[Trunk].end(),[&](auto* s){return blow(*s);}))out.back().text+=" Those are sports and fights: 3 to 8 degrees are enough for a calm gesture.";
 trait(Settle,"settle","The hand freezes the moment it arrives","Let it pass its goal by 1-3 cm and come back over 4-8 frames, or run humanize_motion.",[&](const Mine& s,float x){const float d=x*s.size*arm;return (d<1?string("less than 1 cm"):cm(d))+" of movement in the 8 frames after";});
 trait(Arc,"arcs","The hand goes in a straight line, like a machine","Add a key halfway, off the line on the outside of the elbow, or set the halfway goal in solve_ik_track.",[&](const Mine& s,float x){const float d=x*s.size*arm;return (d<1?string("less than 1 cm"):cm(d))+" off the straight line";});
 trait(Even,"pace","The hand moves at one constant speed","Give it a slow start and a slow end with edit_curve cubic, or remove the keys between the main poses.",[](const Mine&,float x){return "a top speed of "+whole(x*100)+"% of the mean";});
 trait(Stop,"soft stops","The hand stops dead","Spread the stop over 3-5 frames with one more key near the end. Fine for a blow that lands.",[&](const Mine& s,float x){return percent(s,x)+" of the speed lost in one frame";});
 trait(Go,"soft starts","The hand starts at full speed","Lead in over 2-4 frames, or pull it back a little first. Fine for a body that is hit.",[&](const Mine& s,float x){return percent(s,x)+" of the speed gained in one frame";});
 if(enough(hurried.size()))out.push_back({"natural speed","Too quick for a person ("+where(hurried)+"): "+cm(hurried[0]->size*arm)+" in "+to_string(hurried[0]->e-hurried[0]->a)+" frames.","Give the move more frames.",float(hurried.size())/mine.size()});
 if(!sudden.empty())out.push_back({"wind-up","A blow starts without wind-up ("+where(sudden)+"): it goes straight forward from where it was.","Draw the hand back 5-15 cm and turn the shoulders away over the 4-8 frames before.",.5f+float(sudden.size())/mine.size()});
 // Both hands as in a mirror, on the same frames.
 vector<string> twin;for(auto& x:mine)for(auto& y:mine)if(!x.hand&&y.hand&&abs(x.a-y.a)<2&&abs(x.e-y.e)<2&&!laid(x,x.e+1)&&!laid(y,y.e+1)){float off=0;for(int t=x.a;t<=min(x.e,y.e);t++){V d=p.at[t][3]-p.at[x.a][3];d.x=-d.x;off=max(off,Vector3Distance(p.at[t][2]-p.at[x.a][2],d));}if(off<.15f*max(x.size,y.size))twin.push_back(when(x).substr(10));}
 if(!twin.empty()){const float share=float(twin.size())*2/mine.size();if(twin.size()>3)twin.resize(3);out.push_back({"hands differ","Both hands make the same move, as in a mirror, on the same frames ("+listed(twin,", ")+"). None of these people ever did.","Delay one hand by 2-4 frames, or give it a slightly different place.",share*.8f});}
 // Parts that all start, or all stop, together.
 vector<float> starts,ends;const int all=len(p.at);
 for(auto& s:mine){vector<float> a,b;for(int j=0;j<6;j++){const int from=max(0,s.a-8),to=min(all-1,s.e+8);auto v=[&](int t){return Vector3Distance(p.at[t][j],p.at[t+1][j])*30;};int top=from;for(int t=from;t<to;t++)if(v(t)>v(top))top=t;const float m=v(top);if(m<.35f)continue;int lo=top,hi=top;while(lo>from&&v(lo-1)>.2f*m)lo--;while(hi+1<to&&v(hi+1)>.2f*m)hi++;a.push_back(lo);b.push_back(hi);}
  auto spread=[](vector<float>& x){float m=0,d=0;for(float y:x)m+=y/x.size();for(float y:x)d+=(y-m)*(y-m)/x.size();return sqrtf(d);};if(a.size()>=3)starts.push_back(spread(a)),ends.push_back(spread(b));}
 auto middle=[](vector<float> x){nth_element(x.begin(),x.begin()+x.size()/2,x.end());return x[x.size()/2];};
 if(starts.size()>=3){ok.insert("overlap");const bool go=middle(starts)<1,stop=middle(ends)<1;if(go||stop)out.push_back({"overlap",string("Every part of the body ")+(go&&stop?"starts and stops":go?"starts":"stops")+" on the same frame. In people the hips, trunk and hands follow each other by 2-6 frames.","Shift the keys: hips first, trunk 2 frames later, arms 2 more, hands last.",.7f});}
 // Holds with nothing alive in them.
 vector<pair<int,int>> frozen;for(int t=0;t+24<n;t++){float most=0;for(int j=0;j<6&&most<.006f;j++){V lo=p.at[t][j],hi=lo;for(int u=t;u<=t+24;u++){lo=Vector3Min(lo,p.at[u][j]);hi=Vector3Max(hi,p.at[u][j]);}const V d=hi-lo;most=max({most,d.x,d.y,d.z});}
  if(most<.006f){if(!frozen.empty()&&t<=frozen.back().second)frozen.back().second=t+24;else frozen.push_back({t,t+24});}}
 if(!frozen.empty()){int total=0;vector<string> s;for(auto& [a,b]:frozen){total+=b-a;if(s.size()<4)s.push_back(to_string(start+a)+"-"+to_string(start+b));}out.push_back({"alive holds","A statue: nothing at all moves on frames "+listed(s,", ")+(frozen.size()>4?"...":"")+". People never stop breathing and shifting their weight.","Run humanize_motion over it, or drift the hips and trunk by 1-2 cm.",min(1.f,.3f+float(total)/n)});}
 sort(out.begin(),out.end(),[](auto& x,auto& y){return x.share>y.share;});if(judged){for(auto& x:out)ok.erase(x.name);*judged=ok;}return out;
}
J critique(int start,int end){
 if(end-start<8)fail("critique needs at least 9 frames");
 float arm;const auto rows=rowsOf(start,end,arm);int moves=0;set<string> good;const int n=end-start+1;
 vector<array<bool,2>> resting(n);vector<array<float,2>> fold(n,{-1,-1});array<bool,2> mould{};
 try{words::Teller tell;vector<array<V,2>> palm(n);vector<V> hip(n);array<vector<Q>,2> first;const auto joint=boneIndex();
  for(int i=0;i<n;i++){update(start+i);hip[i]=worldPos(tell.body.id("pelvis"));const bool joined=Vector3Distance(tell.palmAt(0),tell.palmAt(1))<.6f*tell.body.head;
   for(int h:{0,1}){palm[i][h]=tell.palmAt(h);const string on=tell.hand(h);resting[i][h]=joined||on.rfind("on the ",0)==0||on.rfind("crossed",0)==0||palm[i][h].y<tell.body.ankle+.08f*tell.body.leg;fold[i][h]=folded(h);
    vector<Q> q;for(auto f:{"index_01","index_02","pinky_01","thumb_01"})if(auto b=joint.find(f+string(h?"_r":"_l"));b!=joint.end())q.push_back(bones[b->second].local.rotation);if(!i)first[h]=q,mould[h]=!q.empty();else for(size_t b=0;b<q.size();b++)mould[h]=mould[h]&&rag::degreesOf(mul(q[b],invQ(first[h][b])))<.5f;}}
  // Held by something that does not move while the body does.
  for(int i=0;i+8<n;i++)for(int h:{0,1})if(Vector3Distance(palm[i][h],palm[i+8][h])*factor<1&&Vector3Distance(hip[i],hip[i+8])*factor>3)resting[i][h]=true;
 }catch(exception&){}update(frame);
 const auto found=notes(rows,looping&&start==0&&end==last,start,arm,people(),&moves,&good,&resting);
 J list=J::array();for(auto& n:found)list.push_back(n.text+" "+n.fix);
 if(n>=45&&(mould[0]||mould[1]))list.push_back(string(mould[0]&&mould[1]?"Both hands keep":mould[0]?"The left hand keeps":"The right hand keeps")+" the same fingers on every frame, like a mould. hand_motion motion=alive makes them live: shape=relaxed, or fist in a fight.");
 {vector<string> open;const auto p=parts(rows);for(int h:{0,1})for(auto& s:strokes(p,2+h))if(s.peak>5&&s.forward>.45f&&s.size>.45f&&p.at[s.e][2+h].z>.55f&&fold[s.e][h]>=0&&fold[s.e][h]<.12f)open.push_back(words::sideName(h)+" "+to_string(start+s.a)+"-"+to_string(start+s.e));
  if(!open.empty())list.push_back("The hand is open on a fast blow ("+listed(open)+"). If it is a punch, close it: hand_motion motion=alive shape=fist.");}
 if(!moves)list.push_back("No hand moves far enough to be compared, only the stillness was judged.");
 set<string> subjects;for(auto& c:matching::database())subjects.insert(c.id.substr(0,2));
 return {{"character",cast[who].name},{"notes",list},{"hand_moves_like_people",good},{"compared",to_string(moves)+" hand moves with "+to_string(people().size())+" of "+to_string(subjects.size())+" people filmed walking, running and fighting, and in sports"},{"not_judged","stance, legs, balance, face, emotion and meaning: no note is not a verdict that the motion is good. A robot, a comic or a very stylised character can break these on purpose"}};
}
}
