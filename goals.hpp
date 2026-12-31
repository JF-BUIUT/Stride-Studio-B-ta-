// Goals of the AI tools: a hand or foot sent to a point, along a path, or kept on something that moves.
// The end of a limb at rest: where the sole touches the ground, relative to the ankle.
struct Limb{
 int end,toe=-1;Q rest,toeRest;V ball{};
 explicit Limb(int i):end(i){
 update(0,true);rest=bones[end].orientation;
 for(int k=0;k<len(bones)&&toe<0;k++)if(bones[k].parent==end)toe=k;
 if(toe>=0){toeRest=bones[toe].orientation;ball=worldPos(toe)-worldPos(end);}
 for(string p:{"heel","toe"})arms[p]=toe<0?V{}:footPoint(end,p);
 height=worldPos(end).y+ball.y;
 }
 // From the ankle to the contact point, when the foot has turned by q. The ball rolls around its joint, toes flat.
 V arm(const string& pivot,Q q)const{return pivot=="ankle"?V{}:pivot=="ball"?rotateV(q,ball)-V{0,height,0}:rotateV(q,arms.at(pivot));}
private:
 map<string,V> arms;float height=0;
};
// bend is the direction the elbow or knee points. offset is a fixed place, or starts from the joint near, "head" or "Bot/hand_r". turns: offset and angles follow that joint's rotation.
struct Goal{V offset;optional<V> bend,angles;string pivot="ankle",near;bool turns=false;};
struct Spot{V at{};Q turn{0,0,0,1};};
// Where the joint is at frame t, in the selected character's space, and how far it has turned from rest.
Spot anchor(const Goal& g,int t){
 update(t);if(g.near.empty())return {};
 const auto slash=g.near.find('/');const bool named=slash!=string::npos;
 const string bone=g.near.substr(named?slash+1:0);const int at=named?findActor(g.near.substr(0,slash)):who,home=who;
 Spot out;
 auto read=[&](int i){
 if(i!=at)return;
 update(t);const int k=findBone(bone);const Q side=turn({0,1,0},cast[i].yaw-cast[home].yaw);
 out={across(cast[i],cast[home],worldPos(k)),mul(mul(side,mul(bones[k].orientation,invQ(restQ(k)))),invQ(side))};
 };
 everyone(read);update(t);
 if(!g.turns)out.turn={0,0,0,1};
 return out;
}
// Key the limb for one goal. With roll, the toes stay flat under a raised heel and straight otherwise.
float organicLevel(float strength){
 if(!isfinite(strength)||strength<0||strength>1)fail("organic must be between 0 and 1");
 return strength;
}
bool armEnd(int i){return bones[i].name=="hand_l"||bones[i].name=="hand_r";}
float reachGoal(const Limb& l,int t,const Goal& g,V drift,bool roll,float organic=0,optional<V>* previous=nullptr){
 const Spot s=anchor(g,t);
 const Q change=g.angles?mul(s.turn,heading(*g.angles)):mul(bones[l.end].orientation,invQ(l.rest));
 V target=s.at+rotateV(s.turn,g.offset)+drift-l.arm(g.pivot,change);
 auto pole=g.bend;
 if(organic>0&&armEnd(l.end)&&!pole){
    bool moving=previous&&*previous;
    pole=elbowDirection(l.end,target,moving?**previous:bendOf(l.end),organic*(moving?.34f:1.f));
 }
 const float error=reach(l.end,t,target,pole,mul(change,l.rest));
 if(previous)*previous=bendOf(l.end);
 if(roll&&l.toe>=0){
 auto& b=bones[l.toe];const Q flat=mul(g.pivot=="ball"?level(change):change,l.toeRest);
 poseKey(b,t,offsets(l.toe,mul(invQ(parentQ(l.toe)),flat),sample(b,t)));update(t);
 }
 return error;
}
// How straight the limb is, in percent of its length. Near 100 a knee or an elbow snaps.
float extension(int end){
 auto [a,b,c]=chain(end);
 return 100*Vector3Distance(worldPos(a),worldPos(c))/(Vector3Distance(worldPos(a),worldPos(b))+Vector3Distance(worldPos(b),worldPos(c)));
}
// Key a limb through goals. With every, also between them: along a smooth path that keeps following the joints.
// velocity is how fast the ground slides, in cm per frame: targets are places on that ground.
J reachTrack(int end,map<int,Goal> goals,int every,V velocity,float organic=0){
 organicLevel(organic);
 if(every<0)fail("Negative sample spacing");
 const Limb l(end);map<int,Q> turned; // Direction already shown at each goal, for those that do not set it.
 bool roll=false;for(auto& [t,g]:goals){validTime(t);update(t);turned[t]=mul(bones[end].orientation,invQ(l.rest));roll=roll||g.pivot!="ankle";}
 // When only some goals set a direction, the others keep theirs as angles too, so that it turns smoothly in between.
 if(auto set=find_if(goals.begin(),goals.end(),[](auto& g){return bool(g.second.angles);});set!=goals.end()){
 const V r=*set->second.angles;P near{r.x,r.y,r.z};
 for(auto& [t,g]:goals)if(!g.angles&&!g.turns)g.angles=part(nearEuler(turned[t],near,true),0);
 }
 map<int,Goal> all=goals;
 for(auto a=goals.begin(),b=next(a);every>0&&b!=goals.end();a++,b++){
 const auto &A=a->second,&B=b->second;
 auto alike=[&](const Goal& g){return g.near==A.near&&g.turns==A.turns&&bool(g.angles)==bool(A.angles);};
 Track path; // Smooth through neighbouring goals of the same kind, all expressed for the contact point of A.
 auto add=[&](int t,const Goal& g){
 const Q q=g.angles?heading(*g.angles):turned[t];const V p=g.offset-l.arm(g.pivot,q)+l.arm(A.pivot,q),r=g.angles.value_or(V{});
 path[t]={r.x,r.y,r.z,p.x,p.y,p.z};
 };
 for(auto i=a;alike(i->second);i--){add(i->first,i->second);if(i==goals.begin())break;}
 for(auto i=b;i!=goals.end()&&alike(i->second);i++)add(i->first,i->second);
 for(int t=a->first+every;t<b->first;t+=every){
 const float u=float(t-a->first)/(b->first-a->first),e=u*u*(3-2*u);
 auto mix=[&](const optional<V>& p,const optional<V>& q)->optional<V>{if(p&&q)return Vector3Lerp(*p,*q,e);return p?p:q;};
 Goal g=A;g.bend=mix(A.bend,B.bend);
 if(alike(B)){
 const P p=between(path,{},t,looping&&path.begin()->first==0&&path.rbegin()->first==last);g.offset=part(p,3);if(g.angles)g.angles=part(p,0);
 }else{ // From one joint to another: ease between the two places.
 auto place=[&](const Goal& g){const Spot s=anchor(g,t);return s.at+rotateV(s.turn,g.offset);};
 g={Vector3Lerp(place(A),place(B),e),g.bend,mix(A.angles,B.angles),A.pivot,"",false};
 }
 // Free hand travel takes a shallow arc. End keys, feet and moving
 // attachments are exact. Match position and velocity at each knot.
 if(organic>0&&armEnd(end)&&A.near.empty()&&B.near.empty()&&A.pivot=="ankle"&&B.pivot=="ankle"){
    V travel=B.offset-A.offset;
    float height=min(7.f,Vector3Length(travel)*.115f)*organic*16*u*u*(1-u)*(1-u);
    V normal=perpendicularTo({bones[end].name=="hand_l"?.42f:-.42f,1,0},unit(travel));
    g.offset=g.offset+normal*height;
 }
 all[t]=g;
 }}
 const auto before=bones;auto keyed=chain(end); // Freeze what is shown, so that no key changes the frames still to do.
 for(auto& [t,g]:all)for(int j:keyed)poseKey(bones[j],t,sample(before[j],t));
 float worst=0,longest=0;int worstFrame=0,longestFrame=0;const int first=all.begin()->first;J missed=J::array();
 optional<V> previous;
 for(auto& [t,g]:all){
 const float error=reachGoal(l,t,g,g.near.empty()?velocity*float(t-first):V{},roll,organic,&previous),reach=extension(end);
 if(error>worst){worst=error;worstFrame=t;}
 if(error>.5f&&goals.count(t)&&missed.size()<20)missed.push_back({{"frame",t},{"cm",error}});
 if(reach>longest){longest=reach;longestFrame=t;}
 }
 // Turn the short way from one goal to the next.
 for(int j:keyed){auto& k=editTrack(bones[j]);for(auto& [t,g]:all)if(auto i=k.find(t);i!=k.begin()){P near=i->second;copy_n(prev(i)->second.begin(),3,near.begin());i->second=nearEuler(quatOf(i->second),near);}}
 // Halfway between two goals, how far the end leaves the straight line.
 float stray=0;int strayFrame=0;
 if(!every)for(auto a=all.begin(),b=next(a);b!=all.end();a++,b++){
 const int t=(a->first+b->first)/2;if(t==a->first)continue;
 update(a->first);const V p=worldPos(end);update(b->first);const V q=worldPos(end);update(t);
 const float d=Vector3Distance(worldPos(end),Vector3Lerp(p,q,.5f));if(d>stray){stray=d;strayFrame=t;}
 }
 update(frame);
 return {{"count",all.size()},{"max_error_cm",worst},{"worst_frame",worstFrame},{"missed_goals",missed},{"max_stray_cm",stray},{"stray_frame",strayFrame},{"max_extension_percent",longest},{"longest_frame",longestFrame}};
}
// Move a planted foot to another place on the ground: heel up, over an arc, flat again. turn is the final heading in degrees.
// A locked foot leaves from its locked place and is locked again where it lands.
J stepFoot(int end,int start,int stop,V to,optional<float> turn,float height){
 validTime(start);validTime(stop);if(stop-start<4)fail("Un pas dure au moins 4 images");
 int held=-1;bool locked=false;for(auto& p:bones[end].pins){if(p.start<=stop&&p.end>stop)held=p.end;if(p.end==start-1)locked=true;}
 const Limb l(end);update(locked?start-1:start);
 const Q q=level(mul(bones[end].orientation,invQ(l.rest)));const float yaw=2*atan2f(q.y,q.w)*RAD2DEG,last=turn.value_or(yaw),n=float(stop-start);
 const V knee=bendOf(end);V from=worldPos(end)+l.arm("ball",q);from.y=to.y=0;
 auto goal=[&](float u,float lift,float pitch){V p=Vector3Lerp(from,to,u);p.y=lift;const float way=remainderf(last-yaw,360)*u;return Goal{p,rotateV(heading({0,way,0}),knee),V{pitch,yaw+way,0},"ball","",false};};
 const map<int,Goal> path={{start,goal(0,0,0)},{start+int(round(n*.3f)),goal(0,.5f,28)},{start+int(round(n*.65f)),goal(.6f,height,8)},{stop-1,goal(.985f,min(1.6f,height),0)},{stop,goal(1,0,0)}}; // Off the ground whenever it travels.
 unpin(end,start,max(held,stop),false);const J done=reachTrack(end,path,1,{});if(held>stop)plant(end,stop,held);return done;
}
