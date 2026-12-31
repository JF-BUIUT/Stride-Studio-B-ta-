#include "view.hpp"
#include "retarget.hpp"
#include "pose.hpp"
#include "fingers.hpp"
#include "goals.hpp"
#include "body.hpp"
#include "ragdoll.hpp"
#include "check.hpp"
#include "perception.hpp"
#include "gesture.hpp"
#include "footwork.hpp"
#include "live.hpp"
#include "matching.hpp"
#include "steer.hpp"
#include "words.hpp"
#include "poses.hpp"
#include "stance.hpp"
#include "self_contact.hpp"
#include "outfits.hpp"
#include "sports.hpp"
double connected=-100;
deque<State> history,future;
bool unsaved(){return revision!=doc->saved;}
void newDocument(string name,string file,bool clean){doc=make_shared<Document>(Document{name,file,clean?revision:-1});}
void push(deque<State>& stack,State s){
 stack.push_back(move(s));size_t keys=0;for(auto& h:stack)keys+=h.keys;
 while(stack.size()>60||(stack.size()>1&&keys>4000000)){keys-=stack.front().keys;stack.pop_front();} // About 400 MB at most.
}
// Before a gesture that changes things over several frames. A single change uses edit.
void remember(State before){
 static long count=0;push(history,move(before));future.clear();revision=++count;playing=false;
}
void remember(){remember(state());}
// Run f as one undo step, or change nothing at all if it throws.
template<class F> auto edit(F f){
 struct Step{
 State before=state();int errors=uncaught_exceptions();
 ~Step(){if(uncaught_exceptions()>errors)recall(move(before));else remember(move(before));}
 } step;
 return f();
}
// The same for a button, once the frame is drawn.
void act(function<void()> f){later([f]{edit(f);});}
// Undo from history to future, redo the other way.
bool travel(deque<State>& from,deque<State>& to){
 if(from.empty())return false;
 push(to,state());const int was=who;recall(move(from.back()));from.pop_back();playing=false;
 if(&from==&future&&to.back().cast.size()==cast.size())selectActor(was); // Redo shows the character that was edited.
 say(&from==&history?"Annulé":"Rétabli");return true;
}
string fresh(string base,string ext){
 string path="exports/"+base+ext;
 for(int i=1;fs::exists(fs::u8path(path));i++)path="exports/"+base+"_"+to_string(i)+ext;
 return path;
}
// Announce a file just written, with a button to show it. Returns its full path.
string written(const string& path,const string& what){
 const auto p=fs::absolute(fs::u8path(path));say(what+"   /   "+p.filename().u8string());return folder=p.u8string();
}
string save(string path){
 ofstream out(fs::u8path(path));out.exceptions(ios::badbit|ios::failbit);out<<sceneData().dump();out.close();
 doc->saved=revision;return written(path,"Enregistré");
}
string exportClip(string name){
 auto path=fresh(name.empty()?cast.size()>1?cast[who].name:"Motion":name,".fbx");
 exportFBX(path);return written(path,cast.size()>1?cast[who].name+" exporté":"Exporté");
}
void loadFile(string path,bool clip=false){
 auto p=fs::u8path(path);const string ext=lower(p.extension().string());const bool project=ext==".stride",clean=!unsaved();
 if(!project&&ext!=".fbx")fail("Format attendu : .fbx ou .stride");
 edit([&]{
 if(ext==".fbx"){int end=last;importRig(path);if(clip)importClip();fitScene(end);return;}
 ifstream input(p);if(!input)fail("Fichier introuvable : "+path);
 J data;try{data=J::parse(input);}catch(exception&){fail("Fichier .stride illisible : "+path);}
 restoreScene(data);
 });
 showBone();
 if(project||cast.size()==1)newDocument(p.stem().u8string(),project?path:"",project||clean); // An FBX replaces one character of a larger scene.
 say("Chargé   /   "+p.filename().u8string());
}
J retarget(){
 J result=edit(transferPlayer);
 say(TextFormat("Transféré sur le joueur Fortnite   /   écart aux chevilles %.1f cm",result["max_ankle_error_cm"].get<double>()));
 return result;
}
// The standing pose every Fortnite player returns to, from the user's own export (see fortnite_porting.py).
const char* idleClip="exports/fortnite/NoWep_Stand_Idle_Loop.fbx";
bool hasIdle(){static const bool found=fs::exists(idleClip);return found;}
Pose idlePose(){
 static Pose pose;
 if(pose.empty()){
 if(!hasIdle())fail("Animation d'attente absente : exporte-la avec Fortnite Porting (voir GUIDE.md)");
 struct Back{State before=state();~Back(){recall(move(before));}} back;
 importRig(idleClip);importClip();transferPlayer();pose=capture(0);
 }
 return pose;
}
// A player that has no animation yet starts like in the game.
void standReady(){
 if(source==playerProfile&&hasIdle())paste({idlePose(),0,source},0,false);
 showBone();
}
// One character alone: the player standing like in the game, or the test mannequin running.
void newScene(bool player){
 const bool clean=!unsaved();
 edit([&]{
 while(cast.size()>1)removeActor(0);
 cast[0].name="Joueur";place(cast[0],0,0,0);looping=false;
 if(!player){demo();return;}
 loadPlayer();standReady();
 });
 newDocument(player?"Sans titre":"Course","",clean);
}
// Cut a track to start..end without changing its motion: slopes near a cut used to come from keys that are gone.
void cutTrack(Track& keys,Curves& curves,int start,int end){
 if(keys.empty())return;
 const Track old=keys;const Curves bends=curves;keys.clear();curves.clear();
 auto bend=[&](int t){auto c=bends.find(t);return c==bends.end()?array<Tangent,6>{}:c->second;};
 auto slope=[&](int t,int j){const double h=1e-3;return (between(old,bends,t+h)[j]-between(old,bends,t-h)[j])/(2*h);};
 for(int t=start;t<=end;t++){
 const auto k=old.find(t);const bool first=t==start,held=looping||(first?old.begin()->first<t:old.rbegin()->first>t);
 if(k!=old.end()){keys[t-start]=k->second;if(bends.count(t))curves[t-start]=bends.at(t);}
 else if((first||t==end)&&held){
 auto l=old.lower_bound(t);l=l==old.begin()?prev(old.end()):prev(l);auto c=bend(l->first);
 for(int j=0;j<6;j++)if(!first||(c[j].mode!="step"&&c[j].mode!="linear")){const double m=slope(t,j);c[j]={"cubic",m,m};}
 keys[t-start]=between(old,bends,t);curves[t-start]=c;
 }}
 if(keys.empty()){keys[0]=between(old,bends,start);return;}
 const Track cut=keys;const Curves shapes=curves;
 for(auto k=cut.begin();k!=cut.end();k++)if(auto o=old.find(k->first+start);o!=old.end())for(int j=0;j<6;j++){
 if(bend(o->first)[j].mode!="smooth")continue;
 const double m=flow(old,bends,o,j);if(abs(m-flow(cut,shapes,k,j,false))>1e-9)curves[k->first][j]={"cubic",m,m};
 }
}
// Keep frames start to end, which become 0 to end-start.
void trim(int start,int end){
 validTime(start);validTime(end);if(end<=start)fail("Il faut garder au moins deux images");
 if(start==0&&end==last)return;
 everyone([&](int){
 for(auto& b:bones){
 cutTrack(b.keys,b.curves,start,end);
 for(auto& [name,keys]:b.over){Curves none;cutTrack(keys,none,start,end);} // shortcut: layer keys have no slopes, a cut between two of them changes the correction slightly.
 const auto pins=b.pins;b.pins.clear();
 for(auto p:pins)if(p.start<=end&&p.end>=start){
 p=p.from(max(p.start,start));p.end=min(p.end,end)-start;p.start-=start;b.pins.push_back(p);
 }}
 for(int i=len(layers)-1;i>=0;i--){
 auto& l=layers[i];if(l.end+l.out<start||l.start-l.in>end){dropLayer(i);continue;}
 if(l.end<start||l.start>end){ // Only a fade remains: its keys take the strength it has at the cut.
 const double w=weight(l,l.end<start?start:end);
 for(auto& b:bones)if(auto it=b.over.find(l.name);it!=b.over.end())for(auto& [t,p]:it->second){for(int j=3;j<6;j++)p[j]*=w;p=nearEuler(ufbx_quat_slerp({0,0,0,1},quatOf(p),w),p);}
 if(l.end<start)l.out-=start-l.end;else l.in-=l.start-end;
 }
 l.start=clamp(l.start,start,end)-start;l.end=clamp(l.end,start,end)-start;
 }});
 looping=false;last=end-start;frame=clamp(frame-start,0,last);
}
// Play in a loop: the last pose, if any, becomes the first one again.
void setLoop(bool on){
 looping=on;if(!on)return;
 auto join=[](Track& keys){if(keys.count(0)&&keys.count(last)){P p=keys[0];for(int j=0;j<3;j++)p[j]=nearTurn(p[j],keys[last][j]);keys[last]=p;}};
 everyone([&](int){for(auto& b:bones){join(b.keys);for(auto& [name,keys]:b.over)join(keys);}});
}
J castList(){J out=J::array();for(auto& a:cast)out.push_back({{"name",a.name},{"x",a.x},{"z",a.z},{"yaw",a.yaw}});return out;}
// Enough digits for an animator, not for a page of noise.
template<class T> J tidy(const T& values){J out=J::array();for(double x:values)out.push_back(round(x*1e4)/1e4+0.);return out;}
J inspect(const vector<string>& only,bool keys){
 update(frame);J list=J::array();
 for(int i=0;i<len(bones);i++){
 auto& b=bones[i];auto q=b.orientation;P p=sample(b,frame);
 if(!only.empty()&&find(only.begin(),only.end(),b.name)==only.end())continue;
 list.push_back({{"name",b.name},{"parent",b.parent},{"pose",tidy(p)},{"turn",tidy(toBody(i,p))},{"world_cm",tidy(xyz(worldPos(i)))},{"world_xyzw",tidy(array<double,4>{q.x,q.y,q.z,q.w})},{"solved_pose",tidy(shownPose(i,p))}});
 }
 for(auto& name:only)findBone(name);
 J info=motionData(keys);if(keys)info["keys"]=tracks();else info.erase("curves");
 info.update({{"bones",list},{"fps",30},{"frame",frame},{"end",last},{"loop",looping},{"source",source},{"playing",playing},{"character",cast[who].name},{"characters",castList()},{"layer",active<0?"":layers[active].name}});
 return info;
}
J done(){return {{"ok",true},{"selected",cast[who].name},{"frame",frame},{"end",last},{"bones",bones.size()},{"layer",active<0?"":layers[active].name},{"fbx_clips",scene?scene->anim_stacks.count:0}};}
// Edits: each runs inside one undo step.
J change(const string& op,const J& req){
 auto time=[&](const char* k){int t=req.at(k);validTime(t);return t;};
 auto point=[&](const J& j){return j.is_null()?optional<V>{}:optional<V>{readVec(j)};};
 if(op=="actor"){
 string name=req.at("name");bool known=false;for(auto& a:cast)known=known||a.name==name;
 const bool copy=req.at("copy");const int from=who;
 if(known&&copy)fail("copy sert seulement à créer un personnage");
 if(known)selectActor(findActor(name));else{addActor(name,copy);placeFacing(cast[who],cast[from]);}
 auto& a=cast[who];auto field=[&](const char* k,float old){return req.at(k).is_null()?old:req.at(k).get<float>();};
 place(a,field("x",a.x),field("z",a.z),field("yaw",a.yaw));
 }
 if(op=="delete_actor")removeActor(findActor(req.at("name")));
 if(op=="actor"||op=="delete_actor")return {{"selected",cast[who].name},{"characters",castList()}};
 if(op=="copy_pose"){
 int from=time("source"),to=time("target");
 J result=paste({capture(from),from,source},to,req.at("mirror"));
 result["frame"]=frame=to;return result;
 }
 if(op=="environment"){
    cast[who].solids=readSolids(req.at("boxes"));
    return {{"boxes",len(cast[who].solids)}};
 }
 if(op=="ragdoll"){
    rag::Options q{};q.start=time("start");q.end=time("end");q.bone=req.at("bone");
    q.speed=readVec(req.at("velocity"));q.kick=readVec(req.at("impulse"));q.attacker=req.at("attacker");
    q.hand=req.at("hand");q.gain=req.at("gain");
    q.correctContact=req.value("correct_contact",true);q.react=req.value("attacker_reacts",true);
    q.organic=organicLevel(req.value("organic",.8f));
    q.active=req.value("active",false);q.rise=req.value("get_up",true);q.balance=req.value("balance",1.f);
    return rag::bake(q);
 }
 if(op=="steer")return steer::play(req);
 if(op=="act")return words::act(req);
 if(op=="strike"){
  const int t=time("frame");const J missed=poses::strike(req.at("pose"),t,req.value("mirror",false),req.value("travel",10));
  words::Teller tell;const string said=tell.pose(t);update(frame=t);return {{"layer",poses::layerName},{"frame",t},{"pose",said},{"out_of_reach",missed}};
 }
 if(op=="hand_motion")return hand::play(req);
 if(op=="play"){const sports::Pack made=req.contains("file")?sports::readPack(req["file"]):sports::Pack{};const bool own=!made.clips.empty();
  auto out=sports::play(own?made:sports::pack(),own?made.clips[0]:sports::named(req.at("motion")),req.at("start"),req.at("times"),req.at("facing_deg"),req.at("partner"),req.value("feet","original"));
  if(req.value("self_collision",false)&&req.at("partner")==""){
     auto report=selfcontact::fix(out.at("start"),out.at("end"),.4f);
     out["self_contact"]=report;
     if(report.at("satisfied").get<bool>())selectLayer(out.at("layer"));
  }
  return out;}
 if(op=="separate")return rag::separate(time("start"),req.at("end").is_null()?last:time("end"));
 if(op=="humanize"){
    body::Request q{};
    q.start=time("start");q.end=req.at("end").is_null()?last:time("end");
    q.polish=true;q.organic=organicLevel(req.value("organic",.8f));
    q.limit=req.value("limit",8.f);q.partner=req.value("partner","");
    q.preserve=req.value("preserve_hands",true);q.details=req.value("details",true);
    return body::bakeMotion(q);
 }
 if(op=="body_ik"||op=="body_physics"){
    body::Request q{};
    q.start=time("start");q.end=time("end");q.feet=req.at("feet");q.limit=req.at("limit");
    q.organic=organicLevel(req.value("organic",.8f));
    q.dynamic=op=="body_physics";q.holdHands=req.value("hold_hands",false);
    if(q.dynamic){
       q.impulse=readVec(req.at("impulse"));q.strength=req.at("strength");
       q.hz=req.at("hz");q.damping=req.at("damping");
    }else for(auto& goal:req.at("targets")){
       int i=findBone(goal.at("bone"));
       if(q.targets.count(i))fail("Duplicate IK target");
       q.targets[i]={readVec(goal.at("point")),point(goal.at("pole"))};
    }
    return body::bakeMotion(q);
 }
 if(op=="cloth"){
    if((!scene||sceneSkin().fabric.empty())&&!req.contains("triangles")&&!req.contains("highlight"))fail("No StrideRig garment");
    auto& c=cast[who].cloth;c.read(req);
    return c.data();
 }
 if(op=="face"){
 string event=req.at("expression");
 if(!set<string>{"blink","blink_l","blink_r","smile","brows","press","neutral"}.count(event))fail("Unknown expression");
 faceKey(event,time("frame"),req.at("strength"));return {{"ok",true}};
 }
 if(op=="hand"){
 int t=time("frame");string side=req.at("side");
 for(string s:{"l","r"})if(side=="both"||side==(s=="l"?"left":"right"))setHand(req.at("pose"),s,t,req.at("blend"));
 frame=t;return {};
 }
 auto goal=[&](const J& g){return Goal{readVec(g.at("target")),point(g.at("bend")),point(g.at("turn")),g.at("pivot"),g.at("near"),g.at("near_turns")};};
 if(op=="ik_track"){
 int i=findBone(req.at("bone"));auto& goals=req.at("goals");
 if(!goals.is_array()||goals.empty()||goals.size()>3601)fail("goals : 1 à 3601 cibles");
 map<int,Goal> path;for(auto& g:goals)path[g.at("frame")]=goal(g);
 array<float,2> v=req.at("velocity");return reachTrack(i,path,req.at("every"),{v[0],0,v[1]},req.value("organic",.8f));
 }
 if(op=="step"){
 const array<float,2> to=req.at("to");const J& turn=req.at("turn");
 return stepFoot(findBone(req.at("bone")),req.at("start"),req.at("end"),{to[0],0,to[1]},turn.is_null()?optional<float>{}:turn.get<float>(),req.at("height"));
 }
 if(op=="ik"||op=="pin"||op=="unpin"||op=="rotate"||op=="curve"){
 int i=findBone(req.at("bone")),t=time("frame");
 J result={{"ok",true},{"frame",t},{"bone",bones[i].name}};
 if(op=="ik"){const auto g=goal(req);result["error_cm"]=reachGoal(Limb(i),t,g,{},g.pivot!="ankle",organicLevel(req.value("organic",.8f)));result["extension_percent"]=extension(i);if(const float d=result["error_cm"];d>2)result["out_of_reach"]="It stops "+to_string(int(roundf(d)))+" cm short, the limb is straight: bring the body closer first.";}
 if(op=="rotate")rotateBone(i,t,req.at("axis"),req.at("degrees"),req.at("world"));
 if(op=="unpin")unpin(i,t,req.at("end"));
 if(op=="curve"){
 int ch=channelIndex(req.at("channel"));P p=baseSample(bones[i],t);
 if(!req.at("value").is_null())p[ch]=req.at("value").get<double>();
 if(!isfinite(p[ch])||abs(p[ch])>1e6)fail("Valeur invalide");
 bones[i].keys[t]=p;setCurve(bones[i],t,ch,{req.at("mode"),req.at("in_slope"),req.at("out_slope")});result["value"]=p[ch];
 }
 if(op=="pin"){
 optional<float> height;if(!req.at("height").is_null())height=req.at("height").get<float>();
 int end=req.at("end");array<float,2> drift=req.at("velocity");update(t);plant(i,t,end,height,point(req.at("bend")),{drift[0],0,drift[1]});
 const Pin pin=*activePin(i,t);float worst=0;
 for(int f=t;f<=end;f++){update(f);worst=max(worst,Vector3Distance(worldPos(i),pin.at(f)));}
 result["target"]=xyz(pin.target);result["max_error_cm"]=worst;
 }
 sel=i;frame=t;update(t);result["world_cm"]=xyz(worldPos(i));return result;
 }
 if(op=="keys"){
 const auto keys=readKeys(req.at("keys"),req.at("space")=="body",req.at("relative"));const bool clear=req.at("clear");
 if(active<0)applyKeys(keys,clear);
 else{if(clear)for(auto& b:bones)editTrack(b).clear();for(auto& k:keys)setKey(bones[k.bone],k.frame,k.values);}
 set<string> held;for(auto& k:keys)if(holder(k.bone,k.frame)>=0)held.insert(bones[k.bone].name);
 J r=done();if(!held.empty())r["held_by_lock"]=held;return r;
 }
 if(op=="delete_keys"){
 const int start=time("start"),end=time("end");int count=0;if(end<start)fail("Plage invalide");
 vector<int> which;for(string name:req.at("bones"))which.push_back(findBone(name));
 if(which.empty())for(int i=0;i<len(bones);i++)which.push_back(i);
 for(int i:which)for(int t=start;t<=end;t++)if(track(bones[i]).count(t)){dropKey(bones[i],t);count++;}
 J r=done();r["deleted"]=count;return r;
 }
 if(op=="idle")for(int t:req.at("frames")){validTime(t);paste({idlePose(),t,source},t,false);}
 else if(op=="trim")trim(req.at("start"),req.at("end"));
 else if(op=="layer"){ // Unspecified settings stay as they are.
 Layer l;l.name=req.at("name");l.start=-1;for(auto& old:layers)if(old.name==l.name)l=old;
 if(l.start<0&&(req.at("start").is_null()||req.at("end").is_null()))fail("Nouveau calque : indiquer start et end");
 auto field=[&](const char* k,auto& v){if(!req.at(k).is_null())v=req.at(k).get<decay_t<decltype(v)>>();};
 field("start",l.start);field("end",l.end);field("fade_in",l.in);field("fade_out",l.out);field("visible",l.on);putLayer(l);
 }
 else if(op=="delete_layer")dropLayer(findLayer(req.at("name")));
 else if(op=="duration"){
 int n=req.at("end");if(n<1||n>3600)fail("Durée : 1 à 3600 images");
 if(n<sceneEnd())fail("Des clés, appuis ou calques vont jusqu'à l'image "+to_string(sceneEnd())+". Utiliser trim pour couper");
 last=n;frame=min(frame,last);if(!req.at("loop").is_null())setLoop(req.at("loop"));
 }
 else fail("Commande inconnue");
 return {};
}
J command(const J& req);
#include "coach.hpp"
J command(const J& req){
 const string op=req.at("op");
 if(op=="cursor")return sense::cursor();
 if(op=="play"&&((req.contains("revision")&&req["revision"]!=revision)||
    (req.contains("actor")&&req["actor"]!=cast[who].name)))
    fail("Scene or selected actor changed during generation. No animation applied.");
 if(steer::live&&op!="live")steer::stop();
 if(op=="live")return sense::feed(req.at("after"));
 if(op=="observe")return sense::scan(req);
 if(op=="outfit"){
    if(!req.at("name").is_null()){auto before=state();dress(req.at("name")=="usual"?"":req.at("name").get<string>());remember(move(before));update(frame);}
    return {{"outfit",outfit.empty()?"usual":outfit},{"available",outfits()}};
 }
 if(op=="check_outfits"&&!req.value("fix",false))return wear::check(req.at("start"),req.at("end").is_null()?last:req.at("end").get<int>());
 if(op=="library")return matching::library(req.value("details",false));
 if(op=="self_contact"||op=="match"||op=="gesture"||op=="footwork"||op=="check_outfits"){
    auto before=state();const bool play=playing;J result;
    try{
       result=op=="check_outfits"?wear::mend(req.at("start"),req.at("end").is_null()?last:req.at("end").get<int>()):op=="self_contact"?selfcontact::request(req):op=="match"?matching::bake(req):op=="gesture"?sense::gesture(req):sense::footwork(req);
       if(op=="match"&&req.value("self_collision",false)){
          int a=req.at("start"),b=req.at("end").is_null()?last:req.at("end").get<int>();
          result["self_contact"]=selfcontact::fix(a,b,.4f);
          selectLayer(result.at("layer"));
          result["motion"]=sense::scan({{"start",a},{"end",b},{"focus",result.at("motion").at("focus")},{"ground_velocity",{0.f,req.at("in_place").get<bool>()?-result.at("requested_cm_s").get<float>()/30:0.f}}});
       }
    }
    catch(...){recall(move(before));playing=play;update(frame);throw;}
    bool commit=!req.value("preview",false)&&result.at("satisfied").get<bool>();
    if(commit)remember(move(before));
    else{recall(move(before));playing=play;update(frame);}
    result["committed"]=commit;result["revision"]=revision;
    if(result.contains("motion"))result["motion"]["revision"]=revision;
    if(commit&&result.contains("after"))result["after"]["revision"]=revision;
    if(!commit&&!result.contains("reason"))result["reason"]=result["satisfied"].get<bool>()?"preview":"Target or ankle tolerance exceeded. Move closer or change the target.";
    return result;
 }
 auto time=[&](const char* k){int t=req.at(k).is_null()?string(k)=="end"?last:frame:req.at(k).get<int>();validTime(t);return t;};
 if(op=="image"){
 int t=time("frame");string focus=req.at("bone");
 const string view=req.at("view");vector<pair<int,string>> shots;
 for(string v:view=="front_side"?vector<string>{"front","side"}:vector<string>{view})shots.push_back({t,v});
 return {{"png",sheet(shots,640,720,2,focus.empty()?-1:findBone(focus),req.at("solo"))}};
 }
 if(op=="film"){
 vector<int> frames=req.at("frames");int n=len(frames);
 if(frames.empty()){
 const int start=time("start"),end=time("end");n=req.at("count");
 if(end<=start||n<2)fail("Planche : 2 à 12 images sur une plage croissante");
 for(int i=0;i<n&&i<13;i++)frames.push_back(start+int(round((end-start)*double(i)/(n-1))));
 }
 if(n>12)fail("Planche : 12 images au maximum");
 for(int t:frames)validTime(t);
 const string view=req.at("view");vector<pair<int,string>> shots;
 for(string v:view=="side_front"?vector<string>{"side","front"}:vector<string>{view})for(int t:frames)shots.push_back({t,v});
 return {{"png",view=="side_front"?sheet(shots,300,420,n):sheet(shots,420,420,min(n,4))}};
 }
 if(op=="check"){array<float,2> v=req.at("ground_velocity");return checkMotion(time("start"),time("end"),{v[0],0,v[1]});}
 if(op=="find")return sports::find(req.value("query",""),req.value("most",10));
 if(op=="goals")return coach::goals(req.at("goals"));
 if(op=="critique")return coach::critique(time("start"),time("end"));
 if(op=="tell")return words::Teller().motion(time("start"),time("end"));
 if(op=="sample"){
 const int start=time("start"),end=time("end"),step=req.at("step");if(step<1||end<start)fail("Plage invalide");
 map<string,int> at;for(string name:req.at("bones"))at[name]=findBone(name);
 J out={{"frames",J::array()},{"world_cm",J::object()}};
 for(int t=start;t<=end;t+=step){update(t);out["frames"].push_back(t);for(auto& [name,i]:at){J p=J::array();for(float x:xyz(worldPos(i)))p.push_back(round(x*100.)/100);out["world_cm"][name].push_back(p);}}
 update(frame);return out;
 }
 if(op=="locate"){
 const int i=findActor(req.at("name")),t=time("frame"),home=who;J at=J::object();
 everyone([&](int k){if(k==i){update(t);for(int j=0;j<len(bones);j++)at[bones[j].name]=tidy(xyz(across(cast[i],cast[home],worldPos(j))));update(frame);}});
 return at;
 }
 if(op=="cloth_info"){
    J data=cast[who].cloth.data();data["garments"]=scene?sceneSkin().garments:vector<string>{};return data;
 }
 if(op=="inspect")return inspect(req.at("bones"),req.at("keys"));
 if(op=="save"||op=="export"){
 string name=req.at("name");if(name.find_first_of("\\/:*?\"<>|")!=string::npos||name.size()>60)fail("Nom de fichier invalide");
 return {{"path",op=="export"?exportClip(name):save(fresh(name.empty()?"Motion":name,".stride"))}};
 }
 if(op=="select_actor"){selectActor(findActor(req.at("name")));update(frame);return {{"selected",cast[who].name},{"characters",castList()}};}
 J result;
 if(op=="undo"){if(!travel(history,future))fail("Rien à annuler");}
 else if(op=="redo"){if(!travel(future,history))fail("Rien à rétablir");}
 else if(op=="select_layer")selectLayer(req.at("name"));
 else if(op=="seek"){int t=time("frame");string name=req.at("bone");if(!name.empty())sel=findBone(name);frame=t;playing=req.at("play");}
 else if(op=="new")newScene(req.at("rig")=="fortnite"); // This and the next two make their own undo step.
 else if(op=="load")loadFile(req.at("path"),req.at("clip"));
 else if(op=="retarget")result=retarget();
 else result=edit([&]{return change(op,req);});
 update(frame);
 return result.is_null()?done():result;
}
// Requests arrive as files: .req when ready, .run while Stride works on it, .out for the answer.
void rpc(){
 static double poll=-1;if(GetTime()<poll)return;poll=GetTime()+.032;
 for(auto& f:fs::directory_iterator(".bridge-player")){
 if(f.path().extension()!=".req")continue;
 auto stem=f.path().stem().string();
 if(stem.size()!=32||stem.find_first_not_of("0123456789abcdef")!=string::npos)continue;
 const string base=".bridge-player/"+stem;J answer;error_code busy;
 fs::rename(f.path(),base+".run",busy);if(busy)continue; // Still held by the sender: retry at the next poll.
 try{ifstream in(base+".run");auto j=J::parse(in);in.close();connected=GetTime();answer=coach::told(j);
    // Sample in the same editor turn. A concurrent user edit cannot slip
    // between an action and the observation delivered with its receipt.
    if(j.contains("_follow")&&answer.is_object()){
       try{answer["observation"]=sense::scan(j.at("_follow"));}
       catch(exception& e){answer["observation"]={{"unavailable",e.what()},{"revision",revision}};}
    }
 }
 catch(exception& e){answer={{"error",e.what()}};}
 ofstream(base+".tmp")<<answer.dump(-1,' ',false,J::error_handler_t::replace);
 fs::rename(base+".tmp",base+".out");fs::remove(base+".run",busy);
 }
}
