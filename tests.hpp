// Self checks run by Stride.exe --test, without a window.
void require(bool pass,string detail){if(!pass)fail(detail);}
template<class F> bool refused(F f){try{f();}catch(exception&){return true;}return false;}
// Edits must land exactly on the keyed frame, fade smoothly and leave the base untouched elsewhere.
void testLayers(){
 demo();
 auto turned=[](const Bone& b,double t){
 Q a=quatOf(baseSample(b,t)),z=quatOf(sample(b,t));
 return 2*acos(min(1.,abs(a.x*z.x+a.y*z.y+a.z*z.z+a.w*z.w)))*RAD2DEG;};
 auto& arm=bones[8];auto base=arm.keys;
 putLayer({"low",28,32,8,8});rotateBone(8,30,1,50,false);
 require(arm.keys==base&&abs(turned(arm,30)-50)<1e-3,"layer key");
 require(turned(arm,20)<1e-4&&turned(arm,40)<1e-4,"layer range");
 double before=0;for(double t=20;t<=28;t+=.25){double now=turned(arm,t);require(now>=before-1e-4&&now-before<3,"layer fade");before=now;}
 require(refused([]{rotateBone(8,25,0,5,false);}),"layer bounds");
 // Edits under and over another layer still give the requested pose.
 putLayer({"high",30,30,5,5});P wanted{20,100,-40,1,2,3};
 for(string name:{"high","low",""}){
 selectLayer(name);wanted[0]+=15;setKey(arm,30,wanted);
 auto got=sample(arm,30);Q a=quatOf(got),b=quatOf(wanted);
 require(abs(a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w)>1-1e-9,"layer order "+name);
 for(int j=3;j<6;j++)require(abs(got[j]-wanted[j])<1e-6,"layer move "+name);
 }
 selectLayer("high");setKey(bones[10],30,{0,0,30,0,0,0}); // Bone without base keys.
 require(minDuration()==60,"layer length");
 auto snapshot=project();restore(snapshot);require(project()==snapshot,"layer reload");
 exportFBX("test.fbx");check("test.fbx");
 dropLayer(findLayer("high"));require(layers.size()==1&&active==-1&&!animated(bones[10]),"layer delete");
}
// Smooth keys must not stall a move in progress, overshoot, or drift through a peak.
// Every place a hand can go is reached, and read back under its own name when it touches the body.
void testWords(){
 demo();const auto before=project();
 for(auto& [name,place]:words::places){
  const bool low=name=="knee";const J r=command({{"op","act"},{"end",40},{"beats",{{{"frame",25},{"left_hand",name},{"right_hand",name=="other_shoulder"||name=="heart"?"side":name},{"crouch",low?.8:0},{"lean",low?50:0}}}}});
  require(r.at("out_of_reach").empty(),"act "+name+" "+r.dump());string said=name;replace(said.begin(),said.end(),'_',' ');
  if(!place.bone.empty()&&name!="crossed"&&name!="clasp")require(r.at("poses")[0].get<string>().find(said)!=string::npos,"tell "+name+": "+r.at("poses")[0].get<string>());
  command({{"op","undo"}});require(project()==before,"act undo "+name);
 }
}
// A named pose reaches its places, mirrors, does not drag the next one along, and holds until it.
void testPoses(){
 loadPlayer();last=80;
 auto strike=[](string pose,int t,bool mirror=false){return command({{"op","strike"},{"pose",pose},{"frame",t},{"mirror",mirror}});};
 auto at=[](string bone,double t){update(t);return worldPos(findBone(bone));};
 // How far a shoulder and a forearm are turned about their own length, in degrees, from the arm at rest.
 words::Body body;auto turned=[&](int k){
  const int h=body.id("hand",k),o=k?-1:1;auto [u,l,e]=chain(h);const V hinge=rotateV(mul(bones[l].orientation,invQ(restQ(l))),*hingeOf(l)*o),axis=unit(worldPos(h)-worldPos(l));
  const V a=unit(perpendicularTo(hinge,axis)),b=unit(perpendicularTo(rotateV(body.turned(h),body.palm[k].face),axis));
  return pair<float,float>{float(limbTwist(*limbOf(u),0)/.95),atan2f(Vector3DotProduct(Vector3CrossProduct(a,b),axis),Vector3DotProduct(a,b))*RAD2DEG};};
 for(auto& [name,s]:poses::all){
  for(int t:{20,60})require(strike(name,t).at("out_of_reach").empty(),"pose "+name);
  update(20);for(int k:{0,1}){auto [shoulder,forearm]=turned(k);require(abs(shoulder)<95&&abs(forearm)<100,"arm turned over in "+name+" "+to_string(k)+": "+to_string(shoulder)+" "+to_string(forearm));}
  strike(name,40,true);
  for(string bone:{"hand_l","hand_r","foot_l","foot_r"}){
   require(Vector3Distance(at(bone,20),at(bone,60))*factor<.1f,"pose drifts "+name+" "+bone);
   const float a=Vector3Distance(at(bone,20),at("head",20)),b=Vector3Distance(at(otherSide(bone),40),at("head",40));require(abs(a-b)*factor<4,"pose mirror "+name+" "+bone+" "+to_string(a-b));
  }
  command({{"op","delete_layer"},{"name","Poses"}});
 }
 strike("punch",20);strike("bow",70);const V guard=at("hand_r",20);strike("jump",45);
 require(Vector3Distance(at("hand_r",20),guard)<.001f&&Vector3Distance(at("hand_r",59),at("hand_r",45))<.001f,"a pose holds until the next");
 // On the way the feet step over the floor. Struck again, or in between, nothing of the old move stays.
 const float floor=min(at("foot_l",20).y,at("foot_r",20).y);auto lowest=[&](int a,int b){float y=1e9;for(int t=a;t<=b;t++)y=min({y,at("foot_l",t).y,at("foot_r",t).y});return y;};
 command({{"op","delete_layer"},{"name","Poses"}});strike("vogue",20);strike("warrior",40);const V arrived=at("hand_l",40);require(lowest(10,40)>floor-3/factor,"a foot under the floor");
 strike("hero_landing",40);strike("warrior",40);require(Vector3Distance(at("hand_l",40),arrived)<.01f&&bones[findBone("pelvis")].over["Poses"].size()==4,"struck again");
 // Getting up, the hand on the floor pushes first and the soles stay flat: a toe never tilts more than in the two poses.
 command({{"op","delete_layer"},{"name","Poses"}});strike("hero_landing",10);command({{"op","strike"},{"pose","hero_stance"},{"frame",60},{"travel",50}});
 {const V down=at("hand_r",10);update(18);const V a=worldPos(findBone("upperarm_r")),b=worldPos(findBone("lowerarm_r")),c=worldPos(findBone("hand_r"));
  require(Vector3Distance(c,down)*factor<.5f||Vector3Distance(a,c)>.98f*(Vector3Distance(a,b)+Vector3Distance(b,c)),"the hand on the floor pushes until the arm is straight");}
 for(string toe:{"ball_l","ball_r"}){auto bend=[&](int t){update(t);auto& q=bones[findBone(toe)].local.rotation;auto& r=bones[findBone(toe)].rest.rotation;return acosf(min(1.,fabs(q.x*r.x+q.y*r.y+q.z*r.z+q.w*r.w)))*2*RAD2DEG;};const float most=max(bend(10),bend(60));for(int t=11;t<60;t++)require(bend(t)<most+1,"toe "+toe+" "+to_string(t));}
 // A thigh raised in front folds the skin of that hip and of no other, and none is torn.
 if(auto s=playerSkin()){
  require(!s->folds.empty(),"folds");update(0);command({{"op","delete_layer"},{"name","Poses"}});update(0);require(hipBend(*s)[0]<.01f&&hipBend(*s)[1]<.01f,"no crease in a standing body");
  vector<V> rest,p,n;placeSkin(*s,rest,n);strike("high_kick",20);update(20);const auto bend=hipBend(*s);require(bend[0]<.1f&&bend[1]>.9f,"crease of the raised thigh");placeSkin(*s,p,n);
  set<int> inside;for(auto& f:s->folds)if(f.amount>.5f&&f.left<.5f)inside.insert(f.vertex);float worst=0;
  for(size_t t=0;t<s->tris.size();t++){const int a=s->tris[t],b=s->tris[t%3==2?t-2:t+1];if(inside.count(a)&&inside.count(b))worst=max(worst,Vector3Distance(p[a],p[b])-Vector3Distance(rest[a],rest[b]));}
  require(worst<3.5f,"torn hip "+to_string(worst)); // 4.8 cm without the folds, 2.5 with them.
 }
 require(refused([&]{strike("moonwalk",20);}),"unknown pose");
}
void testCoach(){
 demo();
 const J wish={{"op","goals"},{"goals",{{{"check","touch"},{"part","left_hand"},{"target","temple"},{"frame",30}},{{"check","pose"},{"target","lying"},{"frame",30}}}}};
 require(command(wish).at("missed").size()==2,"goals missed");
 J r=coach::told({{"op","act"},{"beats",{{{"frame",30},{"left_hand","temple"}}}}});require(r.at("goals").at("reached")=="1 of 2","goal reached");
 r=coach::told({{"op","undo"}});require(r.at("goals").at("lost_by_this_change")==J{1}&&r.at("changed").at("moved")[0].get<string>().find("left hand")!=string::npos,"undo tells what it changed: "+r.dump());
 r=coach::told({{"op","rotate"},{"bone","head"},{"frame",30},{"axis",1},{"degrees",0},{"world",false}});require(r.at("changed").at("moved")[0].get<string>().find("Nothing moved")==0,"no change: "+r.dump());
 command({{"op","goals"},{"goals",J::array()}});
 // People pass, the same motion held still does not.
 auto& walk=matching::database()[0].poses;auto frozen=walk;for(auto& x:frozen)x=walk[0];auto statue=[&](auto& rows){for(auto& n:coach::notes(rows,false,0,60,coach::people()))if(n.name=="alive holds")return true;return false;};
 require(!statue(walk)&&statue(frozen),"critique");
 // Out and back without a pause are two moves. A place said twice is held in between.
 {coach::Track6 p;for(int t=0;t<50;t++){array<V,6> a{};a[2].z=t<15?0:t<22?(t-15)/7.f:t<36?(36-t)/14.f:0;p.at.push_back(a);p.trunk.push_back({});}require(coach::strokes(p,2).size()==2,"out and back");}
 command({{"op","goals"},{"goals",{{{"check","hold"},{"part","right_hand"},{"target","temple"},{"start",20},{"end",42}}}}});
 r=coach::told({{"op","act"},{"beats",{{{"frame",20},{"right_hand","temple"}},{{"frame",42},{"right_hand","temple"}},{{"frame",55},{"right_hand","side"}}}}});require(r.at("goals").at("reached")=="1 of 1","held beat: "+r.dump());
 command({{"op","undo"}});command({{"op","goals"},{"goals",J::array()}});
 // Two people around the same throw.
 command({{"op","actor"},{"name","Bot"},{"x",0},{"z",100},{"yaw",180},{"copy",false}});command({{"op","select_actor"},{"name","Joueur"}});const auto before=project();
 r=command({{"op","play"},{"motion","uchimata"},{"start",5},{"times",1},{"facing_deg",0},{"partner","Bot"}});
 V hips[2];int k=0;everyone([&](int){update(5);hips[k++]=across(cast[who],cast[0],worldPos(findBone("pelvis")));});const float apart=Vector3Distance(hips[0],hips[1]);
 require(r.at("end")==89&&apart>30&&apart<110,"play for two "+to_string(apart));command({{"op","undo"}});require(project()==before,"play undo");
 command({{"op","undo"}});require(cast.size()==1,"actor undo");
}
// A motion made outside, in the form of sports.bin, plays like one of the library. Credits are the same in the app and in the project.
void testMade(){
 const string file="exports/test.made";demo();const auto before=project();
 {const J head={{"source","Test"},{"rest",[]{J all=J::array();for(auto n:sports::joints){const V p=sports::pack().rest.at(n).pos;all.push_back({p.x,p.y,p.z});}return all;}()},{"clips",{{{"key","made"},{"sport","Kimodo"},{"name","Walks"},{"made","generated"},{"frames",40},{"at",0},{"hands",{"relaxed","relaxed"}},{"phases",J::array()}}}}};
 const string text=head.dump();const uint32_t size=len(text);ofstream f(file,ios::binary);f<<"SPO1";f.write((const char*)&size,4);f<<text;
 for(int t=0;t<40;t++){array<int16_t,91> r{};r[1]=int16_t(sports::pack().rest.at("pelvis").pos.y*10);r[2]=int16_t(t*20);for(int i=0;i<22;i++){const float turn=i>6&&i<10?-51:i>14&&i<18?51:0;r[5+4*i]=int16_t(32767*sinf(turn*DEG2RAD));r[6+4*i]=int16_t(32767*cosf(turn*DEG2RAD));}f.write((const char*)r.data(),sizeof r);}}
 const J r=command({{"op","play"},{"file",file},{"motion",""},{"start",0},{"times",1},{"facing_deg",0},{"partner",""}});
 update(0);const V a=worldPos(findBone("pelvis"));update(39);const V b=worldPos(findBone("pelvis"));
 require(r.at("source")=="Test"&&r.at("end")==39&&b.z-a.z>50&&abs(b.x-a.x)<1,"made motion "+to_string(b.z-a.z));
 // Its arms hang 12 degrees inward, through the thighs: they come out.
 for(string k:{"_l","_r"}){const V hip=worldPos(findBone("thigh"+k)),knee=worldPos(findBone("calf"+k)),hand=worldPos(findBone("hand"+k));const float side=Vector3Length(perpendicularTo(hand-hip,unit(knee-hip)));require(side>6,"hand in the thigh "+to_string(side));}
 require(rag::clearThighs(0,39).first<3,"thighs clear");
 command({{"op","undo"}});require(project()==before,"made undo");ofstream(file)<<"no";require(refused([&]{sports::readPack(file);}),"damaged motion");fs::remove(file);
 if(ifstream f("CREDITS.md");f){const string all((istreambuf_iterator<char>(f)),{});for(auto& c:credits)require(all.find(c.url)!=string::npos,string("credit ")+c.name);}
}
void testFlow(){
 demo();auto& b=bones[8];
 auto speed=[&](double t){return (sample(b,t+.01)[0]-sample(b,t-.01)[0])/.02;};
 b.keys={{0,{0.}},{10,{30.}},{40,{60.}},{50,{90.}},{60,{20.}}};
 for(int t:{10,40})require(speed(t)>1&&abs(speed(t-.02)-speed(t+.02))<.1,"flow");
 require(abs(speed(50))<.05&&abs(speed(.02))<.05,"flow rest");
 for(double t=0;t<50;t+=.25)require(sample(b,t+.25)[0]>=sample(b,t)[0],"flow overshoot");
 b.keys={};putLayer({"flow",0,60,0,0});
 for(auto [t,x]:{pair{0,0.},{20,100.},{40,200.},{60,300.}})setKey(b,t,{x});
 double before=0;for(double t=1;t<=60;t++){
 auto q=quatOf(sample(b,t)),p=quatOf(sample(b,t-1));
 double move=2*acos(min(1.,abs(q.x*p.x+q.y*p.y+q.z*p.z+q.w*p.w)))*RAD2DEG;
 require((t<8||t>52||move>4)&&abs(move-before)<2,"flow layer");before=move;}
}
// Hand shapes hold, blend only over the frames before their key and mirror exactly.
// An outfit changes the lengths of the limbs one sees, never the clip.
void testOutfit(){
 loadPlayer();const int thigh=findBone("thigh_l"),calf=findBone("calf_l");setKey(bones[thigh],5,{0,0,30,0,0,0});update(5);
 auto shown=[]{vector<V> p;for(auto& b:bones)p.push_back(b.pos);return p;};const auto usual=shown();
 outfit="test";bones[calf].fit=1.2;bones[calf].fitTurn=turn({0,0,1},10);update(5);
 require(abs(Vector3Distance(bones[calf].pos,bones[thigh].pos)/Vector3Distance(usual[calf],usual[thigh])-1.2f)<1e-4f,"outfit bone length");
 const V goal=bones[calf].pos+V{3,2,1};setPoint(calf,goal);forward();require(Vector3Distance(bones[calf].pos,goal)<.001f,"outfit bone moved");
 {Usual player;update(5);require(shown()==usual,"the clip stays the usual player's");}
 // A club stays held when the filmed hands open for two frames, not when they part.
 {selfcontact::Solver solver(.4f);vector<selfcontact::Pose> swing(15,solver.capture(5,0));
 auto grips=[&](int open){for(int i=0;i<15;i++)for(auto& s:swing[i].seen)s[0]={i>=6&&i<6+open?25.f:10.f,0,0};return selfcontact::holds(solver,swing)[7][0]>>selfcontact::Flesh::LowerR&1;};
 require(grips(2)&&!grips(5),"grip through the impact");}
 require(refused([]{dress("../nobody");}),"unknown outfit");demo();require(outfit.empty(),"a new rig drops the outfit");
}
void testHands(){
 demo();require(refused([]{setHand("fist","l",0,0);}),"hand without fingers");
 loadPlayer();
 auto reachOf=[&](string side,double t){update(t);return Vector3Distance(worldPos(findBone("middle_03_"+side)),worldPos(findBone("hand_"+side)));};
 for(string s:{"l","r"}){setHand("open",s,0,6);setHand("fist",s,30,6);}
 float open=reachOf("l",0),fist=reachOf("l",30);
 require(open>14&&fist<11,"hand shapes");
 require(abs(reachOf("l",24)-open)<1e-3&&abs(reachOf("l",60)-fist)<1e-3,"hand hold");
 require(abs(reachOf("r",27)-reachOf("l",27))<.5,"hand sides");
 float before=open;for(double t=24;t<=30;t+=.5){float now=reachOf("l",t);require(now<=before+1e-3,"hand blend");before=now;}
 putLayer({"hand",40,50,5,5});setHand("open","l",45,6);
 require(abs(reachOf("l",45)-open)<1e-3&&abs(reachOf("l",34)-fist)<1e-3&&abs(reachOf("r",45)-fist)<.5,"hand layer");
 // Living fists stay closed, never hold still and are no twins. A named motion is one undo.
 loadPlayer();for(int k:{0,1})hand::live(k,0,60,{{0,"fist"}});float least=1e9f,most=0,twins=0;for(int t=0;t<=60;t++){const float l=reachOf("l",t),r=reachOf("r",t);least=min(least,l);most=max(most,l);twins=max(twins,abs(l-r));}
 require(most<open-3&&most-least>.1&&twins>.05,"living fists "+to_string(least)+" "+to_string(most)+" "+to_string(twins));
 const J before2=project();command({{"op","hand_motion"},{"motion","Halt"},{"side","right"},{"start",0},{"end",nullptr},{"shape","relaxed"}});
 float opened=0;for(int t=0;t<=60;t++)opened=max(opened,reachOf("r",t));require(opened>open-1.5&&reachOf("l",30)<open-3,"hand motion "+to_string(opened));command({{"op","undo"}});require(project()==before2,"hand motion undo");
}
void testCast(){
 require(abs(gap({"",{0,0,0},{10,0,0},1},{"",{5,5,-5},{5,5,5},1})-3)<1e-4&&abs(gap({"",{0,0,0},{0,0,0},1},{"",{0,9,0},{0,20,0},2})-6)<1e-4,"capsules");
 // Bends read from the shape of a hand close the player's fingers toward the palm, as its own axes do.
 {loadPlayer();vector<Q> rest;const auto joints=fingersOf(rest);require(joints.size()==30,"finger joints "+to_string(joints.size()));
 for(auto& f:joints)if(f.finger<4){const V own=rotateV(rest[f.bone],V{0,0,1});require(Vector3DotProduct(f.axis,own)>.8f,"finger "+bones[f.bone].name+" bends "+to_string(Vector3DotProduct(f.axis,own)));}}
 loadPlayer();setHand("fist","l",0,0);place(cast[0],10,0,90);const J alone=tracks();
 addActor("Bot",false);place(cast[1],10,50,-90);
 require(cast.size()==2&&who==1&&bones.size()==105&&bones[findBone("index_01_l")].keys.empty(),"new character");
 V p=across(cast[0],cast[1],{0,0,30});require(Vector3Distance(p,{-50,0,-30})<1e-3&&Vector3Distance(across(cast[1],cast[0],p),{0,0,30})<1e-3,"placement");
 history.clear();remember();setKey(bones[findBone("head")],5,{20,0,0,0,0,0});
 const J both=sceneData();selectActor(0);require(tracks()==alone,"separate keys");
 travel(history,future);require(who==1&&bones[findBone("head")].keys.empty(),"undo reaches its character");
 restoreScene(both);require(sceneData()==both&&who==1,"scene round trip");
 J bad=both;bad["others"][0]["end"]=0;
 require(refused([&]{edit([&]{restoreScene(bad);});})&&sceneData()==both,"invalid scene leaves the current one");
 // Same spot: every part overlaps. Apart: nothing does.
 place(cast[1],10,0,90);require(!checkMotion(0,1,{})["contacts"].empty(),"contact");
 place(cast[1],10,300,90);J far=checkMotion(0,1,{});require(far["contacts"].empty()&&far["nearest"][0]["gap_cm"].get<float>()>200,"no contact");
 if(auto s=playerSkin())require(s->tris.size()>9000&&s->uv.size()==s->tris.size()&&s->image.size()==s->paint.size()&&3*s->paint.size()==s->tris.size(),"player skin");
 removeActor(1);require(cast.size()==1&&who==0&&tracks()==alone,"remove character");
 require(refused([]{removeActor(0);}),"last character");
 place(cast[0],0,0,0);
}
// One undo step per edit, none for a refused one, and saved means the content on disk.
void testHistory(){
 demo();history.clear();doc->saved=revision;const J start=sceneData();
 edit([]{poseKey(bones[10],20,{0,0,30});});const J edited=sceneData();
 require(bones[10].keys.count(0)&&bones[10].keys.size()==2&&unsaved(),"first key starts from rest");
 require(refused([]{edit([]{bones[0].keys[3]={1};fail("no");});})&&history.size()==1&&sceneData()==edited,"a refused edit changes nothing");
 require(travel(history,future)&&sceneData()==start&&!unsaved(),"undo");
 require(travel(future,history)&&sceneData()==edited&&unsaved()&&!travel(future,history),"redo");
 moveKeys({10},20,25);require(bones[10].keys.count(25)&&!bones[10].keys.count(20),"move a key");
 require(refused([]{moveKeys({8,10},15,30);})&&bones[8].keys.count(15),"occupied frame");
 plant(13,0,60);const P middle=sample(bones[8],22);{vector<P> was;for(int t=5;t<=22;t++)was.push_back(baseSample(bones[8],t));const State all=state();trim(5,22);for(int t=0;t<=17;t++)for(int j=0;j<6;j++)require(abs(baseSample(bones[8],t)[j]-was[t][j])<1e-4,"trim keeps the motion");recall(all);}
 trim(0,22);
 require(last==22&&sceneEnd()==22&&bones[8].keys.at(22)==middle&&bones[13].pins[0].end==22,"cut");
 const P later=sample(bones[8],10);trim(10,22);require(last==12&&sample(bones[8],0)==later&&bones[13].pins[0].end==12,"trim");
}
void testBody(){
 demo();
 bones[0].rest.scale={100,100,100};
 P delta=fromBody(1,{0,0,0,3,-7,11});
 require(abs(delta[4]+.07)<.00001,"body offset on scaled rig");
 require(abs(toBody(1,delta)[5]-11)<.0001,"body offset round trip");
 // The skin of a forearm takes a turned wrist little by little, never all at once.
 {update(0);const auto l=limbOf(findBone("lowerarm_l"));require(l.has_value(),"forearm");auto& h=bones[l->child];h.local.rotation=mul(turn(limbAxis(*l),100),h.rest.rotation);
 require(abs(limbTwist(*l,0))<.01&&abs(limbTwist(*l,.5f)-47.5)<.1&&abs(limbTwist(*l,1)-95)<.1,"forearm twist "+to_string(limbTwist(*l,.5f)));}
 demo();looping=false;
 bones[0].rest.scale={100,100,100};update(0);
 V scaledTarget={24,100,30};
 setPoint(1,scaledTarget);forward();
 require(Vector3Distance(worldPos(1),scaledTarget)<.001f,"scaled pelvis");
 demo();looping=false;
 auto base=bones[1].keys;
 update(10);
 V left=worldPos(10),right=worldPos(18);
 body::Request q{};q.start=q.end=10;
 q.targets[10]={left+V{2,2,1},{}};q.targets[18]={right+V{-2,2,1},{}};
 auto r=body::bakeMotion(q);
 require(r.at("max_error_cm").get<float>()<.02,"body multi IK "+r.dump());
 require(bones[1].keys==base,"body overwrote base");
 dropLayer(active);
 demo();looping=false;for(auto& b:bones)b.keys.clear();
 plant(13,0,60,{},V{0,0,1});plant(21,0,60,{},V{0,0,1});
 q={};q.start=0;q.end=60;q.dynamic=true;q.organic=0;q.impulse={120,-160,0};
 r=body::bakeMotion(q);
 require(r.at("foot_error_cm").get<float>()<.01&&r.at("max_shift_cm").get<float>()>3,"body response "+r.dump());
 update(2);float x=worldPos(1).x;
 update(60);require(abs(x)>1&&abs(worldPos(1).x)<.02,"body damping");
 auto snap=project();restore(snap);update(2);
 require(abs(worldPos(1).x-x)<.001,"body reload");
 exportFBX("test.fbx");check("test.fbx");
 q.dynamic=false;q.targets[10]={V{1000,120,0},{}};q.start=q.end=5;
 require(body::bakeMotion(q).at("max_error_cm").get<float>()>500,"body unreachable");
 demo();
}
void testRagdoll(){
 demo();looping=false;
 for(auto& b:bones)b.keys.clear();
 plant(13,0,60,{},V{0,0,1});
 rag::Options q{};q.start=3;q.end=60;q.kick={6,0,-55};
 update(q.start);V initial=worldPos(1);
 auto r=rag::bake(q);
 require(r["parts"]==20&&r["ground_frame"]!= -1,"ragdoll contact");
 require(r["physics_hz"]==1440&&r["peak_overlap_cm"].get<double>()<.6,"floor contact "+r.dump());
 require(Vector3Distance(initial,worldPos(1))<.001,"release discontinuity");
 require(!activePin(13,25)&&activePin(13,2),"pin release");
 update(60);V end=worldPos(1);
 require(end.y<65&&end.y>0,"fall height "+to_string(end.y));
 auto data=project();restore(data);update(60);
 require(Vector3Distance(worldPos(1),end)<.002,"ragdoll reload");
 layers.back().on=false;update(60);
 require(activePin(13,25)&&worldPos(1).y>90,"ragdoll layer toggle");
 // Joints: a hip bends forward far, backward little; what the animation asks for stays allowed.
 const Q none{0,0,0,1},ahead=turn({1,0,0},-90),behind=turn({1,0,0},60);
 auto apart=[](Q a,Q b){return rag::degreesOf(mul(a,invQ(b)));};
 require(apart(rag::within(rag::ThighL,ahead,none),ahead)<.1&&apart(rag::within(rag::ThighL,behind,none),turn({1,0,0},20))<.1&&apart(rag::within(rag::ThighL,behind,behind),behind)<.1,"hip range");
 require(apart(rag::within(rag::ThighL,turn({0,0,1},60),none),turn({0,0,1},45))<.1&&apart(rag::within(rag::ThighR,turn({0,0,1},60),none),turn({0,0,1},30))<.1,"left and right hips");
 // Active: a light push costs steps, a hard one a fall, then the character stands again.
 for(float push:{45.f,190.f}){
    demo();looping=false;for(auto& b:bones)b.keys.clear();
    q=rag::Options{};q.start=3;q.end=last;q.kick={0,0,-push};q.active=true;
    r=rag::bake(q);const string told=" "+r.dump();
    require(r["falls"].empty()==(push<100)&&r["stood_up"].size()==r["falls"].size(),"active falls"+told);
    require((push>100||!r["steps"].empty())&&r["standing_at_end"]==true&&r["settled_frame"]!=-1,"active recovery"+told);
    update(last);require(worldPos(1).y>80,"active height"+told);
    bool down=false;for(int f=3;f<last;f++){update(f);down=down||worldPos(1).y<45;}require(down==(push>100),"active fall"+told);
    // Nothing bends beyond a human joint, even in a fall, but for the give of its ligaments.
    static const pair<const char*,const char*> joints[]={{"thigh_l","pelvis"},{"thigh_r","pelvis"},{"foot_l","calf_l"},{"foot_r","calf_r"},{"spine_02","spine_01"},{"spine_03","spine_02"},{"head","neck_01"}};
    static const int parts[]={rag::ThighL,rag::ThighR,rag::FootL,rag::FootR,rag::Spine2,rag::Chest,rag::Head};
    update(0,true);vector<Q> rest;for(auto& b:bones)rest.push_back(b.orientation);
    float past=0;string where;
    for(int f=3;f<=last;f++){update(f);for(int j=0;j<7;j++){
       auto shown=[&](const char* n){const int i=findBone(n);return mul(bones[i].orientation,invQ(rest[i]));};
       const Q bent=mul(invQ(shown(joints[j].second)),shown(joints[j].first));const float over=apart(rag::within(parts[j],bent,none),bent);
       if(over>past){past=over;where=string(joints[j].first)+" at "+to_string(f);}
    }}
    require(past<25,"joint "+where+" "+to_string(past)+" degrees too far");
 }
 // Up from the belly: a foot lands flat in front of the hips and carries them, and the arms end where the animation has them.
 demo();looping=false;for(auto& b:bones)b.keys.clear();
 q=rag::Options{};q.start=3;q.end=last;q.kick={0,0,190};q.active=true;r=rag::bake(q);
 require(r["stood_up"].size()==1&&r["standing_at_end"]==true,"up from the belly "+r.dump());
 {bool planted=false;const int up=r["stood_up"][0];
 update(0);const float flat=worldPos(findBone("foot_l")).y+2;
 for(int f=up-35;f<up-8;f++){update(f);for(auto n:{"foot_l","foot_r"}){const V foot=worldPos(findBone(n));planted=planted||(worldPos(1).y<62&&foot.y<flat&&foot.z>worldPos(1).z);}}
 require(planted,"no foot under the body while it rises");
 // A hand pushes on its knee, then the fingers are the animation's again.
 float lean=99;for(int f=up-40;f<up;f++){update(f);for(auto [h,k]:{pair{"hand_l","calf_l"},{"hand_r","calf_r"}})if(worldPos(findBone(k)).y>30)lean=min(lean,Vector3Distance(worldPos(findBone(h)),worldPos(findBone(k))));}
 float top=0,dip=0;for(int f=up-20;f<=up+6;f++){update(f);top=max(top,worldPos(1).y);dip=max(dip,top-worldPos(1).y);}require(dip<5,"sinks "+to_string(dip)+" cm again while standing up");
 require(lean<26,"no hand on a knee, "+to_string(lean)+" cm away");
 update(last);const V left=worldPos(findBone("hand_l"))-worldPos(1),right=worldPos(findBone("hand_r"))-worldPos(1);layers.back().on=false;update(last);
 const float off=max(Vector3Distance(left,worldPos(findBone("hand_l"))-worldPos(1)),Vector3Distance(right,worldPos(findBone("hand_r"))-worldPos(1)));require(off<35,"arm caught "+to_string(off)+" cm away");}
 demo();looping=false;for(auto& b:bones)b.keys.clear();
 cast[who].solids={{{0,24,-95},{150,48,120}}};q.start=3;q.end=last;q.kick={0,0,-60};q.balance=0;
 r=rag::bake(q);require(r["stood_up"].size()==1&&r["standing_at_end"]==true,"up from a bench "+r.dump());cast[who].solids.clear();
 q.balance=2;q.end=last;bool refused=false;try{rag::bake(q);}catch(exception&){refused=true;}require(refused,"active balance range");
 demo();
}
void testContacts(){
 // A punch lands once although the fist comes back, the body it hits is moved, and no limb ends inside the other.
 demo();looping=false;for(auto& b:bones)b.keys.clear();
 addActor("Bot",false);placeFacing(cast[who],cast[0]);cast[who].z=62;for(auto& b:bones)b.keys.clear();selectActor(0);
 reachTrack(findBone("hand_r"),{{0,Goal{{-18,112,22}}},{12,Goal{{-18,112,22}}},{15,Goal{{-3,122,64}}},{17,Goal{{-3,122,64}}},{22,Goal{{-18,112,22}}},{40,Goal{{-18,112,22}}}},1,{});
 selectActor(findActor("Bot"));const int before=last;
 rag::Options q{};q.start=0;q.end=last;q.attacker=cast[0].name;q.hand="any";q.active=true;
 J r=rag::bake(q);const string told=" "+r.dump();
 require(r["blows"].size()==1&&r["blows"][0]["limb"]=="hand_r"&&r["blows"][0]["frame"].get<int>()>=12&&r["blows"][0]["frame"].get<int>()<=16,"one blow"+told);
 require(r["blows"][0]["impulse_ns"][2].get<float>()*cosf(cast[who].yaw*DEG2RAD)>5,"blow direction"+told);
 require(r["contacts"][cast[0].name]["crossed_after_cm"].get<float>()<1&&last>=before,"limbs cross"+told);
 // The one who strikes gives way over planted feet, only after the blow.
 {
    const int hit=r["blows"][0]["frame"];require(r["attacker"].contains("recoil_layer")&&!r["attacker"].contains("physics_layer"),"recoil"+told);
    selectActor(0);auto seen=[&](int t){update(t);return array<V,2>{worldPos(findBone("spine_03")),worldPos(findBone("foot_l"))};};
    const auto on0=seen(hit+1),on=seen(hit+4);layers[findLayer(r["attacker"]["recoil_layer"])].on=false;const auto off0=seen(hit+1),off=seen(hit+4);
    require(Vector3Distance(on0[0],off0[0])<.01f&&Vector3Distance(on[0],off[0])>.3f&&Vector3Distance(on[1],off[1])<.1f,"recoil size "+to_string(Vector3Distance(on[0],off[0])));
    selectActor(findActor("Bot"));
 }
 // Knocked down: the other stops striking, stays up, and the blow before that is the same.
 everyone([](int){while(!layers.empty())dropLayer(len(layers)-1);});last=before;
 q.start=0;q.end=last;q.gain=3;q.balance=0;const J down=rag::bake(q);
 require(!down["falls"].empty()&&down["attacker"].contains("guard_from")&&down["attacker"]["standing_at_end"]==true&&down["blows"][0]["frame"]==r["blows"][0]["frame"],"attacker after a fall "+down.dump());
 q.gain=1;q.balance=1;
 q.hand="foot_l";q.start=0;q.end=last;bool missed=false;try{rag::bake(q);}catch(exception&){missed=true;}require(missed,"a foot that never came");
 // Without physics: an arm through a chest is moved out, a planted foot is not moved.
 dropLayer(len(layers)-1);selectActor(0);while(!layers.empty())dropLayer(len(layers)-1);for(auto& b:bones)b.keys.clear();placeFacing(cast[1],cast[0]);cast[1].z=45;selectActor(1);for(auto& b:bones)b.keys.clear();selectActor(0);
 reachTrack(findBone("hand_r"),{{0,Goal{{-3,120,55}}},{10,Goal{{-3,120,55}}}},1,{});update(5);const V foot=worldPos(findBone("foot_l"));
 J s=rag::separate(0,10);update(5);
 require(s["crossed_before_cm"].get<float>()>5&&s["crossed_after_cm"].get<float>()<s["crossed_before_cm"].get<float>()*.5f&&s.contains("layer"),"separate "+s.dump());
 require(Vector3Distance(foot,worldPos(findBone("foot_l")))<.01,"planted foot moved");
 // A kick with no room stops in front of the other: the knee stays ahead, no jump, no foot behind the other body.
 while(!layers.empty())dropLayer(len(layers)-1);for(auto& b:bones)b.keys.clear();cast[1].z=48;
 const int kick=findBone("foot_r"),knee=findBone("calf_r"),hip=findBone("thigh_r");
 reachTrack(kick,{{0,Goal{{-9,12,0}}},{8,Goal{{-9,75,18},V{0,0,1}}},{12,Goal{{-9,95,75},V{0,1,.3f}}},{16,Goal{{-9,95,75},V{0,1,.3f}}},{20,Goal{{-9,75,18},V{0,0,1}}},{28,Goal{{-9,12,0}}}},1,{});
 s=rag::separate(0,28);require(s["crossed_before_cm"].get<float>()>5&&s["crossed_after_cm"].get<float>()<1.5f,"kick stopped "+s.dump());
 {V was{};float jump=0,ahead=1e9f,past=-1e9f;for(int t=0;t<=28;t++){update(t);const V at=worldPos(knee)-worldPos(hip);if(t>0)jump=max(jump,Vector3Distance(at,was));was=at;if(t>=8&&t<=20)ahead=min(ahead,at.z),past=max(past,worldPos(kick).z);}
 require(ahead>5&&jump<22&&past<48,"kick pose "+to_string(ahead)+" "+to_string(jump)+" "+to_string(past));}
 selectActor(0);while(cast.size()>1)removeActor(1);demo();
}
// Each flaw is told at its frame, and a plain pose has none.
void testProblems(){
 demo();looping=false;last=max(last,60);
 auto flaws=[]{return checkMotion(0,40,{}).at("problems").get<vector<J>>();};
 auto told=[&](string kind,string bone,int frame=-1){for(auto& p:flaws())if(p["kind"]==kind&&p["bone"]==bone&&(frame<0||abs(p["worst_frame"].get<int>()-frame)<2)&&!p["fix"].get<string>().empty())return true;return false;};
 auto clear=[]{while(!layers.empty())dropLayer(len(layers)-1);for(auto& b:bones)b.keys.clear(),b.pins.clear();};
 const int foot=findBone("foot_r"),hand=findBone("hand_l"),pelvis=findBone("pelvis"),head=findBone("head");
 clear();require(flaws().empty(),"standing has no flaw");
 for(float side:{1.f,-1.f}){clear();reachTrack(foot,{{0,Goal{{-9,45,5},V{0,0,side}}},{40,Goal{{-9,55,5},V{0,0,side}}}},1,{});require(told("turned","calf_r")==(side<0),"knee backward");}
 clear();setKey(bones[hand],0,{});setKey(bones[hand],20,{0,0,110,0,0,0});setKey(bones[hand],40,{});require(told("wrist","hand_l",20),"broken wrist");
 clear();for(int t:{0,19,21,40})setKey(bones[head],t,{});setKey(bones[head],20,{0,80,0,0,0,0});require(told("jump","head",20),"jump");
 // Low on both feet is held; the same pose with the hips far ahead is not.
 clear();for(int f:{findBone("foot_l"),foot})plant(f,0,40,{},V{0,0,1});
 setKey(bones[pelvis],0,{0,0,0,0,-14,0});require(flaws().empty(),"crouch has no flaw");
 setKey(bones[pelvis],0,{0,0,0,0,-14,34});require(told("balance","pelvis"),"off balance");
 // A foot sent through to the other side of someone.
 clear();addActor("Bot",false);clear();selectActor(0);place(cast[1],0,40,180);
 reachTrack(foot,{{0,Goal{{-9,12,0}}},{20,Goal{{-25,100,58},V{0,1,.3f}}},{40,Goal{{-9,12,0}}}},1,{});require(told("around","foot_r",20),"foot behind the other");
 while(cast.size()>1)removeActor(1);demo();
}
void testOrganic(){
 demo();looping=false;
 for(auto& b:bones)b.keys.clear();
 int hand=findBone("hand_l"),foot=findBone("foot_r"),head=findBone("head");
 plant(foot,0,last,{},V{0,0,1});
 map<int,Goal> path={{0,{{30,112,22},{},{}}},{30,{{44,145,35},{},{}}}};
 auto track=reachTrack(hand,path,1,{},1);
 require(track["missed_goals"].empty(),"organic hand track");
 update(30);V point=worldPos(hand),ankle=worldPos(foot);Q look=bones[head].orientation;
 body::Request q{};q.polish=true;q.preserve=true;q.start=0;q.end=last;q.organic=1;
 auto r=body::bakeMotion(q);update(30);
 require(r["max_error_cm"].get<float>()<.02,"organic constraints "+r.dump());
 require(activePin(foot,30)&&Vector3Distance(ankle,worldPos(foot))<.01,"organic lock");
 require(Vector3Distance(point,worldPos(hand))<.01,"organic hand contact");
 require(rag::degreesOf(mul(bones[head].orientation,invQ(look)))>2,"organic look");
 layers.back().on=false;update(30);
 require(rag::degreesOf(mul(bones[head].orientation,invQ(look)))<.01,"organic toggle");
 q.organic=-1;require(refused([&]{body::bakeMotion(q);}),"organic validation");
 demo();
}
// A hand sent low, up, then forward, by both tools: the forearm only folds at the elbow, it never spins on itself.
void testHinge(){
 demo();looping=false;const int hand=findBone("hand_r"),elbow=bones[hand].parent,shoulder=bones[elbow].parent;
 auto off=[&]{const V plane=Vector3CrossProduct(worldPos(elbow)-worldPos(shoulder),worldPos(hand)-worldPos(elbow));float worst=0;
  for(int i:{shoulder,elbow})worst=max(worst,Vector3Angle(rotateV(mul(bones[i].orientation,invQ(restQ(i))),*hingeOf(elbow)),plane)*RAD2DEG);return worst;};
 for(auto& b:bones)b.keys.clear();
 reachTrack(hand,{{0,Goal{{-32,104,2},V{-.3f,-.5f,-1}}},{10,Goal{{-33,152,8},V{-1,-.4f,0}}},{20,Goal{{-6,146,40},V{-.7f,-1,-.1f}}}},1,{});
 float worst=0;for(int t=0;t<=20;t++){update(t);worst=max(worst,off());}
 require(worst<10,"forearm spins on itself "+to_string(worst));
 for(auto& b:bones)b.keys.clear();
 setKey(bones[shoulder],0,{0,0,75,0,0,0});body::Request q{};q.start=q.end=20;q.targets[hand].point={-15,165,40};body::bakeMotion(q);update(20);
 require(off()<10,"forearm spins in whole body reach "+to_string(off()));demo();
}
// Walk, turn back, fight: planted feet stay put, each blow lands on its frame, one undo removes everything.
void testSteer(){
 if(!fs::exists("motions.bin"))return;
 demo();looping=false;for(auto& b:bones)b.clear();addActor("Noah",false);place(cast[1],0,170,180);selectActor(0);const J before=sceneData();
 const J walk=command({{"op","steer"},{"end",150},{"moves",{{{"actor",cast[0].name},{"speed_cm_s",140}},{{"actor",cast[0].name},{"frame",70},{"speed_cm_s",140},{"direction_deg",180}}}}});
 const J& w=walk["actors"][cast[0].name];require(w["max_slide_cm"]<5&&w["floor_depth_cm"]<1,"steered feet "+walk.dump());
 // Hips never turn further over a planted foot than a leg allows.
 {const int hip=findBone("pelvis");update(0,true);const Q rest=bones[hip].orientation;
 for(int t=60;t<=150;t++)for(auto name:{"foot_l","foot_r"}){
 update(t);const int f=findBone(name);auto side=[&](int i,Q was){const V d=rotateV(mul(bones[i].orientation,invQ(was)),{1,0,0});return atan2f(-d.z,d.x);};
 if(worldPos(f).y<9)require(abs(remainderf(side(f,restQ(f))-side(hip,rest),2*PI))<1.1f,"twisted leg "+to_string(t));
 }}
 update(70);const float far=worldPos(0).z;update(150);require(far>150&&worldPos(0).z<far-80,"steered turn "+to_string(far)+" "+to_string(worldPos(0).z));
 command({{"op","undo"}});require(sceneData()==before,"steer undo");
 // Knees stay in front of a runner who turns back, never out to the side.
 command({{"op","steer"},{"end",110},{"moves",{{{"actor",cast[0].name},{"speed_cm_s",330}},{{"actor",cast[0].name},{"frame",45},{"speed_cm_s",330},{"direction_deg",180}}}}});
 {const int hip=findBone("pelvis");update(0,true);const Q rest=bones[hip].orientation;
 for(int t=5;t<=110;t++){update(t);const Q back=invQ(mul(bones[hip].orientation,invQ(rest)));for(int j=0;j<2;j++){
 auto [top,mid,end]=chain(findBone(j?"foot_r":"foot_l"));const V leg=worldPos(end)-worldPos(top),knee=worldPos(mid)-worldPos(top);
 const float out=rotateV(back,knee-leg*(knee.y/min(-1.f,leg.y))).x*(j?-1:1);require(out<15,"splayed knee "+to_string(t)+" "+to_string(out));
 }}}
 command({{"op","undo"}});require(sceneData()==before,"running turn undo");
 const J fight=command({{"op","steer"},{"end",110},{"blows",{{{"actor",cast[0].name},{"frame",50},{"limb","hand_l"}},{{"actor","Noah"},{"frame",85},{"limb","hand_r"},{"answer","block"}}}}});
 require(fight["blows"].size()==2&&fight["blows"][0]["frame"]==50&&fight["blows"][1]["frame"]==85,"steered blows "+fight.dump());
 for(auto& b:fight["blows"])require(b["gap_cm"]<3,"steered contact "+b.dump());
 command({{"op","undo"}});removeActor(1);history.clear();future.clear();demo();
}
void testObservation(){
 demo();looping=false;for(auto& b:bones)b.keys.clear();
 const int l=findBone("foot_l"),r=findBone("foot_r");
 bones[findBone("pelvis")].keys[0]={0,0,0,0,-6,0};
 plant(l,0,last,{},V{0,0,1});
 for(int i=0;i<=16;i++)reach(r,i,{-10,8,float(i)},V{0,0,1},restQ(r));
 auto before=project();long rev=revision;
 J request={{"op","footwork"},{"start",0},{"end",16},{"preview",true}};
 auto trial=command(request);
 require(trial["satisfied"]==true&&trial["committed"]==false&&before==project()&&rev==revision,"footwork dry run "+trial.dump());
 request["preview"]=false;auto done=command(request);
 require(done["committed"]==true&&done["after"]["slide_total_cm"]<done["before"]["slide_total_cm"],"step repair");
 for(int i=0;i<=16;i++){update(i);require(activePin(l,i)&&Vector3Distance(worldPos(l),activePin(l,i)->at(i))<.001,"changed lock");}
 command({{"op","undo"}});require(project()==before,"repair undo");history.clear();future.clear();
}
void testSurface(){
 Skin s;s.tris={0,1,2,3,4,5};s.verts.resize(6);s.fabric={3,4,5};s.rank={1,1,1};
 vector<V> p={{-3,5,-3},{0,5,3},{3,5,-3},{0,4.6f,0},{1,6,0},{-1,6,0}};
 vector<V> normal(6,V{0,1,0});auto original=p;
 surface::Tree tree;tree.build(s,p);tree.scan(p);
 require(tree.fabricHits()==1&&tree.hits.size()==1,"mesh crossing");
 auto rest=p;rest[3]={0,6,1};tree.learn(rest,normal,1,vector<char>(6));tree.refit(p);
 tree.lay(p,normal,.4f);tree.scan(p);
 require(tree.hits.empty()&&p[3].y>5,"cloth tip separated");
 for(int i=0;i<3;i++)require(Vector3Distance(p[i],original[i])==0,"body protected");
 tree.scan(original);require(tree.hits.size()==1,"refit");
 s.tris={0,1,2,0,4,5};surface::Tree seam;seam.build(s,original);seam.scan(original);
 require(seam.hits.empty(),"adjacent triangles");
}
void testLimbs(){
 // A steady hold is a grip, hands that pass each other are not.
 vector<V> palms(40,V{4,2,0});for(int i=20;i<40;i++)palms[i].x=4+3.f*(i-19);
 const auto held=selfcontact::steady(palms);require(held[5]&&!held[19]&&!held[30],"grip");
 // An arm pushed into the chest comes out, a locked hand stays.
 demo();for(auto& b:bones)b.keys.clear();last=10;update(0);
 const int hand=findBone("hand_l");const V chest=bones[findBone("spine_03")].pos;
 for(int i=0;i<=10;i++)reach(hand,i,chest+V{0,0,4},V{0,-1,0},restQ(hand));
 J ask={{"op","self_contact"},{"start",0},{"end",10},{"revision",nullptr},{"preserve",J::array()},{"tolerance_cm",.4},{"preview",false}};
 auto r=command(ask);
 require(r["satisfied"]==true&&r["after"]["peak_cm"].get<float>()<r["before"]["peak_cm"].get<float>()*.6f,"arm out of the chest "+r.dump());
 command({{"op","undo"}});ask["preserve"]={"hand_l"};command(ask);update(5);
 require(Vector3Distance(bones[hand].pos,chest+V{0,0,4})<1,"preserved hand");history.clear();future.clear();
}
void testMotion(){
 testSurface();
 testLimbs();
 testObservation();
 testSteer();
 testHinge();
 testProblems();
 testOrganic();
 testBody();
 if(fs::exists("deps/physics/mujoco/mujoco.dll")){testRagdoll();testContacts();}
 exportFBX("test.fbx");check("test.fbx");importRig("test.fbx");importClip();check("test.fbx");
 testHistory();
 demo();
 // A direction set on one goal only turns smoothly from the direction shown at the other.
 {reachTrack(findBone("hand_l"),{{10,Goal{{34,114,30}}},{20,Goal{{34,120,30},{},V{-90,0,0}}}},1,{});Q before{};float worst=0;
 for(int t=10;t<=20;t++){update(t);const Q q=bones[findBone("hand_l")].orientation;if(t>10)worst=max(worst,float(1-abs(q.x*before.x+q.y*before.y+q.z*before.z+q.w*before.w)));before=q;}
 require(worst<.06,"smooth hand turn "+to_string(worst));}
 demo();
 // The demo run is symmetric: its left stride mirrors its right stride.
 auto left=mirrored(capture(15)),right=capture(45);
 for(size_t i=0;i<left.size();i++)for(int j=0;j<6;j++)require(abs(left[i][j]-right[i][j])<.001,"mirror "+bones[i].name);
 testLayers();
 testFlow();
 testWords();
 testCoach();testMade();
 if(fs::exists(playerProfile)){
 testPoses(); // Its tolerances are set for these limbs.
 testHands();
 testOutfit();
 testCast();
 }
 demo();
 // A full turn over a loop keeps its speed at the seam, and cutting inside a layer fade keeps what the layer showed.
 {looping=true;Track spin{{0,{}},{20,{0,120}},{40,{0,240}},{60,{0,360}}};require(abs(between(spin,{},.5)[1]-3)<1e-6&&abs(between(spin,{},59.5)[1]-357)<1e-6,"spin through the seam");looping=false;}
 putLayer({"fade",10,20,5,20});{P p=baseSample(bones[8],15);p[0]+=40;setKey(bones[8],15,p);}
 {const P cut=sample(bones[8],30);trim(30,60);const P now=sample(bones[8],0);for(int j=0;j<6;j++)require(abs(now[j]-cut[j])<1e-3,"cut in a fade");}
 demo();
 setCurve(bones[8],15,0,{"cubic",2,-2});
 setCurve(bones[8],30,0,{"linear"});
 setCurve(bones[8],45,0,{"step"});
 require(abs(sample(bones[8],37.5)[0]+17.5)<.00001,"linear");
 require(sample(bones[8],59.5)[0]==-35&&sample(bones[8],60)[0]==0,"step");
 plant(13,0,60);plant(21,0,60);
 bones[1].keys[10]={0,5,0,3,-14,0};
 rotateBone(6,10,1,28,false);rotateBone(6,10,0,8,true);
 require(reach(10,10,{34,114,30},V{75,80,-30})<.001,"IK");
 auto snapshot=project();restore(snapshot);require(project()==snapshot,"reload");
 for(int i=0;i<=240;i++){
 update(i*.25);
 for(int k:{13,21}){
 auto pin=activePin(k,i*.25);
 require(pin&&Vector3Distance(pin->target,worldPos(k))<.001,"slip");
 require(rotateV(bones[k].orientation,{0,1,0}).y>.99999,"tilt");
 }}
 exportFBX("test.fbx");check("test.fbx");
 auto pins=motionData()["locks"];
 importRig("test.fbx");importClip();check("test.fbx");
 for(int f=0;f<=last;f++){
 update(f);
 for(auto& lock:pins)require(Vector3Distance(worldPos(findBone(lock.at("bone"))),readVec(lock.at("target")))<.001,"FBX slip");
 }
}
