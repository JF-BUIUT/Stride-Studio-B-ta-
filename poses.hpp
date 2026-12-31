// Twenty strong key poses an AI or a person calls by name, in body proportions so that they fit any humanoid.
// Remade by hand after the reference figures of the WaveSpeed AI pose gallery, see CREDITS.md.
namespace poses{
// x goes out from the limb's own side, y up, z forward.
struct Arm{
 string place;V at{},elbow{},fingers{},palm{};string shape; // A place of words.hpp (at.x: how many heads further off it; the ways given replace its own), "floor" (at: leg lengths from between the feet), or none (at: arm lengths from the shoulder).
};
struct Foot{V at,knee;float yaw=0,pitch=0;}; // The ankle in leg lengths from between the feet, 0 high on the floor. Degrees: toes out, toes down.
struct Stance{
 const char* label;
 V hips;                      // Leg lengths from where they are standing straight.
 array<float,3> pelvis,back;  // Degrees: forward, to the left, turned to the left.
 array<float,3> look;         // Turned to the left, down, tilted to the left.
 array<Arm,2> hands;array<Foot,2> feet; // Left, right.
};
const map<string,Stance> all={
 {"boxing_guard",{"Garde",{0,-.07f,0},{4,0,-35},{6,0,-5},{0,4,0},
  {{{"",{.02f,.12f,.44f},{.3f,-1,0},{-.3f,1,.2f},{-1,0,-.4f},"fist"},{"",{.05f,.2f,.62f},{.8f,-1,.7f},{-.3f,1,.2f},{-1,0,-.4f},"fist"}}},
  {{{{.1f,0,.24f},{.1f,0,1},5},{{.16f,0,-.26f},{.6f,0,1},50}}}}},
 {"punch",{"Coup de poing",{0,-.13f,.03f},{5,0,22},{7,0,25},{0,0,0},
  {{{"",{.05f,.2f,.55f},{.8f,-1,.7f},{-.3f,1,.2f},{-1,0,-.4f},"fist"},{"",{-.22f,.02f,.965f},{1,-.4f,0},{0,0,1},{0,-1,0},"fist"}}},
  {{{{.1f,0,.42f},{.1f,0,1},5},{{.12f,0,-.5f},{.3f,-.2f,1},20,45}}}}},
 {"high_kick",{"Coup de pied",{.06f,-.01f,0},{-22,6,10},{-4,0,-10},{0,0,0},
  {{{"",{-.25f,-.02f,.49f},{.5f,-1,0},{-.3f,1,.2f},{-1,0,-.4f},"fist"},{"",{-.25f,-.05f,.49f},{.5f,-1,0},{-.3f,1,.2f},{-1,0,-.4f},"fist"}}},
  {{{{.05f,0,0},{.3f,0,1},30},{{.06f,1.7f,.74f},{.1f,1,-.3f},0,-108}}}}},
 {"sprint",{"Course",{0,.12f,0},{14,0,12},{8,0,-26},{0,0,0},
  {{{"",{-.12f,.02f,.5f},{.25f,-1,-.3f},{-.2f,.8f,.6f},{-1,0,0},"fist"},{"",{.22f,-.42f,-.5f},{.3f,.3f,-1},{.1f,-1,.1f},{-1,0,0},"fist"}}},
  {{{{.06f,.5f,-.77f},{0,-1,.6f},0,75},{{.04f,.66f,.4f},{0,.6f,1},0,-4}}}}},
 {"jump",{"Saut",{0,.32f,0},{-3,0,0},{-4,0,0},{0,-32,0},
  {{{"",{-.06f,.99f,.05f},{1,0,-.1f},{0,1,0},{-.6f,0,.8f},"open"},{"",{-.06f,.99f,.05f},{1,0,-.1f},{0,1,0},{-.6f,0,.8f},"open"}}},
  {{{{.06f,.33f,-.02f},{0,0,1},0,65},{{.06f,.33f,-.05f},{0,0,1},0,65}}}}},
 {"warrior",{"Guerrier",{.1f,-.38f,0},{0,0,12},{0,0,0},{76,0,0},
  {{{"",{.99f,.02f,.02f},{0,-.5f,-1},{1,0,0},{0,-1,0},"open"},{"",{.99f,.02f,-.02f},{0,-.5f,-1},{1,0,0},{0,-1,0},"open"}}},
  {{{{.66f,0,0},{1,.2f,.05f},82},{{.76f,0,-.03f},{.5f,0,1},15}}}}},
 {"horse_stance",{"Cavalier",{0,-.46f,-.06f},{8,0,0},{-6,0,0},{0,0,0},
  {{{"",{.0f,-.62f,.14f},{.35f,.1f,-1},{-.15f,.1f,1},{0,1,0},"fist"},{"",{.0f,-.62f,.14f},{.35f,.1f,-1},{-.15f,.1f,1},{0,1,0},"fist"}}},
  {{{{.52f,0,0},{1,.2f,.35f},25},{{.52f,0,0},{1,.2f,.35f},25}}}}},
 {"throw",{"Lancer",{-.03f,-.1f,-.05f},{-4,0,-38},{-6,-4,-28},{0,-3,0},
  {{{"",{-.05f,.04f,.985f},{.6f,-1,0},{0,0,1},{0,-1,0},"open"},{"",{.4f,.5f,-.12f},{1,-.6f,-.2f},{0,1,-.15f},{0,.2f,1},"relaxed"}}},
  {{{{.16f,0,.4f},{.1f,0,1},5},{{.2f,0,-.46f},{.6f,0,1},40,40}}}}},
 {"kick",{"Tir du pied",{.05f,-.03f,-.02f},{-16,4,14},{0,0,6},{0,24,0},
  {{{"",{.82f,-.3f,.25f},{0,-1,-.6f},{.9f,-.2f,.3f},{0,-1,0},"relaxed"},{"",{.55f,-.32f,-.55f},{.7f,-.2f,-.7f},{.6f,-.6f,-.4f},{-.6f,-.6f,.3f},"relaxed"}}},
  {{{{.07f,0,0},{.2f,0,1},15},{{-.02f,.8f,.98f},{.1f,1,.1f},0,-38}}}}},
 {"arabesque",{"Arabesque",{.07f,0,.02f},{38,0,-6},{-26,0,4},{0,-6,0},
  {{{"",{-.05f,.14f,.98f},{.6f,-1,0},{0,0,1},{0,-1,0},"open"},{"",{.46f,-.06f,-.88f},{0,1,-.6f},{.35f,0,-1},{0,-1,0},"open"}}},
  {{{{.04f,0,0},{.1f,0,1},10},{{.08f,1.02f,-1.01f},{1,-.3f,0},0,160}}}}},
 {"jazz_hands",{"Mains jazz",{.03f,-.03f,0},{0,3,0},{-2,9,0},{0,-3,-16},
  {{{"",{.42f,.3f,.3f},{.5f,-1,-.3f},{.35f,1,0},{0,0,1},"open"},{"",{.42f,.3f,.3f},{.5f,-1,-.3f},{.35f,1,0},{0,0,1},"open"}}},
  {{{{.2f,0,0},{.3f,0,1},18},{{.24f,0,.12f},{.1f,0,1},12}}}}},
 {"freeze",{"Freeze",{-.28f,-.42f,-.05f},{10,-4,0},{14,-16,8},{12,6,-14},
  {{{"",{.6f,-.74f,.12f},{.5f,.3f,-1},{.6f,-.8f,.1f},{0,-.2f,-1},"point"},{"",{-.5f,-.18f,.42f},{1,.3f,.3f},{-1,0,.05f},{0,-1,0},"open"}}},
  {{{{.6f,0,.02f},{.3f,0,1},25},{{.46f,0,.06f},{.8f,.2f,.7f},45}}}}},
 {"vogue",{"Vogue",{.07f,-.015f,0},{0,-5,0},{-2,-8,0},{48,-4,0},
  {{{"",{-.46f,-.5f,.54f},{1,-.6f,0},{-1,0,.1f},{0,-1,0},"open"},{"top_of_head"}}},
  {{{{.06f,0,-.02f},{.1f,0,1},8},{{-.08f,0,.12f},{-.3f,0,1},-5,55}}}}},
 {"charleston",{"Charleston",{.03f,-.04f,0},{-8,0,0},{-2,0,-10},{0,2,12},
  {{{"",{-.05f,-.5f,.62f},{.5f,-1,-.4f},{-.2f,.1f,1},{-1,0,0},"relaxed"},{"",{.32f,-.7f,-.5f},{.4f,.2f,-1},{.3f,-.8f,-.5f},{-1,0,0},"relaxed"}}},
  {{{{.03f,0,0},{.2f,0,1},10,28},{{-.32f,.42f,.52f},{.5f,.7f,.8f},-15,8}}}}},
 {"bow",{"Révérence",{0,-.025f,-.12f},{62,0,0},{18,0,0},{0,62,0},
  {{{"",{.66f,.3f,-.6f},{.8f,.8f,0},{.6f,.35f,-.5f},{0,1,.3f},"open"},{"belly",{.38f},{},{},{},"open"}}},
  {{{{.07f,0,0},{0,0,1},4},{{.07f,0,0},{0,0,1},4}}}}},
 {"hero_landing",{"Atterrissage",{0,-.66f,-.12f},{48,-11,-6},{30,-18,-12},{0,-8,0},
  {{{"",{.61f,.42f,-.65f},{0,.8f,-.8f},{.65f,.25f,-.7f},{.2f,-.8f,-.6f},"open"},{"floor",{.16f,0,.3f},{1,0,-.5f},{.2f,0,1},{0,-1,0},"open"}}},
  {{{{.22f,0,.16f},{.4f,.6f,1},12},{{.24f,0,-.5f},{.5f,-1,.9f},5,70}}}}},
 {"hero_stance",{"Héros",{0,-.03f,0},{-2,0,0},{-7,0,0},{-14,-20,0},
  {{{"hip",{.1f},{1,0,-.55f},{-.9f,-.55f,.35f},{-.1f,-.5f,-.85f},"fist"},{"hip",{.1f},{1,0,-.55f},{-.9f,-.55f,.35f},{-.1f,-.5f,-.85f},"fist"}}},
  {{{{.31f,0,0},{.3f,0,1},22},{{.31f,0,0},{.3f,0,1},22}}}}},
 {"palm_push",{"Onde de choc",{0,-.26f,.03f},{10,0,14},{8,0,14},{0,0,0},
  {{{"",{.1f,-.62f,-.02f},{.3f,.1f,-1},{-.1f,.1f,1},{0,1,0},"fist"},{"",{-.15f,.04f,.96f},{.8f,-1,0},{0,1,.25f},{0,-.2f,1},"open"}}},
  {{{{.12f,0,-.66f},{.2f,-.2f,1},15,45},{{.1f,0,.5f},{.1f,0,1},5}}}}},
 {"archer",{"Archer",{0,-.005f,0},{0,0,-8},{-2,0,-4},{74,0,0},
  {{{"",{.99f,.04f,.02f},{0,-1,-.4f},{1,0,0},{0,0,1},"fist"},{"",{.01f,.19f,.42f},{1,.3f,-.1f},{-1,.05f,.1f},{0,-.7f,-.8f},"grip"}}},
  {{{{.19f,0,0},{.2f,0,1},14},{{.19f,0,0},{.2f,0,1},14}}}}},
 {"fist_raised",{"Poing levé",{-.03f,-.01f,0},{-2,0,0},{-6,0,6},{-6,-36,0},
  {{{"hip",{.1f},{1,0,-.55f},{-.9f,-.55f,.35f},{-.1f,-.5f,-.85f},"fist"},{"",{.04f,.99f,.05f},{1,0,-.1f},{0,1,0},{-1,0,.2f},"fist"}}},
  {{{{.22f,0,.06f},{.2f,0,1},14},{{.2f,0,0},{.2f,0,1},14}}}}},
};
// The same pose to the other side: the limbs trade places, and what leans or turns goes the other way.
Stance flipped(Stance s){
 swap(s.hands[0],s.hands[1]);swap(s.feet[0],s.feet[1]);s.hips.x*=-1;
 for(auto a:{&s.pelvis,&s.back})(*a)[1]*=-1,(*a)[2]*=-1;
 s.look[0]*=-1;s.look[2]*=-1;return s;
}
const char* layerName="Poses"; // Their own layer: where the character stands and faces is read under it, so one pose never drags the next one along.
// From one pose to the next the feet take a step each, rather than slide or dip through the floor, and a hand on the floor pushes until its arm is straight.
void step(const words::Body& body,int from,int to){
 struct Leg{V at,knee,hip;Q sole,toe;};array<Leg,2> was,will;
 for(auto [legs,t]:{pair{&was,from},pair{&will,to}}){update(t);for(int k:{0,1}){const int f=body.id("foot",k);(*legs)[k]={worldPos(f),bendOf(f),worldPos(f)-worldPos(body.id("thigh",k)),bones[f].orientation,bones[max(0,firstChild(f))].local.rotation};}}
 struct Palm{bool down;V at,elbow;Q turn;};array<Palm,2> palms;update(from);for(int k:{0,1}){const int h=body.id("hand",k);palms[k]={worldPos(h).y<.2f*body.leg,worldPos(h),bendOf(h),bones[h].orientation};}
 auto high=[&](const array<Leg,2>& l){return min(l[0].at.y,l[1].at.y)>body.ankle+.1f*body.leg;};
 const float wait=high(was)||high(will)?0:.35f;// Both together in a jump.
 auto up=[&](const array<Leg,2>& l){const float d=l[0].at.y-l[1].at.y;return abs(d)<.1f*body.leg?-1:d>0?0:1;}; // The raised foot, if one is.
 const int last_=up(was)>=0?1-up(was):up(will)==0?0:1; // It lands before the other leaves, and leaves after the other has landed.
 for(int t=from+1;t<to;t++){
  update(t);
  for(int k:{0,1}){
   const Leg &a=was[k],&b=will[k];const float s=words::Player::ease(clamp((float(t-from)/(to-from)-(k==last_?wait:0))/(1-wait),0.f,1.f));
   V at=Vector3Lerp(a.at,b.at,s);at.y+=min(.15f*Vector3Distance(a.at,b.at),.1f*body.leg)*sinf(PI*s);
   if(abs(a.at.y-b.at.y)>.3f*body.leg){ // A kick swings around the hip.
    at=worldPos(body.id("thigh",k))+rotateV(words::part(alignV(a.hip,b.hip),s),unit(a.hip))*Lerp(Vector3Length(a.hip),Vector3Length(b.hip),s);at.y=max(at.y,min(a.at.y,b.at.y));
   }
   const int f=body.id("foot",k),toe=firstChild(f);const Q sole=ufbx_quat_slerp(a.sole,b.sole,s);
   if(toe>=0){ // Nor does a pointed foot scrape under it.
    const V tip=vec(bones[toe].rest.translation)*1.7f;auto drop=[&](Q q){return rotateV(q,tip).y;};
    const float room=min({drop(body.rest[f])+body.ankle,a.at.y+drop(a.sole),b.at.y+drop(b.sole)});at.y=max(at.y,room-drop(sole));
   }
   solve(f,at,unit(Vector3Lerp(a.knee,b.knee,s)+V{0,0,1e-4f}),sole,true);
   if(toe>=0)bones[toe].local.rotation=ufbx_quat_slerp(a.toe,b.toe,s);
  }
  vector<int> moved;for(int k:{0,1}){for(int i:chain(body.id("foot",k)))moved.push_back(i);if(const int toe=firstChild(body.id("foot",k));toe>=0)moved.push_back(toe);}
  for(int k:{0,1})if(const float held=1-words::Player::ease(clamp((float(t-from)/(to-from)-.2f)/.4f,0.f,1.f));palms[k].down&&held>0){
   const int h=body.id("hand",k);const auto arm=chain(h);vector<Q> free;for(int i:arm)free.push_back(bones[i].local.rotation);
   solve(h,palms[k].at,palms[k].elbow,palms[k].turn,true);
   for(int j=0;j<3;j++)bones[arm[j]].local.rotation=ufbx_quat_slerp(free[j],bones[arm[j]].local.rotation,held),moved.push_back(arm[j]);
  }
  map<int,P> now;for(int i:moved)now[i]=shownPose(i,sample(bones[i],t));
  for(auto& [i,p]:now)setKey(bones[i],t,p);
 }
}
// Reach a pose at frame t, travel frames after the one before, and hold it until the next.
J strike(const string& name,int t,bool mirror=false,int travel=10){
 validTime(t);auto found=all.find(name);if(found==all.end())fail("Pose inconnue : "+name);if(travel<1||travel>300)fail("travel: 1 to 300 frames");
 const Stance s=mirror?flipped(found->second):found->second;
 for(int i=0;i<len(bones);i++)notHeld(i,t);
 int from=max(0,t-travel);Layer l;l.name=layerName;l.start=from;l.end=last;l.in=l.out=0;
 for(auto& old:layers)if(old.name==l.name)l=old,l.start=min(old.start,from),l.end=max(old.end,t);
 l.on=false;putLayer(l);words::Player p;p.look(t);layers[active].on=true;
 const auto& body=p.body;const Q face=p.face;const int pelvis=body.id("pelvis");
 auto mine=[](int i){return bones[i].parent>=0&&bones[i].name.rfind("Face_",0)!=0;};
 for(int i=0;i<len(bones);i++)if(mine(i))bones[i].local=bones[i].rest;
 forward();
 const float tall=worldPos(pelvis).y;const V ground{p.hips.x,0,p.hips.z};
 auto place=[&](V v,int k){return ground+rotateV(face,words::flip(v,k))*body.leg;};
 V at=place(s.hips,0);at.y+=tall;
 setWorld(pelvis,mul(face,body.rest[pelvis]));setPoint(pelvis,at);forward();
 auto bend=[&](int i,const array<float,3>& a,float part){p.spin(i,{1,0,0},a[0]*part);p.spin(i,{0,0,1},-a[1]*part);p.spin(i,words::up,a[2]*part);};
 bend(pelvis,s.pelvis,1);for(int i:body.spine)bend(i,s.back,1.f/body.spine.size());
 J missed=J::array();
 for(int k:{0,1}){
  const Foot& f=s.feet[k];const int foot=body.id("foot",k),toe=firstChild(foot);const Q way=mul(face,turn(words::up,k?-f.yaw:f.yaw)),q=mul(mul(way,turn({1,0,0},f.pitch)),body.rest[foot]);
  V to=place(f.at,k);to.y+=body.ankle;const bool rolled=!f.at.y&&f.pitch>0&&toe>=0;
  if(rolled){const V ball=vec(bones[toe].rest.translation);to=to+rotateV(mul(way,body.rest[foot]),ball)-rotateV(q,ball);} // The heel rises around the ball of the foot.
  solve(foot,to,unit(rotateV(face,words::flip(f.knee,k))),q,true);
  if(rolled)setWorld(toe,mul(way,body.rest[toe])),forward();
  if(const float d=Vector3Distance(worldPos(foot),to)*factor;d>1)missed.push_back(words::sideName(k)+" foot "+words::cm(d));
 }
 p.parts["look"]={{0,0,J(),J{s.look[0],s.look[1],s.look[2]}}};p.gaze(t);
 for(int k:{0,1}){
  const Arm& a=s.hands[k];words::Place own{"","",a.at,{},a.fingers,a.palm,a.elbow};J word=a.place;
  if(a.place.empty()||a.place=="floor"){
   if(a.place=="floor"){V w=place(a.at,k);w.y=.4f*body.head;w=rotateV(invQ(face),w-worldPos(body.id("upperarm",k)))*(1/body.arm);own.at=words::flip(w,k);}
   word="own";
  }else own.gap=a.at.x;
  p.own[k]=&own;
  p.arm(k,{0,0,J(),word},t);
  const float d=Vector3Distance(worldPos(body.id("hand",k)),p.grip(k,word).wrist)*factor;if(d>3)missed.push_back(words::sideName(k)+" hand "+words::cm(d));
 }
 Pose out;for(int i=0;i<len(bones);i++){auto& b=bones[i];P v=offsets(i,b.local.rotation,sample(b,t));for(int j=0;j<3;j++)v[3+j]=b.local.translation.v[j]-b.rest.translation.v[j];out.push_back(v);}
 // The pose before holds until the move begins, and what was held after t now holds this one.
 const Track& beats=editTrack(bones[pelvis]);
 auto before=[&](int f){auto k=beats.lower_bound(f);return k==beats.begin()?-1:prev(k)->first;};auto after=[&](int f){auto k=beats.upper_bound(f);return k==beats.end()?-1:k->first;};
 auto key=[&](int i,int f){auto& keys=editTrack(bones[i]);return keys.empty()||f<0?P{}:between(keys,{},f,false);};
 auto same=[&](int f,int g){for(int i=0;i<len(bones);i++)if(mine(i)){const P a=key(i,f),b=key(i,g);for(int j=0;j<6;j++)if(abs(a[j]-b[j])>1e-6)return false;}return true;};
 const int next=after(t);const bool held=next>=0&&same(t,next),again=beats.count(t);int h=before(t);
 const bool move=again&&h>=0&&same(h,before(h)); // Struck again: the old one goes, with the hold its move began from.
 for(int i=0;i<len(bones);i++)if(mine(i)){auto& keys=editTrack(bones[i]);keys.erase(keys.lower_bound(move?h:h+1),keys.upper_bound(t));}
 h=before(t);from=max(from,h);
 for(int i=0;i<len(bones);i++)if(mine(i)){if(from<t){const P was=key(i,h);editTrack(bones[i])[from]=was;}setKey(bones[i],t,out[i]);}
 vector<Q> scratch;if(!fingersOf(scratch).empty())for(int k:{0,1}){
  const Arm& a=s.hands[k];setHand(a.shape.empty()?words::places.at(a.place).shape:a.shape,k?"r":"l",t,0);
 }
 if(held)for(int i=0;i<len(bones);i++)if(mine(i)){const P now=key(i,t);editTrack(bones[i])[next]=now;}
 step(body,from,t);if(const int a=held?next:t,b=after(a);next>=0&&b>=0)step(body,a,b);
 update(frame);return missed;
}
}
