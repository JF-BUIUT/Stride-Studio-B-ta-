// Included from body.hpp. Analyse a frozen take first. No solved key is fed
// back into the anticipation, contact or gaze calculations.
struct OrganicPlan {
 struct Sample {
    V hips{},look{},interest{},load{};float focus=0,support=0,upright=0;
 };
 vector<Sample> frames;
 vector<Finger> loose;
 vector<Q> rest;
 map<string,int> ids;
 vector<int> blinks;
 int first=0,hip=-1;
 float size=1,amount=0;
 bool cyclic=false;
 V previousShift{},lag{},response{};
 
 int id(const string& s)const{auto i=ids.find(s);return i==ids.end()?-1:i->second;}
 const Sample& get(int t)const{
    int i=t-first,n=len(frames);
    if(cyclic&&n>1)i=((i%(n-1))+n-1)%(n-1);
    return frames[clamp(i,0,n-1)];
 }
 static float ramp(float u){u=clamp(u,0.f,1.f);return u*u*(3-2*u);}
 void prepare(const Request& q){
    amount=q.organic*(q.dynamic?q.strength:1.f);
    if(amount==0)return;
    ids=boneIndex();hip=id("pelvis");first=q.start;
    cyclic=looping&&first==0&&q.end==last;
    update(0,true);
    size=clamp(Vector3Distance(worldPos(hip),worldPos(id("foot_l")))/85.f,.35f,2.4f);
    int h=id("head");if(h<0)h=id("spine_01");
    float floor[2]={worldPos(id("foot_l")).y,worldPos(id("foot_r")).y};
    vector<V> partner;
    if(!q.partner.empty()){
       int other=findActor(q.partner),home=who;
       if(home==other)fail("Choose another character to follow");
       others([&](int i){
          if(i!=other)return;
          int head=findBone("head");
          for(int t=first;t<=q.end;t++){
             update(t);
             V point=across(cast[other],cast[home],bones[head].pos);
             partner.push_back(point);
          }
       });
    }
    if(q.details){
       for(auto f:fingersOf(rest))if(!animated(bones[f.bone]))loose.push_back(f);
    }
    if(q.details)for(auto n:{"Face_blink_l","Face_blink_r"})if(id(n)>=0&&!animated(bones[id(n)]))eyeAllowed.insert(id(n));
    int lastBlink=-90;
    for(int t=first;t<=q.end;t++){
       update(t);Sample s;s.hips=worldPos(hip);s.look=worldPos(h);
       Q torso=mul(bones[hip].orientation,invQ(restQ(hip)));
       s.upright=ramp((rotateV(torso,{0,1,0}).y-.5f)*2);
       Q yaw=level(torso);float weights=0;
       for(int k=0;k<2;k++){
          int foot=id(k?"foot_r":"foot_l"),hand=id(k?"hand_r":"hand_l");
          V p=worldPos(foot);float weight=1-ramp((p.y-floor[k])/(9*size));
          s.load=s.load+p*weight;s.support+=weight;
          if(hand<0)continue;
          auto g=q.targets.find(hand);
          V target=g==q.targets.end()?worldPos(hand):q.point(hand,t);
          V d=rotateV(invQ(yaw),target-s.hips)*(1/size);
          float w=g==q.targets.end()?ramp((d.z+max(0.f,d.y-15)*.45f-12)/42):1;
          s.interest=s.interest+target*w;weights+=w;
       }
       if(s.support>.01f)s.load=(s.load*(1/s.support)-s.hips);
       s.load.y=0;s.load=bounded(s.load,15*size);
       if(weights>.001f){s.interest=s.interest*(1/weights);s.focus=min(weights,1.f);}
       if(!partner.empty()){
          s.interest=(partner[t-first]+center)*(1/factor);s.focus=1;
       }
       frames.push_back(s);
       if(q.dynamic&&q.details&&t==first+1&&q.end-t>6&&Vector3Length(q.impulse)>180){
          blinks.push_back(t);lastBlink=t;
       }
       if(q.details&&t>first+6&&t<q.end-7&&t-lastBlink>46){
          float speed=Vector3Distance(s.hips,get(t-3).hips)/size;
          if(speed>10||abs(s.focus-get(t-4).focus)>.42f||t-lastBlink>128){
             blinks.push_back(t);lastBlink=t;
          }
       }
    }
 }
 // Distribute the turn over the trunk. The eyes lead a reach, the free
 // arm counters it, and the feet and requested wrists are solved afterwards.
 void apply(const Request& q,int t,V& shift,set<int>& changed){
    if(!amount)return;
    auto& s=get(t);Q yaw=level(mul(bones[hip].orientation,invQ(restQ(hip))));
    V support{},aim{};float attention=0;
    for(int j=-2;j<=2;j++){
       auto& f=get(t+j+2);float w=(3-abs(j))/9.f;
       support=support+f.load*(w*min(f.support,1.f));
       aim=aim+(f.interest-f.look)*(w*f.focus);attention+=w*f.focus;
    }
    aim=rotateV(invQ(yaw),aim);
    float forward=aim.z/max(.01f,attention*size);
    attention*=ramp((forward+4)/22);
    float side=clamp(atan2f(aim.x,max(.1f,aim.z))*RAD2DEG,-57.f,57.f)*attention;
    float pitch=clamp(atan2f(-aim.y,max(.1f,Vector3Length(V{aim.x,0,aim.z})))*RAD2DEG,-30.f,40.f)*attention;
    float effort=ramp((forward-18)/44)*attention*(q.partner.empty()?1.f:.14f);
    float gain=amount*s.upright;
    float phase=cyclic?2*PI*roundf(last/105.f)*t/max(1,last):t*.061f;
    float breath=sinf(phase)+.18f*sinf(2*phase-.6f);
    // Delayed upper-body reaction to changes in pelvis velocity at 30 Hz.
    V speed=(get(t+1).hips-get(t-1).hips)*.5f;
    V delta=shift-previousShift;previousShift=shift;
    lag=lag*.68f+delta+speed*.28f;
    response=Vector3Lerp(response,bounded(rotateV(invQ(yaw),lag)*(1/size),12),.44f);
    V recoil=cyclic?rotateV(invQ(yaw),speed)*(1/size):response;
    V weight=rotateV(invQ(yaw),support)*(1/size);
    float sway=cyclic?sinf(phase):sinf(t*.078f);
    float lean=9*effort+pitch*.13f-1.6f*breath+clamp(-recoil.z*.92f,-9.f,9.f);
    float roll=clamp(weight.x*.38f+recoil.x*.88f-side*.08f+sway,-12.f,12.f);
    V bias={weight.x*.34f+side*.046f+.85f*sway,-1.7f*effort-.55f*(breath+1)-abs(roll)*.11f,weight.z*.19f+effort*3.1f};
    if(q.feet&&s.support>.1f)
       shift=bounded(shift+rotateV(yaw,bias)*(size*gain*min(s.support,1.f)),q.limit);
    auto add=[&](string name,V e,float scale){
       int i=id(name);if(i<0||scale==0)return;
       auto& b=bones[i];e=e*scale;
       Q spin=quatOf(fromBody(i,{e.x,e.y,e.z}));
       b.local.rotation=mul(mul(b.rest.rotation,spin),mul(invQ(b.rest.rotation),b.local.rotation));
       changed.insert(i);
    };
    float twist=side*.37f;
    for(int j=1;j<=3;j++)add("spine_0"+to_string(j),{lean,twist,roll},gain*(j==2?.4f:.3f));
    for(auto n:{"head","neck_01"})add(n,{pitch*.87f-lean*.74f,side*.54f,-roll*.7f},gain*.5f);
    for(int k=0;k<2;k++){
       string suffix=k?"_r":"_l";int hand=id("hand"+suffix);
       float sign=k?-1:1;
       if(hand<0||q.targets.count(hand)||q.preserve||activePin(hand,t))continue;
       float catchUp=clamp(Vector3Length(recoil)*2.8f,0.f,28.f);
       add("clavicle"+suffix,{0,0,sign*(breath*2+catchUp*.27f)},gain);
       add("upperarm"+suffix,{clamp(1.7f*recoil.z+lean*.42f+sign*twist,-22.f,22.f),0,sign*catchUp*.65f},gain);
       add("lowerarm"+suffix,{-catchUp*.72f,0,0},gain);
    }
    ::forward();
    for(auto& f:loose){
       float a=(f.finger==4?9:13+5*f.finger)*(f.rank==2?.6f:1.f);
       int i=f.bone,p=bones[i].parent;
       Q curl=mul(invQ(rest[p]),mul(turn(f.axis,a*(1+.1f*breath)),rest[i]));
       bones[i].local.rotation=ufbx_quat_slerp(bones[i].local.rotation,curl,gain);
       changed.insert(i);
    }
    for(auto n:{"Face_blink_l","Face_blink_r"}){
       int i=id(n);if(i<0)continue;
       if(!eyeAllowed.count(i))continue;
       float closed=0;
       for(int b:blinks)closed=max(closed,ramp((t-b)/2.f)*ramp((b+6-t)/3.f));
       bones[i].local=placed(bones[i],P{90*amount*closed});changed.insert(i);
    }
 }
 set<int> eyeAllowed;
};
