// Active ragdoll: decides, 360 times a second, what every muscle aims for.
// Metres, Y up, actor axes. A body frame matches the actor axes at release, so "body" turns count from there,
// while "pose" turns count from the upright rest pose: body = pose * neutral.
namespace rag {
enum{Hips,ThighL,CalfL,FootL,ThighR,CalfR,FootR,Spine1,Spine2,Chest,Neck,Head,ClavL,ArmL,ForeL,HandL,ClavR,ArmR,ForeR,HandR,Parts};
constexpr int above[Parts]={-1,Hips,ThighL,CalfL,Hips,ThighR,CalfR,Hips,Spine1,Spine2,Chest,Neck,Chest,ClavL,ArmL,ForeL,Chest,ClavR,ArmR,ForeR};
using Turns=array<Q,Parts>;
struct Moment{V hips;V feet[2];Turns pose;}; // One frame of the animation the character wants to go on with.
Q blend(Q a,Q b,float u){return ufbx_quat_slerp(a,b,clamp(u,0.f,1.f));}
Q lean(V axis,float degrees){return turn(axis,degrees);}
float ease(float u){u=clamp(u,0.f,1.f);return u*u*(3-2*u);}
float ramp(float v,float a,float b){return ease((v-a)/(b-a));}
V flat(V v){v.y=0;return v;}
float degreesOf(Q q){return 2*atan2f(sqrtf(float(q.x*q.x+q.y*q.y+q.z*q.z)),abs(float(q.w)))*RAD2DEG;}
// How far each joint of an adult opens, in degrees, from the upright rest pose and in its parent's axes.
// Ranges of the CDC joint study and the AAOS, the ankle as it bends under the body's weight; the spine and the neck share theirs between their joints.
struct Range{float back,front,out,in,twist;}; // About X, then away from and toward the midline, then around the limb.
const Range* rangeOf(int i){
 static const Range hip={-125,20,45,30,45},ankle={-35,50,25,25,20},spine={-11,26,12,12,14},neck={-32,28,22,22,40},collar={-20,20,32,10,22};
 switch(i){case ThighL:case ThighR:return &hip;case FootL:case FootR:return &ankle;case Spine1:case Spine2:case Chest:return &spine;case Neck:case Head:return &neck;case ClavL:case ClavR:return &collar;}
 return nullptr; // Knees and elbows are hinges with their own stops.
}
V opening(Q q){ // Swing about X and Z, twist about Y.
 if(q.w<0)q={-q.x,-q.y,-q.z,-q.w};
 const float t=atan2f(float(q.y),float(q.w));const Q s=mul(q,{0,-sinf(t),0,cosf(t)});
 const float n=sqrtf(float(s.x*s.x+s.z*s.z)),k=n<1e-6f?2:2*atan2f(n,float(s.w))/n;return V{float(s.x)*k,2*t,float(s.z)*k}*RAD2DEG;
}
// The closest turn the joint allows. What the animation itself asks for is always allowed.
Q within(int i,Q q,Q animated){
 const Range* r=rangeOf(i);if(!r)return q;
 const V v=opening(q),a=opening(animated);const bool right=i==ThighR||i==FootR||i==ClavR;
 const V w={clamp(v.x,min(r->back,a.x),max(r->front,a.x)),clamp(v.y,min(-r->twist,a.y),max(r->twist,a.y)),clamp(v.z,min(right?-r->out:-r->in,a.z),max(right?r->in:r->out,a.z))};
 if(Vector3Distance(v,w)<.01f)return q;
 const V swing={w.x,0,w.z};return mul(lean(unit(swing),Vector3Length(swing)),lean({0,1,0},w.y));
}
// A whole-body goal. Get-ups are a few of them, joined smoothly.
struct Goalpose{
 enum{Hip,SoleL,SoleR,PalmL,PalmR,KneeL,KneeR,ElbowL,ElbowR,Points};
 enum{Pelvis,Trunk,Face,StepL,StepR,Turned};
 array<V,Points> at{};array<Q,Turned> turn{};
 array<float,2> onKnee{}; // How much each hand leans on the thigh of its side.
};
struct Beat{float time;Goalpose goal;};
// Through every beat without overshooting, resting where a value holds. Hands and feet that travel are lifted.
Goalpose between(const vector<Beat>& beats,float t){
 int i=0;while(i<len(beats)-2&&t>beats[i+1].time)i++;
 auto &a=beats[i],&b=beats[i+1];const float h=b.time-a.time,u=clamp((t-a.time)/h,0.f,1.f);
 auto mix=[&](auto get){
    const float v=get(a.goal),w=get(b.goal),d=(w-v)/h;
    auto slope=[&](int k){
       if(k<=0||k>=len(beats)-1)return 0.f;
       float p=(get(beats[k].goal)-get(beats[k-1].goal))/(beats[k].time-beats[k-1].time),n=(get(beats[k+1].goal)-get(beats[k].goal))/(beats[k+1].time-beats[k].time);
       return p*n<=0?0.f:2*p*n/(p+n);
    };
    return v+d*h*u*u*(3-2*u)+h*u*(1-u)*((1-u)*slope(i)-u*slope(i+1));
 };
 Goalpose out;for(int k=0;k<2;k++)out.onKnee[k]=clamp(mix([k](const Goalpose& g){return g.onKnee[k];}),0.f,1.f);
 for(int k=0;k<Goalpose::Points;k++){
    out.at[k]={mix([k](const Goalpose& g){return g.at[k].x;}),mix([k](const Goalpose& g){return g.at[k].y;}),mix([k](const Goalpose& g){return g.at[k].z;})};
    if(k>=Goalpose::SoleL&&k<=Goalpose::PalmR)out.at[k].y+=.07f*min(1.f,Vector3Length(flat(b.goal.at[k]-a.goal.at[k]))*5)*4*u*(1-u);
 }
 // Turns keep their speed through a beat too: a stop at each one looks like a machine.
 auto step=[&](int k,int j){Q d=mul(beats[j+1].goal.turn[k],invQ(beats[j].goal.turn[k]));if(d.w<0)d={-d.x,-d.y,-d.z,-d.w};V v={float(d.x),float(d.y),float(d.z)};const float n=Vector3Length(v);return n<1e-5f?V{}:v*(2*atan2f(n,float(d.w))/n/(beats[j+1].time-beats[j].time));};
 for(int k=0;k<Goalpose::Turned;k++){
    const V d=step(k,i),p=i?(step(k,i-1)+d)*.5f:V{},n=i<len(beats)-2?(step(k,i+1)+d)*.5f:V{};
    const V v=d*(h*u*u*(3-2*u))+(p*(1-u)-n*u)*(h*u*(1-u));
    out.turn[k]=mul(lean(unit(v),Vector3Length(v)*RAD2DEG),a.goal.turn[k]);
 }
 return out;
}
// The arm, seen from its collarbone: how far behind the body it goes, in which direction it is free.
V reachable(V d,float side){ // d: unit direction of the upper arm, trunk axes. The arm cannot hide behind the back or the head.
 const float behind=d.y>0?-.25f:-.72f,across=d.z<0?-.12f:-.62f; // A raised arm goes back less.
 V v=d;v.z=max(v.z,behind);v.x=side*max(v.x*side,across);return unit(v);
}
struct Fighter{
 float organic=0,braceTime[2]{},palmWeight[2]{},fatigue=0;
 int wallBraces=0; V contact[2]{},inward[2]{};
 int lead=0;float late=0; // The foot that carries the body up from the ground, and how long the body has waited for it.
 // Set by bake.
 array<V,Parts> origin; // Joint positions at release.
 Turns neutral;V hinge[Parts];
 vector<Moment> plan;vector<Solid> walls; // Boxes in metres.
 float ankle=.08f,kneecap=.05f,will=1;int held=0;bool rises=true; // will: how hard it tries to stay up. 0 falls, still protecting itself. held: from this frame the animation stands still.
 V restHand[2],restArm[2];bool idleHand[2]{}; // idleHand: the animation never poses this hand.
 // Report.
 vector<int> steps,falls,rose;float help=0,lift=0;bool standing=false;int settled=-1;

