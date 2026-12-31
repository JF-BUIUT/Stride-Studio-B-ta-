// Residual correction for explicit ground travel, never for a treadmill.
// Select the moving leg only where the other foot has support. Keep the
// ankle's horizontal trajectory, the hip, the timing and the original pose
// on either side. Evaluation and rollback are part of the same RPC.
namespace sense {
J footwork(const J& req){
 if(req.contains("revision")&&!req["revision"].is_null()&&req["revision"]!=revision)fail("Stale revision. Observe the current clip first.");
 if(!req.value("actor","").empty()&&req.at("actor")!=cast[who].name)fail("Selected character changed");
 int start=req.at("start"),end=req.at("end").is_null()?last:req.at("end").get<int>();
 validTime(start);validTime(end);if(end-start<4)fail("Need at least five frames");
 const J window={{"focus","pelvis"},{"start",start},{"end",end}};
 auto before=scan(window);
 const int foot[]={findBone("foot_l"),findBone("foot_r")},hip=findBone("pelvis");
 update(0,true);
 auto [a,b,c]=chain(foot[0]);
 float scale=(Vector3Distance(worldPos(a),worldPos(b))+Vector3Distance(worldPos(b),worldPos(c)))/87.f;
 Sole soles[]={Sole(foot[0]),Sole(foot[1])};
 struct Step{int k,i,j;float travel;};
 struct Pose{V at;Q q;array<V,3> points;float height=INFINITY,slip=0;bool locked=false;};
 int n=end-start+1;
 vector<array<Pose,2>> src(n);vector<char> eligible(n),taken(n);
 for(int i=0;i<n;i++){
    update(start+i);
    bool ok=worldPos(hip).y>54*scale;
    for(int k=0;k<2;k++){
       auto& p=src[i][k];p.at=worldPos(foot[k]);p.q=bones[foot[k]].orientation;
       p.points=soles[k].read();
       for(int joint:chain(foot[k]))if(holder(joint,start+i)>=0)p.locked=true;
       float step=INFINITY;
       for(int j=0;j<3;j++){
          V x=p.points[j];p.height=min(p.height,x.y);
          if(i&&x.y<=1.5f*scale&&src[i-1][k].points[j].y<=1.5f*scale)
             step=min(step,Vector3Length(rag::flat(x-src[i-1][k].points[j])));
       }
       if(isfinite(step))p.slip=step;
       ok=ok&&p.height<=1.5f*scale;
    }
    eligible[i]=ok;
 }
 vector<Step> candidates;
 for(int k=0;k<2;k++)for(int i=1;i<n;){
    auto usable=[&](int t){return eligible[t]&&!src[t][k].locked;};
    if(!usable(i)||src[i][k].slip<.55f*scale){i++;continue;}
    int l=i;
    while(i<n&&usable(i)&&src[i][k].slip>.28f*scale)i++;
    int r=i-1;
    float dist=0,other=0;
    for(int t=l;t<=r;t++){dist+=src[t][k].slip;other+=src[t][1-k].slip;}
    if(dist<5*scale||other>dist*.8f||r-l>25)continue;
    int x=l-1,y=r+1;
    while(x>0&&x>l-3&&usable(x))x--;
    while(y<n-1&&y<r+3&&usable(y))y++;
    x=max(0,x);y=min(n-1,y);
    if(y-x>=5&&Vector3Distance(src[x][k].at,src[y][k].at)>4*scale)candidates.push_back({k,x,y,dist});
 }
 sort(candidates.begin(),candidates.end(),[](Step a,Step b){return a.travel>b.travel;});
 vector<array<float,2>> height(n);
 J steps=J::array();
 for(auto [k,l,r,d]:candidates){
    if(any_of(taken.begin()+l+1,taken.begin()+r,[](char v){return v!=0;}))continue;
    float h=clamp(2.f*scale+.16f*d,3.8f*scale,9.f*scale);
    for(int t=l+1;t<r;t++){
       float u=float(t-l)/(r-l);
       height[t][k]=max(0.f,h-src[t][k].height)*16*u*u*(1-u)*(1-u);taken[t]=1;
    }
    steps.push_back({{"foot",bones[foot[k]].name},{"from",start+l},{"to",start+r},{"lift_cm",neat(h)}});
 }
 J out={{"before",before},{"steps",steps},{"satisfied",false}};
 if(steps.empty()){out["reason"]="No supported step to repair";return out;}
 string name=freeName("Footwork",layers);putLayer({name,start,end,0,0});out["layer"]=name;
 float maxError=0;
 for(int i=0;i<n;i++){
    int t=start+i;
    layers[active].on=false;update(t);
    set<int> changed;
    for(int k=0;k<2;k++)if(height[i][k]>0){
       auto& p=src[i][k];V target=p.at+V{0,height[i][k],0};
       float e=solve(foot[k],target,bendOf(foot[k]),p.q);
       if(!isfinite(e))fail("Invalid leg");maxError=max(maxError,e);
       for(int j:chain(foot[k]))changed.insert(j);
    }
    layers[active].on=true;
    // Explicit zero deltas between disjoint steps prevent interpolation
    // through the next hold, including locks hidden by a ragdoll.
    for(int k=0;k<2;k++)for(int j:chain(foot[k])){
       if(changed.count(j))poseKey(bones[j],t,shownPose(j,baseSample(bones[j],t)));
       else editTrack(bones[j])[t]=P{};
    }
 }
 auto after=scan(window);out["after"]=after;
 bool better=after.at("slide_total_cm").get<float>()+.5f<before.at("slide_total_cm").get<float>();
 bool safe=after.at("air_frames")<=before.at("air_frames")&&after.at("floor_depth_cm").get<float>()<=before.at("floor_depth_cm").get<float>()+.1f&&maxError<.15f;
 out["satisfied"]=better&&safe;
 if(!better||!safe)out["reason"]="Insufficient improvement or support constraint violated";
 return out;
}
}
