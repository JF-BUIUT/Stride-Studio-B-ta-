#include "gaits.hpp"
// Motion matching in real time. Characters walk, run, turn and fight from the captured poses of matching.hpp,
// one key per frame in a layer: a live session is a recording that can be replayed, edited and undone.
// Angles are radians and lengths are leg lengths until a pose meets a body.
namespace steer{
using matching::sq;
const V Up{0,1,0};
constexpr int Size=38,Marks=33; // Pose: 0 and 2 travel, 3 hip height, 4..7 trunk and hips, 8..35 limbs, 36 and 37 feet headings.
using Pose=array<float,Size>;
enum Kind{Walk,Run,Box,Kick,Idle};
// left: frames to the end of the take. calm: frames to the next blow, for a guard.
struct Instant{Pose p;int kind,left,calm;bool down[2],loop;float pace,spin;array<float,Marks> mark;};
struct Hit{int at,limb;}; // Limbs in the order hand_l, hand_r, foot_l, foot_r.
struct Library{vector<Instant> all;vector<Hit> hits;array<float,Marks> scale;int idle=0;Pose mean[2]{};}; // mean: of each loop, by kind.
Q yawQ(float a){return turn(Up,a*RAD2DEG);}
V spin(float a,V v){const float c=cosf(a),s=sinf(a);return {c*v.x+s*v.z,v.y,c*v.z-s*v.x};}
float wrap(float a){return remainderf(a,2*PI);}
V at3(const Pose& p,int i){return {p[i],p[i+1],p[i+2]};}
vector<float> blur(const vector<float>& x,float width){
 vector<float> y(x.size());const int n=int(3*width);
 for(int i=0;i<len(x);i++){float sum=0,all=0;for(int k=-n;k<=n;k++){const float w=expf(-.5f*sq(k/width));sum+=w*x[clamp(i+k,0,len(x)-1)];all+=w;}y[i]=sum/all;}
 return y;
}
float middle(vector<float> x,float none){if(x.empty())return none;nth_element(x.begin(),x.begin()+x.size()/2,x.end());return x[x.size()/2];}
constexpr float ArmPerLeg=.62f; // Only to tell where a captured fist goes, the captures give each limb in its own length.
void describe(Library& lib,int first,const vector<V>& way,const vector<float>& face){
 const int n=len(way);
 // What a search compares: feet and their speed, travel, the way ahead at 10, 20 and 30 frames, hands.
 const V speed=(way[n-1]-way[max(0,n-9)])*(1.f/min(8,n-1));
 for(int i=0;i<n;i++){
    auto& x=lib.all[first+i];auto& next=lib.all[first+min(i+1,n-1)];auto& m=x.mark;
    for(int k=0;k<3;k++){m[k]=x.p[8+k];m[3+k]=x.p[22+k];m[6+k]=next.p[8+k]-x.p[8+k];m[9+k]=next.p[22+k]-x.p[22+k];m[27+k]=x.p[14+k];m[30+k]=x.p[28+k];}
    m[12]=x.p[0];m[13]=x.p[2];m[14]=x.spin;
    for(int k=0;k<3;k++){
       const int t=i+10*(k+1),in=min(t,n-1);const V d=spin(-face[i],way[in]+speed*float(t-in)-way[i]);const float a=face[in]-face[i];
       m[15+4*k]=d.x;m[16+4*k]=d.z;m[17+4*k]=sinf(a);m[18+4*k]=cosf(a);
    }
 }
}
// One take as facing-relative poses. Boxers face the way they strike, others the way their hips point.
void addTake(Library& lib,const matching::Clip& clip,bool mirror){
 auto rows=clip.poses;const int n=len(rows),first=len(lib.all);
 if(mirror)for(auto& r:rows){
    for(int i=0;i<14;i++)swap(r[8+i],r[22+i]);
    for(int i:{0,5,6,7,8,11,14,17,22,25,28,31})r[i]=-r[i];
 }
 vector<float> hips(n),face;
 for(int i=0;i<n;i++)hips[i]=i?hips[i-1]+wrap(rows[i][7]-rows[i-1][7]):rows[i][7];
 face=blur(hips,clip.kind<2?5:8);
 vector<Hit> hits;
 for(int limb=0;limb<4;limb++){
    const bool foot=limb>1;if(clip.kind<2||foot!=(clip.kind==Kick))continue;
    const int b=8+14*(limb%2)+(foot?0:6);
    auto far=[&](int i){const V v=matching::xyz(rows[i],b);return foot?v.y+(Vector3Length(v)>.8f?1.f:0.f):Vector3Length(v);};
    for(int i=12;i<n-10;i++){
       bool top=foot?far(i)>.5f:far(i)>.86f&&rows[i][b+1]>-.45f;
       for(int k=-8;k<=8;k++)top=top&&far(i)>=far(i+k);
       if(!foot){float before=9;for(int k=1;k<=12;k++)before=min(before,far(i-k));top=top&&before<.62f;}
       if(top)hits.push_back({i,limb});
    }
 }
 sort(hits.begin(),hits.end(),[](Hit a,Hit b){return a.at<b.at;});
 if(!hits.empty()){
    vector<float> off;
    for(auto& h:hits){
       auto& r=rows[h.at];const float side=h.limb%2?-1.f:1.f;const int b=8+14*(h.limb%2)+(h.limb>1?0:6);
       const V tip=h.limb>1?matching::xyz(r,b):spin(r[5],{side*.2f,0,0})+matching::xyz(r,b)*ArmPerLeg;
       off.push_back(wrap(atan2f(tip.x,tip.z)-face[h.at]));
    }
    vector<float> fix(n);
    for(int i=0,k=0;i<n;i++){
       while(k+1<len(hits)&&hits[k+1].at<=i)k++;
       auto typical=[&](int j){return middle({off[max(0,j-1)],off[j],off[min(len(off)-1,j+1)]},0);};
       const int next=min(k+1,len(hits)-1);
       const float u=next==k?0:clamp(float(i-hits[k].at)/(hits[next].at-hits[k].at),0.f,1.f);
       fix[i]=typical(k)+u*wrap(typical(next)-typical(k));
    }
    fix=blur(fix,6);for(int i=0;i<n;i++)face[i]+=fix[i];
 }
 vector<V> way(n),foot[2],ball[2];
 for(int i=0;i<n;i++){
    way[i]={rows[i][0],0,rows[i][2]};
    for(int j=0;j<2;j++){
       auto& r=rows[i];const int b=8+14*j;const float tilt=r[b+13]-.32f;
       foot[j].push_back(way[i]+V{0,r[b+12],0}+rag::flat(matching::xyz(r,b))+spin(r[7],{j?-.1f:.1f,0,0}));
       ball[j].push_back(foot[j][i]+spin(face[i],{0,-.16f*sinf(tilt),.16f*cosf(tilt)}));
    }
 }
 vector<char> down[2];
 for(int j=0;j<2;j++){
    down[j].assign(n,0);
    for(int i=0;i<n;i++){
       auto still=[&](const vector<V>& x){const int a=max(0,i-1),b=min(n-1,i+1);return Vector3Distance(x[a],x[b])/(b-a);};
       down[j][i]=rows[i][20+14*j]<.12f&&min(still(foot[j]),still(ball[j]))<.03f;
    }
    // A contact or a gap of one or two frames is noise.
    for(char value:{0,1})for(int i=0;i<n;){int e=i;while(e<n&&down[j][e]==down[j][i])e++;if(down[j][i]==value&&e-i<3&&i&&e<n)for(int k=i;k<e;k++)down[j][k]=!value;i=e;}
 }
 vector<float> lift,flat[2];
 for(int i=0;i<n;i++)for(int j=0;j<2;j++)if(down[j][i]){lift.push_back(rows[i][3]+rows[i][9+14*j]-rows[i][20+14*j]);flat[j].push_back(rows[i][21+14*j]);}
 const float hip=middle(lift,.1f),sole[]={middle(flat[0],.32f),middle(flat[1],.32f)};
 for(int i=0;i<n;i++){
    auto& r=rows[i];Instant x{};auto& p=x.p;x.kind=clip.kind;x.left=n-1-i;
    copy(r.begin(),r.end(),p.begin());
    auto turned=[&](int k){const V v=spin(-face[i],matching::xyz(r,k));p[k]=v.x;p[k+1]=v.y;p[k+2]=v.z;};
    const V go=i+1<n?way[i+1]-way[i]:way[i]-way[i-1],mine=spin(-face[i],go);
    p[0]=mine.x;p[1]=0;p[2]=mine.z;p[3]=r[3]-hip;
    const V lean=spin(-face[i],{-tanf(r[6]),0,tanf(r[4])});p[4]=atanf(lean.z);p[6]=-atanf(lean.x);
    p[5]=wrap(r[5]-face[i]);p[7]=wrap(r[7]-face[i]);
    for(int j=0;j<2;j++){
       for(int k:{8,11,14,17})turned(k+14*j);
       p[21+14*j]=clamp(r[21+14*j]-sole[j],-.5f,1.2f);x.down[j]=down[j][i];
       // A foot points the way its knee folds; a straight leg says nothing, so weigh the frames around by the fold.
       V fold{};for(int k=max(0,i-8);k<=min(n-1,i+8);k++){const V thigh=matching::xyz(rows[k],11+14*j);fold+=rag::flat(spin(-face[k],perpendicularTo(thigh,unit(matching::xyz(rows[k],8+14*j)))));}
       p[36+j]=clip.kind==Box?clamp(atan2f(fold.x,max(fold.z,.05f)),-.9f,.9f):clamp(atan2f(fold.x,max(fold.z,.2f)),-.2f,.2f)+(j?-.07f:.07f);
    }
    x.pace=Vector3Distance(way[min(n-1,i+10)],way[max(0,i-10)])/(min(n-1,i+10)-max(0,i-10));
    x.spin=i+1<n?face[i+1]-face[i]:0;
    lib.all.push_back(x);
 }
 for(int i=n-1,run=0;i>=0;i--){
    bool guard=lib.all[first+i].p[3]>.84f&&abs(lib.all[first+i].p[4])<.5f;for(int b:{14,28}){const V h=at3(lib.all[first+i].p,b);guard=guard&&Vector3Length(h)<.8f&&h.y>-.6f;}
    lib.all[first+i].calm=run=guard?run+1:0;
 }
 for(auto& h:hits)lib.hits.push_back({first+h.at,h.limb});
 describe(lib,first,way,face);
}
// A loop walked for a while, in thousandths.
template<int N> void addLoop(Library& lib,const short (&loop)[N][40],int kind){
 const int n=N*(160/N),first=len(lib.all);vector<V> way(n);const vector<float> face(n);float pace=0;
 for(auto& r:loop){pace+=r[2]*.001f/N;for(int k=0;k<Size;k++)lib.mean[kind][k]+=r[k]*.001f/N;}
 for(int i=0;i<n;i++){
    Instant x{};auto& r=loop[i%N];for(int k=0;k<Size;k++)x.p[k]=r[k]*.001f;
    x.kind=kind;x.left=n-1-i;x.down[0]=r[38];x.down[1]=r[39];x.pace=pace;x.loop=true;
    if(i)way[i]=way[i-1]+V{lib.all.back().p[0],0,lib.all.back().p[2]};
    lib.all.push_back(x);
 }
 describe(lib,first,way,face);
}
const Library& library(){
 static const Library made=[]{
    Library lib;for(auto& c:matching::database())if(c.kind>=Box)for(bool m:{false,true})addTake(lib,c,m);
    // The captures hold no rest: feet apart, arms down, breathing.
    matching::Clip rest{"rest",Idle,vector<matching::Row>(120)};
    for(int i=0;i<120;i++){
       auto& r=rest.poses[i];const float breath=sinf(2*PI*i/120);r={};r[3]=.985f;r[4]=.03f+.008f*breath;
       for(int j=0;j<2;j++){const float s=j?-1.f:1.f;const int b=8+14*j;
          const float limbs[]={s*.045f,-.985f,j?-.03f:.03f, 0,-1,.1f, s*.2f,-.93f+.006f*breath,.09f, s*.3f,-.9f,-.2f, 0,.32f};copy(limbs,limbs+14,r.begin()+b);}
    }
    addTake(lib,rest,false);
    for(int i=0;i<120;i++){auto& x=lib.all[lib.all.size()-120+i];x.left=1000;x.p[3]=.985f;x.down[0]=x.down[1]=true;x.p[36]=.16f;x.p[37]=-.12f;}
    // Each family of marks weighs its share, whatever its unit.
    const pair<int,float> groups[]={{6,.9f},{12,1.f},{15,1.f},{27,1.6f},{33,.35f}};int from=0;
    for(auto [to,share]:groups){
       double sum=0;for(int k=from;k<to;k++){double a=0,b=0;for(auto& x:lib.all){a+=x.mark[k];b+=double(x.mark[k])*x.mark[k];}a/=lib.all.size();sum+=sqrt(max(0.,b/lib.all.size()-a*a));}
       for(int k=from;k<to;k++)lib.scale[k]=share*float((to-from)/sum)/sqrtf(float(to-from));
       from=to;
    }
    lib.idle=len(lib.all)-120;addLoop(lib,Walking,Walk);addLoop(lib,Running,Run);
    return lib;
 }();
 return made;
}
// The rig a pose is put on, measured at rest.
struct Body{
 int root,hip;vector<int> spine,neck;array<int,4> tip;array<int,2> toe;set<int> driven;
 float leg=0,arm=0,ankle=0;V socket[2],sole[2][2];float knuckle=0,point=0; // Heel on the ground and toe joint, from the ankle; height of that joint and length of the toes.
 map<string,int> names=boneIndex();
 vector<V> hits;float range[2]={}; // Where each captured blow lands, from the hips; the usual reach of a fist and of a foot.
 Body(){
    root=findBone("root");hip=findBone("pelvis");
    for(int i=0;i<len(bones);i++){if(bones[i].name.rfind("spine_0",0)==0)spine.push_back(i);if(bones[i].name.rfind("neck_0",0)==0||bones[i].name=="head")neck.push_back(i);}
    if(spine.empty()||neck.empty())fail("Steering needs a spine and a head");
    tip={findBone("hand_l"),findBone("hand_r"),findBone("foot_l"),findBone("foot_r")};
    update(0,true);
    for(int j=0;j<2;j++){
       auto size=[&](int i){auto [a,b,c]=chain(i);driven.insert({a,b,c});return Vector3Distance(worldPos(a),worldPos(b))+Vector3Distance(worldPos(b),worldPos(c));};
       arm+=size(tip[j])/2;leg+=size(tip[2+j])/2;const int f=tip[2+j];toe[j]=firstChild(f);if(toe[j]<0)fail("Steering needs toes");driven.insert(toe[j]);
       socket[j]=worldPos(chain(f)[0])-worldPos(hip);ankle+=worldPos(f).y/2;
       sole[j][0]=footPoint(f,"heel");sole[j][1]=worldPos(toe[j])-worldPos(f);knuckle+=worldPos(toe[j]).y/2;point=Vector3Distance(footPoint(f,"ball"),footPoint(f,"toe"));
       if(bones[chain(tip[j])[0]].parent>=0)driven.insert(bones[chain(tip[j])[0]].parent);
    }
    if(min(leg,arm)<1)fail("Degenerate limb");
    driven.insert({root,hip});driven.insert(spine.begin(),spine.end());driven.insert(neck.begin(),neck.end());
 }
};
// Root, hips and trunk of a pose, then the arms. look turns the head only.
void stand(const Body& b,const Pose& p,V hipAt,float face,V look){
 for(int i:b.driven)bones[i].local=bones[i].rest;
 auto set=[&](int i,Q q){setWorld(i,mul(q,restQ(i)));refresh(i);};
 const Q way=yawQ(face);forward();
 bones[b.root].local.translation={hipAt.x,bones[b.root].rest.translation.y,hipAt.z};set(b.root,way);
 const Q hips=mul(way,heading(V{p[4]*.3f,p[7],p[6]*.3f}*RAD2DEG)),chest=mul(way,heading(V{p[4],p[5],p[6]}*RAD2DEG)),head=mul(way,heading(V{p[4]*.25f+look.x,look.y,p[6]*.3f+look.z}*RAD2DEG));
 setPoint(b.hip,hipAt);set(b.hip,hips);
 for(int k=0;k<len(b.spine);k++)set(b.spine[k],ufbx_quat_slerp(hips,chest,(k+1.)/b.spine.size()));
 for(int k=0;k<len(b.neck);k++)set(b.neck[k],ufbx_quat_slerp(chest,head,(k+1.)/b.neck.size()));
 forward();
}
V handOf(const Body& b,const Pose& p,int j,float face){return worldPos(chain(b.tip[j])[0])+spin(face,at3(p,14+14*j))*b.arm;}
void putHand(const Body& b,const Pose& p,int j,float face,V to){
 const int h=b.tip[j],top=chain(h)[0],girdle=bones[top].parent;
 // A long reach takes the shoulder along.
 const V d=to-worldPos(top),s=worldPos(top)-worldPos(girdle);const float far=clamp(Vector3Length(d)-.93f*b.arm,0.f,.16f*b.arm);
 if(far>0){setWorld(girdle,mul(alignV(s,s+unit(d)*far),bones[girdle].orientation));forward();}
 solve(h,to,spin(face,at3(p,17+14*j)),restQ(h),true);bones[h].local.rotation=bones[h].rest.rotation;refresh(h);
}
// Reaches of the captured blows on this body.
void measure(Body& b){
 vector<float> reach[2];
 for(auto& h:library().hits){
    auto& p=library().all[h.at].p;stand(b,p,{0,b.ankle+p[3]*b.leg,0},0,{});
    V tip=h.limb<2?handOf(b,p,h.limb,0):V{0,b.ankle+p[3]*b.leg,0}+rag::flat(spin(p[7],b.socket[h.limb-2]))+at3(p,8+14*(h.limb-2))*b.leg;
    b.hits.push_back(tip);reach[h.limb/2].push_back(tip.z);
 }
 for(int k:{0,1})b.range[k]=middle(reach[k],b.leg);
}
void fade(float& x,float& v,float half){ // One frame of a critically damped return to zero.
 const float y=2*.6931f/half,j=v+x*y,e=expf(-y/30);const float now=e*(x+j/30);v=e*(v-j*y/30);x=now;
}
void fade(V& x,V& v,float half){fade(x.x,v.x,half);fade(x.y,v.y,half);fade(x.z,v.z,half);}
constexpr float Twist=.7f; // How far the hips turn over a planted foot.
struct Foot{bool on=false;V spot{},off{},drift{},shown{};float yaw=0,turn=0,turning=0,clear=0,rise=0;int lift=0,loose=0;};
enum Answer{Take,Guard,Slip};
struct Blow{int hit=-1,limb=0,left=0;bool low=false;Answer answer=Take;V goal{};int whole=1;}; // left: frames until it lands.
struct Mover{
 Body body;Pose shift{},pull{},shown{},calm=library().mean[Walk];int now=0,wait=0,cuts=0;float play=0,rate=1,face=0,turning=0,lean=0,drop=0,slow=1,stride=1,ahead=0;
 V at{},speed{},reach[2]{};Foot feet[2];bool fight=false,around=false; // reach: from the hip to the ankle as captured, before the steps are shortened.
 Blow blow;                      // The one being thrown.
 int alert=99;Answer answer=Take;bool below=false;float slipSide=1; // Frames until a blow arrives, below zero after; whether at the body.
 vector<Part> flesh;             // Where its body is.
 optional<V> rival;V toes[2]{};  // Where the hips and the feet of the other are.
 float cover=0,belly=0,duck=0,retreat=0,hold[4]={};V held[4]; // How far the arms guard, the trunk dodges, each limb is drawn to what it strikes.
 V jolt{},joltV{},push{};        // What a blow leaves: trunk pitch, yaw, roll, and a step back in cm/s.
 float brisk=0;                  // Speed asked for, in cm/s.
 V look{};optional<V> foe;V head{},chest{},gloves{};      // For the other one, in this character's space.
 V last{};
 const Instant& key() const{return library().all[now];}
 bool striking() const{return blow.hit>=0;}
 Pose raw() const{
    auto& a=key();if(!a.left||a.kind==Idle)return a.p;auto& b=library().all[now+1];Pose p;
    for(int k=0;k<Size;k++)p[k]=a.p[k]+play*(b.p[k]-a.p[k]);return p;
 }
 void jump(int to){
    const Pose a=raw(),b=library().all[to].p;auto pace=[](int i){auto& x=library().all[i];Pose d{};if(x.left&&x.kind!=Idle)for(int k=0;k<Size;k++)d[k]=(library().all[i+1].p[k]-x.p[k])*30;return d;};
    const Pose u=pace(now),v=pace(to);
    for(int k=0;k<Size;k++){shift[k]+=a[k]-b[k];pull[k]+=u[k]-v[k];}
    now=to;play=0;cuts++;
 }
 // Compare the pose playing and the way wanted with every captured instant.
 void search(V want,float toward,float most){
    auto& lib=library();array<float,Marks> q=key().mark;
    V v=speed,p{};float a=face;
    for(int t=1;t<=30;t++){
       v+=(want-v)*.1f;p+=v*(1/30.f);a+=clamp(wrap(toward-a)*.14f,-most,most);
       if(t%10==0){const V d=spin(-face,p)*(1/body.leg);const int k=15+4*(t/10-1);q[k]=d.x;q[k+1]=d.z;q[k+2]=sinf(a-face);q[k+3]=cosf(a-face);}
    }
    V near[2];if(rival)for(int j=0;j<2;j++)near[j]=spin(-face,rag::flat(toes[j]-at));
    auto cost=[&](const Instant& x,float limit){float sum=0;for(int k=0;k<Marks&&sum<limit;k++)sum+=sq((x.mark[k]-q[k])*lib.scale[k]);
       if(rival&&sum<limit)for(int j=0;j<2;j++){const V foot=rag::flat(spin(x.p[7],body.socket[j])+at3(x.p,8+14*j)*body.leg);for(auto& o:near)sum+=sq(max(0.f,.24f-Vector3Distance(foot,o)/body.leg)*7);} // Not on the feet of the other.
       return sum;};
    const bool still=Vector3Length(want)<1;
    const int gait=brisk>(key().kind==Run?195:225)?Run:Walk; // Their own loops carry a steady walk or run.
    auto fits=[&](const Instant& x){return fight?x.kind==Box:x.loop?x.kind==gait&&!still:x.kind==Idle&&still;};
    float best=INFINITY;int found=now;
    const int hold=fight?12:0;
    if(fits(key())&&key().left>8&&(!fight||key().calm>5))best=cost(key(),INFINITY)*.8f-.02f;
    for(int i=0;i<len(lib.all);i++){auto& x=lib.all[i];if(!fits(x)||x.left<10||x.calm<hold||(i<now+12&&i>now-12))continue;const float c=cost(x,best);if(c<best){best=c;found=i;}}
    if(found!=now)jump(found);
    wait=6;
 }
 // How far from the goal a captured blow would land, thrown from here at this instant of it.
 V missing(int hit,int from,float aim,V goal) const{
    V go{};for(int k=from;k<library().hits[hit].at;k++)go+={library().all[k].p[0],0,library().all[k].p[2]};
    return rag::flat(goal-at-spin(aim,go*body.leg+body.hits[hit]));
 }
 // The captured blow that starts most like the present pose and lands nearest the goal, lead frames from now.
 bool strike(int limb,V goal,int lead){
    auto& lib=library();float best=INFINITY;Blow b=blow;const V to=rag::flat(goal-at);const float aim=atan2f(to.x,to.z);
    for(int i=0;i<len(lib.hits);i++){
       auto& h=lib.hits[i];if(h.limb!=limb)continue;
       const int from=h.at-lead;if(from<0||lib.all[from].left!=lib.all[h.at].left+lead||lib.all[h.at].left<9)continue;
       float c=sq((body.hits[i].y-goal.y)/14)+sq(Vector3Length(missing(i,from,aim,goal))/22);
       for(int k=0;k<12;k++)c+=.5f*sq((lib.all[from].mark[k]-key().mark[k])*lib.scale[k]);
       for(int k=27;k<33;k++)c+=2*sq((lib.all[from].mark[k]-key().mark[k])*lib.scale[k]);
       if(c<best){best=c;b.hit=i;}
    }
    if(!isfinite(best))return false;
    b.limb=limb;b.left=b.whole=lead;b.goal=goal;blow=b;jump(lib.hits[b.hit].at-lead);rate=1;return true;
 }
 V ground(const Pose& p,int j,float yaw,float tilt) const{ // From a flat ankle to the same foot rolled over its heel or its ball.
    const V o=body.sole[j][tilt>0?1:0];return spin(yaw,o-rotateV(turn({1,0,0},tilt*RAD2DEG),o));
 }
 void step(V want,optional<float> facing){
    auto& lib=library();const float leg=body.leg;
    want+=push;push*=.86f;
    const float go=Vector3Length(rag::flat(want));const float toward=facing.value_or(go>5?atan2f(want.x,want.z):face);
    float gap=wrap(toward-face);if(abs(gap)>2.2f&&gap*turning<0)gap+=copysignf(2*PI,turning); // Half way round, keep turning the same way.
    const float most=(go>220&&!fight?5.f:6.5f)*DEG2RAD;const bool walks=!fight&&key().kind<2;
    // A runner who turns back brakes, comes round in a few upright steps, then runs again.
    if(facing||abs(gap)<1.1f)around=false;else if(abs(gap)>2.1f)around=true;
    brisk=around?min(go,150.f):go;
    // Nobody turns back at full speed.
    if(!facing)want*=clamp(1.25f-abs(gap)/2.1f,.3f,1.f);
    // Slower or tighter than the capture: shorter steps, and quicker ones to turn.
    const float ratio=Vector3Length(want)/max(1.f,key().pace*leg*30),busy=clamp((abs(gap)-.3f)/.9f,0.f,1.f);
    slow+=((walks?max(clamp(sqrtf(ratio),.85f,1.2f),1+.3f*busy):1)-slow)*.2f;
    stride+=((walks?clamp(ratio/slow,.2f,1.3f):1)-stride)*.2f;
    if(--wait<=0||key().left<9||(fight&&key().calm<5)||(key().kind==Idle&&go>5))if(!striking())search(want,toward,most);
    rate=striking()||fight||key().kind==Idle?1:slow;
    play+=rate;
    while(play>=1){play-=1;if(key().kind==Idle){now=now+1<lib.idle+120?now+1:lib.idle;play=0;}else if(key().left)now++;}
    Pose p=raw();
    for(int k=0;k<Size;k++){p[k]+=shift[k];fade(shift[k],pull[k],.13f);}
    for(int j=0;j<2;j++)reach[j]=at3(p,8+14*j);
    for(int k:{2,10,24})p[k]*=stride;
    if(walks){ // Short steps are low steps, on straighter legs.
       const float high=clamp(.3f+.7f*stride,.3f,1.f),hips=p[3]+max(0.f,.985f-p[3])*(1-high);
       for(int k:{9,23}){p[k]=(p[3]+p[k])*high-hips;p[k+12]*=high;}p[3]=hips;
       for(int k:{5,14,15,16,28,29,30}){calm[k]+=(lib.mean[key().kind][k]-calm[k])*.15f;p[k]=calm[k]+(p[k]-calm[k])*high;} // Arms swing with them.
    }
    // Turn over the planted foot, so that steering slides nothing, and no further than a hip allows: then a step comes first.
    float turned=clamp(gap*(striking()?.22f:.14f),-most,most);
    if(!fight){
       turned=turning+clamp(turned-turning,-.02f,.02f);
       for(auto& f:feet)if(f.on){const float r=wrap(face-f.yaw);turned=clamp(turned,min(0.f,(-Twist-r)*.3f),max(0.f,(Twist-r)*.3f));}
       ahead+=(clamp(gap*.6f,-Twist,Twist)-ahead)*.25f;
    }
    turning=turned;V hub=at;int planted=0;
    for(auto& f:feet)if(f.on){hub=planted++?(hub+f.spot)*.5f:f.spot;}
    const V before=at;at=hub+spin(turned,at-hub);face=wrap(face+turned);
    at+=spin(face,{p[0],0,p[2]})*(leg*rate);
    // Step in or back so that the blow lands, even if the other one moves.
    if(striking()&&blow.left>0)at+=Vector3ClampValue(missing(blow.hit,now,face,blow.goal)*(1.5f/(blow.left+1)),0,.05f*leg);
    if(fight&&!striking())at+=Vector3ClampValue(want-speed,0,150)*(.3f/30);
    // Arms are long enough: closer than this, thighs would cross.
    if(rival){
       const V d=rag::flat(at-*rival);const bool back=answer==Slip&&below&&alert<=9&&alert>-2; // A blow at the body is dodged by stepping back.
       at+=unit(d)*(back?.045f*leg:clamp((.88f*leg-Vector3Length(d))*.3f,0.f,.035f*leg));
    }
    speed+=((at-before)*30.f-speed)*.3f;at.y=0;
    const float tip=clamp(Vector3Length(speed)/330,0.f,1.f)*.16f;lean+=(clamp(.55f*Vector3Length(speed)*turned*30/981,-tip,tip)*(fight?0:1)-lean)*.18f;
    p[6]-=lean;
    fade(jolt,joltV,.3f);
    p[4]+=jolt.x;p[5]+=jolt.y;p[6]+=jolt.z;
    auto near=[](float& x,bool on,float pace){x=clamp(x+(on?pace:-pace),0.f,1.f);return sense::smooth(x);};
    const float ducking=near(duck,answer==Slip&&alert<=9&&alert>-3,.125f);near(cover,answer==Guard&&alert<=7&&alert>-4,.16f);
    if(cover>.16f)near(belly,below,.16f);else belly=below;
    for(int k=0;k<4;k++){const bool on=striking()&&blow.limb==k&&blow.left<=5&&blow.left>-1;if(on)held[k]=blow.goal;near(hold[k],on,.2f);}
    if(duck>.13f)near(retreat,below,.1f);else retreat=below;
    const float aside=ducking*(1-sense::smooth(retreat));p[6]+=aside*.6f*slipSide;p[5]+=aside*.25f*slipSide;p[4]+=aside*.22f+(ducking-aside)*.3f;p[3]-=aside*.11f+(ducking-aside)*.04f;
    shown=p;pose(p);
    if(striking()&&--blow.left<-6)blow={};
    if(alert<90&&--alert<-12)alert=99;
 }
 void pose(const Pose& p){
    const float leg=body.leg;const V hips=at+V{0,body.ankle+p[3]*leg,0}+spin(face,{lean*leg*.4f,0,0});
    V goal[2];float tilt[2],yaw[2];const bool planted[]={key().down[0],key().down[1]};
    for(int j=0;j<2;j++){
       auto& f=feet[j];auto& other=feet[1-j];
       const V joint=rag::flat(at)+spin(face+p[7],rag::flat(body.socket[j]));
       // In a turn the foot in the air goes where the body will face.
       V free=rag::flat(at)+spin(ahead,joint-rag::flat(at)+spin(face,at3(p,8+14*j))*leg);free.y=body.ankle+(p[3]+p[9+14*j])*leg;
       if(!fight&&other.on){const V out=spin(face,{j?-1.f:1.f,0,0});free+=out*max(0.f,.085f*leg-Vector3DotProduct(free-other.spot,out));} // It passes beside the other one, not across it.
       tilt[j]=p[21+14*j];const float heading=face+ahead+p[36+j];
       if(rival&&free.y<body.ankle+.3f*leg)for(auto& o:toes){const V d=rag::flat(free+spin(heading,{0,0,.07f*leg})-o);const float near=.21f*leg-Vector3Length(d);if(near>0)free+=unit(d)*near;} // Beside the foot of the other, not on it.
       const bool kick=striking()&&blow.limb==2+j&&blow.left<=blow.whole-3&&blow.left>-7;
       auto locked=[&]{return f.spot+V{0,body.ankle,0}+ground(p,j,f.yaw,tilt[j]);};
       const V top=hips+spin(face+p[7],body.socket[j]);auto over=[&](V a){const V d=rag::flat(a-top);const float r=.996f*leg;return top.y-a.y-sqrtf(max(0.f,r*r-Vector3LengthSqr(d)));};
       if(f.on&&planted[j]){tilt[j]=max(tilt[j],f.rise-.12f);if(Vector3DotProduct(f.spot-rag::flat(top),spin(f.yaw,{0,0,1}))<0)while(tilt[j]<.95f&&over(locked())>0)tilt[j]+=.04f;}
       f.rise=f.on?tilt[j]:0;
       if(f.lift>0)f.lift--;
       if(f.on){
          const bool far=Vector3Distance(f.spot,rag::flat(free-ground(p,j,heading,tilt[j])))>(fight?.16f:.2f)*leg||abs(wrap(heading-f.yaw))>.6f;
          const bool tight=over(locked())>.05f*leg;
          f.loose=planted[j]?0:f.loose+1; // A capture that lets go for one frame changes nothing.
          if(f.loose>1||kick||tight||(far&&other.on&&!other.lift)){
             f.off=f.off+locked()-free;f.turn=wrap(f.yaw+f.turn-heading);f.on=false;
             if(planted[j]&&!kick)f.lift=other.on?8:5; // Out of place: a small step rather than a slide.
          }
       }else if(planted[j]&&!kick&&!f.lift&&Vector3Length(rag::flat(f.off))<.12f*leg&&free.y+f.off.y+ground(p,j,heading,tilt[j]).y<body.ankle+.09f*leg){
          const V seen=free+f.off;f.yaw=heading+f.turn;f.turn=f.turning=0;
          f.spot=rag::flat(seen-ground(p,j,f.yaw,tilt[j]));f.on=true;f.loose=0;f.off=seen-locked();f.off.x=f.off.z=0;f.drift={};
       }
       fade(f.off,f.drift,f.on?.05f:.09f);fade(f.turn,f.turning,.1f);
       yaw[j]=(f.on?f.yaw:heading)+f.turn;goal[j]=(f.on?locked():free)+f.off;
       if(f.lift)goal[j].y+=.07f*leg*sinf(PI*(f.lift+.5f)/9.f);
       const Q roll=turn({1,0,0},tilt[j]*RAD2DEG);const float low=min(rotateV(roll,body.sole[j][0]).y,rotateV(roll,body.sole[j][1]).y-body.knuckle);
       // A foot that travels leaves the ground.
       const V moved=rag::flat(goal[j]-f.shown);f.shown=goal[j];
       f.clear=f.on?0:max(f.clear*.55f,min(.034f*leg,1.5f*Vector3Length(moved)));
       goal[j].y=max(goal[j].y,f.clear-low);
       if(hold[2+j]>0){const float w=sense::smooth(hold[2+j]);goal[j]=Vector3Lerp(goal[j],held[2+j],w);tilt[j]+=(-1.3f-tilt[j])*w;} // Sole first.
    }
    // Hips go down when a planted leg is too short.
    float need=0;
    for(int j=0;j<2;j++)if(feet[j].on){const V joint=hips+spin(face+p[7],body.socket[j]),d=goal[j]-joint;const float r=.996f*leg;need=max(need,joint.y-goal[j].y-sqrtf(max(0.f,r*r-d.x*d.x-d.z*d.z)));}
    drop=max(need,drop*.8f);
    V eyes=look;
    if(foe){const V d=*foe-(hips+V{0,.62f*leg,0});eyes=V{-.6f*atan2f(d.y,max(20.f,hypotf(d.x,d.z))),clamp(wrap(atan2f(d.x,d.z)-face),-.9f,.9f),0};}
    stand(body,p,hips-V{0,drop,0},face,eyes+jolt*.9f);
    for(int j=0;j<2;j++){
       const int f=body.tip[2+j],t=body.toe[j];const Q flat=yawQ(yaw[j]);
       // The knee keeps the side of the leg it was captured on, wherever the foot goes.
       const float out=face+.4f*wrap(yaw[j]-face-p[36+j]);const V knee=rotateV(alignV(reach[j],spin(-out,goal[j]-worldPos(chain(f)[0]))),at3(p,11+14*j)+V{j?-.02f:.02f,0,.12f});
       solve(f,goal[j],fight?spin(yaw[j],{j?-.08f:.08f,.1f,1}):spin(out,knee),mul(mul(flat,turn({1,0,0},tilt[j]*RAD2DEG)),restQ(f)),true);
       // Toes stay flat under a rising heel, and follow the foot as far as the ground allows.
       const float size=hypotf(body.point,body.knuckle),room=(worldPos(t).y-.022f*leg)/size;
       const float bend=min(tilt[j],room<1?max(0.f,atan2f(body.point,body.knuckle)-acosf(max(room,0.f))):9.f);
       setWorld(t,mul(mul(flat,turn({1,0,0},bend*RAD2DEG)),restQ(t)));forward();
    }
    const V face3=spin(face,{0,0,1}),side=spin(face,{1,0,0});head=worldPos(body.neck.back());
    for(int j=0;j<2;j++){const float cover=sense::smooth(this->cover);
       V to=handOf(body,p,j,face);Pose q=p;
       if(cover>0){to=Vector3Lerp(to,Vector3Lerp(head+face3*(.17f*leg)+side*((j?-.085f:.085f)*leg)+V{0,.01f*leg,0},worldPos(body.spine[body.spine.size()/2])+face3*(.27f*leg)+side*((j?-.05f:.05f)*leg),sense::smooth(belly)),cover);const V down=spin(-face,side*(j?-.25f:.25f)+V{0,-1,0}+face3*.2f);for(int k=0;k<3;k++)q[17+14*j+k]=p[17+14*j+k]*(1-cover)+(&down.x)[k]*cover;}
       if(hold[j]>0)to=Vector3Lerp(to,held[j],sense::smooth(hold[j]));
       putHand(body,q,j,face,to);
    }
    chest=worldPos(body.spine[body.spine.size()/2]);gloves=(worldPos(body.tip[0])+worldPos(body.tip[1]))*.5f;
 }
};
struct Landed{int frame,by,on,limb;bool low;Answer answer;float gap;};
struct Session{
 int start,t;vector<Mover> all;vector<string> layer;vector<Landed> landed;
 // Every character keeps the place it has at the first frame.
 Session(int from,const set<int>& actors,bool fight):start(from),t(from){
    layer.resize(cast.size());last=max(last,from+1);
    vector<optional<Mover>> made(cast.size());
    everyone([&](int i){
       if(!actors.count(i))return;
       Body b;measure(b);Mover m{b};update(from);
       m.at=rag::flat(worldPos(b.hip));const V ahead=rotateV(mul(bones[b.hip].orientation,invQ(restQ(b.hip))),{0,0,1});m.face=atan2f(ahead.x,ahead.z);
       m.fight=fight;m.now=library().idle;
       // Start from the present pose: what differs from rest fades like any other change.
       const Pose rest=m.raw();
       for(int j=0;j<2;j++){
          const V h=spin(-m.face,worldPos(b.tip[j])-worldPos(chain(b.tip[j])[0]))*(1/b.arm),f=spin(-m.face,worldPos(b.tip[2+j])-worldPos(chain(b.tip[2+j])[0]))*(1/b.leg);
          for(int k=0;k<3;k++){m.shift[14+14*j+k]=(&h.x)[k]-rest[14+14*j+k];m.shift[8+14*j+k]=(&f.x)[k]-rest[8+14*j+k];}
       }
       m.shift[3]=(worldPos(b.hip).y-b.ankle)/b.leg-rest[3];
       layer[i]=freeName(fight?"Combat":"Direct",layers);putLayer({layer[i],from?from+1:0,from+1,0,0,true,true}); // The frame it starts from stays as it was.
       if(fight&&boneIndex().count("index_01_l"))for(auto side:{"l","r"})setHand("fist",side,from+1,0);
       made[i]=move(m);
    });
    for(auto& m:made)all.push_back(m?move(*m):Mover{all.empty()?Body():all[0].body});
    used=actors;
 }
 set<int> used;
 V seen(int from,int to,V p) const{return across(cast[from],cast[to],p);}
 // Where a blow must arrive for the knuckles or the sole to touch, in the space of the one who strikes.
 V target(int by,int on,int limb,bool low,Answer answer){
    auto& a=all[by];auto& b=all[on];const float leg=b.body.leg;const V fore=spin(b.face,{0,0,1});
    V p=answer==Guard?b.gloves+fore*(.06f*leg):low?b.chest+fore*(.15f*leg):b.head+V{0,.08f*leg,0}+fore*(.1f*leg);
    p=seen(on,by,p);const V d=unit(rag::flat(p-a.at));return p-d*((limb<2?.11f:.09f)*leg);
 }
 // Room left between a limb and the body of the other, below zero inside it.
 float room(int by,int on,int limb,bool trunk=false) const{
    const string side=limb%2?"_r":"_l",ends[]={(limb<2?"hand":"foot")+side,(limb<2?"lowerarm":"calf")+side};float d=INFINITY;
    for(auto& p:all[by].flesh)if(p.name==ends[0]||p.name==ends[1])for(auto q:all[on].flesh)if(!trunk||q.name=="head"||q.name=="torso"){q.a=seen(on,by,q.a);q.b=seen(on,by,q.b);d=min(d,gap(p,q));}
    return d;
 }
 // A blow stops where it arrives instead of going through.
 void stop(int by,int on){
    auto& a=all[by];const V back=unit(rag::flat(a.at-seen(on,by,all[on].at)));
    for(int k=0;k<4;k++)if(k<2||a.hold[k]>0)for(int n=0;n<6;n++){
       const float d=room(by,on,k,a.hold[k]<=0)+(k<2?2.f:1.f);if(d>0)break; // A fist is a little shorter than the open hand.
       const int tip=a.body.tip[k];auto [top,mid,end]=chain(tip);const V way=worldPos(mid)-(worldPos(top)+worldPos(end))*.5f;
       solve(tip,worldPos(tip)-back*d,way,bones[tip].orientation);a.flesh=volumes(a.body.names);
    }
 }
 bool strike(int by,int on,int limb,bool low,Answer answer,int lead){
    auto& a=all[by];auto& b=all[on];if((a.striking()&&a.blow.left>0)||(a.alert<4&&a.alert>-4))return false;
    if(!a.strike(limb,target(by,on,limb,low,Take),lead))return false;
    a.blow.low=low;a.blow.answer=answer;b.alert=lead;b.answer=answer;b.below=low;if(b.duck<=0)b.slipSide=limb%2?1.f:-1.f;return true;
 }
 // want: speed in cm/s in each character's own space; facing: where to look, if not ahead.
 void tick(const vector<V>& want,const vector<optional<float>>& facing,const vector<int>& foe){
    t++;if(t>3600)fail("3600 images au maximum");last=max(last,t);
    vector<int> order(used.begin(),used.end());
    // The one who is struck moves first: the fist then finds where the face really is.
    stable_sort(order.begin(),order.end(),[&](int a,int b){return all[a].striking()<all[b].striking();});
    const int home=who;struct Back{int home;~Back(){if(who!=home)selectActor(home);}} back{home};
    for(int i:order){
       auto& m=all[i];if(who!=i)selectActor(i);
       active=findLayer(layer[i]);layers[active].end=t;layers[active].on=false;update(t);layers[active].on=true;
       m.rival={};if(foe[i]>=0){
          auto& o=all[foe[i]];m.rival=seen(foe[i],i,o.at);for(int j=0;j<2;j++)m.toes[j]=seen(foe[i],i,o.feet[j].shown+spin(o.face,{0,0,.07f*o.body.leg}));m.foe=seen(foe[i],i,o.head+V{0,.08f*o.body.leg,0});
          if(m.striking()&&m.blow.left>=1&&m.blow.answer!=Slip)m.blow.goal=target(i,foe[i],m.blow.limb,m.blow.low,m.blow.left<=8?m.blow.answer:Take);
       }else m.foe={};
       const bool lands=m.striking()&&m.blow.left==1;
       m.step(want[i],facing[i]);
       if(m.fight){m.flesh=volumes(m.body.names);if(foe[i]>=0&&!all[foe[i]].flesh.empty())stop(i,foe[i]);}
       for(int b:m.body.driven)poseKey(bones[b],t,shownPose(b,baseSample(bones[b],t)));
       if(lands&&foe[i]>=0)land(i,foe[i]);
    }
 }
 void land(int by,int on){
    auto& a=all[by];auto& b=all[on];const Blow k=a.blow;
    landed.push_back({t,by,on,k.limb,k.low,k.answer,room(by,on,k.limb)});
    if(k.answer==Slip)return;
    const V from=spin(-b.face,rotateV(turn(Up,cast[by].yaw-cast[on].yaw),spin(a.face,{0,0,1}))); // The way it pushes, seen by the one struck.
    const float f=(k.answer==Guard?.3f:1.f)*(k.limb>1?1.25f:1.f),side=k.limb%2?1.f:-1.f;
    b.joltV+=k.low?V{5.f*f,1.2f*side*f,0}:V{(from.z)*4.6f*f,2.6f*side*f,-from.x*3.5f*f};
    b.push+=spin(b.face,from)*((k.limb>1?190.f:85.f)*f);
 }
};
// Face to face at striking distance.
V stance(const Session& s,int me,int foe,float range,float circle){
 const V d=rag::flat(s.seen(foe,me,s.all[foe].at)-s.all[me].at),way=unit(d);const float gap=Vector3Length(d)-range;
 return way*(abs(gap)<5?0.f:clamp(gap*2.6f,-120.f,150.f))+V{way.z,0,-way.x}*circle;
}
float bearing(const Session& s,int me,int foe){const V d=s.seen(foe,me,s.all[foe].at)-s.all[me].at;return atan2f(d.x,d.z);}
float rangeOf(const Mover& m,bool foot){return m.body.range[foot]+(foot?.2f:.28f)*m.body.leg;}
const array<string,4> limbs={"hand_l","hand_r","foot_l","foot_r"};
const array<string,3> answers={"hit","block","dodge"};
// The same thing from a script: where each character goes, who strikes whom and when.
J play(const J& req){
 const int from=req.value("start",0);validTime(from);
 const int end=req.contains("end")&&!req["end"].is_null()?req["end"].get<int>():last;if(end<=from||end>3600)fail("Choose an end after the start, 3600 at most");
 struct Move{int at,who;float speed,way;bool aims;V to;optional<float> face;};struct Plan{int at,by,on,limb;bool low;int answer;bool done=false;};
 vector<Move> moves;vector<Plan> plans;set<int> used;bool fight=req.value("fight",false);
 auto actor=[&](const J& j){return j.contains("actor")&&!j["actor"].get<string>().empty()?findActor(j["actor"]):who;};
 auto when=[&](const J& j){const int t=j.value("frame",from);if(t<from||t>end)fail("Frame "+to_string(t)+" is outside the scene");return t;};
 for(auto& j:req.value("moves",J::array())){
    Move m{when(j),actor(j),j.value("speed_cm_s",140.f),j.value("direction_deg",0.f)*DEG2RAD,j.contains("to")&&!j["to"].is_null(),{},{}};
    if(!isfinite(m.speed)||m.speed<0||m.speed>520||!isfinite(m.way))fail("Speeds go from 0 to 520 cm/s");
    if(m.aims){array<float,2> p=j["to"];if(!isfinite(p[0])||!isfinite(p[1])||max(abs(p[0]),abs(p[1]))>1e4)fail("Invalid destination");m.to={p[0],0,p[1]};}
    if(j.contains("facing_deg")&&!j["facing_deg"].is_null())m.face=j["facing_deg"].get<float>()*DEG2RAD;
    moves.push_back(m);used.insert(m.who);
 }
 if(!req.value("blows",J::array()).empty())fight=true;
 if(fight&&cast.size()<2)fail("A fight needs two characters");
 auto nearest=[&](int i){int best=-1;float gap=INFINITY;for(int k=0;k<len(cast);k++)if(k!=i){const float d=hypotf(cast[k].x-cast[i].x,cast[k].z-cast[i].z);if(d<gap){gap=d;best=k;}}return best;};
 for(auto& j:req.value("blows",J::array())){
    const int by=actor(j);const string limb=j.value("limb","hand_r"),answer=j.value("answer","hit"),at=j.value("at","head");
    const int l=int(find(limbs.begin(),limbs.end(),limb)-limbs.begin()),a=int(find(answers.begin(),answers.end(),answer)-answers.begin());
    if(l>3||a>2||(at!="head"&&at!="body"))fail("Unknown limb, target or answer");
    plans.push_back({when(j),by,nearest(by),l,at=="body",a});used.insert({by,plans.back().on});
 }
 if(fight&&used.empty())used={who,nearest(who)};
 if(used.empty())fail("Give at least one move or blow");
 for(auto& p:plans)if(p.at<from+12)fail("The first blow needs 12 frames to start");
 stable_sort(moves.begin(),moves.end(),[](auto& a,auto& b){return a.at<b.at;});stable_sort(plans.begin(),plans.end(),[](auto& a,auto& b){return a.at<b.at;});
 last=max(last,end);
 Session s(from,used,fight);const int n=len(cast);vector<int> foe(n,-1);if(fight)for(int i:used)foe[i]=nearest(i);
 for(int i:used)if(foe[i]>=0&&!used.count(foe[i]))foe[i]=-1;
 J missed=J::array();
 while(s.t<end){
    vector<V> want(n);vector<optional<float>> facing(n);
    for(int i:used){
       const Move* m=nullptr;for(auto& k:moves)if(k.who==i&&k.at<=s.t+1)m=&k;
       if(m){
          V way=spin(m->way,{0,0,1});float speed=m->speed;
          if(m->aims){const V d=rag::flat(m->to-across(cast[i],Actor{},s.all[i].at));const float gap=Vector3Length(d);way=unit(d);speed=gap<14?0:min(speed,35+2.1f*gap);}
          want[i]=rotateV(turn(Up,-cast[i].yaw),way*speed);if(m->face)facing[i]=*m->face-cast[i].yaw*DEG2RAD;
       }
       if(foe[i]>=0){
          bool foot=false,soon=false;for(auto& p:plans)if(p.at>s.t&&(p.by==i||p.on==i)&&!soon){soon=true;foot=p.limb>1&&p.at<s.t+50;}
          if(!m||m->speed==0)want[i]=stance(s,i,foe[i],rangeOf(s.all[i],foot),((s.t/90)%2?6.f:-6.f));
          facing[i]=bearing(s,i,foe[i]);
       }
    }
    for(auto& p:plans)if(!p.done&&p.at-s.t<=(p.limb>1?16:13)){
       if(p.at-s.t<6){p.done=true;missed.push_back(p.at);continue;}
       const int home=who;if(who!=p.by)selectActor(p.by);
       p.done=s.strike(p.by,p.on,p.limb,p.low,Answer(p.answer),p.at-s.t);
       if(who!=home)selectActor(home);
    }
    s.tick(want,facing,foe);
 }
 J out={{"start",from},{"end",end},{"blows",J::array()},{"actors",J::object()}};if(!missed.empty())out["not_thrown"]=missed;
 for(auto& l:s.landed)out["blows"].push_back({{"frame",l.frame},{"by",cast[l.by].name},{"on",cast[l.on].name},{"limb",limbs[l.limb]},{"at",l.low?"body":"head"},{"answer",answers[l.answer]},{"gap_cm",sense::neat(l.gap)}});
 everyone([&](int i){
    if(!used.count(i))return;
    if(end>from+8){const int was=active;for(active=0;active<len(layers)&&layers[active].name!=s.layer[i];)active++;
     if(active<len(layers))for(int k:{0,1})if(const auto at=boneIndex();at.count(k?"index_01_r":"index_01_l")&&(fight||!animated(bones[at.at(k?"index_01_r":"index_01_l")])))hand::live(k,from+1,end,{{from+1,fight?"fist":"relaxed"}});active=was;}
    const J m=sense::scan({{"start",from},{"end",end},{"focus","pelvis"}});auto& w=s.all[i];
    out["actors"][cast[i].name]={{"layer",s.layer[i]},{"transitions",w.cuts},{"path_cm",m["path_cm"]},{"max_slide_cm",m["max_slide_cm"]},{"slide_total_cm",m["slide_total_cm"]},{"floor_depth_cm",m["floor_depth_cm"]},{"jolt_cm",m["jolt_cm"]},{"air_frames",m["air_frames"]},{"final_cm",sense::point(across(cast[i],Actor{},w.at))}};
 });
 update(frame);return out;
}
// Played from the keyboard, recorded as it goes. The other fighter answers by itself.
struct Live{
 Session s;bool fight;double clock=0;int next=60;unsigned seed=7;
 float draw(){seed=seed*1664525u+1013904223u;return float(seed>>8)/float(1<<24);}
 int foe() const{
    if(!fight)return -1;int best=-1;float gap=INFINITY;
    for(int k=0;k<len(cast);k++)if(k!=who){const float d=Vector3Length(rag::flat(s.seen(k,who,s.all[k].at)-s.all[who].at));if(d<gap){gap=d;best=k;}}
    return best;
 }
 void tick(){
    const int n=len(cast),me=who,other=foe();vector<V> want(n);vector<optional<float>> facing(n);vector<int> against(n,-1);
    auto held=[](int a,int b){return IsKeyDown(a)||IsKeyDown(b);};
    const V ahead{-sinf(yaw),0,-cosf(yaw)},right{cosf(yaw),0,-sinf(yaw)}; // As seen by the camera.
    V go=ahead*float(held(KEY_W,KEY_UP)-held(KEY_S,KEY_DOWN))+right*float(held(KEY_D,KEY_RIGHT)-held(KEY_A,KEY_LEFT));
    const bool moving=Vector3Length(go)>0;
    if(moving)want[me]=unit(go)*(other>=0?(fine()?190.f:120.f):fine()?340.f:145.f);
    if(other>=0){
       auto &a=s.all[me],&b=s.all[other];against[me]=other;against[other]=me;
       if(!moving)want[me]=stance(s,me,other,rangeOf(a,false),0);
       want[other]=stance(s,other,me,rangeOf(b,false),(s.t/90)%2?8.f:-8.f);
       facing[me]=bearing(s,me,other);facing[other]=bearing(s,other,me);
       const float gap=Vector3Length(rag::flat(s.seen(other,me,b.at)-a.at)),reach=rangeOf(a,false)*1.45f;
       for(int k=0;k<3;k++)if(IsKeyDown(array<int,3>{KEY_J,KEY_K,KEY_L}[k])&&gap<reach){
          const float luck=draw();
          s.strike(me,other,k==2?3:k,k==2||fine(),luck<.5f?Take:luck<.8f||k==2?Guard:Slip,k==2?14:10);
       }
       // The key held when the blow comes decides how it is met.
       if(b.striking()&&b.blow.left>4)a.answer=b.blow.answer=IsKeyDown(KEY_U)?Guard:IsKeyDown(KEY_I)?Slip:Take;
       if(s.t>=next&&gap<reach&&!a.striking()){next=s.t+35+int(70*draw());const float luck=draw();const int limb=luck<.45f?0:luck<.85f?1:3;s.strike(other,me,limb,limb==3||draw()<.25f,Take,limb==3?16:14);}
    }
    s.tick(want,facing,against);
 }
};
unique_ptr<Live> live;
void stop(){
 if(!live)return;
 const int from=live->s.start,to=live->s.t;live.reset();focus=0;frame=from;playing=to>from+1;
 say(english?"Recorded   /   "+to_string(to-from)+" frames, Ctrl Z removes them":"Enregistré   /   "+to_string(to-from)+" images, Ctrl Z pour les effacer");
}
// Goes on from the end of the animation, or replaces a scene that has none.
void start(){
 const bool fight=cast.size()>1;set<int> used;for(int i=0;i<len(cast);i++)if(!fight||i<2||i==who)used.insert(i);
 if(!fight)used={who};
 State before=state();
 try{const int from=sceneEnd()>1?last:0;looping=false;if(!from)last=1;live=make_unique<Live>(Live{Session(from,used,fight),fight});}
 catch(...){live.reset();recall(move(before));throw;}
 remember(move(before));frame=live->s.t;
}
// Once per drawn frame. Returns the time to show, between the last two recorded poses.
double play(){
 focus=-1;focusDrawn=true; // Letters move the character meanwhile, they are no shortcuts.
 live->clock=min(live->clock+GetFrameTime()*30,4.);
 while(live->clock>=1){live->clock-=1;live->tick();}
 frame=live->s.t;return max(double(live->s.start),live->s.t-1+live->clock);
}
void help(int left,int bottom){
 const bool two=live->fight;const char* rows[]={two?(english?"Arrows     Move, Shift faster":"Flèches     Bouger, Maj plus vite"):(english?"Arrows     Walk, Shift runs":"Flèches     Marcher, Maj pour courir"),
    english?"J  K  L     Left, right, kick":"J  K  L     Gauche, droite, pied",english?"U  I     Block, dodge":"U  I     Parer, esquiver",english?"F9     Stop":"F9     Arrêter"};
 const int n=two?4:2,y=bottom-34-24*n;box(left+14,y,276,24*n+12,0x101923,8);
 for(int i=0,k=0;i<4;i++)if(two||i==0||i==3)label(rows[i],left+26,y+7+24*k++,i==3?mint:white,15);
}
}
