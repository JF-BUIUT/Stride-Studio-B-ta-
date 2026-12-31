// Body volumes as capsules, in the character's own space.
struct Part{string name;V a,b;float r;};
vector<Part> volumes(const map<string,int>& at){
 vector<Part> out;
 auto add=[&](string name,string a,string b,float r,float s=0,float e=1){
 if(!at.count(a)||!at.count(b))return;
 V p=worldPos(at.at(a)),q=worldPos(at.at(b));out.push_back({name,Vector3Lerp(p,q,s),Vector3Lerp(p,q,e),r});};
 add("torso","pelvis","spine_03",13);add("torso","spine_03","neck_01",13.5,0,.6);
 // The skull extends above the head joint, along the neck.
 string neck=at.count("neck_02")?"neck_02":"neck_01";add("head",neck,"head",7.8,1.5,2.5);
 for(string s:{"_l","_r"}){
 add("upperarm"+s,"upperarm"+s,"lowerarm"+s,6);add("lowerarm"+s,"lowerarm"+s,"hand"+s,4.5);
 if(at.count("middle_01"+s))add("hand"+s,"hand"+s,"middle_01"+s,4.5,.4,1.15);else add("hand"+s,"lowerarm"+s,"hand"+s,4,1.1,1.35);
 add("thigh"+s,"thigh"+s,"calf"+s,10);add("calf"+s,"calf"+s,"foot"+s,6.5);add("foot"+s,"foot"+s,"ball"+s,4.5);
 }
 return out;
}
float gap(const Part& p,const Part& q){auto [a,b]=rag::closest(p.a,p.b,q.a,q.b);return Vector3Distance(a,b)-p.r-q.r;}
// The same scene in sentences, for an AI that reads better than it looks: what no body does, when it is worst and what to try. Worst first.
// seen is the rest of the report: crossings, slides and feet under the floor get their sentence too.
J problems(int start,int end,const J& seen){
 using rag::flat;using rag::degreesOf;
 struct Flaw{int start,end,worst;float size,score;V way;int other;string joint;};
 map<array<string,3>,vector<Flaw>> found; // By character, kind and joint.
 auto note=[&](const string& name,const string& kind,const string& joint,int t,float size,float limit,V way={},int other=-1,string limb=""){
 if(t<start||size<=limit)return;
 auto& v=found[{name,kind,limb.empty()?joint:limb}];const Flaw now{t,t,t,size,size/limit,way,other,joint};
 if(v.empty()||t>v.back().end+3)v.push_back(now);
 else{auto& f=v.back();const int first=f.start;if(now.score>f.score)f=now;f.start=first;f.end=t;}
 };
 const int n=len(cast),from=max(0,start-2);const string sides[]={"_l","_r"};
 const V none{INFINITY,0,0};vector<vector<V>> trunk(n,vector<V>(end-from+1,none)),hips(n,vector<V>(end-from+1));vector<vector<array<V,4>>> tips(n,vector<array<V,4>>(end-from+1)),aims=tips; // In the scene, and in the character's own space as the tools take them.
 vector<float> leg(n,1);
 everyone([&](int i){
 const string& me=cast[i].name;auto at=boneIndex();if(!at.count("pelvis")||!at.count("foot_l"))at=sourceMap();
 for(string s:{"pelvis","spine_03","neck_01","head","thigh_l","thigh_r","calf_l","calf_r","foot_l","foot_r","upperarm_l","upperarm_r","lowerarm_l","lowerarm_r","hand_l","hand_r"})if(!at.count(s))return; // Not a whole body: only the measures speak.
 update(0,true);map<string,Q> rest;map<string,V> home;for(auto& [k,b]:at)rest[k]=bones[b].orientation,home[k]=worldPos(b);
 auto spot=[&](const string& k){return worldPos(at.at(k));};
 auto turned=[&](const string& k){return mul(bones[at.at(k)].orientation,invQ(rest[k]));};
 leg[i]=(Vector3Distance(home["thigh_l"],home["calf_l"])+Vector3Distance(home["calf_l"],home["foot_l"]))*factor;
 const vector<pair<string,string>> links={{"thigh_l","pelvis"},{"thigh_r","pelvis"},{"calf_l","thigh_l"},{"calf_r","thigh_r"},{"foot_l","calf_l"},{"foot_r","calf_r"},{"upperarm_l","spine_03"},{"upperarm_r","spine_03"},{"lowerarm_l","upperarm_l"},{"lowerarm_r","upperarm_r"},{"hand_l","lowerarm_l"},{"hand_r","lowerarm_r"},{"head","spine_03"}};
 map<string,array<Q,2>> past;map<string,V> feet;V before{};
 for(int t=from;t<=end;t++){
 update(t);
 // Which way a bent knee or elbow points, read from the joints' places alone.
 for(auto& s:sides)for(bool knee:{true,false}){
 const string joint=(knee?"calf":"lowerarm")+s;const V top=spot((knee?"thigh":"upperarm")+s),mid=spot(joint),tip=spot((knee?"foot":"hand")+s);
 const Q back=invQ(turned(knee?"pelvis":"spine_03"));const V u=rotateV(back,unit(mid-top)),v=rotateV(back,unit(tip-mid)),line=unit(rotateV(back,tip-top));
 const float fold=acosf(clamp(Vector3DotProduct(u,v),-1.f,1.f))*RAD2DEG;note(me,"folded",joint,t,fold,155);
 if(fold<30||u.y>.5f)continue; // Straight or raised high, it has no side of its own.
 // Knee and elbow follow a plain swing of the limb; an elbow may also hang low and out, as in elbowDirection.
 const V now=unit(perpendicularTo(u-v,line));const float limit=knee?u.y>-.8f?105:78:95; // A raised thigh turns out much further, as in a round kick.
 auto off=[&](V side){side=unit(perpendicularTo(side,line));return atan2f(Vector3DotProduct(Vector3CrossProduct(now,side),line),Vector3DotProduct(now,side))*RAD2DEG;};
 float away=off(rotateV(alignV(V{0,-1,0},u),V{0,0,knee?1.f:-1.f}));if(const float low=off({s=="_l"?.53f:-.53f,-1,-.38f});!knee&&abs(low)<abs(away))away=low;
 // The advice stops just inside the limit, so that it meets the frames around without a jump.
 const float toward=away>0?away-limit+15:away+limit-15;
 note(me,"turned",joint,t,abs(away),limit,rotateV(turned(knee?"pelvis":"spine_03"),Vector3RotateByAxisAngle(now,line,toward*DEG2RAD)));
 }
 for(int k=0;k<2;k++){
 const auto& s=sides[k];
 const V d=rotateV(invQ(turned("pelvis")),unit(spot("calf"+s)-spot("thigh"+s)));
 if(hypotf(d.y,d.z)>.5f)note(me,"behind","thigh"+s,t,d.z<0?atan2f(-d.z,-d.y)*RAD2DEG:0,55,rotateV(turned("pelvis"),V{0,0,1}));
 const V along=unit(home["hand"+s]-home["lowerarm"+s]);
 note(me,"wrist","hand"+s,t,acosf(clamp(Vector3DotProduct(rotateV(mul(invQ(turned("lowerarm"+s)),turned("hand"+s)),along),along),-1.f,1.f))*RAD2DEG,85);
 }
 // A joint whose speed appears or vanishes in one frame.
 for(auto& [k,parent]:links){
 const Q now=mul(invQ(turned(parent)),turned(k));auto& p=past[k];
 if(t>from+1){const Q in=mul(p[1],invQ(p[0])),out=mul(now,invQ(p[1]));note(me,"jump",k,t,degreesOf(mul(out,invQ(in))),k[0]=='h'||k[0]=='f'?60:45,{degreesOf(in),degreesOf(out),0},-1,k=="head"?k:(k[0]=='t'||k[0]=='c'||k[0]=='f'?"leg":"arm")+k.substr(k.size()-2));}
 p={p[1],now};
 }
 // A pose held still with its weight outside its feet.
 {V weight{};float total=0;auto add=[&](V p,V q,float u,float mass){weight=weight+Vector3Lerp(p,q,u)*mass;total+=mass;};
 add(spot("thigh_l"),spot("thigh_r"),.5f,8.7f);add(spot("pelvis"),spot("spine_03"),.6f,11.4f);add(spot("spine_03"),spot("neck_01"),.4f,11.6f);add(spot("neck_01"),spot("head"),1.4f,5);
 for(auto& s:sides){add(spot("thigh"+s),spot("calf"+s),.43f,10.7f);add(spot("calf"+s),spot("foot"+s),.45f,3.35f);add(spot("foot"+s),spot("foot"+s),0,1);add(spot("upperarm"+s),spot("lowerarm"+s),.5f,1.94f);add(spot("lowerarm"+s),spot("hand"+s),.6f,1.55f);}
 weight=weight*(1/total);const float speed=Vector3Length(flat(weight-before))*30;before=weight;
 vector<V> soles;bool lying=false;
 for(auto& s:sides){const int foot=at.at("foot"+s);lying=lying||spot("hand"+s).y<15||spot("calf"+s).y<15;for(auto p:{"heel","toe"})if(const V q=spot("foot"+s)+rotateV(turned("foot"+s),footPoint(foot,p));q.y<4)soles.push_back(flat(q));}
 if(!lying&&spot("pelvis").y>.5f*home["pelvis"].y&&len(soles)&&t>from&&speed<25&&!any_of(sides,sides+2,[&](auto& s){return Vector3Distance(spot("foot"+s),feet[s])*30>40;})){
 V out{INFINITY};for(auto& a:soles)for(auto& b:soles){const V ab=b-a;const V near=a+ab*clamp(Vector3DotProduct(flat(weight)-a,ab)/max(1e-4f,Vector3LengthSqr(ab)),0.f,1.f);if(Vector3Distance(near,flat(weight))<Vector3Length(out))out=near-flat(weight);}
 // Between the feet the weight is held, also away from the lines that join them.
 bool inside=false;for(auto& a:soles)for(auto& b:soles)for(auto& c:soles){auto turn=[&](V p,V q){return (q.x-p.x)*(weight.z-p.z)-(q.z-p.z)*(weight.x-p.x);};const float x=turn(a,b),y=turn(b,c),z=turn(c,a);inside=inside||(x>0&&y>0&&z>0);}
 if(!inside)note(me,"balance","pelvis",t,Vector3Length(out),8,out);
 }
 for(auto& s:sides)feet[s]=spot("foot"+s);}
 auto world=[&](const string& k){return across(cast[i],Actor{},bones[at.at(k)].pos);};
 trunk[i][t-from]=(world("pelvis")+world("spine_03"))*.5f;hips[i][t-from]=world("pelvis");tips[i][t-from]={world("hand_l"),world("hand_r"),world("foot_l"),world("foot_r")};aims[i][t-from]={spot("hand_l"),spot("hand_r"),spot("foot_l"),spot("foot_r")};
 }
 update(frame);
 });
 // A hand or a foot that comes out on the far side of someone's trunk.
 static const char* ends[]={"hand_l","hand_r","foot_l","foot_r"};
 for(int i=0;i<n;i++)for(int j=0;j<n;j++)if(i!=j)for(int t=start;t<=end;t++){
 const V me=hips[i][t-from],it=trunk[j][t-from],d=flat(it-me);const float low=.55f*leg[j];
 if(Vector3Length(d)>1.3f*leg[i]||me.y<.55f*leg[i]||hips[j][t-from].y<low)continue;
 const V u=unit(d);for(int k=0;k<4;k++){const V p=tips[i][t-from][k],off=flat(p-it);const float beyond=Vector3DotProduct(off,u);
 const float side=Vector3Length(off-u*beyond);
 // A kick can also slip past the side of the belly it was sent into.
 if((side<40&&beyond>6||k>1&&side>25&&side<50&&beyond>-22)&&p.y>hips[j][t-from].y-20&&p.y<it.y+40)note(cast[i].name,"around",ends[k],t,beyond+25,5,u,j);}
 }
 J list=J::array();
 auto say=[&](const string& name,const string& kind,const string& joint,const Flaw& f,string text,string fix){
 string when=f.start==f.end?"frame "+to_string(f.start):"frames "+to_string(f.start)+"-"+to_string(f.end)+", worst at "+to_string(f.worst);
 list.push_back({{"who",name},{"kind",kind},{"bone",joint},{"start",f.start},{"end",f.end},{"worst_frame",f.worst},{"score",round(f.score*10)/10},{"text",name+", "+when+": "+text},{"fix",fix}});
 };
 auto whole=[](float x){return to_string(int(roundf(x)));};
 auto plain=[](string bone){static const map<string,string> words={{"thigh","hip"},{"calf","knee"},{"foot","foot"},{"upperarm","shoulder"},{"lowerarm","elbow"},{"hand","hand"}};
 const auto cut=bone.rfind('_');auto it=words.find(bone.substr(0,cut));return it==words.end()?bone:string(bone.back()=='l'?"left ":"right ")+it->second;};
 // Where to put someone to leave this much more room.
 auto away=[&](int other,V u,float cm){auto& a=cast[other];return "set_character name="+a.name+" x="+whole(a.x+u.x*cm)+" z="+whole(a.z+u.z*cm)+" ("+whole(cm)+" cm farther)";};
 for(auto& [key,flaws]:found)for(auto& f:flaws){
 const auto& [name,kind,limb]=key;const string joint=f.joint,part=plain(joint),at=to_string(f.worst),deg=whole(f.size)+" degrees";const char s=joint.back();const bool lower=joint[0]=='c'||joint[0]=='t'||joint[0]=='f';
 if(kind=="balance"&&f.end-f.start<9)continue; // Anyone can pass through such a pose.
 const string tip=string(lower?"foot_":"hand_")+s;
 string room;{const int i=findActor(name);float close=leg[i]*.8f+14;for(int j=0;j<n;j++)if(j!=i){const V d=flat(trunk[j][f.worst-from]-hips[i][f.worst-from]);if(Vector3Length(d)<close)room="No room there, so first "+away(j,unit(d),close-Vector3Length(d)+5)+" and redo the contacts or the ragdoll. Then ",close=Vector3Length(d);}}
 const V reached=aims[findActor(name)][f.worst-from][(lower?2:0)+(s=='r')];
 const string ik="solve_ik bone="+tip+" frame="+at+" target=["+whole(reached.x)+","+whole(reached.y)+","+whole(reached.z)+"] bend="+TextFormat("[%.2f,%.2f,%.2f]",f.way.x,f.way.y,f.way.z)+(f.end-f.start>3?"; solve_ik_track does the whole range.":".");
 if(kind=="turned")say(name,kind,joint,f,part+" bends the wrong way: it points "+deg+" away from its natural side.",room+ik);
 if(kind=="folded")say(name,kind,joint,f,part+" folded to "+deg+", more than a body can.",room+"move "+tip+" farther from the "+(lower?"hip":"shoulder")+" with solve_ik at frame "+at+".");
 if(kind=="behind")say(name,kind,joint,f,"thigh_"+string(1,s)+" points "+deg+" behind the pelvis.",room+ik+" If the leg is meant to go back, lean the pelvis forward.");
 if(kind=="wrist")say(name,kind,joint,f,part+" bent "+deg+" at the wrist.","Reduce the rotation of "+joint+" over these frames with set_keys: all zeros is a straight wrist, up to 70 degrees looks natural.");
 if(kind=="jump")say(name,kind,joint,f,part+" turns "+whole(max(f.way.x,f.way.y))+" degrees in one frame"+(min(f.way.x,f.way.y)>.5f*max(f.way.x,f.way.y)&&f.size>1.2f*max(f.way.x,f.way.y)?" and back in the next: only frame "+to_string(f.worst-1)+" is out of line.":"."),"Look at frames "+to_string(max(0,f.start-2))+"-"+to_string(min(last,f.end+1))+": remove or smooth the odd key. A jump at a hit or a landing can be meant.");
 if(kind=="around")say(name,kind,joint,f,part+" goes past "+cast[f.other].name+"'s body, "+whole(f.size)+" cm beyond its front.",away(f.other,f.way,f.size)+", or stop the limb in front with solve_ik near="+cast[f.other].name+"/spine_02. Expected in a hug, a throw or a miss.");
 if(kind=="balance")say(name,kind,joint,f,"stands still with the weight "+whole(f.size)+" cm outside the feet, and would fall.","Move the pelvis by x "+whole(f.way.x)+", z "+whole(f.way.z)+" cm with set_keys space=body relative=true, or put a foot under it with step_foot.");
 }
 auto span=[](const J& c,float size,float limit){return Flaw{c.at("start"),c.at("end"),c.value("deepest_frame",c.at("end").get<int>()),size,size/limit,{},-1,""};};
 vector<J> crossed=seen.at("contacts");sort(crossed.begin(),crossed.end(),[](const J& a,const J& b){return a["depth_cm"].get<float>()>b["depth_cm"].get<float>();});
 for(auto c=crossed.begin();c!=crossed.end();c++)if(const float d=c->at("depth_cm");d>(c->at("a")==c->at("b")&&c->at("part_b")=="torso"?10:5)){ // The torso is a thick capsule: on the waist and chest, the skin is up to 10 cm inside it.
 // Two bodies that overlap do so with many parts: the deepest one speaks for the moment.
 if(c->at("a")!=c->at("b")&&any_of(crossed.begin(),c,[&](const J& o){return o["a"]==c->at("a")&&o["b"]==c->at("b")&&o["start"]<=c->at("end")&&o["end"]>=c->at("start");}))continue;
 const string a=c->at("a"),b=c->at("b"),p=c->at("part_a"),q=c->at("part_b");const Flaw f=span(*c,d,5);const int i=findActor(a),j=findActor(b);
 say(a,"crossing",p,f,p+" is "+whole(d)+" cm inside "+(i==j?"its own ":b+"'s ")+q+".",i==j?"Move "+p+" out by "+whole(d)+" cm at frame "+to_string(f.worst)+" with solve_ik or rotate_bone.":"separate_bodies with "+a+" selected; if it stays deep, "+away(j,unit(flat(hips[j][f.worst-from]-hips[i][f.worst-from])),d)+".");
 }
 for(auto& c:seen.at("characters")){
 const string name=c.at("name");
 for(auto& s:c.at("sliding_feet"))if(const float d=s.at("cm");d>10){const string foot=s.at("foot");Flaw f=span(s,d,10);f.score=min(f.score,3.f); // Seen less than a broken joint.
 const int i=findActor(name);if(hips[i][f.worst-from].y<.6f*leg[i])continue;const float quick=d*30/max(1,f.end-f.start);if(quick>120){f.score=min(f.score,1.2f);say(name,"slide",foot,f,plain(foot)+" skims the floor for "+whole(d)+" cm while it steps.","A step, not a slide: lift the foot 2-3 cm over these frames if it shows.");continue;}
 say(name,"slide",foot,f,plain(foot)+" slides "+whole(d)+" cm on the floor.","lock_foot bone="+foot+" start="+to_string(f.start)+" end="+to_string(f.end)+", or a step_foot if it has to travel. In place walks need ground_velocity in this check.");}
 if(c.contains("below_floor")){const J& s=c["below_floor"];const float d=s.at("cm");const string foot=s.at("foot");if(d>2)say(name,"floor",foot,{s.at("start"),s.at("end"),s.at("frame"),d,d/2,{},-1,""},(s.at("both")?string("both feet go "):plain(foot)+" goes ")+whole(d)+" cm under the floor.","If the pelvis was lowered on purpose, bring the feet back up with lock_foot or solve_ik, or crouch with act; otherwise raise the pelvis by "+whole(d)+" cm.");}
 }
 sort(list.begin(),list.end(),[](const J& a,const J& b){return a["score"].get<float>()>b["score"].get<float>();});
 if(list.size()>25)list.erase(list.begin()+25,list.end());
 return list;
}
// What makes a scene look wrong: bodies crossing, fists that miss, feet that slide or sink, sudden jolts.
// ground is how fast the floor moves in cm per frame, for a walk or run in place.
J checkMotion(int start,int end,V ground){
 validTime(start);validTime(end);if(end<start)fail("Plage invalide");
 const int n=len(cast);
 vector<vector<vector<Part>>> body(n);vector<J> report(n);
 everyone([&](int i){
 // Standard names, whatever the rig calls its bones.
 auto at=boneIndex();if(!at.count("pelvis")||!at.count("foot_l"))at=sourceMap();
 struct Sole{int bone;V local;};map<string,vector<Sole>> soles; // Heel, ball and toe tip of each foot.
 update(start,true);
 for(string s:{"l","r"}){
 const int foot=at.at("foot_"+s),toe=firstChild(foot);
 if(toe<0)continue;
 auto add=[&](int bone,V p){soles["foot_"+s].push_back({bone,rotateV(invQ(bones[bone].orientation),p-worldPos(bone))});};
 add(foot,worldPos(foot)+footPoint(foot,"heel"));add(toe,worldPos(foot)+footPoint(foot,"ball"));add(toe,worldPos(foot)+footPoint(foot,"toe"));
 }
 J slides=J::array(),jolts=J::array(),sink;map<string,int> under;int first=end,final=start;
 map<string,vector<V>> before;map<string,J> slide;float lowest=-1.5f;
 map<string,array<V,3>> past;vector<pair<float,J>> shakes;
 map<string,J> contact;J straight;float longest=0; // Frames on the floor, and the straightest leg.
 for(int t=start;t<=end;t++){
 update(t);auto parts=volumes(at);
 for(auto& [name,points]:soles){
 vector<V> now;bool down=false;for(auto& p:points)now.push_back(worldPos(p.bone)+rotateV(bones[p.bone].orientation,p.local));
 auto& old=before[name];float step=INFINITY; // A rolling foot has one point at rest.
 for(size_t k=0;k<now.size();k++){
 down=down||now[k].y<1.5f;
 if(now[k].y<-1.5f){under[name]++;first=min(first,t);final=t;}if(now[k].y<lowest){lowest=now[k].y;sink={{"cm",-lowest},{"frame",t},{"foot",name},{"part",array<const char*,3>{"heel","ball","toe"}[k]}};}
 if(!old.empty()&&now[k].y<1.5f&&old[k].y<1.5f)step=min(step,hypotf(now[k].x-old[k].x-ground.x,now[k].z-old[k].z-ground.z));
 }
 if(isfinite(step)&&step>.6f){
 auto& s=slide[name];
 if(!s.is_null()&&s["end"]==t-1){s["end"]=t;s["cm"]=s["cm"].get<float>()+step;}
 else{if(!s.is_null()&&s["cm"]>2)slides.push_back(s);s={{"foot",name},{"start",t-1},{"end",t},{"cm",step}};}
 }
 old=now;
 if(J& r=contact[name];down){if(!r.empty()&&r.back()[1]==t-1)r.back()[1]=t;else r.push_back({t,t});}
 const int foot=at.at(name);if(float e=extension(foot);e>longest){longest=e;straight={{"percent",e},{"frame",t},{"foot",name}};}
 }
 for(string k:{"pelvis","head","hand_l","hand_r","lowerarm_l","lowerarm_r","calf_l","calf_r","foot_l","foot_r"}){
 auto& p=past[k];V now=worldPos(at.at(k));
 // The change of speed that itself appears or vanishes in one frame.
 if(t>start+2)shakes.push_back({Vector3Length(now-p[2]*3+p[1]*3-p[0]),{{"bone",k},{"frame",t-1}}});
 p={p[1],p[2],now};
 }
 for(auto& p:parts){p.a=across(cast[i],Actor{},p.a*factor-center);p.b=across(cast[i],Actor{},p.b*factor-center);p.r*=factor;} // As displayed: where the skins meet.
 body[i].push_back(move(parts));
 }
 for(auto& [foot,s]:slide)if(s["cm"]>2)slides.push_back(s);
 sort(shakes.begin(),shakes.end(),[](auto& a,auto& b){return a.first>b.first;});
 for(auto& [size,j]:shakes)if(size>8&&jolts.size()<5){j["cm"]=size;jolts.push_back(j);}
 float seam=0;{map<string,V> first;update(start);for(auto& [k,b]:at)first[k]=worldPos(b);update(end);for(auto& [k,b]:at)if(k.rfind("ik_",0))seam=max(seam,Vector3Distance(first[k],worldPos(b)));}
 report[i]={{"name",cast[i].name},{"sliding_feet",slides},{"jolts",jolts},{"loop_gap_cm",seam},{"on_ground",contact},{"straightest_leg",straight}};if(!sink.is_null()){sink["start"]=first;sink["end"]=final;sink["both"]=under.size()>1;report[i]["below_floor"]=sink;}
 update(frame);
 });
 J out={{"characters",report},{"contacts",J::array()},{"nearest",J::array()}};
 auto is=[](const Part& p,const char* name){return p.name.rfind(name,0)==0;};
 // Within one body: hands against head, torso and thighs, and one lower leg against the other.
 auto worth=[&](const Part& p,const Part& q){
 if(is(p,"hand"))return is(q,"head")||is(q,"torso")||is(q,"thigh");
 return (is(p,"foot")||is(p,"calf"))&&(is(q,"foot")||is(q,"calf"))&&p.name.back()=='l'&&q.name.back()=='r';
 };
 for(int i=0;i<n;i++)for(int k=i;k<n;k++){
 map<pair<string,string>,J> open;J nearest;float best=INFINITY;
 for(int t=start;t<=end;t++)for(auto& p:body[i][t-start])for(auto& q:body[k][t-start]){
 if(i==k&&!worth(p,q))continue;
 float d=gap(p,q);
 if(i!=k&&d<best){best=d;nearest={{"a",cast[i].name},{"b",cast[k].name},{"part_a",p.name},{"part_b",q.name},{"frame",t},{"gap_cm",d}};}
 if(d>=0)continue;
 auto& c=open[{p.name,q.name}];
 if(!c.is_null()&&c["end"].get<int>()>=t-1){c["end"]=t;if(-d>c["depth_cm"].get<float>()){c["depth_cm"]=-d;c["deepest_frame"]=t;}}
 else{if(!c.is_null())out["contacts"].push_back(c);
 c={{"a",cast[i].name},{"b",cast[k].name},{"part_a",p.name},{"part_b",q.name},{"start",t},{"end",t},{"depth_cm",-d},{"deepest_frame",t}};}
 }
 for(auto& [key,c]:open)out["contacts"].push_back(c);
 if(i!=k)out["nearest"].push_back(nearest);
 }
 out["problems"]=problems(start,end,out);
 return out;
}
