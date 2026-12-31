// Ground correction after retargeting. Work on the new layer only.
// Sampling the solved rig accounts for the destination shoe and leg length.
namespace stance {
struct Foot {
 V ankle{},offset{};
 array<V,3> points;
 float low=INFINITY,speed=0,mesh=INFINITY;
 bool hold=false;
};
J stats(const J& m){
 J s;for(auto k:{"max_slide_cm","slide_total_cm","floor_depth_cm","air_frames","jolt_cm"})s[k]=m.at(k);
 return s;
}
J refine(int start,int end,bool travel){
 sense::RestorePose reset;
 const J window={{"focus","pelvis"},{"start",start},{"end",end}};
 auto ids=boneIndex();
 if(!ids.count("pelvis")||!ids.count("foot_l")||!ids.count("foot_r"))
    return {{"applied",false},{"reason","Requires Stride limb names"}};
 int hip=ids.at("pelvis"),foot[]={ids.at("foot_l"),ids.at("foot_r")},n=end-start+1;
 if(n<5||firstChild(foot[0])<0||firstChild(foot[1])<0)
    return {{"applied",false},{"reason","Needs toes and at least five frames"}};
 auto before=sense::scan(window);
 J report={{"applied",false},{"before",stats(before)}};
 update(0,true);
 auto [a,b,c]=chain(foot[0]);
 float scale=(Vector3Distance(worldPos(a),worldPos(b))+Vector3Distance(worldPos(b),worldPos(c)))/87;
 sense::Sole soles[]={sense::Sole(foot[0]),sense::Sole(foot[1])};
 // Skin only the vertices driven by shoes and toes. Use the same
 // weights and blend as the viewport, including the scale of the FBX.
 Skin shoes;
 vector<int> side;
 vector<V> verts,normals;
 const Skin* mesh=scene?&sceneSkin():source==playerProfile?playerSkin():nullptr;
 if(mesh&&!mesh->binds.empty()){
    shoes.limbs=mesh->limbs;shoes.slots=mesh->slots;
    for(auto v:mesh->verts){
       if(!v.count)continue;
       int joint=shoes.slots[mesh->binds[v.first].slot].bone;
       for(int k=0;k<2;k++)if(joint==foot[k]||joint==soles[k].toe){
          int first=len(shoes.binds);
          for(int u=0;u<v.count;u++)shoes.binds.push_back(mesh->binds[v.first+u]);
          v.first=first;shoes.verts.push_back(v);side.push_back(k);break;
       }
    }
 }
 auto measureShoe=[&](array<Foot,2>& pair){
    if(side.empty())return;
    placeSkin(shoes,verts,normals);
    for(int u=0;u<len(verts);u++){
       auto& p=pair[side[u]];p.mesh=min(p.mesh,verts[u].y/factor);
    }
 };
 vector<array<Foot,2>> src(n);
 vector<float> vx,vz;
 for(int i=0;i<n;i++){
    update(start+i);measureShoe(src[i]);
    for(int k=0;k<2;k++){
       auto& p=src[i][k];p.ankle=worldPos(foot[k]);p.points=soles[k].read();
       for(auto v:p.points)p.low=min(p.low,v.y);
       if(travel&&i&&max(p.low,src[i-1][k].low)<1.55f*scale){
          auto d=src[i-1][k].ankle-p.ankle;
          vx.push_back(d.x);vz.push_back(d.z);
       }
    }
 }
 // A treadmill clip has a consistent support velocity. Never guess a
 // path for an existing moving clip, a duet or a stationary exercise.
 V stride{};
 if(travel){
    auto median=[](vector<float>& v){sort(v.begin(),v.end());return .5f*(v[v.size()/2]+v[(v.size()-1)/2]);};
    if(vx.size()<4){report["reason"]="Not enough support samples";return report;}
    stride={median(vx),0,median(vz)};
    float speed=Vector3Length(stride);
    if(speed<.7f*scale||speed>30*scale){report["reason"]="No credible treadmill speed";return report;}
    report["travel_per_frame_cm"]=sense::point(stride);
 }
 for(int i=0;i<n;i++)for(auto& p:src[i])for(auto& site:p.points)site+=stride*float(i);
 // Detect a step skimming the floor only if the other foot is supporting.
 for(int i=0;i<n;i++){
    int l=max(0,i-1),r=min(n-1,i+1);
    for(int k=0;k<2;k++){
       auto& p=src[i][k];p.speed=INFINITY;
       for(int j=0;j<3;j++)
          p.speed=min(p.speed,Vector3Length(rag::flat(src[r][k].points[j]-src[l][k].points[j]))/(r-l));
    }
    for(int k=0;k<2;k++){
       auto& p=src[i][k];auto& other=src[i][1-k];
       bool step=other.low<=1.5f*scale&&p.speed>max(2.4f*scale,other.speed*1.6f);
       p.hold=!step&&p.low<=1.6f*scale;
       if(p.hold)p.offset.y=-p.low;
       else if(step)p.offset.y=max(0.f,scale*min(5.f,1.f+p.speed/scale*.6f)-p.low);
       else p.offset.y=max(0.f,-p.low);
       // The three support sites are an approximation. Do not push a
       // rounded outsole through the ground to meet the virtual sole.
       if(isfinite(p.mesh))p.offset.y=max(p.offset.y,.025f*scale-p.mesh);
    }
 }
 int holds=0;
 for(int k=0;k<2;k++){
    // Preserve rolling and pivoting: anchor the lowest common support
    // site for each consecutive pair, not the ankle during a toe-off.
    int previous=-1;
    for(int i=0;i<n;){
       if(!src[i][k].hold){i++;continue;}
       int e=i;V mean{};
       while(e+1<n&&src[e+1][k].hold){
          auto& p=src[e][k];auto& q=src[e+1][k];
          float best=INFINITY;V diff{};
          for(int j=0;j<3;j++){
             V d=rag::flat(p.points[j]-q.points[j]);
             float score=Vector3Length(d)+2*max(p.points[j].y-p.low,q.points[j].y-q.low);
             if(score<best){best=score;diff=d;}
          }
          if(Vector3Length(diff)>6.f*scale)break;
          q.offset+=rag::flat(p.offset)+diff;
          mean+=rag::flat(q.offset);e++;
       }
       if(e>i)holds++;
       mean=Vector3Scale(mean,1.f/(e-i+1));
       for(int u=i;u<=e;u++){
          auto& d=src[u][k].offset;
          d=Vector3ClampValue(rag::flat(d)-mean,0,9.f*scale)+V{0,d.y,0};
       }
       for(int u=previous+1;u<i;u++){
          float left=previous<0?0:1-sense::smooth(float(u-previous)/4);
          float right=1-sense::smooth(float(i-u)/4);
          V d=src[i][k].offset*right;
          if(previous>=0)d+=src[previous][k].offset*left;
          src[u][k].offset+=rag::flat(d)*(1/max(1.f,left+right));
       }
       previous=e;i=e+1;
    }
    if(previous>=0)for(int u=previous+1;u<n;u++)
       src[u][k].offset+=rag::flat(src[previous][k].offset)*(1-sense::smooth(float(u-previous)/4));
 }
 report["stances"]=holds;
 map<int,Track> saved;
 for(int f:foot)for(int j:chain(f))saved[j]=track(bones[j]);
 if(travel)saved[hip]=track(bones[hip]);
 float oldDepth=0,newDepth=0;
 int oldAir=0,newAir=0,unexplained=0;
 const bool bothShoes=isfinite(src[0][0].mesh)&&isfinite(src[0][1].mesh);
 for(int i=0;i<n;i++){
    int t=start+i;update(t);
    V advance=stride*float(i);
    if(travel){setPoint(hip,worldPos(hip)+advance);forward();}
    for(int k=0;k<2;k++){
       auto& p=src[i][k];
       if(Vector3Length(p.offset)>.001f)
          solve(foot[k],p.ankle+p.offset+advance,bendOf(foot[k]),bones[foot[k]].orientation);
    }
    array<Foot,2> check{};
    measureShoe(check);
    if(bothShoes){
       // A shoe may stand on its outside edge during a pivot. The three
       // central sole markers can be airborne even when the mesh is not.
       const float limit=1.5f*scale;
       float low=min(check[0].mesh,check[1].mesh);
       oldAir+=min(src[i][0].mesh,src[i][1].mesh)>limit;
       newAir+=low>limit;
       float proxy=INFINITY;
       for(auto& sole:soles)for(auto site:sole.read())proxy=min(proxy,site.y);
       if(min(src[i][0].low,src[i][1].low)<=limit&&proxy>limit&&low>.25f*scale)unexplained++;
    }
    for(int k=0;k<2;k++){
       oldDepth=max(oldDepth,-src[i][k].mesh*factor);
       newDepth=max(newDepth,-check[k].mesh*factor);
    }
    for(auto& [j,keys]:saved)poseKey(bones[j],t,shownPose(j,baseSample(bones[j],t)));
 }
 auto after=sense::scan(window);
 if(!side.empty()){
    report["shoe_vertices"]=side.size();
    report["shoe_depth_before_cm"]=sense::neat(oldDepth);
    report["shoe_depth_candidate_cm"]=sense::neat(newDepth);
 }
 if(bothShoes){
    report["shoe_air_before"]=oldAir;report["shoe_air_candidate"]=newAir;
 }
 bool support=after["air_frames"]<=before["air_frames"]||
    (bothShoes&&newAir<=oldAir&&unexplained==0);
 bool safe=newDepth<=oldDepth+.04f&&support&&
    after["floor_depth_cm"].get<float>()<=before["floor_depth_cm"].get<float>()+.05f&&
    after["max_slide_cm"].get<float>()<=before["max_slide_cm"].get<float>()+.05f;
 bool better=after["slide_total_cm"].get<float>()+.1f<before["slide_total_cm"].get<float>()||
    (after["slide_total_cm"]<=before["slide_total_cm"]&&after["floor_depth_cm"]<before["floor_depth_cm"]);
 if(!safe||!better){
    for(auto& [j,keys]:saved)editTrack(bones[j])=move(keys);
    report["candidate"]=stats(after);
    report["reason"]="Original retained: no safe support improvement";
    report["after"]=report["before"];
 }else{report["applied"]=true;report["after"]=stats(after);}
 return report;
}
}
