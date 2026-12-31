#include "motiondata.hpp"
// Observations use the solved rig, in the same character-local coordinates
// as sample_motion and IK. They never render or advance fabric history.
namespace sense {
double neat(float x){return round(double(x)*1000)/1000;}
J point(V p){return {neat(p.x),neat(p.y),neat(p.z)};}
float angle(V a,V b,V c){
 return acosf(clamp(Vector3DotProduct(unit(b-a),unit(c-b)),-1.f,1.f))*RAD2DEG;
}
struct Sole{
 int ankle,toe;
 array<V,3> offset;
 explicit Sole(int i):ankle(i),toe(firstChild(i)){
    if(toe<0)fail("Foot needs a toe joint for support analysis");
    int n=0;
    for(string pivot:{"heel","ball","toe"}){
       int b=n?toe:ankle;
       offset[n++]=rotateV(invQ(bones[b].orientation),worldPos(ankle)+footPoint(ankle,pivot)-worldPos(b));
    }
 }
 array<V,3> read() const{
    auto a=offset;
    for(int k=0;k<3;k++){
       int i=k?toe:ankle;
       a[k]=worldPos(i)+rotateV(bones[i].orientation,a[k]);
    }
    return a;
 }
};
struct RestorePose{~RestorePose(){update(frame);}};
J cursor(){
 return {{"revision",revision},{"actor",cast[who].name},{"cursor",frame},{"playing",playing},{"last",last},{"layer",active<0?"":layers[active].name}};
}
J scan(const J& req){
 const int a=req.value("start",0),b=req.contains("end")&&!req["end"].is_null()?req["end"].get<int>():last;
 validTime(a);validTime(b);if(b<a)fail("Invalid observation interval");
 const string focus=req.value("focus","hand_r");
 auto at=boneIndex();if(!at.count("pelvis")||!at.count("foot_l"))at=sourceMap();
 auto id=[&](string k){if(!at.count(k))fail("Missing joint: "+k);return at.at(k);};
 const int h=id(focus),hip=id("pelvis"),now=clamp(frame,a,b);
 RestorePose reset;update(0,true);
 int ankle[]={id("foot_l"),id("foot_r")},knee[]={id("calf_l"),id("calf_r")},thigh[]={id("thigh_l"),id("thigh_r")};
 Sole soles[]={Sole(ankle[0]),Sole(ankle[1])};
 float leg=Vector3Distance(worldPos(thigh[0]),worldPos(knee[0]))+Vector3Distance(worldPos(knee[0]),worldPos(ankle[0]));
 if(leg<1e-4f)fail("Degenerate leg");
 float scale=leg/87.f,contact=1.5f*scale;
 V goal{};bool target=req.contains("target")&&!req["target"].is_null();if(target)goal=readVec(req.at("target"));
 array<float,2> belt=req.value("ground_velocity",array<float,2>{0,0});V ground={belt[0],0,belt[1]};
 J out=cursor(),phases=J::array();out["range"]={a,b};out["focus"]=focus;
 float minY=INFINITY,maxY=-INFINITY,sink=0,drift=0,largest=0,travel=0,peak=0,closest=INFINITY,jerk=0;
 float totalSlide=0;
 int low=a,high=a,fast=a,near=a,worst=a,shock=a,drop=a,side=0,flying=0,changes=0;
 V prev{},velocity{},accel{},p{};array<V,3> previous[2];float sliding[2]{};
 vector<float> angles[2];string support;
 for(int t=a;t<=b;t++){
    update(t);p=worldPos(h);V v=t>a?p-prev:V{},dv=v-velocity;
    if(t>a){float d=Vector3Length(v);travel+=d;if(d>peak){peak=d;fast=t;}}
    if(t>a+2){float j=Vector3Length(dv-accel);if(j>jerk){jerk=j;shock=t-1;}}
    if(target&&Vector3Distance(p,goal)<closest){near=t;closest=Vector3Distance(p,goal);}
    const float y=worldPos(hip).y;
    if(y<minY){minY=y;low=t;}if(y>maxY){maxY=y;high=t;}
    int mask=0;array<int,2> touching{};
    for(int k=0;k<2;k++){
       auto feet=soles[k].read();float slide=INFINITY;
       for(int j=0;j<3;j++){
          V x=feet[j];
          if(-x.y>sink){sink=-x.y;drop=t;}
          if(x.y>contact)continue;
          mask|=1<<k;
          touching[k]|=1<<j;
          if(t>a&&previous[k][j].y<=contact)slide=min(slide,Vector3Length(rag::flat(x-previous[k][j]-ground)));
       }
       previous[k]=feet;
       if(isfinite(slide)&&slide>.08f*scale&&y>leg*.62f){sliding[k]+=slide;totalSlide+=slide;}
       else sliding[k]=0;
       if(sliding[k]>drift){drift=sliding[k];worst=t;side=k;}
       angles[k].push_back(angle(worldPos(thigh[k]),worldPos(knee[k]),worldPos(ankle[k])));
    }
    const string state=y<leg*.55f?"low":mask==3?"both":mask==1?"left":mask==2?"right":"air";
    if(state=="air")flying++;
    if(state!=support){support=state;changes++;if(phases.size()<16)phases.push_back({t,state});}
    if(t==now){
       J here={{"frame",t},{"position_cm",point(p)},{"pelvis_cm",point(worldPos(hip))},{"support",state},
               {"knee_deg",{neat(angles[0].back()),neat(angles[1].back())}}};
       if(t>a)here["velocity_cm_s"]=point(v*30);
       for(int k=0;k<2;k++){
          auto& sites=here[k?"right_contact":"left_contact"]=J::array();
          for(int j=0;j<3;j++)if(touching[k]&(1<<j))sites.push_back(array<const char*,3>{"heel","ball","toe"}[j]);
       }
       if(armEnd(h)){
          auto [root,mid,tip]=chain(h);V s=worldPos(root),e=worldPos(mid);
          float radius=Vector3Distance(s,e)+Vector3Distance(e,p);
          here["elbow_deg"]=neat(angle(s,e,p));here["extension_pct"]=neat(100*Vector3Distance(p,s)/max(.001f,radius));
          if(target)here["extra_reach_cm"]=neat(max(0.f,Vector3Distance(goal,s)-radius));
       }
       if(target)here["to_target_cm"]=point(goal-p);
       out["pose"]=here;
    }
    prev=p;velocity=v;accel=dv;
 }
 out["support_changes"]=phases;if(changes>16)out["omitted_changes"]=changes-16;
 out["air_frames"]=flying;
 out["path_cm"]=neat(travel);out["peak_cm_s"]=neat(peak*30);out["peak_frame"]=fast;
 out["jolt_cm"]=neat(jerk);out["jolt_frame"]=shock;
 out["pelvis_range_cm"]={neat(minY),neat(maxY)};
 out["max_slide_cm"]=neat(drift);out["floor_depth_cm"]=neat(sink);
 out["slide_total_cm"]=neat(totalSlide);
 if(drift>2*scale)out["slide_at"]={{"foot",side?"foot_r":"foot_l"},{"end",worst}};
 if(sink>contact)out["floor_frame"]=drop;
 if(target){out["closest_cm"]=neat(closest);out["closest_frame"]=near;out["end_error_cm"]=neat(Vector3Distance(p,goal));}
 // Use alternating knee maxima rather than root speed. This also handles
 // treadmill cycles and avoids calling a simultaneous jump a fast stride.
 vector<pair<int,int>> peaks;
 for(int k=0;k<2;k++)for(int i=2;i<len(angles[k])-2;i++){
    auto& x=angles[k];if(x[i]>45&&x[i]>x[i-1]&&x[i]>=x[i+1]&&x[i]>=x[i-2]&&x[i]>x[i+2])peaks.emplace_back(i,k);
 }
 sort(peaks.begin(),peaks.end());vector<float> periods;
 for(int i=2;i<len(peaks);i++){
    auto [f,k]=peaks[i];auto [g,l]=peaks[i-1];auto [r,j]=peaks[i-2];
    if(k==j&&k!=l&&min(f-g,g-r)>=5&&max(f-g,g-r)<=30){
       periods.push_back(float(f-r));largest=max(largest,angles[k][f]);
    }
 }
 if(!periods.empty()&&minY>.62f*leg){
    sort(periods.begin(),periods.end());float cadence=3600.f/periods[periods.size()/2];
    auto best=motiondata::walking;float loss=INFINITY;
    for(auto c:{motiondata::walking,motiondata::brisk,motiondata::jogging}){
       float d=hypotf((cadence-c.cadence)/25,(largest-c.peak)/25);if(d<loss){loss=d;best=c;}
    }
    out["cycle"]={{"steps_min",neat(cadence)},{"knee_peak_deg",neat(largest)},{"periods",periods.size()},
                  {"nearest_cmu",best.trial},{"reference_steps_min",best.cadence},{"reference_knee_deg",best.peak}};
 }else if(flying>=2&&(maxY-minY)/leg>.35f&&minY>leg*.6f)
    out["vertical"]={{"excursion_legs",neat((maxY-minY)/leg)},{"cmu_02_04",motiondata::jumpExcursion}};
 vector<int> review;
 auto add=[&](int t){if(find(review.begin(),review.end(),t)==review.end()&&review.size()<6)review.push_back(t);};
 add(a);if(target)add(near);if(drift>2*scale)add(worst);if(sink>contact)add(drop);
 if(req.value("diagnose",false)){
    auto audit=checkMotion(a,b,ground);auto& flags=audit["problems"];
    out["reported"]=flags.size();out["issues"]=J::array();
    for(auto& f:flags){if(out["issues"].size()>=3)break;out["issues"].push_back(f);add(f.at("worst_frame"));}
    if(!audit["nearest"].empty())out["nearest_pair"]=audit["nearest"].front();
 }
 add(fast);if(jerk>8*scale)add(shock);add(b);add(low);add(high);
 if(review.size()==1&&b>a)add(b);
 sort(review.begin(),review.end());out["review_frames"]=review;
 return out;
}
}