 enum Phase{Stand,Fall,Down,Rise} phase=Stand;
 float since=0,now=0,tone=1,alarm=0,leg=0,arm=0;int frameNow=0;
 V foot[2],from[2],to[2];float facing[2]{},turnFrom=0;
 int swing=-1,lastSwing=-1,next=-1;float swingTime=0,waited=0,swingLength=.3f;bool correcting=false,content=false;
 int tries=0;float yaw=0,gaze=0;V fallWay{},drift{};bool prone=false,placed=false;vector<Beat> beats;Turns before{};bool started=false;float quiet=0;
 float dip=0,sink=0,settle=0,effort=0,spread[2]{},opened[2]{},reflex=0,gone[2]{},reach[2]{};float grounded=0; // Knees that give at a landing, breath to catch, opened hands.
 vector<array<float,3>> fingers; // Each frame, both hands: 0 at rest, 1 spread to meet the ground; then how far reflexes replace the animation.
 dynamics::Step* s=nullptr;

 V at(int i){auto& p=s->bodies[i].p;return {float(p[0]),float(p[1]),float(p[2])};}
 Q body(int i){auto& q=s->bodies[i].q;return {q[1],q[2],q[3],q[0]};}
 Q shown(int i){return mul(body(i),invQ(neutral[i]));} // Pose turn of a part right now.
 V com(){return {float(s->com[0]),float(s->com[1]),float(s->com[2])};}
 V moving(){return {float(s->velocity[0]),float(s->velocity[1]),float(s->velocity[2])};}
 V capture(){V v=moving();return flat(com()+v*sqrtf(max(.2f,com().y)/9.81f));}
 Q way(float degrees){return lean({0,1,0},degrees);}
 const Moment& moment(int later=0){return plan[min(frameNow+later,len(plan)-1)];}
 float headingOf(Q pose){V f=rotateV(pose,{0,0,1});return atan2f(f.x,f.z)*RAD2DEG;}
 // yaw counts from the animation, which may turn by itself: this is where the body faces.
 float front(){return yaw+headingOf(moment().pose[Hips]);}
 // The animation's stance. After a stumble a very wide one is taken narrower: nobody lands in a perfect lunge.
 V stance(int k,int later=0){
    auto& m=moment(later);V mid=(m.feet[0]+m.feet[1])*.5f,d=flat(m.feet[k]-mid);if(!steps.empty()||!falls.empty())d=body::bounded(d,.14f);
    return {mid.x+d.x,m.feet[k].y,mid.z+d.z};
 }
 // Where the animation wants this foot, around the point the character stands on.
 V planned(int k){
    auto& m=moment();V mid=(m.feet[0]+m.feet[1])*.5f,here=(foot[0]+foot[1])*.5f;
    V p=flat(here)+rotateV(way(yaw),flat(stance(k)-mid));p.y=max(ankle,m.feet[k].y);return p;
 }
 float plannedTurn(int k){return yaw+headingOf(moment().pose[k?FootR:FootL]);}

