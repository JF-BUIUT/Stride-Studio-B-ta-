// SMM1. Centimetres in the solver, limb lengths in the captured features.
namespace matching {
using Row=array<float,36>;
struct Clip{string id;int kind;vector<Row> poses;};
const vector<string> kinds={"walk","run","boxing","kick"};
const vector<Clip>& database(){
 static const auto data=[]{
    ifstream f("motions.bin",ios::binary);
    auto read=[&](void* p,size_t n){if(!f.read((char*)p,n))fail("Missing or incomplete motions.bin beside Stride.exe");};
    char magic[4];uint32_t count,total=0;read(magic,4);read(&count,4);
    if(string(magic,4)!="SMM1"||!count||count>5000)fail("Invalid motion database");
    vector<Clip> result;
    while(count--){
       char id[5];unsigned char kind;uint32_t n;read(id,5);read(&kind,1);read(&n,4);
       if(kind>=4||n<16||n>50000||(total+=n)>1000000)fail("Invalid motion clip");
       Clip c{string(id,5),kind,vector<Row>(n)};read(c.poses.data(),n*sizeof(Row));
       for(auto& row:c.poses)for(float x:row)if(!isfinite(x)||abs(x)>1000)fail("Invalid motion feature");
       result.push_back(move(c));
    }
    return result;
 }();
 return data;
}
J library(bool details){
 J result={{"fps",30},{"clips",database().size()},{"source","CMU Graphics Lab"}};
 int n=0;set<string> subjects;
 for(int k=0;k<4;k++){
    int count=0;
    for(auto& c:database())if(c.kind==k){
       count++;n+=len(c.poses);subjects.insert(c.id.substr(0,2));
       if(details)result["takes"][kinds[k]][c.id]=len(c.poses);
    }
    result["counts"][kinds[k]]=count;
 }
 result["frames"]=n;result["subjects"]=subjects.size();return result;
}
V xyz(const Row& r,int i){return {r[i],r[i+1],r[i+2]};}
float sq(float x){return x*x;}
J bake(const J& req){
 if(!req.at("revision").is_null()&&req["revision"]!=revision)fail("Observe the new revision first");
 if(!req.value("actor","").empty()&&req.at("actor")!=cast[who].name)fail("Selected character changed");
 int start=req.at("start"),end=req.at("end").is_null()?last:req.at("end").get<int>();
 validTime(start);validTime(end);
 int n=end-start+1;if(n<8||n>900)fail("Match 8 to 900 frames per call");
 int k=int(find(kinds.begin(),kinds.end(),req.at("action").get<string>())-kinds.begin());
 if(k>=4)fail("Unknown motion type");
 bool gait=k<2,place=req.at("in_place");
 float speed=req.at("speed_cm_s").is_null()?(k==0?130.f:k==1?300.f:0.f):req.at("speed_cm_s").get<float>();
 if(!isfinite(speed)||(gait?(speed<20||speed>650):speed!=0))fail("Use 20..650 cm/s for gait, zero for combat");
 int impact=req.at("impact").is_null()?n/2:req.at("impact").get<int>()-start;
 if(impact<0||impact>=n||(!req["impact"].is_null()&&gait))fail("Impact must be within a combat interval");
 int side=req.at("side")=="left"?0:1;
 int hip=findBone("pelvis"),back=findBone("spine_01"),head=findBone("head");
 int tips[]={findBone("foot_l"),findBone("foot_r"),findBone("hand_l"),findBone("hand_r")};
 set<int> driven={hip,back,head};
 if(hip<0||back<0||head<0)fail("Missing pelvis, spine_01 or head");
 float size[4],ground[2];V origin,sole[2][3];
 update(0,true);origin=worldPos(hip);
 for(int j=0;j<4;j++){
    if(tips[j]<0)fail("Missing hand or foot");
    auto [a,b,c]=chain(tips[j]);driven.insert({a,b,c});
    size[j]=Vector3Distance(worldPos(a),worldPos(b))+Vector3Distance(worldPos(b),worldPos(c));
    if(size[j]<1)fail("Degenerate limb");
    if(j<2){
       ground[j]=worldPos(c).y;
       sole[j][0]=footPoint(c,"heel");sole[j][1]=footPoint(c,"ball");sole[j][2]=footPoint(c,"toe");
    }
 }
 Row pose{},prior{};
 auto measure=[&](int t,Row& r){
    update(t);
    for(int j=0;j<4;j++){
       V v=Vector3Scale(worldPos(tips[j])-worldPos(chain(tips[j])[0]),1/size[j]);
       int b=8+14*(j%2)+(j>=2?6:0);r[b]=v.x;r[b+1]=v.y;r[b+2]=v.z;
    }
 };
 measure(max(0,start-1),prior);measure(start,pose);
 V anchor=worldPos(hip);anchor.y=origin.y;
 // Query every eighth frame. Compare current pose, velocity, future path
 // and strike intent. Continue the playing segment unless a jump pays off.
 vector<Row> track;J segments=J::array();const Clip* old=nullptr;int next=0;
 for(int t=0;t<n;){
    int step=min(8,n-t),ahead=impact-t;
    float best=INFINITY;const Clip* chosen=nullptr;int index=0;
    for(auto& c:database())if(c.kind==k){
       auto& p=c.poses;
       for(int i=1;i+max(12,step)<len(p);i++){
          float cost=0;
          for(int b:{8,14,22,28})for(int d=b;d<b+3;d++){
             float delta=(p[i][d]-p[i-1][d])-(pose[d]-prior[d]);
             cost+=sq(p[i][d]-pose[d])+8*sq(delta);
          }
          if(gait){
             for(int h:{6,12})cost+=4*(sq(p[i+h][2]-p[i][2]-speed*h/(30*size[0]))+sq(p[i+h][0]-p[i][0]));
          }else if(ahead>=0&&ahead<=36){
             if(i+ahead>=len(p))continue;
             int b=8+side*14+(k==2?6:0);
             auto& hit=p[i+ahead];
             cost+=18*sq(1-hit[b+2])+3*sq(hit[b])+2*sq(hit[b+1]-(k==2?0.f:-.25f));
             if(ahead>6)cost+=3*sq(max(0.f,p[i+ahead-6][b+2]-.5f));
          }
          if(old&&(old!=&c||i!=next))cost+=gait?.23f:1.2f;
          if(cost<best){best=cost;chosen=&c;index=i;}
       }
    }
    if(!chosen)fail("No matching take");
    bool jump=chosen!=old||next!=index;
    if(jump)segments.push_back({{"frame",start+t},{"take",chosen->id},{"sample",index},{"cost",best}});
    for(int u=0;u<step;u++){
       Row r=chosen->poses[index+u];
       if(old&&jump&&u<5){
          auto& prev=old->poses[min(next+u,len(old->poses)-1)];
          float a=sense::smooth((u+1)/6.f);
          for(int d=0;d<36;d++)r[d]=prev[d]+a*(r[d]-prev[d]);
       }
       track.push_back(r);prior=pose;pose=r;
    }
    old=chosen;next=index+step;t+=step;
 }
 // Align the local maximum after retargeting. The shoulder advances
 // with chest yaw, so arm length alone does not predict impact time.
 auto orient=[&](const Row& r){
    setWorld(hip,mul(turn({0,1,0},r[7]*57.29578),restQ(hip)));forward();
    setWorld(back,mul(heading(V{r[4],r[5],r[6]}*57.29578f),restQ(back)));forward();
 };
 int shift=0,limb=side+(k==2?2:0);
 if(!gait&&impact>0&&impact<n-1){
    update(0,true);
    float peak=-INFINITY;
    for(int t=max(1,impact-6);t<=min(n-2,impact+6);t++){
       orient(track[t]);
       float z=track[t][2]*size[0]+worldPos(chain(tips[limb])[0]).z+track[t][10+14*side+(k==2?6:0)]*size[limb];
       if(z>peak){peak=z;shift=t-impact;}
    }
    auto src=track;
    for(int t=1;t<n-1;t++){
       float u=t<=impact?float(t)/impact:float(n-1-t)/(n-1-impact);
       float x=t+shift*u;int i=min(n-2,int(x));
       for(int d=0;d<36;d++)track[t][d]=src[i][d]+(src[i+1][d]-src[i][d])*(x-i);
    }
 }
 string name=freeName("Motion Match",layers);
 putLayer({name,start,end,min(5,start),min(5,last-end),true,true});
 float maxMiss=0;int contacts=0;
 struct Goal{V foot,offset,pivot;float pitch;bool contact;};
 vector<array<Goal,2>> goals(n);vector<V> roots(n);
 V travel{};
 update(0,true);
 for(int t=0;t<n;t++){
    auto& r=track[t];orient(r);
    V root=anchor;
    if(gait){
       root.z+=place?0:speed*t/30;
       root.x+=size[0]*clamp(r[6]*.42f,-.08f,.08f);
    }else{
       if(t)travel+=Vector3ClampValue(rag::flat(xyz(r,0)-xyz(track[t-1],0)),0,.09f);
       root+=travel*size[0];
    }
    roots[t]=root;
    for(int j=0;j<2;j++){
       auto& g=goals[t][j];int b=8+j*14;float clearance=r[b+12]*size[j];
       g.offset=worldPos(chain(tips[j])[0])-worldPos(hip);
       g.foot=root+g.offset+xyz(r,b)*size[j];
       g.foot.y=ground[j]+clearance;
       g.pitch=clamp(r[b+13]-.32f,-.52f,1.35f)*min(1.f,clearance/6);
       g.pivot={0,INFINITY,0};
       for(V p:sole[j]){
          V x=rotateV(turn({1,0,0},g.pitch*57.29578),p);
          if(x.y<g.pivot.y)g.pivot=x;
       }
       g.foot.y=max(g.foot.y,-g.pivot.y);
       g.contact=g.foot.y+g.pivot.y<=1.55f*size[0]/87;
       if(g.contact)contacts++;
    }
 }
 // Walking has no flight phase. Remove the common vertical bias
 // from retargeting while preserving the swing foot's relative lift.
 if(k==0){
    contacts=0;
    int stance=-1;
    vector<int> support;
    for(int t=0;t<n;t++){
       int a=max(0,t-2),b=min(n-1,t+2);
       float cost[2]{};
       for(int j=0;j<2;j++){
          auto& g=goals[t][j];
          float dz=(goals[b][j].foot.z-goals[a][j].foot.z)/(b-a);
          cost[j]=g.foot.y+g.pivot.y+2*abs(dz+(place?speed/30:0.f))+(stance==j?0.f:3.f);
       }
       stance=cost[0]<=cost[1]?0:1;support.push_back(stance);
    }
    for(int t=0;t<n;t++){
       auto& pair=goals[t];int j=support[t];
       auto& plant=pair[j];auto& swing=pair[1-j];
       float gap=plant.foot.y+plant.pivot.y;
       plant.foot.y=-plant.pivot.y;plant.contact=true;
       bool exchange=(t>0&&support[t-1]!=j)||(t+1<n&&support[t+1]!=j);
       float lift=exchange?0.f:2.4f*size[0]/87;
       swing.foot.y=max(swing.foot.y-gap,lift-swing.pivot.y);
       swing.contact=swing.foot.y+swing.pivot.y<=1.5f*size[0]/87;
       contacts+=1+swing.contact;
    }
 }
 // A low shuffle in a strike can turn into a drag on longer legs.
 // Recover clearance only during rapid travel with opposite support.
 if(!gait)for(int j=0;j<2;j++)for(int t=3;t+3<n;t++){
    if(!goals[t][j].contact)continue;
    bool supported=true;
    for(int u=t-3;u<=t+3;u++)supported&=goals[u][1-j].contact;
    float d=Vector3Length(rag::flat(goals[t+2][j].foot-goals[t-2][j].foot));
    if(!supported||d<size[j]*.13f)continue;
    for(int u=-3;u<=3;u++){
       auto& g=goals[t+u][j];
       float lift=size[j]*.055f*sense::smooth(1-abs(u)/4.f);
       g.foot.y=max(g.foot.y,lift-g.pivot.y);
       if(lift>1.55f*size[0]/87){contacts-=g.contact;g.contact=false;}
    }
 }
 // Project each stance onto a stationary ground point. Account for
 // rolling from heel to toe, then fade the correction through swing.
 for(int j=0;j<2;j++){
    vector<V> fix(n);int lastPlant=-1;
    for(int i=0;i<n;){
       if(!goals[i][j].contact){i++;continue;}
       int e=i;V mean{};
       while(e+1<n&&goals[e+1][j].contact){
          auto& a=goals[e][j];auto& b=goals[e+1][j];
          V p=b.pitch>0?sole[j][2]:sole[j][0];
          V roll=rotateV(turn({1,0,0},a.pitch*57.29578),p)-rotateV(turn({1,0,0},b.pitch*57.29578),p);
          fix[e+1]=fix[e]+rag::flat(a.foot-b.foot+roll)-V{0,0,place?speed/30:0.f};
          mean+=fix[++e];
       }
       mean=Vector3Scale(mean,1.f/(e-i+1));
       for(int u=i;u<=e;u++)fix[u]=Vector3ClampValue(fix[u]-mean,0,size[j]*(gait?.19f:.17f));
       for(int u=lastPlant+1;u<i;u++){
          float a=lastPlant<0?0:1-sense::smooth((u-lastPlant)/4.f);
          float b=1-sense::smooth((i-u)/4.f);
          fix[u]=((lastPlant<0?V{}:fix[lastPlant])*a+fix[i]*b)*(1/max(1.f,a+b));
       }
       lastPlant=e;i=e+1;
    }
    if(lastPlant>=0)for(int u=lastPlant+1;u<n;u++)fix[u]=fix[lastPlant]*(1-sense::smooth((u-lastPlant)/4.f));
    for(int t=0;t<n;t++)goals[t][j].foot+=fix[t];
 }
 // Smooth pelvis height below the reach envelope. A single tight
 // stance otherwise creates an abrupt downward spike in the hips.
 vector<float> heights(n,INFINITY);
 for(int t=0;t<n;t++)for(int j=0;j<2;j++){
    auto& g=goals[t][j];V d=g.foot-roots[t]-g.offset;
    float reach=sqrtf(max(0.f,sq(size[j]*.999f)-sq(d.x)-sq(d.z)));
    heights[t]=min(heights[t],g.foot.y-g.offset.y+min(reach,-track[t][9+14*j]*size[j]));
 }
 for(int pass=0;pass<4;pass++){
    auto prev=heights;
    for(int t=1;t+1<n;t++)heights[t]=min(prev[t],.25f*(prev[t-1]+2*prev[t]+prev[t+1]));
 }
 for(int t=0;t<n;t++){
    int at=start+t;auto& r=track[t];
    layers[active].on=false;update(at);layers[active].on=true;
    for(int b:driven)bones[b].local=bones[b].rest;
    forward();orient(r);
    setWorld(head,mul(heading(V{r[4]*.28f,r[5]*.22f,r[6]*.35f}*57.29578f),restQ(head)));forward();
    V root=roots[t],target[2];float pitch[2];
    for(int j=0;j<2;j++){
       auto& g=goals[t][j];target[j]=g.foot;pitch[j]=g.pitch;
    }
    root.y=heights[t];setPoint(hip,root);forward();
    for(int j=0;j<2;j++){
       int b=8+j*14;V pole=xyz(r,b+3);
       if(gait)pole={j?-.1f:.1f,0,1};
       maxMiss=max(maxMiss,solve(tips[j],target[j],pole,mul(turn({1,0,0},pitch[j]*57.29578),restQ(tips[j])),true));
       int hand=tips[j+2];V base=worldPos(chain(hand)[0]);
       solve(hand,base+xyz(r,b+6)*size[j+2],xyz(r,b+9),restQ(hand),true);
       bones[hand].local.rotation=bones[hand].rest.rotation;forward();
    }
    for(int b:driven)poseKey(bones[b],at,shownPose(b,baseSample(bones[b],at)));
 }
 frame=start;update(frame);
 const string focus=gait?"pelvis":bones[tips[limb]].name;
 J metrics=sense::scan({{"start",start},{"end",end},{"focus",focus},{"ground_velocity",{0.f,place?-speed/30:0.f}}});
 return {{"satisfied",true},{"impact_shift_frames",shift},{"layer",name},{"segments",segments},{"frames",n},{"requested_cm_s",speed},{"contact_samples",contacts},{"max_ankle_ik_error_cm",maxMiss},{"motion",metrics}};
}
}
