// 2129 motions of 411 sports in sports.bin, made by research/build_sports.py.
// kimodo_motion.py writes the motions it makes in the same form.
// Motions: Booca All Sports, booca.org, CC BY 4.0. Recordings in them: mocap.cs.cmu.edu, NSF EIA-0196217.
namespace sports{
const char* const joints[]={"pelvis","spine_01","spine_02","spine_03","neck_01","head","clavicle_l","upperarm_l","lowerarm_l","hand_l","thigh_l","calf_l","foot_l","ball_l","clavicle_r","upperarm_r","lowerarm_r","hand_r","thigh_r","calf_r","foot_r","ball_r"};
const int parents[]={-1,0,1,2,3,4,3,6,7,8,0,10,11,12,3,14,15,16,0,18,19,20};
struct Clip{string key,sport,name,made,group,partner,flag,hands[2];int frames,props;size_t at;vector<pair<string,int>> phases;vector<int> contact;bool loop;V step{};};
struct Pack{string file,source;SamplePose rest;vector<Clip> clips;size_t data;};
Pack readPack(const string& file){
  ifstream f(fs::u8path(file),ios::binary);char magic[4]{};uint32_t size=0;f.read(magic,4);f.read((char*)&size,4);if(!f||string(magic,4)!="SPO1"||size>1<<24)fail("Missing or unreadable "+file);
  string text(size,0);f.read(text.data(),size);const J j=J::parse(text);Pack p;p.file=file;p.source=j.at("source");p.data=8+size;
  for(int i=0;i<22;i++)p.rest[joints[i]]={readVec(j.at("rest").at(i)),{0,0,0,1}};
  for(auto& c:j.at("clips")){
   Clip x;x.key=c.at("key");x.sport=c.at("sport");x.name=c.at("name");x.made=c.at("made");x.group=c.value("group","");x.partner=c.value("partner","");x.flag=c.value("flag","");x.frames=c.at("frames");x.at=c.at("at");x.props=c.value("props",0);x.loop=c.value("loop",false);
   for(int k:{0,1})x.hands[k]=c.at("hands").at(k);for(auto& q:c.at("phases"))x.phases.push_back({q.at(0),q.at(1)});if(c.contains("contact"))x.contact=c["contact"].get<vector<int>>();if(c.contains("step"))x.step={c["step"][0],0,c["step"][1]};
   if(x.frames<2||x.frames>5000)fail("Damaged "+file);p.clips.push_back(x);
  }
  return p;
}
const Pack& pack(){static const Pack all=readPack("sports.bin");return all;}
const Clip& named(const string& key){for(auto& c:pack().clips)if(c.key==key)return c;fail("Unknown motion "+key+": search with find_motion");}
// The clip as poses of its own skeleton, in cm, standing on the floor and looking to +Z.
vector<SamplePose> poses(const Pack& p,const Clip& c){
 ifstream f(fs::u8path(p.file),ios::binary);f.seekg(p.data+c.at);vector<array<int16_t,91>> raw(c.frames);if(!f.read((char*)raw.data(),raw.size()*sizeof raw[0]))fail("Damaged "+p.file);
 vector<SamplePose> out;for(auto& r:raw){SamplePose s;for(int i=0;i<22;i++){const Q q=ufbx_quat_normalize({r[3+4*i]/32767.,r[4+4*i]/32767.,r[5+4*i]/32767.,r[6+4*i]/32767.});
  V at{r[0]*.1f,r[1]*.1f,r[2]*.1f};if(i){auto& up=s.at(joints[parents[i]]);at=up.pos+rotateV(up.q,p.rest.at(joints[i]).pos-p.rest.at(joints[parents[i]]).pos);}s[joints[i]]={at,q};}out.push_back(move(s));}
 return out;
}
string lower(string s){for(char& c:s)c=char(tolower((unsigned char)c));return s;}
J card(const Clip& c,int from=0){
 string when;for(auto& [name,t]:c.phases)when+=(when.empty()?"":", ")+name+" "+to_string(from+t);J j={{"motion",c.key},{"what",c.sport+": "+c.name},{"frames",c.frames},{"phases",when},{"made",c.made}};
 if(!c.contact.empty()){j["contact"]=J::array();for(int t:c.contact)j["contact"].push_back(from+t);}if(!c.partner.empty())j["for_two"]=true;if(c.loop)j["loops"]=true;if(!c.flag.empty())j["known_flaw"]=c.flag.size()<160?c.flag:c.flag.substr(0,c.flag.rfind(' ',156))+"...";return j;
}
J find(const string& query,int most){
 vector<string> words;{istringstream s(lower(query));for(string w;s>>w;)words.push_back(w);}
 if(words.empty()){map<string,int> n;for(auto& c:pack().clips)n[c.sport]++;string all;for(auto& [s,k]:n)all+=(all.empty()?"":", ")+s+" "+to_string(k);return {{"motions",pack().clips.size()},{"sports",all},{"source",pack().source}};}
 vector<pair<float,const Clip*>> hits;set<string> partners;for(auto& c:pack().clips)partners.insert(c.partner);
 for(auto& c:pack().clips){if(partners.count(c.key))continue; // Its first player leads to it.
  const string name=" "+lower(c.name)+" ",sport=" "+lower(c.sport)+" "+lower(c.group)+" ";string rest=" "+lower(c.key)+" ";for(auto& p:c.phases)rest+=lower(p.first)+" ";float score=0;int found=0;
  for(auto& w:words){const float s=name.find(" "+w+" ")!=string::npos?5:name.find(w)!=string::npos?3:sport.find(" "+w+" ")!=string::npos?3:sport.find(w)!=string::npos?2:rest.find(w)!=string::npos?1:0;score+=s;found+=s>0;}
  if(found)hits.push_back({found*20+score+(c.made=="captured"?1:c.made=="mixed"?.6f:0)+(c.flag.empty()?.5f:0)-.001f*len(c.name),&c});}
 stable_sort(hits.begin(),hits.end(),[](auto& a,auto& b){return a.first>b.first;});
 // Only the best level of match: half the words is no answer when others have them all.
 const int level=hits.empty()?0:int(hits[0].first/20);J list=J::array();int total=0;for(auto& [s,c]:hits)if(int(s/20)==level&&++total<=most)list.push_back(card(*c));
 return {{"found",total},{"motions",list}};
}
// Puts a motion on the selected character from frame start, where its hips are, as one layer; partner plays the second role around it.
J play(const Pack& from,const Clip& c,int start,int times,float facing,const string& partner,const string& feet="original"){
 if(feet!="original"&&feet!="plant"&&feet!="travel")fail("Unknown foot mode");
 if(feet!="original"&&!partner.empty())fail("Keep original footwork for paired motions");
 if(feet=="travel"&&(!c.loop||Vector3Length(c.step)>.001f))fail("Travel needs a treadmill loop without a step offset");
 if(times<1||times>20||(times>1&&!c.loop))fail("times: 1 to 20, and only for motions that loop");if(start<0||start+c.frames*times>3601)fail("The motion must fit in frames 0 to 3600");
 int other=-1;if(!partner.empty()){if(c.partner.empty())fail(c.key+" is a motion for one");other=findActor(partner);if(other==who)fail("The partner is another character");}
 const int home=who,end=start+c.frames*times-1;bool still=start==0&&layers.empty();everyone([&](int){for(auto& b:bones)still=still&&b.keys.empty()&&b.over.empty();});last=still?max(end,1):max(last,end); // Alone in the scene, it is the clip.
 const Q way=turn({0,1,0},facing);float path=0;V shift{};float worst=0;string made,name;
 struct Back{int home=who;~Back(){if(who!=home)selectActor(home);}} back;
 auto on=[&](const Clip& clip){
  const auto shown=poses(from,clip);update(0,true);const Transfer move(from.rest);update(start);
  if(who==home){path=move.scale*factor;const V from=shown[0].at("pelvis").pos;shift=worldPos(findBone(bones[move.dest.at("pelvis")].name))*factor-rotateV(way,from)*path;shift.y=0;}
  const float yaw=cast[home].yaw-cast[who].yaw;const Q q=mul(turn({0,1,0},yaw),way);
  name=freeName(clip.name.substr(0,34),layers);putLayer({name,start,end,min(5,start),min(5,last-end),true,true});
  vector<int> driven;for(int i=0;i<len(bones);i++){const string& n=move.called[i];if(move.rest.count(n)||n=="root"||n.rfind("spine_0",0)==0)driven.push_back(i);}
  for(int t=start;t<=end;t++){
   const int u=t-start;SamplePose s=shown[u%clip.frames];const V hips=s.at("pelvis").pos,at=hips+clip.step*float(u/clip.frames);
   V place=across(cast[home],cast[who],rotateV(way,at)*path+shift)*(1/(factor*move.scale));place.y=hips.y;for(auto& [n,j]:s)j={rotateV(q,j.pos-hips)+place,mul(q,j.q)};
   layers[active].on=false;update(t);layers[active].on=true;worst=max(worst,move.pose(s)*factor);for(int i:driven)poseKey(bones[i],t,shownPose(i,baseSample(bones[i],t)));
  }
  rag::clearThighs(start,end);
  for(int k:{0,1})hand::live(k,start,end,{{start,clip.hands[k]}});
  frame=start;update(frame);
 };
 on(c);J out=card(c,start);out["layer"]=name;out["start"]=start;out["end"]=end;
 if(feet!="original")out["support"]=stance::refine(start,end,feet=="travel");
 if(other>=0){selectActor(other);on(named(c.partner));selectActor(home);out["partner_layer"]=name;}
 if(c.props)out["note"]="What it holds, stands on or uses (ball, mat, machine) is not shown.";
 if(end<last)out["after"]="From "+to_string(end-4)+" it goes back to the animation underneath, wherever that stands. trim, or start the next motion there.";
 if(worst>2)out["feet_short_cm"]=round(worst);
 J flaws=J::array();const J seen=checkMotion(start,end,{});for(auto& p:seen.at("problems"))if(const string kind=p.at("kind");flaws.size()<5&&(other<0||(kind!="around"&&kind!="balance"&&kind!="crossing"))) // Two who hold each other overlap and lean on purpose.
  flaws.push_back(p.at("text").get<string>()+" "+p.value("fix",""));out["problems"]=flaws;out["source"]=from.source;return out;
}
}