 // --- Limbs --------------------------------------------------------------------
 Turns aim,early,soft;float nerve=.3f;array<float,Parts> brace{};array<bool,Parts> firm{}; // firm: holds its angle to the parent's goal, so the parent is held in return.
 void limb(int root,V start,V target,V bend){
    const int mid=root+1,tip=root+2;
    const V u0=unit(origin[mid]-origin[root]),w0=unit(origin[tip]-origin[mid]),a0=hinge[mid];
    const float l=Vector3Distance(origin[root],origin[mid]),r=Vector3Distance(origin[mid],origin[tip]);
    V d=target-start;const float size=clamp(Vector3Length(d),abs(l-r)+.08f,(l+r)*.995f);d=unit(d);
    V b=perpendicularTo(bend,d);if(Vector3Length(b)<.02f)b=perpendicularTo({0,.3f,1},d);b=unit(b);
    const float along=(size*size+l*l-r*r)/(2*size);
    const V u=unit(d*along+b*sqrtf(max(0.f,l*l-along*along))),w=unit(d*size-u*l),n=unit(Vector3CrossProduct(b,d));
    Q q=alignV(u0,u);V a=unit(perpendicularTo(rotateV(q,a0),u));
    q=mul(lean(u,atan2f(Vector3DotProduct(Vector3CrossProduct(a,n),u),Vector3DotProduct(a,n))*RAD2DEG),q);
    auto angle=[](V p,V q,V axis){return atan2f(Vector3DotProduct(Vector3CrossProduct(p,q),axis),Vector3DotProduct(p,q))*RAD2DEG;};
    aim[root]=q;aim[mid]=mul(q,lean(a0,angle(u,w,n)-angle(u0,w0,a0)));
 }
 // Palm flat on what it leans on, fingers the given way. A free hand hangs in line with its forearm, thumb turned a little inward.
 void hand(int k,V fingers,float onGround,V into={0,-1,0}){
    const int h=k?HandR:HandL,f=h-1;spread[k]=onGround;const Q fore=mul(aim[f],invQ(neutral[f]));
    aim[h]=mul(mul(lean(rotateV(fore,unit(origin[h]-origin[f])),k?-32:32),fore),neutral[h]);if(onGround<=0)return;
    V h0=restHand[k],n0=unit(perpendicularTo({k?.3f:-.3f,-1,0},h0));into=unit(into);const V f1=unit(perpendicularTo(fingers,into)+V{0,0,.0001f});
    Q q=alignV(h0,f1);V n=rotateV(q,n0);
    q=mul(lean(f1,atan2f(Vector3DotProduct(Vector3CrossProduct(n,into),f1),Vector3DotProduct(n,into))*RAD2DEG),q);
    aim[h]=blend(aim[h],mul(q,neutral[h]),onGround);
 }
 void trunk(Q pelvis,Q chest,Q face){
    aim[Hips]=mul(pelvis,neutral[Hips]);
    for(int i=Spine1;i<=Chest;i++)aim[i]=mul(blend(pelvis,chest,(i-Hips-6)/3.f),neutral[i]);
    if(phase==Fall)brace[Neck]=brace[Head]=2;
    aim[Neck]=mul(blend(chest,face,.5f),neutral[Neck]);aim[Head]=mul(face,neutral[Head]);
 }
 // The collarbone follows a raised or reaching arm by about a third, and both lift when startled.
 void shoulder(int k){
    const int c=k?ClavR:ClavL;const float side=k?-1.f:1.f;auto& m=moment();const Q chest=mul(aim[Chest],invQ(neutral[Chest]));
    const V along=unit(origin[c+2]-origin[c+1]);
    auto seen=[&](Q arm,Q trunk){return rotateV(invQ(trunk),rotateV(arm,along));};
    const V now=seen(aim[c+1],chest),was=seen(mul(m.pose[c+1],neutral[c+1]),m.pose[Chest]);
    const float lift=clamp((asinf(clamp(now.y,-1.f,1.f))-asinf(clamp(was.y,-1.f,1.f)))*RAD2DEG/3,-6.f,24.f)+9*startle()+1.5f*breath();
    const float reach=clamp((now.z-was.z)*15,-14.f,14.f);
    aim[c]=mul(mul(mul(chest,mul(lean({0,1,0},-reach*side),lean({0,0,1},lift*side))),mul(invQ(m.pose[Chest]),m.pose[c])),neutral[c]);
 }
 float startle(){return ramp(now,.07f,.16f)*(1-ramp(now,.3f,.75f));}
 float breath(){return (.5f+effort)*sinf(now*2*PI*(.27f+.18f*effort));}
 // First surface met from a point: the ground or a box.
 bool surface(V p,V d,float reach,V& hit,V& normal){
    float best=reach;bool found=false;
    if(d.y<-.01f&&p.y/-d.y<best){best=p.y/-d.y;normal={0,1,0};found=true;}
    for(auto& w:walls){
       float in=0,out=best;int side=-1;const float P[]={p.x-w.center.x,p.y-w.center.y,p.z-w.center.z},D[]={d.x,d.y,d.z},H[]={w.size.x/2,w.size.y/2,w.size.z/2};
       for(int k=0;k<3;k++){
          if(abs(D[k])<1e-5f){if(abs(P[k])>H[k])out=-1;continue;}
          float a=(-H[k]-P[k])/D[k],b=(H[k]-P[k])/D[k];if(a>b)swap(a,b);
          if(a>in){in=a;side=k;}out=min(out,b);
       }
       if(side>=0&&in<out){best=in;normal=axisV(side)*(D[side]>0?-1.f:1.f);found=true;}
    }
    hit=p+d*best;return found;
 }
 // Height of the ground or of the box top under a point.
 float floorAt(V p){float top=0;for(auto& w:walls)if(abs(p.x-w.center.x)<w.size.x/2&&abs(p.z-w.center.z)<w.size.z/2&&w.center.y+w.size.y/2<p.y+.1f)top=max(top,w.center.y+w.size.y/2);return top;}
 // --- Arms and wrists, whose rest direction is their own axis --------------------
 Q armWithin(int k,Q q,Q animated){
    const float side=k?-1.f:1.f;const V d=rotateV(q,restArm[k]),a=rotateV(animated,restArm[k]);
    const V to=Vector3DotProduct(d,a)>.94f?d:reachable(d,side);
    auto rolled=[&](Q t,V along){const Q r=mul(invQ(alignV(restArm[k],along)),t);return remainderf(2*atan2f(float(r.x*restArm[k].x+r.y*restArm[k].y+r.z*restArm[k].z),float(r.w))*RAD2DEG,360);};
    const float roll=rolled(q,d),own=rolled(animated,a),kept=clamp(roll,min(-100.f,own),max(100.f,own)); // Turned in or out about its own axis.
    if(Vector3Distance(to,d)<.01f&&abs(roll-kept)<.1f)return q;
    return mul(alignV(d,to),mul(lean(d,kept-roll),q));
 }
 // An arm caught behind the back comes out by the side, not through the body.
 Q aroundTheSide(int k,Q real,Q wish){
    const float side=k?-1.f:1.f;const V d=rotateV(real,restArm[k]),g=rotateV(wish,restArm[k]);
    if(d.z>-.1f||d.x*side>.75f||g.z<d.z+.15f)return wish;
    const V out=unit(V{side,clamp(d.y*.5f+g.y*.3f,-.5f,.4f),-.05f});return mul(alignV(g,out),wish);
 }
 // Bends 75 degrees, leans 32 to a side, and turns 85 with the forearm.
 Q handWithin(int k,Q q,Q animated){
    const V y=restHand[k],z=unit(perpendicularTo({k?.3f:-.3f,-1,0},y)),x=Vector3CrossProduct(y,z);
    auto parts=[&](Q t){if(t.w<0)t={-t.x,-t.y,-t.z,-t.w};const V v={float(t.x),float(t.y),float(t.z)};const Q local={Vector3DotProduct(v,x),Vector3DotProduct(v,y),Vector3DotProduct(v,z),t.w};return opening(local);};
    const V v=parts(q),a=parts(animated),w={clamp(v.x,min(-75.f,a.x),max(75.f,a.x)),clamp(v.y,min(-85.f,a.y),max(85.f,a.y)),clamp(v.z,min(-32.f,a.z),max(32.f,a.z))};
    if(Vector3Distance(v,w)<.01f)return q;
    const V swing=x*w.x+z*w.z;return mul(lean(unit(swing),Vector3Length(swing)),lean(y,w.y));
 }
 // --- Muscles ------------------------------------------------------------------
 void muscles(){
    // stiffness, damping, strongest torque
    static const float power[Parts][3]={{0,0,0},{420,24,280},{360,14,260},{170,6,150},{420,24,280},{360,14,260},{170,6,150},
     {1000,60,300},{1000,55,300},{900,45,280},{110,5,60},{90,3.6f,50},{260,9,120},{75,4,95},{48,2,65},{9,.35f,14},{260,9,120},{75,4,95},{48,2,65},{9,.35f,14}};
    // Commands reach the muscles through nerves: the trunk first, the hands last.
    static const float quick[Parts]={0,16,16,16,16,16,16,22,20,18,16,14,20,17,14,11,20,17,14,11};
    for(int i=0;i<Parts;i++){
       if(!started||!i||(phase==Stand&&i<Spine1)){early[i]=soft[i]=aim[i];continue;}
       const float k=quick[i]*(phase==Rise?1.7f:phase==Fall?1:1.f)/360;early[i]=blend(early[i],aim[i],k);soft[i]=blend(soft[i],early[i],k);
    }
    // Before a tenth of a second only resting tone resists a blow; then muscles gather strength, and rest once safe.
    const float wanted=now<.09f?.42f:phase==Stand?.45f+.55f*max(alarm,1-ramp(since,.2f,.8f)):1;
    nerve+=(wanted-nerve)*(wanted>nerve?.045f:.012f);
    auto& m=moment();
    for(int i=1;i<Parts;i++){
       auto& w=s->motors[i];
       const int p=above[i];const Q asked=mul(invQ(m.pose[p]),m.pose[i]),real=mul(invQ(shown(p)),shown(i));
       Q q=mul(invQ(firm[i]?soft[p]:body(p)),soft[i]);
       auto allowed=[&](Q turned){return i==ArmL||i==ArmR?armWithin(i==ArmR,turned,asked):i==HandL||i==HandR?handWithin(i==HandR,turned,asked):within(i,turned,asked);};
       Q wish=mul(mul(neutral[p],q),invQ(neutral[i]));
       if(i==ArmL||i==ArmR)wish=aroundTheSide(i==ArmR,real,wish);
       q=mul(mul(invQ(neutral[p]),allowed(wish)),neutral[i]);
       const float past=degreesOf(mul(allowed(real),invQ(real))),hold=(i<Spine1?1:nerve)*(1+(i==HandL||i==HandR?10:3)*ramp(past,0,12)); // Ligaments stop what goes too far.
       V speed{};
       if(started){Q d=mul(invQ(before[i]),q);if(d.w<0)d={-d.x,-d.y,-d.z,-d.w};speed=body::bounded(V{float(d.x),float(d.y),float(d.z)}*720.f,14);}
       before[i]=q;w.target={q.w,q.x,q.y,q.z};w.velocity={speed.x,speed.y,speed.z};
       w.stiffness=power[i][0]*tone*brace[i]*hold;w.damping=power[i][1]*(.25f+.75f*tone)*brace[i]*sqrtf(hold);w.limit=power[i][2]*min(1.f,tone)*brace[i]*hold;if(i<Spine1)w.limit=min(w.limit,420.); // About the hips of a sprinter.
    }
    started=true;
 }
 void balance(V force,float most,Q pelvis,float twist,float mostTwist){
    force=body::bounded(force,most);s->push={force.x,force.y,force.z};
    const Q q=mul(pelvis,neutral[Hips]);s->upright={q.w,q.x,q.y,q.z};
    s->tilt=twist;s->tiltDamping=twist*.11f;s->tiltLimit=mostTwist;
    float& peak=phase==Rise?lift:help;peak=max(peak,Vector3Length(force)/float(s->mass*9.81));
 }
 void enter(Phase p){phase=p;for(int k=0;k<2;k++){gone[k]=reach[k]=0;}since=0;swing=next=-1;quiet=0;drift={};dip=sink=0;if(p==Stand)alarm=0;}
 // --- Standing: keep the animation going, and step where the body is falling. -----
 void landingSpot(int k,V& spot){ // Not inside a box, nor across the other foot.
    const V left=rotateV(way(front()),{1,0,0}),other=foot[1-k];const float side=k?-1.f:1.f;
    V d=flat(spot-other);const float gap=Vector3DotProduct(d,left)*side;
    if(gap<.13f)spot=spot+left*((.13f-gap)*side);
    d=body::bounded(flat(spot-other),.86f*leg);spot=other+d;
    for(auto& w:walls){
       const float x=spot.x-w.center.x,z=spot.z-w.center.z,ox=w.size.x/2+.13f-abs(x),oz=w.size.z/2+.13f-abs(z);
       if(ox<=0||oz<=0||w.center.y-w.size.y/2>.4f)continue;
       if(ox<oz)spot.x+=x<0?-ox:ox;else spot.z+=z<0?-oz:oz;
    }
    spot.y=ankle;
 }
 void stand(){
    auto& m=moment();const V c=com(),v=moving(),xi=capture();const float w=sqrtf(9.81f/max(.3f,c.y));
    // Goal of the centre of mass: as the animation holds it over its feet.
    const V rest=flat((m.feet[0]+m.feet[1])*.5f),natural=rotateV(way(yaw),flat(m.hips-rest))+flat(c-at(Hips)),shift=body::bounded(natural,.06f);
    const V a=flat(foot[0])+shift,b=flat(foot[1])+shift,mid=swing<0?(a+b)*.5f:flat(foot[1-swing])+shift;
    const V hold=swing>=0?mid:next>=0?flat(foot[1-next])+shift:flat((foot[0]+foot[1])*.5f)+natural;
    const V span=b-a;const float along=swing<0?clamp(Vector3DotProduct(xi-a,span)/max(1e-4f,Vector3LengthSqr(span)),0.f,1.f):0;
    const V nearest=swing<0?a+span*along:mid,out=xi-nearest;
    const float off=Vector3Length(out);
    const bool aware=now>.09f; // Nobody reacts before a tenth of a second.
    alarm+=(ramp(off,.05f,.32f)-alarm)*.035f;
    if(swing<0&&aware&&will>0){
       if(since>4&&(!rose.empty()||frameNow>held))content=true; // Enough fidgeting: the animation is over, or was cut by a fall.
       int pick=-1;V spot{};const bool shifting=next>=0;next=-1;
       if(off>(shifting?.13f:.075f)){
          float cheapest=1e9f;
          for(int k=0;k<2;k++){
             const V held=flat(foot[1-k])+shift,left=rotateV(way(front()),{k?-1.f:1.f,0,0});
             V p=held+(xi-held)*expf(w*.27f)*.8f+left*.07f;landingSpot(k,p);
             const float travel=Vector3Distance(p,foot[k]);float cost=travel+(k==lastSwing&&since-swingTime<.5f?.45f:0)+(travel<.12f?1:0); // A step that goes nowhere saves nobody.
             if(Vector3DotProduct(out,left)<-.05f)cost+=.12f; // Prefer the foot on the side of the fall.
             const float loaded=Vector3DotProduct(flat(c)-(k?a:b),(k?b:a)-(k?a:b))/max(1e-4f,Vector3LengthSqr(span));cost+=clamp(loaded-.6f,0.f,.4f)*1.5f; // The foot that carries the body cannot leave the ground.
             if(cost<cheapest){cheapest=cost;pick=k;spot=p;}
          }
          correcting=false;swingLength=clamp(.33f-off*.35f,.23f,.33f);
       }else if(!content&&(shifting||(off<.03f&&Vector3Length(flat(v))<.12f&&since-swingTime>(correcting?.1f:.45f)))){
          // Calm again: return to the stance of the animation, one foot at a time.
          float worst=.07f;
          for(int k=0;k<2;k++){V p=planned(k);float d=Vector3Distance(flat(p),flat(foot[k]))+abs(remainderf(plannedTurn(k)-facing[k],360))*.004f;if(k!=lastSwing)d*=1.15f;if(d>worst){worst=d;pick=k;spot=p;}}
          correcting=true;swingLength=.36f;
          // The weight goes over the other foot before this one leaves the ground.
          waited=shifting?waited+1/360.f:0;
          if(pick>=0){
             const float missing=Vector3Distance(xi,flat(foot[1-pick])+shift);
             if(waited<1.2f&&missing>.05f){next=pick;pick=-1;}
             else if(missing>.1f){content=true;pick=-1;} // Cannot shift: this stance will do.
          }
       }
       if(pick>=0){
          swing=pick;from[pick]=at(pick?FootR:FootL);to[pick]=spot;turnFrom=facing[pick];swingTime=since;
          if(!correcting){steps.push_back(frameNow);tries++;content=false;}
       }
    }
    V goal[2]={foot[0],foot[1]};float turned[2]={facing[0],facing[1]},roll=0,stroll=0; // stroll: +1 while the left leg swings forward.
    if(swing>=0){
       const int k=swing;const float u=(since-swingTime)/swingLength,e=ease(u);
       if(!correcting&&u<.75f){ // Keep correcting the landing while the foot is in the air.
          const V left=rotateV(way(front()),{k?-1.f:1.f,0,0});
          V p=mid+(xi-mid)*expf(w*max(0.f,swingLength*(1-u)))*.88f+left*.07f;landingSpot(k,p);
          to[k]=to[k]+(p-to[k])*.05f;
       }
       const V stride=flat(to[k]-from[k]);const float far=Vector3Length(stride);
       goal[k]=from[k]+(to[k]-from[k])*e;
       const float arc=clamp(u,0.f,1.f);
       goal[k].y=from[k].y+(to[k].y-from[k].y)*e+(correcting?.05f:.05f+.09f*min(1.f,far*1.6f))*4*u*(1-u)*(1-.32f*organic);
       goal[k]=goal[k]+rotateV(way(front()),{k?-.028f:.028f,0,0})*(organic*min(1.f,far*3.f)*sinf(PI*arc));
       turned[k]=turnFrom+remainderf(plannedTurn(k)-turnFrom,360)*e;
       // The heel leaves first; then a step forward lands on the heel, a step back on the toes.
       const float onward=Vector3DotProduct(rotateV(way(turned[k]),{0,0,1}),far>.02f?unit(stride):V{});
       roll=min(1.f,far*3)*(26*ramp(u,0,.25f)*(1-ramp(u,.3f,.65f))+(onward>0?-13:15)*abs(onward)*ramp(u,.45f,.8f)*(1-ramp(u,.95f,1.25f)));
       stroll=min(1.f,far*2.2f)*sinf(PI*clamp(u,0.f,1.f))*onward*(k?-1.f:1.f);
       if(u>=1.5f||(u>(correcting?.9f:.84f)&&(u>1.3f||Vector3Distance(flat(at(k?FootR:FootL)),flat(to[k]))<(u>.75f?.25f:.09f))&&s->touching[k?FootR:FootL])){
          foot[k]=at(k?FootR:FootL);foot[k].y=to[k].y;facing[k]=turned[k];sink+=.43f*min(1.f,far*2);lastSwing=k;swing=-1;swingTime=since;
       }
    }
    sink+=(-dip*85-sink*11)/360;dip=clamp(dip+sink/360,-.01f,.09f);effort=max(alarm*.8f,effort*(1-1/1100.f)); // The knees give, then push back.
    const float lost=1-Vector3DotProduct(rotateV(shown(Hips),{0,1,0}),V{0,1,0});
    if(lost>.42f||c.y<leg*.62f||(aware&&will<=0)||off>1.05f*will||tries>9){fallWay=off>.02f?unit(out):unit(flat(v));falls.push_back(frameNow);enter(Fall);return;}
    const bool rooted=s->touching[FootL]||s->touching[FootR];
    // The trunk works against the fall while the arms open.
    gaze+=clamp(remainderf(yaw-gaze,360),-.35f,.35f);const Q turnTo=way(gaze),look=way(gaze+front()-yaw);const V axis=Vector3CrossProduct({0,1,0},off>.01f?unit(out):V{0,0,1});
    const float counter=-16*ramp(off,.04f,.35f);
    const Q pelvis=mul(lean(axis,counter*.35f),mul(turnTo,m.pose[Hips])),chest=mul(lean(axis,counter),mul(turnTo,m.pose[Chest])),face=mul(turnTo,m.pose[Head]);
    // Shoulders turn against the hips at each step, the back rounds a little while out of breath.
    auto alive=[&](Q q,float yaw,float pitch){return mul(look,mul(mul(way(yaw),lean({1,0,0},pitch)),mul(invQ(look),q)));};
    // Let the shoulders settle after the pelvis, with a glance toward the load.
    fatigue=max(fatigue*.998f,max(alarm,rose.empty()?0.f:1-ramp(since,0,1.3f)));
    V reaction=rotateV(invQ(look),out);
    float glance=organic*clamp(reaction.x*64.f,-18.f,18.f);
    float wind=organic*fatigue*(1-alarm);
    trunk(alive(pelvis,-7*stroll,0),alive(chest,6*stroll+glance*.32f,5*effort*(1-alarm)-1.3f*breath()+7*startle()+wind*8),
          alive(face,glance,2*effort*(1-alarm)-.4f*breath()+12*startle()+wind*11));
    float height=m.hips.y-.05f*alarm-dip;
    // A long step costs height: the hips come down until the legs that carry reach the ground.
    for(int k=0;k<2;k++)if(k!=swing||since-swingTime>swingLength*.5f){
       const V hip=at(k?ThighR:ThighL);const float d=Vector3Distance(flat(hip),flat(goal[k])),l=leg*.985f;
       height=min(height,goal[k].y+sqrtf(max(leg*leg*.4f,l*l-d*d))+at(Hips).y-hip.y);
    }
    settle+=(height-settle)*.12f;if(swing>=0&&correcting)settle=min(settle,at(Hips).y+.05f);height=settle; // A small step never throws the body up.
    // A lean that stays, whatever the stance, is worked off little by little.
    if(swing<0&&next<0&&aware&&off<.15f)drift=body::bounded(drift+(flat(hold)-xi)*(1.5f/360),.10f);else drift=drift*.99f;
    const V sway=rotateV(look,V{sinf(now*1.13f+.4f),0,.7f*sinf(now*1.71f)}*.007f*(1-alarm)); // Nobody stands perfectly still.
    V force=(flat(hold)+sway+drift-flat(xi))*float(s->mass*9.81*(rooted?1.5:0))/max(.4f,c.y);
    force=body::bounded(force,float(s->mass*9.81)*.13f*will);force.y=rooted?clamp(float(s->mass)*((height-at(Hips).y)*90-v.y*14),-120.f,float(s->mass*9.81)*.35f):0;
    balance(force,1e4f,pelvis,rooted?620:200,260);
    // On two feet, press harder with the leg on the side the body leans to: that is what moves the weight.
    const V apart=flat(foot[0]-foot[1]),press=xi+(xi-hold-drift);
    const float load=swing<0?clamp(Vector3DotProduct(press-flat(foot[1]),apart)/max(.01f,Vector3LengthSqr(apart)),0.f,1.f)-.5f:0;
    for(int k=0;k<2;k++){
       const int root=k?ThighR:ThighL;V hip=at(root);hip.y+=height-at(Hips).y+(k==swing?0:.012f+(k?-load:load)*((k?-load:load)<0?.10f:.06f));
       limb(root,hip,goal[k],rotateV(way(turned[k]),{k?-.08f:.08f,.1f,1}));
       firm[root]=k!=swing;if(k!=swing)brace[root]=brace[root+1]=swing<0?(next>=0&&k!=next?1.8f:1.3f):1.14f;else brace[root]=brace[root+1]=2.6f; // A leg that catches a fall is thrown forward; the other must not push the body into the air.
       aim[root+2]=mul(way(turned[k]-headingOf(m.pose[root+2])),mul(m.feet[k].y>ankle+.03f?way(headingOf(m.pose[root+2])):m.pose[root+2],neutral[root+2]));
       if(k==swing)aim[root+2]=mul(lean(rotateV(way(turned[k]),{1,0,0}),roll),aim[root+2]);
    }
    // Ankles: press on the toes, the heel or an edge to hold the centre of mass, as far as the foot is long.
    for(int k=0;k<2;k++)if(k!=swing&&rooted){
       const Q w=way(facing[k]);V d=rotateV(invQ(w),swing<0?natural*.65f+xi-hold-drift:xi-flat(foot[k])-shift*.35f);
       d={clamp(d.x,-.035f,.035f),0,clamp(d.z,-.045f,.12f)};
       const float bend=float(s->mass*9.81)*(swing<0?.5f:1.f)*1.15f/170;
       if(Vector3Length(d)>.002f)aim[k?FootR:FootL]=mul(lean(rotateV(w,unit(Vector3CrossProduct({0,1,0},d))),Vector3Length(d)*bend*RAD2DEG),aim[k?FootR:FootL]);
    }
    // Arms follow the trunk as in the animation, then open to balance.
    for(int k=0;k<2;k++){
       const int root=k?ArmR:ArmL;const Q carry=mul(shown(Chest),invQ(m.pose[Chest]));
       const Q pace=lean(rotateV(look,{1,0,0}),(k?-1:1)*22*stroll); // Each arm swings with the opposite leg.
       Q kept[3];for(int i=0;i<3;i++)kept[i]=mul(mul(mul(pace,carry),m.pose[root+i]),neutral[root+i]);
       if(idleHand[k])kept[2]=mul(lean(rotateV(mul(kept[1],invQ(neutral[root+1])),unit(origin[root+2]-origin[root+1])),k?-32:32),kept[2]);
       const V left=rotateV(look,{k?-1.f:1.f,0,0}),ahead=rotateV(look,{0,0,1}),shoulder=at(root);
       const float away=off>.03f?-Vector3DotProduct(unit(out),left):0; // The arm on the far side of the fall goes up and out.
       V reachTo=shoulder+(left*(.58f+.14f*away)+ahead*(.40f-.12f*away)+V{0,-.24f+.25f*alarm+.22f*away,0})*arm;
       V hit{},normal{};bool wall=false;
       if(Vector3Length(flat(v))>.35f){V d=unit(flat(v));if(surface(shoulder,d,arm*1.25f,hit,normal)&&abs(normal.y)<.5f&&Vector3DotProduct(d,left)>-.35f){wall=true;reachTo=hit+normal*.05f+V{0,-.08f,0};}}
       // Retain a wall target through deceleration. Fade out at the reach limit.
       if(wall&&organic>0&&braceTime[k]<=0){
          contact[k]=reachTo;inward[k]=normal*-1;braceTime[k]=.45f;wallBraces++;
       }
       braceTime[k]=max(0.f,braceTime[k]-1.f/360);
       bool holding=braceTime[k]>0&&Vector3Distance(contact[k],shoulder)<arm*1.08f;
       palmWeight[k]+=((holding?organic:0)-palmWeight[k])*(holding?.11f:.04f);
       const float plant=palmWeight[k];
       reachTo=Vector3Lerp(reachTo,contact[k],plant);
       limb(root,shoulder,reachTo,V{0,-1,0}-ahead*.4f);
       if(plant>.001f)hand(k,{0,1,0},plant,inward[k]);else hand(k,ahead,0);
       float sideLoad=clamp(.65f+away*.35f+(k==lastSwing?.08f:-.08f),.25f,1.f);
       float open=max(plant,wall?.95f:.75f*ramp(alarm,.15f,.8f));
       open=max(open,wind*.64f*sideLoad);
       for(int i=0;i<3;i++)aim[root+i]=blend(kept[i],aim[root+i],open);
       spread[k]=wall?1.f:max(plant,.6f*open);this->shoulder(k);
    }
    tone+=((aware?1.f:.8f)-tone)*(aware?.035f:.2f);
    const bool calm=swing<0&&next<0&&off<.05f&&Vector3Length(flat(v))<.12f&&since-swingTime>.55f&&(content||Vector3Distance(flat(planned(0)),flat(foot[0]))<.08f);
    // Turn back to where the animation looks, a few steps on the spot.
    if(swing<0&&next<0&&off<.05f&&Vector3Length(flat(v))<.2f&&since-swingTime>.1f&&abs(remainderf(yaw-gaze,360))<8&&Vector3Distance(flat(planned(0)),flat(foot[0]))<.09f)yaw-=clamp(remainderf(yaw,360),-55.f,55.f);
    quiet=calm&&(content||abs(remainderf(yaw,360))<2)?quiet+1/360.f:0;standing=quiet>.25f;
    if(standing&&settled<0)settled=frameNow;if(!standing)settled=-1;
 }
 // --- Falling: hands to the ground, chin away from it, knees soft. ---------------
 void fall(){
    const Q pelvis=shown(Hips),chestNow=shown(Chest);const V v=moving();
    if(Vector3Length(flat(v))>.5f)fallWay=unit(Vector3Lerp(fallWay,unit(flat(v)),.02f));
    const V front=rotateV(chestNow,{0,0,1}),up=rotateV(chestNow,{0,1,0}),left=rotateV(chestNow,{1,0,0});
    V facingNow=unit(flat(rotateV(way(headingOf(pelvis)),{0,0,1})));
    if(abs(up.y)<.6f)facingNow=unit(flat(front.y>0?up*-1.f:up)+facingNow*.01f); // Lying: along the body.
    // +1 falls on the face, -1 on the back.
    const float ahead=clamp(up.y>.6f?Vector3DotProduct(fallWay,facingNow):-front.y*1.3f,-1.f,1.f),aside=Vector3DotProduct(fallWay,left);
    // Down: the legs drop, the back unrolls, the head comes to rest.
    const bool flatOut=min(com().y-floorAt(com()),at(Chest).y-floorAt(at(Chest))+.1f*leg)<leg*.36f;grounded=clamp(grounded+(flatOut?1/160.f:-1/60.f),0.f,1.f);const float rest=ease(grounded);
    effort=min(1.f,effort+1/200.f);
    // Time the tuck to the descent, then let the neck relax after landing.
    const float descent=ramp(-v.y,.35f,2.1f)*(1-rest)*organic;
    const float tuckBack=max(0.f,-ahead)*descent;
    const float curl=(ahead<0?40*-ahead:-10*ahead)*(1-.75f*rest)+9*tuckBack;
    const Q chest=mul(pelvis,mul(lean({0,1,0},(lastSwing==1?-1:1)*9*(1-rest)),lean({1,0,0},curl))),face=mul(chest,mul(lean({1,0,0},(ahead<0?36*-ahead:-30*ahead)*(1-.8f*rest)),mul(lean({0,1,0},ahead>.3f?35*rest:0),lean({0,0,1},16*aside*(1-abs(ahead))))));
    trunk(pelvis,chest,mul(face,lean({1,0,0},12*tuckBack)));
    brace[Head]+=tuckBack;brace[Neck]+=tuckBack;
    const float over=ramp(-rotateV(pelvis,{0,1,0}).y,-.1f,.35f)*ramp(at(Hips).y-floorAt(at(Hips)),.38f*leg,.6f*leg); // Rolled onto the shoulders: the legs reach out and bring the hips back down.
    for(int k=0;k<2;k++){
       const int root=k?ThighR:ThighL;const V hip=at(root);const float side=k?-1.f:1.f;
       const V tuck=hip+rotateV(pelvis,ahead<0?V{.10f*side,-.62f,.42f}:V{.09f*side,-.86f,-.22f})*leg;
       const float held=ahead<0?(1-ramp(Vector3Distance(hip,foot[k]),leg*.93f,leg*1.05f))*(1-rest):0;
       // One knee stays higher than the other: nobody lies down in a mirror.
       const bool lead=k==(lastSwing<0?0:lastSwing);const V legs=facingNow*(ahead<0?1.f:-1.f);
       V lay=hip+legs*(leg*(ahead<0?(lead?.60f:.86f):(lead?.90f:.985f)))+flat(left)*(side*(lead?.10f:.05f)*leg);lay.y=floorAt(lay)+ankle*(ahead<0?1.f:.8f);
       const V loose=over>0?Vector3Lerp(tuck,hip+(legs*.85f+flat(left)*(side*.12f)+V{0,-.35f,0})*leg,over):tuck+rotateV(pelvis,{0,lead?.12f:-.10f,lead?.06f:-.08f})*leg;
       limb(root,hip,Vector3Lerp(Vector3Lerp(loose,foot[k],held),lay,rest*(1-over)),Vector3Lerp(rotateV(pelvis,{.15f*side,.2f,1}),ahead<0?V{0,1,0}+left*(side*.35f):V{0,-.6f,0}+left*(side*.8f),rest*(1-over)));
       aim[root+2]=mul(mul(aim[root+1],invQ(neutral[root+1])),mul(lean({1,0,0},ahead>0?42*rest:16*rest),neutral[root+2]));
       brace[root]=brace[root+1]=1-.75f*rest*(1-over); // Legs that lie down no longer push the hips up.
       if(held>.5f)aim[root+2]=mul(way(facing[k]),neutral[root+2]);
    }
    bool braced=false;
    for(int k=0;k<2;k++){
       const int root=k?ArmR:ArmL;const V shoulder=at(root),outward=left*(k?-1.f:1.f);
       V d=fallWay*(ahead>.3f?.55f:.35f)+V{0,-1,0}+flat(outward)*(ahead<-.2f?.55f:.28f),hit{},normal{};
       V to=shoulder+unit(d)*arm*.86f;float touch=0;
       if(surface(shoulder,unit(d),arm*1.6f,hit,normal)){
          const float far=Vector3Distance(hit,shoulder);touch=1-ramp(far,arm*.9f,arm*1.4f);
          to=far<arm*.9f?hit+normal*.05f:to;braced=braced||far<arm;
       }
       // Then the arm lies down too, elbow on the ground: beside the head on the belly, along the body on the back.
       V flatArm=shoulder+(flat(outward)*(ahead<0?.55f:.50f)+facingNow*(ahead<0?.55f:.42f))*arm;flatArm.y=floorAt(flatArm)+.05f;
       // The low shoulder reaches first. Once loaded, yield at the elbow.
       const float lowSide=clamp(-outward.y*2,-1.f,1.f);
       const float yield=s->touching[root+2]?1.f:0.f;
       palmWeight[k]+=(yield-palmWeight[k])*(yield>.5f?.085f:.025f);
       to=to+flat(outward)*((.048f+.032f*lowSide)*descent)+V{0,.038f*organic*palmWeight[k],0};
       to=Vector3Lerp(to,flatArm,rest);
       limb(root,shoulder,to,Vector3Lerp(flat(outward)*.7f+(ahead<0?fallWay:fallWay*-1.f)*.6f+V{0,.35f,0},flat(outward)-facingNow*(ahead<0?.2f:.5f)+V{0,-.25f,0},rest));
       hand(k,ahead<-.2f?flat(outward)+facingNow*.4f:facingNow,normal.y>.5f?touch:0);
       spread[k]=max(spread[k],ramp(since,.02f,.15f))*(1-rest);this->shoulder(k);
       if(touch>.5f)brace[root]=brace[root+1]=.75f; // Bent elbows soak up the landing.
    }
    balance({},0,pelvis,0,0);
    const float speed=Vector3Length(v);
    tone+=((now<.09f?.3f:.55f)-tone)*.05f;
    const bool low=com().y-floorAt(com())<leg*.55f;
    quiet=speed<.45f&&(low||since>.8f)?quiet+1/360.f:0; // Not low: held up by an edge or a wall.
    if(quiet>.12f||(low&&since>2.2f))enter(Down);
 }
 void lie(){
    fallWay=unit(fallWay);const float kept=since;const Phase was=phase;fall();phase=was;since=kept; // Same shape, muscles let go.
    tone+=(.2f-tone)*.02f;
    if(rises&&since>.42f+organic*clamp(.12f+effort*.19f,.12f,.31f)&&!plot()&&settled<0)settled=frameNow;
 }
 // --- Getting up ---------------------------------------------------------------
 Goalpose current(){
    Goalpose g;g.at[g.Hip]=at(Hips);g.turn[g.Pelvis]=shown(Hips);g.turn[g.Trunk]=shown(Chest);g.turn[g.Face]=shown(Head);
    for(int k=0;k<2;k++){
       const int l=k?ThighR:ThighL,a=k?ArmR:ArmL;
       g.at[g.SoleL+k]=at(l+2);g.at[g.PalmL+k]=at(a+2);g.turn[g.StepL+k]=shown(l+2);
       auto bent=[&](int r){V d=unit(at(r+2)-at(r));V b=perpendicularTo(at(r+1)-at(r),d);return Vector3Length(b)<.01f?rotateV(shown(Hips),{0,0,1}):unit(b);};
       g.at[g.KneeL+k]=bent(l);g.at[g.ElbowL+k]=bent(a);
    }
    return g;
 }
 bool plot(){ // False when there is no way up from here.
    const Q p=shown(Hips);const V front=rotateV(p,{0,0,1}),up=rotateV(p,{0,1,0});
    const bool faceUp=rotateV(shown(Chest),{0,0,1}).y>-.15f;
    prone=!faceUp;placed=false;const V F=unit(flat(front)+flat(up)*(faceUp?-1.f:1.f)),L=Vector3CrossProduct({0,1,0},F),B=flat(at(Hips));
    const float H=atan2f(F.x,F.z)*RAD2DEG,g=leg/.85f;
    // Lying on something high: sit on its edge, feet on the ground in front.
    const float high=floorAt(at(Hips))/g,step=high>.2f?.05f:0;float edge=0;
    while(step>0&&edge<.62f&&floorAt(at(Hips)+F*(edge*g))/g>.2f)edge+=step;
    // shortcut: in the middle of a wide, high box the character stays down; crawl to the edge if scenes need it.
    if(edge>=.62f)return false;
    const bool seat=edge>0;edge=max(.46f,edge+.14f);
    const int later=85;auto& m=moment(later); // Getting up takes about that long: aim at the pose the animation will have by then.
    yaw=gaze=H-headingOf(m.pose[Hips]);
    auto spot=[&](float ahead,float side,float up){V p=B+(F*ahead+L*side)*g;p.y=at(Hips).y;p.y=floorAt(p)+up*g;return p;};
    auto pitch=[&](float x,float z=0,float y=0){return mul(way(H+y),mul(lean({0,0,1},z),lean({1,0,0},x)));};
    const float sole=ankle/g,palm=.055f;
    // The lower shoulder gives the hand that pushes; the other foot is planted first.
    const int h=at(ArmL).y<=at(ArmR).y?0:1,o=1-h;const float s1=h?-1.f:1.f;
    beats={{0,current()}};
    auto beat=[&](float t,V hip,Q pelvis,Q chest,Q face,V footH,V footO,V handH,V handO,Q soleH,Q soleO,V kneeH,V kneeO,V elbow,float holdH=0,float holdO=0){
       Goalpose q;q.at[q.Hip]=hip;q.turn[q.Pelvis]=pelvis;q.turn[q.Trunk]=chest;q.turn[q.Face]=face;
       q.at[q.SoleL+h]=footH;q.at[q.SoleL+o]=footO;q.at[q.PalmL+h]=handH;q.at[q.PalmL+o]=handO;
       q.turn[q.StepL+h]=soleH;q.turn[q.StepL+o]=soleO;q.at[q.KneeL+h]=kneeH;q.at[q.KneeL+o]=kneeO;
       q.at[q.ElbowL]=q.at[q.ElbowR]=elbow;q.onKnee[h]=holdH;q.onKnee[o]=holdO;beats.push_back({t,q});
    };
    const float thigh=Vector3Distance(origin[ThighL],origin[CalfL])/g,shin=Vector3Distance(origin[CalfL],origin[FootL])/g,joint=(origin[Hips].y-origin[ThighL].y)/g;
    const float kneel=thigh+kneecap/g,upright=kneel+joint*.8f,heel=-joint-shin*.97f;
    const V up1={0,1,0},knee=F+up1*.6f,down=F*.6f-up1,back=F*-1.f;V planted;
    if(faceUp&&seat){
       planted=spot(edge,-s1*.13f,sole);const V side=spot(edge-.06f,s1*.13f,sole),push=spot(-.24f,s1*.30f,palm),rest=spot(-.20f,-s1*.30f,palm);
       beat(.70f,spot(0,0,.13f),pitch(-14),pitch(12),pitch(16),side,planted,push,rest,pitch(0),pitch(0),knee,knee,back-up1*.2f);
       beat(1.25f,spot(edge-.42f,0,.15f),pitch(22),pitch(38),pitch(14),side,planted,push,rest,pitch(0),pitch(0),knee,knee,back-up1*.2f);
       V up2=spot(edge-.18f,0,0);up2.y=.66f*g;V arms=flat(up2)+F*(.30f*g)+V{0,.72f*g,0};
       beat(1.80f,up2,pitch(34),pitch(42),pitch(12),side,planted,arms+L*(s1*.2f*g),arms-L*(s1*.2f*g),pitch(0),pitch(0),knee,knee,back-up1*.6f,1,1);
    }else if(faceUp){
       // Lean on the hand behind and on the other foot: the hips lift, the foot of that side slides back under them, then both legs push.
       planted=spot(.42f,-s1*.14f,sole);const V push=spot(-.22f,s1*.30f,palm+.02f),wide=F*.5f+L*(s1*.9f)+up1*.35f,under=spot(.06f,s1*.15f,sole+.03f);const float roll=-24; // Toward that arm.
       beat(.50f,spot(-.01f,0,.12f),pitch(-52,s1*roll*.5f),pitch(-38,s1*roll),pitch(-6),spot(.40f,s1*.16f,sole),planted,push,spot(.16f,-s1*.24f,.34f),pitch(0),pitch(0),knee,knee,back-up1*.2f);
       beat(.90f,spot(0,s1*.02f,.12f),pitch(-26,s1*roll*.6f),pitch(-6,s1*roll),pitch(14),spot(.34f,s1*.17f,sole),planted,push,spot(.32f,-s1*.20f,.46f),pitch(0),pitch(0),wide,knee,back-up1*.2f,0,.8f);
       beat(1.24f,spot(.06f,s1*.04f,.20f),pitch(-8,s1*roll),pitch(12,s1*roll*1.1f),pitch(14),spot(.22f,s1*.17f,sole+.03f),planted,push,spot(.42f,-s1*.18f,.55f),pitch(10),pitch(0),wide,knee,back-up1*.2f,0,1);
       beat(1.55f,spot(.14f,s1*.04f,.32f),pitch(10,s1*roll*.7f),pitch(30,s1*roll*.9f),pitch(16),under,planted,push,spot(.42f,-s1*.17f,.55f),pitch(35),pitch(0),wide,knee,back-up1*.3f,0,1);
       beat(1.90f,spot(.22f,s1*.02f,.44f),pitch(26,s1*roll*.3f),pitch(40,s1*roll*.3f),pitch(14),under,planted,spot(.20f,s1*.28f,.36f),spot(.42f,-s1*.16f,.55f),pitch(38),pitch(0),knee,knee,back-up1*.4f,.3f,1);
       beat(2.35f,spot(.29f,0,.66f),pitch(30),pitch(38),pitch(12),under,planted,spot(.40f,s1*.22f,.60f),spot(.42f,-s1*.18f,.58f),pitch(24),pitch(0),knee,knee,back-up1*.5f,.7f,1);
    }else{
       // On all fours the thighs stand upright and the shins lie flat, whatever the legs' proportions.
       const V push=spot(.50f,s1*.25f,palm),other=spot(.50f,-s1*.25f,palm),toe=spot(heel,s1*.11f,sole-.02f),lunge=F+up1*.35f;planted=spot(.24f,-s1*.13f,sole);
       beat(.55f,spot(-.02f,0,.17f),pitch(82),pitch(66),pitch(40),spot(heel-.18f,s1*.12f,sole),spot(heel-.18f,-s1*.12f,sole),push,other,pitch(60),pitch(60),down,down,back+up1*.5f);
       beat(1.15f,spot(0,0,kneel),pitch(78),pitch(82),pitch(48),toe,spot(heel+.03f,-s1*.11f,sole+.02f),push,other,pitch(70),pitch(70),down,down,back+up1*.2f);
       // Half kneeling: a hip bends 125 degrees at most, so the pelvis comes upright before the foot passes in front.
       // The toes hang low while the shin is flat: the knee rises first, then the foot swings through.
       beat(1.50f,spot(-.02f,s1*.03f,kneel+.02f),pitch(44,s1*5),pitch(58,s1*7),pitch(30),toe,spot(heel+.06f,-s1*.14f,sole+.16f),push,spot(.42f,-s1*.24f,.20f),pitch(70),pitch(60),down,lunge,back);
       beat(1.80f,spot(-.04f,s1*.05f,max(kneel+.05f,upright)),pitch(10,s1*7),pitch(36,s1*5),pitch(18),toe,spot(.02f,-s1*.17f,sole+.27f),spot(.34f,s1*.27f,.24f),spot(.36f,-s1*.18f,.46f),pitch(70),pitch(20),down,lunge,back,0,.6f);
       beat(2.00f,spot(-.03f,s1*.05f,max(kneel+.05f,upright)),pitch(8,s1*6),pitch(34,s1*3),pitch(16),toe,planted+F*(.04f*g)+up1*(.27f*.55f*g),spot(.32f,s1*.24f,.32f),spot(.36f,-s1*.17f,.48f),pitch(70),pitch(-8),down,lunge,back,0,1);
       beat(2.22f,spot(.02f,s1*.02f,max(kneel+.05f,upright)),pitch(18),pitch(38),pitch(14),toe,planted,spot(.34f,s1*.20f,.42f),spot(.32f,-s1*.15f,.48f),pitch(70),pitch(0),down,lunge,back,.25f,1);
       beat(2.72f,spot(.17f,0,.70f),pitch(28),pitch(36),pitch(12),spot(-.22f,s1*.13f,sole+.04f),planted,spot(.32f,s1*.22f,.62f),spot(.32f,-s1*.16f,.56f),pitch(40),pitch(0),knee,lunge,back-up1*.4f,.6f,.95f);
    }
    // Gather weight over the supporting hand before pushing.
    for(auto& beat:beats){
       float load=ramp(beat.time,.35f,1.25f)*(1-ramp(beat.time,1.35f,2.4f));
       beat.goal.at[Goalpose::Hip]=beat.goal.at[Goalpose::Hip]+L*(.027f*s1*organic*load*g);
    }
    lead=o;late=0;
    // Last beat: the animation again, standing around the planted foot.
    Goalpose q;const Q w=way(yaw);const V base=flat(planted)-rotateV(w,flat(stance(o,later)));auto put=[&](V p){return base+rotateV(w,p);};
    q.at[q.Hip]=put(m.hips);q.turn[q.Pelvis]=mul(w,m.pose[Hips]);q.turn[q.Trunk]=mul(w,m.pose[Chest]);q.turn[q.Face]=mul(w,m.pose[Head]);
    for(int k=0;k<2;k++){
       q.at[q.SoleL+k]=put(stance(k,later));q.at[q.SoleL+k].y=max(ankle,m.feet[k].y);q.turn[q.StepL+k]=mul(w,m.pose[k?FootR:FootL]);
       q.at[q.PalmL+k]=put(m.hips)+rotateV(w,{(k?-.24f:.24f)*g,.02f*g,.16f*g});q.at[q.KneeL+k]=F;q.at[q.ElbowL+k]=back-up1*.4f;
    }
    beats.push_back({beats.back().time+.55f,q});enter(Rise);return true;
 }
 void rise(){
    // The head leads, the chest follows, the hips come last.
    const float end=beats.back().time;Goalpose g=between(beats,since);const Goalpose next=between(beats,min(end,since+.03f)),first=between(beats,min(end,since+.14f)),then=between(beats,min(end,since+.06f));
    g.turn[g.Face]=first.turn[g.Face];g.turn[g.Trunk]=then.turn[g.Trunk];effort=min(1.f,effort+1/500.f);grounded=0;
    trunk(g.turn[g.Pelvis],g.turn[g.Trunk],g.turn[g.Face]);
    const float weight=float(s->mass*9.81);
    V rate=(next.at[g.Hip]-g.at[g.Hip])*(1/.03f);
    V force=((g.at[g.Hip]-at(Hips))*130+(rate-moving())*17)*float(s->mass);
    force.y+=weight*.2f*ramp(since,0,.4f);
    balance(force,weight*.95f,g.turn[g.Pelvis],2200,600);
    auto& m=moment();const float resume=ramp(since,end-.6f,end);
    for(int k=0;k<2;k++){
       const int l=k?ThighR:ThighL,a=k?ArmR:ArmL;
       firm[l]=true;const bool carried=Vector3Distance(flat(g.at[g.SoleL+k]),flat(next.at[g.SoleL+k]))>.006f;brace[l]=carried?1.8f:1.2f;brace[l+1]=carried?1.6f:1;if(prone&&k!=lead&&since>1.4f)brace[l]=brace[l+1]=1.8f; // The knee on the ground carries while the other foot passes.
       for(int i=0;i<3;i++)brace[a+i]=2; // The arms carry the trunk, the hips do not pull it down.
       V sole=g.at[g.SoleL+k];float foresee=k==lead?.15f:0;
       // Short thighs or long shins: the foot does not get all the way in front. It is planted where it came, and the body rises over it.
       if(prone&&k==lead&&!placed&&since>1.9f){
          placed=true;const V ahead=rotateV(way(gaze),{0,0,1});const float behind=min(.30f,Vector3DotProduct(flat(sole-at(l+2)),ahead));
          if(behind>.05f)for(auto& b:beats)if(b.time>since)for(int i=0;i<g.KneeL;i++)if(i!=g.SoleL+1-k||&b==&beats.back())b.goal.at[i]=b.goal.at[i]-ahead*behind; // The kneeling foot stays, but for the last stance.
       }
       if(k==lead&&!placed&&since>1.4f&&since<end-.3f){ // Toes that still drag are lifted first, then carried forward.
          const float behind=Vector3DotProduct(flat(sole-at(l+2)),flat(rotateV(way(gaze),{0,0,1}))),stuck=ramp(behind,.07f,.22f);
          sole.y=max(sole.y,floorAt(at(l+2))+.10f+.28f*stuck);sole=sole-flat(rotateV(way(gaze),{0,0,1}))*(behind*.5f*stuck);
          if(stuck>.2f&&since>end-1.0f&&late<.4f){late+=1/360.f;since-=1/360.f;}
          if(stuck>0){brace[l]=1.8f;foresee=0;}
       }
       if(prone&&since<1.4f){ // From the belly the knees stay on the floor and slide under the hips: the shin lies behind them, it does not swing up.
          const float thigh=Vector3Distance(origin[l],origin[l+1]),shin=Vector3Distance(origin[l+1],origin[l+2]),rise=min(thigh,max(0.f,at(l).y-kneecap));
          const V ahead=rotateV(way(gaze),{0,0,1}),lie=flat(at(l))-ahead*(sqrtf(thigh*thigh-rise*rise)+shin*.97f);const float hold=(k==lead?1-ramp(since,1.15f,1.35f):1-ramp(since,1.2f,1.4f));
          sole=sole+ahead*(Vector3DotProduct(lie-flat(sole),ahead)*hold);sole.y+=(floorAt(sole)+ankle-sole.y)*hold;
       }
       V joint=g.at[g.Hip]+rotateV(aim[Hips],origin[l]-origin[Hips]);joint.y=max(joint.y,at(l).y)+max(0.f,moving().y)*foresee; // Orders reach the leg late: it aims at where the hip will be, so the foot that carries stays down.
       limb(l,joint,sole,g.at[g.KneeL+k]);aim[l+2]=mul(g.turn[g.StepL+k],neutral[l+2]);
       // A hand pushes on the ground, then on the thigh above the knee: palm down, fingers over the kneecap.
       const float side=k?-1.f:1.f,onFloor=1-ramp(g.at[g.PalmL+k].y,.07f,.16f);const V ahead=rotateV(way(gaze),{0,0,1}),out=rotateV(way(gaze),{side,0,0});
       const V thigh=unit(at(l+1)-at(l)),top=unit(perpendicularTo(ahead*.35f+V{0,1,0},thigh)+out*.12f),grip=at(l+1)-thigh*(.115f*leg/.8f)+top*(.07f*leg/.8f)+out*.02f;
       // Once the ground is out of reach the hand leaves it for the knee, if there is one to lean on.
       if(since>.5f&&onFloor>.5f&&at(l+1).y>.3f*leg/.8f)gone[k]=max(gone[k],ramp(Vector3Distance(at(a),g.at[g.PalmL+k])/arm,1.0f,1.12f));
       reach[k]+=(gone[k]-reach[k])*.02f;const float lay=max(g.onKnee[k],reach[k]*(1-ramp(since,end-.7f,end-.2f))),flatHand=onFloor*(1-lay);
       limb(a,at(a),Vector3Lerp(g.at[g.PalmL+k]-V{0,.06f*flatHand,0},grip,lay),g.at[g.ElbowL+k]+out*(.7f*lay));
       if(lay>flatHand)hand(k,thigh-out*.3f,lay,top*-1.f);else hand(k,rotateV(way(headingOf(g.turn[g.StepL])),{0,0,1}),flatHand);
       spread[k]=max(flatHand,.35f*lay);
       const Q carry=mul(shown(Chest),invQ(m.pose[Chest]));
       const Q free=mul(aim[a+1],invQ(neutral[a+1]));for(int i=0;i<3;i++)aim[a+i]=blend(aim[a+i],i==2&&idleHand[k]?mul(mul(lean(rotateV(free,unit(origin[a+2]-origin[a+1])),k?-32:32),free),neutral[a+2]):mul(mul(carry,m.pose[a+i]),neutral[a+i]),resume);
       shoulder(k);
    }
    tone+=(ramp(since,-.1f,.45f)-tone)*.05f;
    if(since<end)return;
    if(at(Hips).y<m.hips.y*.8f){fallWay=unit(flat(moving())+V{0,0,.001f});falls.push_back(frameNow);enter(Fall);return;}
    for(int k=0;k<2;k++){foot[k]=at(k?FootR:FootL);foot[k].y=g.at[g.SoleL+k].y;facing[k]=headingOf(g.turn[g.StepL+k]);}
    settle=at(Hips).y;rose.push_back(frameNow);tries=0;will=1;lastSwing=-1;swingTime=0;enter(Stand);
 }
 void operator()(dynamics::Step& state){
    s=&state;now=float(s->time);frameNow=int(now*30+.01f);
    if(!started){
       leg=Vector3Distance(origin[ThighL],origin[CalfL])+Vector3Distance(origin[CalfL],origin[FootL]);
       arm=Vector3Distance(origin[ArmL],origin[ForeL])+Vector3Distance(origin[ForeL],origin[HandL]);
       for(int k=0;k<2;k++){foot[k]=at(k?FootR:FootL);foot[k].y=max(ankle,foot[k].y);facing[k]=headingOf(shown(k?FootR:FootL));}
       for(auto& q:aim)q={0,0,0,1};
       settle=at(Hips).y;
    }
    brace.fill(1);firm.fill(false);for(int i=Spine1;i<=Head;i++)firm[i]=true;
    for(int i:{CalfL,CalfR,ForeL,ForeR})firm[i]=true; // Knees and elbows only know their own angle.
    switch(phase){case Stand:stand();break;case Fall:fall();break;case Down:lie();break;case Rise:rise();}
    for(int k=0;k<2;k++)opened[k]+=(spread[k]-opened[k])*.035f;
    const float wanted=phase==Stand?ramp(alarm,.1f,.6f):phase==Rise?1-ramp(since,beats.back().time-.5f,beats.back().time):1;reflex+=(wanted-reflex)*(wanted>reflex?.04f:.012f);
    if(frameNow>=len(fingers))fingers.push_back({opened[0],opened[1],reflex});
    since+=1/360.f;muscles();
 }
};
}
