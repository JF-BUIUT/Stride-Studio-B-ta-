// The body in words, for an AI that reads better than it measures. One table of places serves both ways:
// acting puts a hand on the hip or a knee up on any humanoid, telling says in sentences what a motion does.
namespace words{
const V up{0,1,0};
// Everything is said for the left side, x toward it, y up, z forward. The right side mirrors it.
struct Place{
 string bone,from;           // The bone that carries the place and the joint it is measured from. No bone: a hand in the air, from its shoulder.
 V at,out;                   // Inside the body in head heights, then the way out to the skin. In the air: arm lengths.
 V fingers,palm,elbow;       // Where they point.
 string shape="relaxed";
 bool tip=false;             // The fingertips touch, not the palm.
 float gap=0;                // Head heights in front of the skin.
 float along()const{return !tip?.55f:shape=="open"?1.f:.8f;} // The part of the hand that touches, from the wrist to straight fingertips.
};
const map<string,Place> places={
 {"side",{"","",{.1f,-.985f,.06f},{},{.03f,-1,.12f},{-1,0,.12f},{.5f,0,-1}}},
 {"forward",{"","",{-.04f,0,.97f},{},{0,0,1},{0,-1,0},{.7f,-1,0},"open"}},
 {"sideways",{"","",{.97f,.01f,.05f},{},{1,0,0},{0,-1,0},{0,-.5f,-1},"open"}},
 {"overhead",{"","",{.1f,.97f,.08f},{},{0,1,0},{-.5f,0,.8f},{1,0,-.1f},"open"}},
 {"high_v",{"","",{.52f,.82f,.1f},{},{.5f,1,0},{0,0,1},{1,-.4f,-.3f},"open"}},
 {"guard",{"","",{-.12f,.1f,.42f},{},{-.4f,.85f,.4f},{-.8f,0,-.45f},{.5f,-1,-.05f},"fist"}},
 {"wave",{"","",{.4f,.42f,.2f},{},{.12f,1,0},{0,0,1},{.7f,-1,-.25f},"open"}},
 {"stop",{"","",{-.02f,.08f,.86f},{},{0,1,.25f},{0,-.2f,1},{.7f,-1,0},"open"}},
 {"offer",{"","",{.02f,-.33f,.6f},{},{-.1f,.05f,1},{0,1,0},{.35f,-1,-.35f},"open"}},
 {"point",{"","",{-.05f,0,.97f},{},{0,0,1},{-.35f,-1,0},{.7f,-1,0},"point"}},
 {"top_of_head",{"head","head",{0,.5f,.1f},{.1f,1,.05f},{-1,0,.25f},{},{1,.1f,.2f}}},
 {"forehead",{"head","head",{0,.6f,.1f},{.1f,.1f,1},{-1,.2f,0},{},{.8f,-.6f,.45f}}},
 {"temple",{"head","head",{0,.55f,.1f},{.7f,.05f,.75f},{-.8f,.55f,-.05f},{-.1f,-.75f,-.6f},{1,-.15f,.15f},"open",true}},
 {"eyes",{"head","head",{0,.4f,.1f},{0,0,1},{-1,.12f,0},{},{.8f,-.75f,.45f}}},
 {"ear",{"head","head",{0,.35f,0},{1,0,.1f},{-.1f,.9f,-.35f},{},{.8f,-.8f,.25f}}},
 {"cheek",{"head","head",{0,.12f,.15f},{.75f,0,.65f},{-.15f,1,-.1f},{},{.5f,-1,.3f}}},
 {"mouth",{"head","head",{0,.05f,.15f},{0,0,1},{-.6f,.75f,0},{},{.55f,-1,.35f}}},
 {"chin",{"head","head",{.06f,-.04f,.1f},{.1f,0,1},{-.35f,.8f,-.45f},{-.2f,-.6f,-.75f},{.45f,-1,.25f},"relaxed",true}},
 {"nape",{"head","head",{0,.12f,-.1f},{.15f,0,-1},{-1,.25f,0},{},{1,.35f,.3f}}},
 {"throat",{"neck_01","neck_01",{0,.35f,0},{0,0,1},{-.8f,.5f,0},{},{.6f,-1,.35f}}},
 {"other_shoulder",{"spine_03","upperarm_x",{.15f,-.1f,0},{0,.6f,.8f},{-.75f,.35f,-.45f},{},{.15f,-.8f,1}}},
 {"heart",{"spine_03","neck_01",{-.35f,-1.1f,0},{0,0,1},{-1,.3f,0},{},{.65f,-1,.1f}}},
 {"chest",{"spine_03","neck_01",{0,-1.15f,0},{0,0,1},{-1,.2f,0},{},{.8f,-1,0}}},
 {"crossed",{"spine_03","neck_01",{-.75f,-1.45f,0},{0,0,1},{-1,.25f,-.2f},{},{1,-.7f,.1f},"relaxed",false,.12f}},
 {"clasp",{"spine_03","neck_01",{.17f,-1.2f,0},{0,0,1},{0,1,.75f},{-1,0,0},{1,-.55f,0},"open",false,.75f}},
 {"belly",{"spine_01","pelvis",{0,1.15f,0},{0,0,1},{-1,-.05f,0},{},{1,-.5f,-.2f}}},
 {"hip",{"pelvis","pelvis",{0,.55f,0},{1,0,.25f},{-.3f,-.45f,1},{},{1,0,-.55f}}},
 {"lower_back",{"pelvis","pelvis",{.1f,.85f,0},{.1f,0,-1},{-1,-.2f,0},{},{1,-.1f,-.7f}}},
 {"knee",{"thigh","calf",{0,.25f,0},{.1f,.3f,1},{-.15f,-1,.15f},{},{1,.1f,-.1f}}},
};
// A foot off the ground, from the hip in leg lengths, with where the knee points and the pitch of the foot, toes down.
struct Step{V at,knee;float pitch;};
const map<string,Step> steps={
 {"knee_up",{{0,-.4f,.3f},{.05f,.3f,1},15}},
 {"front",{{0,-.12f,.95f},{0,.6f,1},-55}},
 {"back",{{.03f,-.8f,-.5f},{.05f,-.5f,1},55}},
 {"side",{{.72f,-.62f,.05f},{.3f,.2f,1},-5}},
};
const map<string,array<float,2>> gazes={{"ahead",{0,0}},{"left",{60,0}},{"right",{-60,0}},{"up",{0,-32}},{"down",{0,32}}}; // Yaw to the left, pitch down.
V flip(V v,int side){return {side?-v.x:v.x,v.y,v.z};}
string sideName(int k){return k?"right":"left";}
float angle(V a,V b){return Vector3Angle(a,b)*RAD2DEG;}
Q part(Q q,float u){return ufbx_quat_slerp({0,0,0,1},q,u);}
// What the words need to know of this body, read once at rest: sizes, joints, and where the skin is.
struct Body{
 map<string,int> at;float head=0,arm=0,leg=0,ankle=0;
 vector<int> spine,neck;
 struct Mark{int bone;V point,out;};
 map<string,array<Mark,2>> marks;      // In the axes the bone has turned from rest.
 struct Palm{V along,face;float length;};array<Palm,2> palm;
 vector<Q> rest;
 int id(const string& n)const{auto i=at.find(n);if(i==at.end())fail("This body has no "+n);return i->second;}
 int id(const string& n,int k)const{return id(n+(k?"_r":"_l"));}
 Q turned(int b)const{return mul(bones[b].orientation,invQ(rest[b]));}
 Body(){
  at=boneIndex();for(const char* n:{"pelvis","neck_01","head","spine_01","spine_03","upperarm_l","upperarm_r","hand_l","hand_r","thigh_l","thigh_r","foot_l","foot_r"})id(n);
  for(int k=1;at.count("spine_0"+to_string(k));k++)spine.push_back(at["spine_0"+to_string(k)]);
  for(int k=1;at.count("neck_0"+to_string(k));k++)neck.push_back(at["neck_0"+to_string(k)]);neck.push_back(at["head"]);
  const auto shapes=rag::shapesOf();
  update(0,true);for(auto& b:bones)rest.push_back(b.orientation);
  auto far=[&](string a,string b){return Vector3Distance(worldPos(id(a)),worldPos(id(b)));};
  arm=far("upperarm_l","lowerarm_l")+far("lowerarm_l","hand_l");leg=far("thigh_l","calf_l")+far("calf_l","foot_l");
  head=.105f*(worldPos(at["head"]).y-worldPos(at["foot_l"]).y+.05f*leg)*1.03f;
  ankle=min(worldPos(at["foot_l"]).y,worldPos(at["foot_r"]).y);
  struct Capsule{string bone;V a,b;float r;};vector<Capsule> skin;
  for(auto& s:shapes)skin.push_back({bones[s.bone].name,worldPos(s.bone)+rotateV(bones[s.bone].orientation,s.a)*(1/factor),worldPos(s.bone)+rotateV(bones[s.bone].orientation,s.b)*(1/factor),s.r/factor});
  // The real skin and clothes where there are some, the capsules elsewhere.
  vector<V> points,normals;const Skin* mesh=scene?&sceneSkin():source==playerProfile?playerSkin():nullptr;if(mesh&&!mesh->binds.empty())placeSkin(*mesh,points,normals);
  vector<int> holder(points.size());for(size_t i=0;i<points.size();i++){const auto& v=mesh->verts[i];auto b=mesh->binds.begin()+v.first;holder[i]=mesh->slots[max_element(b,b+v.count,[](auto& a,auto& c){return a.w<c.w;})->slot].bone;points[i]=(points[i]+center)*(1/factor);}
  for(int k:{0,1}){
   auto& p=palm[k];const V hand=worldPos(id("hand",k));const string s=k?"_r":"_l";
   p.along=unit(hand-worldPos(id("lowerarm",k)));V across{0,0,1};p.length=1.05f*head;
   if(at.count("index_01"+s)&&at.count("pinky_01"+s)&&at.count("middle_03"+s)){
    const V i=worldPos(at["index_01"+s]),j=worldPos(at["pinky_01"+s]);p.along=unit((i+j)*.5f-hand);across=unit(i-j);
    float reach=0;for(int b=at["middle_03"+s];b!=id("hand",k);b=bones[b].parent)reach+=Vector3Distance(worldPos(b),worldPos(bones[b].parent));
    p.length=reach+.8f*Vector3Distance(worldPos(at["middle_03"+s]),worldPos(at["middle_02"+s]));
   }
   p.face=unit(Vector3CrossProduct(across,p.along))*(k?1.f:-1.f);
   for(auto& [name,place]:places)if(!place.bone.empty()){
    const bool limb=place.bone=="thigh";const int bone=limb?id("thigh",k):id(place.bone);
    const V out=unit(flip(place.out,k)),inside=worldPos(place.from=="upperarm_x"?id("upperarm",1-k):limb?id("calf",k):id(place.from))+flip(place.at,k)*head;
    auto own=[&](const string& b){return limb?b=="thigh"+s||b=="calf"+s:b=="pelvis"||b=="head"||b.rfind("spine",0)==0||b.rfind("neck",0)==0||(place.from=="upperarm_x"&&(b==string("upperarm")+(k?"_l":"_r")||b.rfind("clavicle",0)==0));};
    float reach=0;for(size_t i=0;i<points.size();i++)if(const V d=points[i]-inside;holder[i]>=0&&own(bones[holder[i]].name)){const float along=Vector3DotProduct(d,out);if(along>reach&&Vector3Length(d-out*along)<.15f*head)reach=along;}
    auto touching=[&](V q){for(auto& c:skin)if(own(c.bone)&&Vector3Distance(rag::closest(q,q,c.a,c.b).second,q)<c.r)return true;return false;};
    if(!reach)for(reach=3*head;reach>.02f*head&&!touching(inside+out*reach);)reach-=.015f*head;
    const V p=inside+out*reach;
    marks[name][k]={bone,p-worldPos(bone),out};
   }
  }
  update(frame);
 }
 V spot(const Mark& m)const{return worldPos(m.bone)+rotateV(turned(m.bone),m.point);}
 // Which way the character faces: the turn of its hips around the vertical.
 Q facing()const{return level(turned(id("pelvis")));}
};
// --- Acting ---
struct Beat{int frame=0,travel=0;map<string,J> say;};
struct Move{int from=0,to=0;J a,b;}; // What a part of the body goes from and to. Null: the animation underneath.
struct Grip{V wrist,elbow;Q wristTurn;}; // The hand turns with its forearm.
struct Player{
 Body body;vector<Beat> beats;int first=0,end=0;
 map<string,vector<Move>> parts;
 const Place* own[2]={}; // What the word "own" means for each hand: a place of a named pose, in the axes of the body.
 struct Swing{int t=-9,from;bool around;V axis,way;Q a,b;};Swing swings[2]; // The arms at the frame before.
 vector<ufbx_transform> under;     // The animation underneath, and what is measured on it.
 V ankle[2],knee[2],elbow[2],wrist[2],hips;Q sole[2],face;
 void look(int t){
  update(t);under.clear();for(auto& b:bones)under.push_back(b.local);
  face=body.facing();hips=worldPos(body.id("pelvis"));
  for(int k:{0,1}){const int f=body.id("foot",k),h=body.id("hand",k);ankle[k]=worldPos(f);sole[k]=bones[f].orientation;knee[k]=bendOf(f);wrist[k]=worldPos(h);elbow[k]=bendOf(h);}
 }
 static float ease(float u){return sense::smooth(u);}
 static const Move& at(const vector<Move>& v,int t){const Move* m=&v.front();for(auto& x:v)if(t>=x.from)m=&x;return *m;}
 static float progress(const Move& m,int t){return m.to<=m.from?float(t>=m.to):clamp(float(t-m.from)/(m.to-m.from),0.f,1.f);}
 void spin(int i,V axis,float deg){if(deg)setWorld(i,mul(turn(rotateV(face,axis),deg),bones[i].orientation)),forward();}
 // A wrist folds this far from its forearm before it hurts.
 static Q eased(Q q,V fingers,V fore){const float a=angle(fingers,fore),most=62;return a<=most?q:mul(ufbx_quat_slerp({0,0,0,1},alignV(fingers,fore),(a-most)/a),q);}
 // Where the hand goes for a word, on the body as it stands now.
 Grip grip(int k,const J& word){
  const int h=body.id("hand",k),shoulder=body.id("upperarm",k);const auto& p=body.palm[k];const V root=worldPos(shoulder);
  if(word.is_null()||word=="free")return {wrist[k],elbow[k],under[h].rotation};
  Place place{"","",{},{},{},{0,-1,0},{.6f,-1,-.3f}};V wrist;Q lean=level(body.turned(body.id("spine_03")));const Body::Mark* mark=nullptr;V touch,out;
  if(word.is_array())wrist=readVec(word);
  else{
   auto it=places.find(word.get<string>());const bool named=word=="own"&&own[k];if(it==places.end()&&!named)fail("Unknown place for a hand: "+word.get<string>());
   place=named?*own[k]:it->second;if(named)lean=face;
   if(place.bone.empty())wrist=root+rotateV(lean,flip(place.at,k))*body.arm;
   else{mark=&body.marks.at(it->first)[k];lean=body.turned(mark->bone);touch=body.spot(*mark);out=rotateV(lean,mark->out);
    float gap=(place.tip?.05f:.13f)+place.gap;if(it->first=="crossed"&&!k)gap+=.42f;if(own[k]){gap+=own[k]->gap;for(V Place::*way:{&Place::fingers,&Place::palm,&Place::elbow})if(Vector3Length(own[k]->*way)>.01f)place.*way=own[k]->*way;}touch=touch+out*(gap*body.head);}
  }
  const V way=unit(rotateV(lean,flip(place.elbow,k)));V fingers=rotateV(lean,flip(place.fingers,k)),palm=mark&&Vector3Length(place.palm)<.01f?out*-1.f:rotateV(lean,flip(place.palm,k));
  Q q;const auto held=bones;
  for(int turn=0;turn<4;turn++){ // The forearm decides how far the hand can follow, and the hand where the wrist goes.
   const V fore=turn?unit(worldPos(h)-worldPos(bones[h].parent)):unit(Vector3Length(fingers)>.01f?fingers:wrist-root);
   const V to=unit(Vector3Length(fingers)>.01f?fingers:fore);q=mul(onto(p.along,p.face,to,palm),body.rest[h]);
   if(turn)q=eased(q,to,fore);
   if(mark){const V now=rotateV(mul(q,invQ(body.rest[h])),p.along);wrist=touch-now*(p.length*place.along());}
   solve(h,wrist,way,q,true);
  }
  const Q bent=bones[h].local.rotation;bones=held;return {wrist,way,bent};
 }
 // The words of a hand at frame t: from one place to the next around the shoulder, not through the body.
 void arm(int k,const Move& m,int t){
  const int h=body.id("hand",k),top=body.id("upperarm",k),collar=bones[top].parent;const float u=ease(progress(m,t));
  auto shrug=[&](const Grip& g){const V d=rotateV(invQ(level(body.turned(body.id("spine_03")))),unit(g.wrist-worldPos(top)));return V{0,0,clamp(d.y+.05f,0.f,1.f)*22.f}+V{0,clamp(d.z-.6f,0.f,1.f)*18.f,0};};
  const bool own=m.a.is_null()||m.a=="free",back=m.b.is_null()||m.b=="free";Grip a=grip(k,m.a),b=grip(k,m.b);
  if(bones[collar].name.rfind("clavicle",0)==0){
   const V s=Vector3Lerp(own?V{}:shrug(a),back?V{}:shrug(b),u);const float w=own&&back?0:own?u:back?1-u:1;const Q kept=bones[collar].local.rotation;
   bones[collar].local.rotation=bones[collar].rest.rotation;forward();const Q lean=level(body.turned(body.id("spine_03")));
   setWorld(collar,mul(turn(rotateV(lean,{0,0,1}),k?-s.z:s.z),mul(turn(rotateV(lean,up),k?s.y:-s.y),bones[collar].orientation)));
   bones[collar].local.rotation=ufbx_quat_slerp(kept,bones[collar].local.rotation,w);forward();a=grip(k,m.a);b=grip(k,m.b);
  }
  const V root=worldPos(top),da=a.wrist-root,db=b.wrist-root;const Q swing=part(alignV(da,db),u);
  const float mid=sinf(PI*u);
  // On the way, stay off the trunk: in front of the chest and the face, or around the side from the back.
  const Q lean=body.turned(body.id("spine_03"));const V from=worldPos(body.id("pelvis"));const float tall=Vector3DotProduct(worldPos(body.id("neck_01"))-from,rotateV(lean,up))+1.6f*body.head,want=1.4f*body.head;
  auto round=[&](V w){w=rotateV(invQ(lean),w-from);const float x=k?-w.x:w.x,a=atan2f(x,w.z)*RAD2DEG;return V{a<-90?a+360:a,hypotf(x,w.z),w.y};}; // Angle from the front toward its own side, distance, height.
  auto straight=[&](V r){const float x=r.y*sinf(r.x*DEG2RAD);return from+rotateV(lean,V{k?-x:x,r.z,r.y*cosf(r.x*DEG2RAD)});};
  V to=root+unit(rotateV(swing,unit(da))+rotateV(lean,V{k?-.25f:.25f,0,1})*(mid*clamp((angle(da,db)-60)/60,0.f,1.f)))*Lerp(Vector3Length(da),Vector3Length(db),u); // A wide move passes in front.
  const V ra=round(a.wrist),rb=round(b.wrist);const bool same=swings[k].t==t-1&&swings[k].from==m.from;auto behind=[&](V r){return r.x>105&&r.z<tall-.6f*body.head;};
  const bool around=same?swings[k].around:behind(ra)||behind(rb);if(around)to=straight(Vector3Lerp(ra,rb,u)); // Decided once for the whole move.
  if(V r=round(to);mid>.01f&&r.y<want&&r.z<tall){
   const float push=min(1.f,3*mid)*min(1.f,(tall-r.z)/body.head)*(want-r.y);
   if(around)r.y+=push,to=straight(r);else to=to+rotateV(lean,V{0,0,1})*push;
  }
  if(mid>.01f){ // Nor through the thigh, nor so close to the shoulder that the elbow folds flat.
   auto keep=[&](V near,float least){const V d=to-near;const float l=Vector3Length(d);if(l<least)to=near+(l>.01f?d*(1/l):rotateV(lean,V{k?-1.f:1.f,0,0}))*Lerp(l,least,min(1.f,1.6f*mid));};
   keep(rag::closest(to,to,worldPos(body.id("thigh",k)),worldPos(body.id("calf",k))).second,.85f*body.head);keep(root,.36f*body.arm);
  }
  if(m.b=="wave"&&t>m.to){ // Two swings a second until the hand leaves.
   int until=t+99;for(auto& x:parts.at(k?"right_hand":"left_hand"))if(x.from>m.from){until=x.from;break;}
   to=to+rotateV(lean,V{(k?-.2f:.2f)*body.arm*min(1.f,min(t-m.to,until-t)/5.f)*sinf(2*PI*(t-m.to)/15),0,0});
  }
  const V axis=unit(to-root);V way=elbowDirection(h,to,unit(Vector3Lerp(a.elbow,b.elbow,u)+V{0,-.001f,0}),.75f*mid*mid); // Between two places the elbow hangs.
  if(Swing& s=swings[k];s.t==t-1){ // It turns around the arm at a human pace, never in a flip.
   const V was=unit(perpendicularTo(rotateV(alignV(s.axis,axis),s.way),axis)),now=unit(perpendicularTo(way,axis));const float off=atan2f(Vector3DotProduct(Vector3CrossProduct(was,now),axis),Vector3DotProduct(was,now))*RAD2DEG;
   way=rotateV(turn(axis,clamp(off,-16.f,16.f)),was);
  }
  // Two ways to turn a wrist from one place to the next: keep the one it began with.
  auto side=[](Q q,Q like){return q.x*like.x+q.y*like.y+q.z*like.z+q.w*like.w<0?Q{-q.x,-q.y,-q.z,-q.w}:q;};
  Q qa=a.wristTurn,qb=side(b.wristTurn,qa);if(same)qa=side(qa,swings[k].a),qb=side(qb,swings[k].b);
  swings[k]={t,m.from,around,axis,way,qa,qb};
  const double half=acos(clamp(double(qa.x*qb.x+qa.y*qb.y+qa.z*qb.z+qa.w*qb.w),-1.,1.)),p=half<1e-4?1-u:sin((1-u)*half)/sin(half),q=half<1e-4?u:sin(u*half)/sin(half);
  const array<int,3> bonesOf=chain(h);array<Q,3> kept;for(int j=0;j<3;j++)kept[j]=bones[bonesOf[j]].local.rotation;
  solve(h,to,way,bones[h].orientation,true);bones[h].local.rotation=ufbx_quat_normalize({qa.x*p+qb.x*q,qa.y*p+qb.y*q,qa.z*p+qb.z*q,qa.w*p+qb.w*q});
  const float w=own&&back?0:own?min(1.f,3*u):back?min(1.f,3*(1-u)):1;
  if(w<1)for(int j=0;j<3;j++)bones[bonesOf[j]].local.rotation=ufbx_quat_slerp(kept[j],bones[bonesOf[j]].local.rotation,w);
  forward();
 }
 static float number(const J& m,const char* k){return m.is_null()?0:m.value(k,0.f);}
 // Hips, trunk and legs. The hips move so that the weight stays over the feet that carry it.
 void trunk(int t){
  const Move* b=parts.count("body")?&at(parts["body"],t):nullptr;const Move* l[2]={};float lift[2]={};
  for(int k:{0,1})if(auto i=parts.find(k?"right_leg":"left_leg");i!=parts.end()){l[k]=&at(i->second,t);const float u=ease(progress(*l[k],t));auto off=[](const J& j){return j.is_null()||j=="down"?0.f:1.f;};lift[k]=Lerp(off(l[k]->a),off(l[k]->b),u);}
  if(!b&&!l[0]&&!l[1])return;
  const int pelvis=body.id("pelvis");const float u=b?ease(clamp(progress(*b,t)*1.1f,0.f,1.f)):0,on=!b?0:Lerp(b->a.is_null()?0:1,b->b.is_null()?0:1,u);
  auto value=[&](const char* k){return !b?0:b->a.is_null()?number(b->b,k):b->b.is_null()?number(b->a,k):Lerp(number(b->a,k),number(b->b,k),u);};
  const float crouch=value("crouch"),lean=value("lean"),tilt=value("tilt"),twist=value("twist");
  auto weigh=[&]{V sum=worldPos(pelvis)*.14f+(worldPos(body.id("spine_03"))+worldPos(body.id("neck_01")))*.25f+worldPos(body.id("head"))*.08f;for(int k:{0,1})sum=sum+worldPos(body.id("calf",k))*.14f;return sum;};
  V before{},wanted{};float hold=0;for(int k:{0,1})wanted=wanted+ankle[k]*(1-lift[k]),hold+=1-lift[k];
  wanted=hold>.05f?wanted*(1/hold)-(ankle[0]+ankle[1])*.5f:V{};wanted.y=0;
  if(b){
   setWorld(pelvis,mul(face,body.rest[pelvis]));for(int i:body.spine)bones[i].local.rotation=bones[i].rest.rotation;for(int i:body.neck)bones[i].local.rotation=bones[i].rest.rotation;forward();
   before=weigh();const float n=float(body.spine.size()),bow=1.38f*lean+26*crouch; // The curve of the back makes the trunk lean less than its bones turn.
   setPoint(pelvis,hips-up*(.56f*crouch*body.leg));forward();spin(pelvis,{1,0,0},bow*.35f);spin(pelvis,up,twist*.2f);spin(pelvis,{0,0,1},-tilt*.2f);
   for(int i:body.spine){spin(i,{1,0,0},bow*.65f/n);spin(i,{0,0,1},-tilt*.8f/n);spin(i,up,twist/n);}
  }else before=weigh();
  for(int pass=0;pass<3;pass++){
   for(int k:{0,1})if(lift[k]<.5f)solve(body.id("foot",k),ankle[k],knee[k],sole[k],true);
   V shift=wanted-(weigh()-before);shift.y=0;V at=worldPos(pelvis)+shift*(pass?.5f:1.f);
   for(int k:{0,1})if(lift[k]<.5f){const V hip=at+worldPos(body.id("thigh",k))-worldPos(pelvis);const float most=max(.99f*body.leg,min(body.leg,Vector3Distance(hips,ankle[k])*.9f)),d=Vector3Distance(hip,ankle[k]);if(d>most)at.y-=(d-most)*1.02f;}
   setPoint(pelvis,at);forward();
  }
  if(b&&on<1){ // Come in from the animation underneath, and go back to it.
   vector<int> mine=body.spine;mine.insert(mine.end(),body.neck.begin(),body.neck.end());mine.push_back(pelvis);
   for(int i:mine){auto& x=bones[i].local;const auto& v=under[i];x.rotation=ufbx_quat_slerp(v.rotation,x.rotation,on);for(int j=0;j<3;j++)x.translation.v[j]=Lerp(float(v.translation.v[j]),float(x.translation.v[j]),on);}
   forward();
  }
  for(int k:{0,1}){
   const int f=body.id("foot",k);V to=ankle[k],way=unit(knee[k]+rotateV(face,flip({.45f,0,1},k))*(3*crouch*on));Q q=sole[k];
   if(l[k]){
    auto goal=[&](const J& j,V& p,V& w,Q& r){if(j.is_null()||j=="down"){p=to;w=way;r=q;return;}auto i=steps.find(j.get<string>());if(i==steps.end())fail("Unknown place for a leg: "+j.get<string>());
     p=worldPos(body.id("thigh",k))+rotateV(face,flip(i->second.at,k))*body.leg;w=unit(rotateV(face,flip(i->second.knee,k)));r=mul(mul(face,turn({1,0,0},i->second.pitch)),body.rest[f]);};
    V p[2],w[2];Q r[2];goal(l[k]->a,p[0],w[0],r[0]);goal(l[k]->b,p[1],w[1],r[1]);const float v=ease(progress(*l[k],t));
    to=Vector3Lerp(p[0],p[1],v);to.y+=.06f*body.leg*sinf(PI*v)*(lift[k]<1);way=unit(Vector3Lerp(w[0],w[1],v));q=ufbx_quat_slerp(r[0],r[1],v);
   }
   solve(f,to,way,q,true);
  }
 }
 // The eyes lead: the head arrives before the rest, and never turns further than a neck does.
 void gaze(int t){
  const bool moved=parts.count("body");if(!parts.count("look")&&!moved)return;
  static const vector<Move> ahead{{0,0,J("ahead"),J("ahead")}};const auto& v=parts.count("look")?parts["look"]:ahead;const Move& m=at(v,t);const float u=ease(clamp(progress(m,t)*1.35f,0.f,1.f));
  const int skull=body.id("head"),chest=body.id("spine_03");const V eyes=worldPos(skull);
  auto aim=[&](const J& w)->Q{
   if(w.is_null()||w=="free")return body.turned(skull);
   array<float,2> a{};float roll=0;
   if(w.is_array())a=w.get<array<float,2>>(),roll=w.size()>2?w[2].get<float>():0;
   else if(auto g=gazes.find(w.get<string>());g!=gazes.end())a=g->second;
   else{const int who_=findActor(w.get<string>()),home=who;V target{};others([&](int i){if(i==who_){update(t);target=across(cast[i],cast[home],worldPos(findBone("head")));}});
    const V d=rotateV(invQ(face),target-eyes);a={atan2f(d.x,d.z)*RAD2DEG,-atan2f(d.y,hypotf(d.x,d.z))*RAD2DEG};}
   return mul(face,mul(turn(up,a[0]),mul(turn({1,0,0},a[1]),turn({0,0,1},-roll))));
  };
  Q goal=ufbx_quat_slerp(aim(m.a),aim(m.b),u);const Q base=body.turned(chest);Q rel=mul(invQ(base),goal);if(rel.w<0)rel={-rel.x,-rel.y,-rel.z,-rel.w};
  const float a=2*acosf(clamp(float(rel.w),-1.f,1.f))*RAD2DEG;if(a>68)rel=part(rel,68/a);
  const float n=float(body.neck.size());for(int i=0;i<len(body.neck);i++){setWorld(body.neck[i],mul(mul(base,part(rel,(i+1)/n)),body.rest[body.neck[i]]));forward();}
 }
 void pose(int t){look(t);trunk(t);gaze(t);for(int k:{0,1})if(auto i=parts.find(k?"right_hand":"left_hand");i!=parts.end())arm(k,at(i->second,t),t);}
 // Every beat keeps what the one before said, unless it says otherwise.
 void plan(){
  bool still=true;for(auto& b:bones)still=still&&!animated(b);
  if(still){ // Nobody moves underneath: stand, arms down, rather than in the pose of the model.
   Beat stand;stand.say={{"left_hand","side"},{"right_hand","side"},{"look","ahead"},{"body",J::object()}};
   if(beats.front().frame==0)for(auto& [k,v]:stand.say){if(!beats.front().say.count(k))beats.front().say[k]=v;}
   else beats.insert(beats.begin(),stand);
  }
  first=beats.front().frame;
  for(const char* name:{"body","left_leg","right_leg","look","left_hand","right_hand"}){
   vector<Move> v;J last_;int free=0;const bool leg=string(name).find("leg")!=string::npos;
   for(auto& b:beats){
    auto said=b.say.find(name);if(said==b.say.end())continue;
    J next=said->second;if(string(name)=="body"&&last_.is_object()){J all=last_;all.update(next);next=all;}
    if(leg&&next=="down"&&v.empty()&&beats.front().frame<b.frame)continue;
    if(!v.empty()&&next==last_){free=b.frame;continue;} // Said again: held until here.
    const int most=b.travel?b.travel:natural(name,last_,next,b.frame);v.push_back({b.frame==0?0:max(free,b.frame-most),b.frame,last_,next});free=b.frame;last_=next;
   }
   if(!v.empty()){first=min(first,v.front().from);parts[name]=v;}
  }
 }
 // How long a person takes for it, in frames.
 int natural(const string& name,const J& a,const J& b,int t){
  if(name=="body"){float most=0;for(auto [k,full]:{pair<const char*,float>{"crouch",1},{"lean",70},{"tilt",40},{"twist",80}})most=max(most,abs(number(a,k)-number(b,k))/full);return int(10+18*min(1.f,most));}
  if(name=="look")return 9;
  if(name.find("leg")!=string::npos)return 11;
  const int k=name=="right_hand";look(max(0,t-12));const V p=grip(k,a).wrist,q=grip(k,b).wrist,root=worldPos(body.id("upperarm",k));return clamp(int(8+12*max(Vector3Distance(p,q)/body.arm,angle(p-root,q-root)/62)),8,32);
 }
};
// --- Telling ---
string listed(const vector<string>& v,const char* last=" and "){string s;for(size_t i=0;i<v.size();i++)s+=(i?i+1==v.size()?last:", ":"")+v[i];return s;}
string cm(float x){return to_string(int(roundf(x)))+" cm";}
string placeName(string n){replace(n.begin(),n.end(),'_',' ');return n;}
struct Teller{
 Body body;
 V palmAt(int k,float along=.55f){const int h=body.id("hand",k);return worldPos(h)+rotateV(body.turned(h),body.palm[k].along)*(body.palm[k].length*along);}
 // On the body when it touches, otherwise where it is around it.
 string hand(int k){
  const int h=body.id("hand",k);
  string best;float near=.75f*body.head;
  for(auto& [name,m]:body.marks){const auto& p=places.at(name);if(p.gap>.5f)continue;const float d=Vector3Distance(body.spot(m[k]),palmAt(k,p.along()))+(p.tip?.05f:-.13f)*body.head;if(d<near){near=d;best=name;}}
  if(!best.empty())return (best=="crossed"?"crossed on the chest":(near<.35f*body.head?"on the ":"near the ")+placeName(best));
  const Q face=body.facing();const V w=worldPos(h),r=rotateV(invQ(face),w-worldPos(body.id("upperarm",k)));const float own=(k?-r.x:r.x)/body.arm,ahead=r.z/body.arm;
  const float y=w.y,hd=worldPos(body.id("head")).y,sh=worldPos(body.id("upperarm",k)).y,hip=worldPos(body.id("pelvis")).y,floor=min(worldPos(body.id("foot_l")).y,worldPos(body.id("foot_r")).y);
  if(abs(own)<.3f&&abs(ahead)<.3f&&r.y<-.8f*body.arm)return "hanging at the side";
  const string level=y>hd+body.head?"above the head":y>hd-.1f*body.head?"at head height":y>sh-.15f*body.arm?"at shoulder height":y>sh-.5f*body.arm?"at chest height":y>hip+.1f*body.arm?"at belly height":y>hip-.2f*body.leg?"at hip height":y>floor+.25f*body.leg?"at knee height":"near the floor";
  vector<string> where;if(abs(ahead)>.25f)where.push_back(cm(abs(r.z)*factor)+(ahead>0?" ahead":" behind"));if(own>.35f)where.push_back(cm(abs(r.x)*factor)+" out to the side");if(own<-.3f)where.push_back("across the body");
  return level+(where.empty()?"":", "+listed(where));
 }
 string detail(int k){
  const int h=body.id("hand",k),l=bones[h].parent,a=bones[l].parent;const float bend=angle(worldPos(l)-worldPos(a),worldPos(h)-worldPos(l));
  const V p=rotateV(invQ(body.facing()),rotateV(body.turned(h),body.palm[k].face));string s=bend<25?"arm straight":"elbow bent "+to_string(int(roundf(bend/5)*5));
  for(auto& [v,n]:vector<pair<V,string>>{{{0,1,0},"up"},{{0,-1,0},"down"},{{0,0,1},"forward"},{{0,0,-1},"back"},{{k?1.f:-1.f,0,0},"inward"},{{k?-1.f:1.f,0,0},"outward"}})if(Vector3DotProduct(p,v)>.75f)s+=", palm "+n;
  return s;
 }
 string stance(){
  const V hip=worldPos(body.id("pelvis")),neck=worldPos(body.id("neck_01")),top=unit(neck-hip);const Q face=body.facing();const V r=rotateV(invQ(face),top);
  const float low=min(worldPos(body.id("foot_l")).y,worldPos(body.id("foot_r")).y),tall=(hip.y-low)/body.leg;vector<string> s;
  if(top.y<.45f)s.push_back(hip.y<.45f*body.leg?r.z>.5f?"lying face down":r.z<-.5f?"lying on the back":"lying on the side":"bent far over");
  else if(low>.18f*body.leg)s.push_back("in the air");
  else s.push_back(hip.y<.38f*body.leg?"down on the floor, trunk upright":tall<.55f?"in a deep crouch":tall<.8f?"half crouched":tall<.93f?"standing, knees bent":"standing");
  if(top.y>=.45f){
   const float bow=atan2f(r.z,r.y)*RAD2DEG,side=atan2f(r.x,r.y)*RAD2DEG;if(abs(bow)>9)s.push_back("trunk leaning "+to_string(int(abs(bow)))+(bow>0?" degrees forward":" degrees back"));if(abs(side)>8)s.push_back("leaning "+to_string(int(abs(side)))+" degrees to its "+(side>0?"left":"right"));
   const Q t=mul(invQ(face),level(body.turned(body.id("spine_03"))));const float twist=remainderf(2*atan2f(float(t.y),float(t.w))*RAD2DEG,360);if(abs(twist)>10)s.push_back("shoulders turned "+to_string(int(abs(twist)))+" degrees "+(twist>0?"left":"right"));
   const V e=rotateV(invQ(face),rotateV(body.turned(body.id("head")),V{0,0,1}));const float yaw=atan2f(e.x,e.z)*RAD2DEG,pitch=asinf(clamp(e.y,-1.f,1.f))*RAD2DEG;vector<string> g;if(abs(yaw)>18)g.push_back(yaw>0?"left":"right");if(abs(pitch)>18)g.push_back(pitch>0?"up":"down");
   if(!g.empty())s.push_back("looking "+listed(g));
  }
  return listed(s,", ");
 }
 string feet(){
  vector<string> s;const Q face=body.facing();V p[2];for(int k:{0,1})p[k]=worldPos(body.id("foot",k));const V d=rotateV(invQ(face),p[0]-p[1]);
  const float rest=body.ankle;for(int k:{0,1})if(p[k].y-rest>.1f*body.leg)s.push_back(sideName(k)+" foot "+cm((p[k].y-rest)*factor)+" off the ground");
  if(s.empty()){if(abs(d.z)>.22f*body.leg)s.push_back(string(d.z>0?"left":"right")+" foot "+cm(abs(d.z)*factor)+" in front");if(d.x>.55f*body.leg)s.push_back("feet "+cm(d.x*factor)+" apart");if(d.x<0)s.push_back("legs crossed");}
  return listed(s);
 }
 string pose(int t){
  update(t);const string l=hand(0),r=hand(1);string s=stance();if(const string f=feet();!f.empty())s+="; "+f;
  s+=l==r?"; both hands "+l+" ("+detail(0)+")":"; left hand "+l+" ("+detail(0)+"); right hand "+r+" ("+detail(1)+")";
  const int home=who;const V me=worldPos(body.id("pelvis"));const Q face=body.facing();
  others([&](int i){if(!boneIndex().count("pelvis"))return;update(t);const V d=rotateV(invQ(face),across(cast[i],cast[home],worldPos(findBone("pelvis")))-me);
   s+="; "+cast[i].name+" is "+cm(hypotf(d.x,d.z)*factor)+(abs(d.x)>abs(d.z)?d.x>0?" to the left":" to the right":d.z>0?" ahead":" behind");});
  return s;
 }
 // What moves, when, from where to where: the clip as a storyboard one can read.
 J motion(int start,int end){
  struct Line{int from,to;float size;string text;};vector<Line> lines;
  const int n=end-start+1;struct Seen{V hand[2],foot[2],hip;float turn,bow,twist;string on[2];};vector<Seen> all;const float rest=body.ankle;float yaw=0,was=0;
  for(int t=start;t<=end;t++){
   update(t);Seen s;const Q face=body.facing();const V neck=worldPos(body.id("neck_01"));
   for(int k:{0,1})s.hand[k]=rotateV(invQ(face),palmAt(k)-neck),s.foot[k]=worldPos(body.id("foot",k)),s.on[k]=hand(k);
   s.hip=worldPos(body.id("pelvis"));const float now=2*atan2f(float(face.y),float(face.w))*RAD2DEG;yaw=t==start?now:yaw+remainderf(now-was,360);was=now;s.turn=yaw;
   const V r=rotateV(invQ(face),unit(neck-s.hip));s.bow=atan2f(r.z,r.y)*RAD2DEG;const Q w=mul(invQ(face),level(body.turned(body.id("spine_03"))));s.twist=remainderf(2*atan2f(float(w.y),float(w.w))*RAD2DEG,360);all.push_back(s);
  }
  // Stretches where a value changes fast enough, short pauses joined.
  auto spans=[&](function<float(int)> speed,float least,function<void(int,int)> f){
   int from=-1,quiet=0;for(int i=1;i<=n;i++){const bool on=i<n&&speed(i)>least;if(on){if(from<0)from=i-1;quiet=0;}else if(from>=0&&(++quiet>3||i==n)){if(i-quiet-from>=2)f(from,i-quiet);from=-1;quiet=0;}}
  };
  auto when=[&](int i){return start+i;};const float real=factor;
  for(int k:{0,1}){
   auto v=[&](int i){return Vector3Distance(all[i].hand[k],all[i-1].hand[k])*real*30;};
   spans(v,.9f*body.arm*real,[&](int a,int b){
    float peak=0,path=0,far=0;int turnAt=b;for(int i=a+1;i<=b;i++){peak=max(peak,v(i));path+=v(i)/30;const float d=Vector3Distance(all[i].hand[k],all[a].hand[k]);if(d>far){far=d;turnAt=i;}}
    const float gone=Vector3Distance(all[b].hand[k],all[a].hand[k]);const bool back=gone<.45f*far;
    // A wave: the hand turns back, over 4 cm, again and again. Its first way there does not count as width.
    int turns=0,top=a;float wide=0,best=0;V corner=all[a].hand[k],side{};
    for(int i=a+1;i<=b;i++){const V d=all[i].hand[k]-corner;const float x=Vector3DotProduct(d,side);
     if(Vector3Length(side)<.5f){if(Vector3Length(d)*real>4)side=unit(d),best=Vector3Length(d),top=i;}
     else if(x>best)best=x,top=i;
     else if((best-x)*real>4){if(turns++)wide=max(wide,best);corner=all[top].hand[k];side=unit(all[i].hand[k]-corner);best=Vector3Distance(all[i].hand[k],corner);top=i;}}
    string s=sideName(k)+" hand"+(turns>2?": "+all[a].on[k]+" -> "+all[b].on[k]+", going back and forth "+to_string((turns+1)/2)+" times, "+cm(wide*real)+" wide":back?": "+all[a].on[k]+" -> "+all[turnAt].on[k]+" at "+to_string(when(turnAt))+" and back":all[a].on[k]==all[b].on[k]?" moves, still "+all[b].on[k]:": "+all[a].on[k]+" -> "+all[b].on[k]);
    if(far*real>8)lines.push_back({when(a),when(b),path,s+" ("+cm(path)+", peak "+to_string(int(peak))+" cm/s)"});});
   spans([&](int i){return max(all[i].foot[k].y,all[i-1].foot[k].y)-rest>.03f*body.leg?1.f:0.f;},.5f,[&](int a,int b){
    float high=0;for(int i=a;i<=b;i++)high=max(high,all[i].foot[k].y-rest);const V d=rotateV(turn(up,-all[a].turn),all[b].foot[k]-all[a].foot[k])*real;
    string way=hypotf(d.x,d.z)<8?"and comes down in place":"and lands "+cm(hypotf(d.x,d.z))+(abs(d.z)>abs(d.x)?d.z>0?" ahead":" behind":d.x>0?" to the left":" to the right");
    lines.push_back({when(a),when(b),hypotf(d.x,d.z)+high*real,sideName(k)+" foot leaves the ground, "+cm(high*real)+" up, "+(b==n-1&&all[b].foot[k].y-rest>.05f*body.leg?"and stays up":way)});});
  }
  spans([&](int i){return hypotf(all[i].hip.x-all[i-1].hip.x,all[i].hip.z-all[i-1].hip.z)*real*30;},30,[&](int a,int b){const V d=rotateV(turn(up,-all[a].turn),all[b].hip-all[a].hip)*real;const float s=hypotf(d.x,d.z);if(s>15)lines.push_back({when(a),when(b),2*s,"travels "+cm(s)+(abs(d.z)>abs(d.x)?d.z>0?" forward":" backward":d.x>0?" to the left":" to the right")+", "+to_string(int(s*30/(b-a)))+" cm/s"});});
  spans([&](int i){return abs(all[i].hip.y-all[i-1].hip.y)*real*30;},22,[&](int a,int b){const float d=(all[b].hip.y-all[a].hip.y)*real;if(abs(d)>7)lines.push_back({when(a),when(b),2*abs(d),string("hips go ")+(d>0?"up ":"down ")+cm(abs(d))});});
  auto swing=[&](float Seen::*v,const char* plus,const char* minus){spans([&,v](int i){return abs(all[i].*v-all[i-1].*v)*30;},35,[&,v,plus,minus](int a,int b){const float d=all[b].*v-all[a].*v;if(abs(d)>12)lines.push_back({when(a),when(b),abs(d),string(d>0?plus:minus)+" "+to_string(int(abs(d)))+" degrees"});});};
  swing(&Seen::turn,"turns left","turns right");swing(&Seen::bow,"trunk leans forward","trunk comes back up");swing(&Seen::twist,"shoulders turn left","shoulders turn right");
  const int found=len(lines);sort(lines.begin(),lines.end(),[](auto& a,auto& b){return a.size>b.size;});if(found>40)lines.resize(40);
  sort(lines.begin(),lines.end(),[](auto& a,auto& b){return tie(a.from,a.to)<tie(b.from,b.to);});
  J out=J::array();for(auto& l:lines)out.push_back("frames "+to_string(l.from)+"-"+to_string(l.to)+": "+l.text);
  J r={{"character",cast[who].name},{"at_start",pose(start)},{"events",out},{"at_end",pose(end)}};if(found>40)r["smaller_events_left_out"]=found-40;
  update(frame);return r;
 }
};
// Bake the beats on one layer, replacing the layer of the same name, and say what came out of it.
J act(const J& req){
 const string name=req.value("layer","Acting");
 if(!req.at("beats").is_array()||req.at("beats").empty()||req.at("beats").size()>60)fail("beats: 1 to 60 key moments");
 for(int i=0;i<len(layers);i++)if(layers[i].name==name){dropLayer(i);break;}
 active=-1;Player play;
 for(auto& j:req.at("beats")){
  Beat b;b.frame=j.at("frame");validTime(b.frame);if(!play.beats.empty()&&b.frame<=play.beats.back().frame)fail("beats must come in order of frame");
  auto given=[&](const char* k){return j.contains(k)&&!j.at(k).is_null();};
  if(given("travel")){b.travel=j.at("travel");if(b.travel<1||b.travel>300)fail("travel: 1 to 300 frames");}
  J trunk=J::object();for(auto [k,lo,hi]:{tuple<const char*,float,float>{"crouch",0,1},{"lean",-45,90},{"tilt",-45,45},{"twist",-90,90}})if(given(k)){const float v=j.at(k);if(!isfinite(v)||v<lo||v>hi)fail(string(k)+": "+to_string(int(lo))+" to "+to_string(int(hi)));trunk[k]=v;}
  if(!trunk.empty())b.say["body"]=trunk;
  for(const char* k:{"left_hand","right_hand","left_leg","right_leg","look","left_shape","right_shape"})if(given(k))b.say[k]=j.at(k);
  if(b.say.empty())fail("beat at frame "+to_string(b.frame)+" says nothing");
  play.beats.push_back(b);
 }
 play.end=req.contains("end")&&!req.at("end").is_null()?req.at("end").get<int>():last;validTime(play.end);if(play.end<play.beats.back().frame)fail("end comes before the last beat");
 for(int k:{0,1})for(auto& b:play.beats)if(b.say.count(k?"right_leg":"left_leg"))for(int i:chain(play.body.id("foot",k)))for(int t=max(0,b.frame-11);t<=play.end;t++)notHeld(i,t);
 play.plan();
 vector<vector<ufbx_transform>> made;set<int> touched;
 for(int t=play.first;t<=play.end;t++){
  play.pose(t);vector<ufbx_transform> now;for(int i=0;i<len(bones);i++){now.push_back(bones[i].local);const auto &a=bones[i].local,&b=play.under[i];
   const double same=abs(a.rotation.x*b.rotation.x+a.rotation.y*b.rotation.y+a.rotation.z*b.rotation.z+a.rotation.w*b.rotation.w);if(same<1-1e-9||hypot(a.translation.x-b.translation.x,a.translation.y-b.translation.y,a.translation.z-b.translation.z)>1e-4)touched.insert(i);}
  made.push_back(now);
 }
 J missed=J::array();
 for(auto& b:play.beats){play.pose(b.frame);for(int k:{0,1})if(auto m=play.parts.find(k?"right_hand":"left_hand");m!=play.parts.end()){
  const Move& move=Player::at(m->second,b.frame);const auto& word=move.b;if(move.to>b.frame||word.is_null()||word=="free"||word=="wave")continue;const Grip g=play.grip(k,word);const float d=Vector3Distance(worldPos(play.body.id("hand",k)),g.wrist)*factor;
  if(d>3)missed.push_back("frame "+to_string(b.frame)+": "+sideName(k)+" hand stops "+cm(d)+" short of "+(word.is_string()?word.get<string>():"the point")+". Crouch or lean toward it, or choose a nearer place.");}}
 Layer l;l.name=name;l.start=play.first;l.end=play.end;l.in=0;l.out=min(10,last-play.end);putLayer(l);
 for(int t=play.first;t<=play.end;t++)for(int i:touched)setKey(bones[i],t,[&]{const auto& x=made[t-play.first][i];P p=offsets(i,x.rotation,sample(bones[i],t));for(int j=0;j<3;j++)p[3+j]=x.translation.v[j]-bones[i].rest.translation.v[j];return p;}());
 // Finger shapes: what the beat says, or what goes with the place.
 vector<Q> scratch;const bool fingers=!fingersOf(scratch).empty();
 for(int k:{0,1})if(fingers){
  map<int,string> shapes;const string part=k?"right":"left";bool alone=true;for(auto& f:fingersOf(scratch))alone=alone&&(f.side!=k||!animated(bones[f.bone]));
  for(auto& b:play.beats){
   string next;if(auto s=b.say.find(part+"_shape");s!=b.say.end())next=s->second;else if(auto h=b.say.find(part+"_hand");h!=b.say.end()&&h->second.is_string()&&places.count(h->second))next=places.at(h->second).shape;
   if(!next.empty())shapes[b.frame]=next;
  }
  if(alone||!shapes.empty()){if(!shapes.count(play.first))shapes[play.first]="relaxed";hand::live(k,play.first,play.end,shapes);}
 }
 frame=play.beats.front().frame;update(frame);
 J poses=J::array(),flaws=J::array();Teller tell;for(auto& b:play.beats)poses.push_back("frame "+to_string(b.frame)+": "+tell.pose(b.frame));
 // A hand that rests on the body by its own words is no flaw, though the rough volumes of the check overlap there.
 auto meant=[&](const J& p){
  const string joint=p.value("bone","");if(p.at("text").get<string>().find("inside its own")==string::npos||joint.rfind("hand_",0)!=0)return false;
  auto i=play.parts.find(joint=="hand_r"?"right_hand":"left_hand");if(i==play.parts.end())return false;
  const int t=p.at("worst_frame");auto touches=[](const J& w){return w.is_string()&&places.count(w)&&!places.at(w).bone.empty();};const Move& m=Player::at(i->second,t);
  return t>=m.to-6?touches(m.b):t<=m.from+6&&touches(m.a);
 };
 const J seen=checkMotion(play.first,play.end,{});for(auto& p:seen.at("problems"))if(p.value("who","")==cast[who].name&&!meant(p))flaws.push_back(p.at("text").get<string>()+" "+p.value("fix",""));
 update(frame);return {{"layer",name},{"start",play.first},{"end",play.end},{"poses",poses},{"out_of_reach",missed},{"problems",flaws}};
}
}
