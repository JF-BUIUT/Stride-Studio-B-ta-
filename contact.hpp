// Two bodies in one scene: the same capsules serve the physics, the blows and the limbs that must not cross.
using Span=array<V,2>;
// Closest points of two segments (Ericson, Real-Time Collision Detection 5.1.9).
pair<V,V> closest(V p,V p2,V q,V q2){
 V d=p2-p,e=q2-q,r=p-q;
 float a=Vector3DotProduct(d,d),f=Vector3DotProduct(e,e),b=Vector3DotProduct(d,e),c=Vector3DotProduct(d,r),g=Vector3DotProduct(e,r);
 float den=a*f-b*b,s=den>1e-6f*a*f?clamp((b*g-c*f)/den,0.f,1.f):0,t=f>1e-6f?(b*s+g)/f:0;
 if(t<0||t>1){t=clamp(t,0.f,1.f);s=a>1e-6f?clamp((b*t-c)/a,0.f,1.f):0;}
 return {p+d*s,q+e*t};
}
Span spanOf(const Shape& s){auto& b=bones[s.bone];return {b.pos+rotateV(b.orientation,s.a),b.pos+rotateV(b.orientation,s.b)};}
// The muscles move bare capsules, thinner than the body one sees. Between characters it is the skin that counts:
// capsules fitted to the vertices each part carries, limbs in two halves because they taper.
vector<Shape> shapesOf(){
 update(0,true);Model m;m.build();
 const Skin* skin=scene?&sceneSkin():source==playerProfile?playerSkin():nullptr;if(!skin||skin->binds.empty())return m.shapes;
 vector<V> shown,normals;placeSkin(*skin,shown,normals);
 vector<vector<V>> carried(m.parts.size());map<int,int> part;for(int j=0;j<len(m.parts);j++)part.emplace(m.parts[j].bone,j);
 for(int i=0;i<len(shown);i++)for(int b=skin->slots[skin->binds[skin->verts[i].first].slot].bone;b>=0;b=bones[b].parent)if(auto p=part.find(b);p!=part.end()){
    if(bones[b].name.rfind("hand_",0)!=0||b==skin->slots[skin->binds[skin->verts[i].first].slot].bone)carried[p->second].push_back(shown[i]); // Fingers fold: they have their own.
    break;
 }
 const auto at=boneIndex();const V side=unit(bones[at.at("thigh_l")].pos-bones[at.at("thigh_r")].pos);
 auto quantile=[](vector<float> v,float u){const auto k=v.begin()+size_t(u*(v.size()-1));nth_element(v.begin(),k,v.end());return *k;};
 vector<Shape> out;
 auto add=[&](int j,int bone,V a,V b,float r){const Q back=invQ(bones[bone].orientation);out.push_back({j,bone,rotateV(back,a-bones[bone].pos),rotateV(back,b-bones[bone].pos),r});};
 // Along the axis from p: the points between two fractions of it, or all of them inside rounded ends.
 auto wrap=[&](int j,V p,V axis,float from,float to,bool whole){
    vector<V> near;vector<float> along;const V d=unit(axis);const float size=Vector3Length(axis);
    for(V v:carried[j]){const float u=Vector3DotProduct(v-p,d)/size;if(whole||(u>=from&&u<=to)){near.push_back(v);along.push_back(u*size);}}
    if(near.size()<12)return false;
    const V x=unit(Vector3Perpendicular(d)),y=Vector3CrossProduct(d,x);vector<float> us,vs,far;
    for(V v:near)us.push_back(Vector3DotProduct(v-p,x)),vs.push_back(Vector3DotProduct(v-p,y));
    const V mid=p+x*((quantile(us,.04f)+quantile(us,.96f))/2)+y*((quantile(vs,.04f)+quantile(vs,.96f))/2);
    for(V v:near)far.push_back(Vector3Length(perpendicularTo(v-mid,d)));float r=quantile(far,.8f),a=from*size,b=to*size;
    if(whole){a=quantile(along,.02f);b=quantile(along,.98f);r=min(r,(b-a)/2);a+=r;b-=r;}
    add(j,m.parts[j].bone,mid+d*a,mid+d*b,r);return true;
 };
 // The trunk is wide and shallow: capsules lying across it, as thick as it is deep.
 auto across=[&](int j){
    auto& c=carried[j];if(c.size()<12)return false;
    const V front=unit(Vector3CrossProduct(side,V{0,1,0}));const V p=m.parts[j].at;vector<float> x,y,z;
    for(V v:c)x.push_back(Vector3DotProduct(v-p,side)),y.push_back(v.y-p.y),z.push_back(Vector3DotProduct(v-p,front));
    const float z0=quantile(z,.05f),z1=quantile(z,.95f),r=(z1-z0)/2,w=max(0.f,(quantile(x,.97f)-quantile(x,.03f))/2-r);
    const V mid=p+front*((z0+z1)/2)+V{0,(quantile(y,.1f)+quantile(y,.9f))/2,0};
    add(j,m.parts[j].bone,mid-side*w,mid+side*w,r);return true;
 };
 for(int j=0;j<len(m.parts);j++){
    const string n=bones[m.parts[j].bone].name,k=n.size()>2?n.substr(n.size()-2):"";bool fitted=false;const V p=m.parts[j].at;
    auto to=[&](const string& child){return at.count(child)?bones[at.at(child)].pos-p:V{};};
    if(Model::collarless(k)&&j&&m.parts[j].bone==m.parts[j-1].bone)continue;
    if(n=="pelvis"||n.rfind("spine",0)==0)fitted=across(j);
    else if(n=="head")fitted=wrap(j,p,p-bones[at.at("neck_01")].pos,0,1,true);
    else if(n=="neck_01")fitted=wrap(j,p,to("head"),0,1,false);
    else if(n.rfind("foot",0)==0){
       V d=to("ball"+k);d.y=0;fitted=wrap(j,p,d,0,1,true);
       if(fitted){ // A shoe is wide at the toes: one more capsule across them.
          const V f=unit(d),w=Vector3CrossProduct({0,1,0},f);vector<float> z,x,y;for(V v:carried[j])z.push_back(Vector3DotProduct(v-p,f));const float tip=quantile(z,.99f),from=tip-.4f*(tip-quantile(z,.01f));
          for(V v:carried[j])if(Vector3DotProduct(v-p,f)>from)x.push_back(Vector3DotProduct(v-p,w)),y.push_back(v.y-p.y);
          const float r=(quantile(y,.97f)-quantile(y,.03f))/2,half=max(0.f,(quantile(x,.97f)-quantile(x,.03f))/2-r);const V mid=p+f*(tip-r)+w*((quantile(x,.97f)+quantile(x,.03f))/2)+V{0,(quantile(y,.97f)+quantile(y,.03f))/2,0};
          add(j,m.parts[j].bone,mid-w*half,mid+w*half,r);
       }
    }
    else if(n.rfind("hand",0)==0){
       const V reach=at.count("middle_01"+k)?to("middle_01"+k):unit(p-bones[at.at("lowerarm"+k)].pos)*8.f;fitted=wrap(j,p,reach,.15f,1,false);
       if(at.count("middle_01"+k)&&at.count("middle_03"+k)){const int f=at.at("middle_02"+k);add(j,f,bones[at.at("middle_01"+k)].pos,bones[at.at("middle_03"+k)].pos,2.2f);}
    }else if(n.rfind("clavicle",0)==0)fitted=wrap(j,p,to("upperarm"+k),.3f,.9f,false);
    else{const V d=to(n.rfind("thigh",0)==0?"calf"+k:n.rfind("calf",0)==0?"foot"+k:n.rfind("upperarm",0)==0?"lowerarm"+k:"hand"+k);fitted=wrap(j,p,d,.04f,.5f,false)&&wrap(j,p,d,.5f,.96f,false);}
    if(!fitted){out.erase(remove_if(out.begin(),out.end(),[&](const Shape& s){return s.part==j&&s.bone==m.parts[j].bone;}),out.end());for(auto& s:m.shapes)if(s.part==j)out.push_back(s);}
 }
 return out;
}
// The selected character's capsules at each frame, in the space of another one. The last pose holds.
vector<vector<Span>> tracked(const vector<Shape>& shapes,int from,int count,int home){
 vector<vector<Span>> out;
 for(int t=0;t<count;t++){
    if(from+t>last&&!looping){out.push_back(out.back());continue;}
    update(looping?(from+t)%last:from+t);auto& now=out.emplace_back();
    for(auto& s:shapes){Span p=spanOf(s);for(V& v:p)v=across(cast[who],cast[home],v);now.push_back(p);}
 }
 return out;
}
struct Near{V p,q;float gap;}; // Closest points of two capsules, from the first to the second.
Near nearest(const Span& a,float ra,const Span& b,float rb){auto [p,q]=closest(a[0],a[1],b[0],b[1]);return {p,q,Vector3Distance(p,q)-ra-rb};}
struct Rival{int actor;vector<Shape> shapes;vector<string> names;vector<vector<Span>> at;}; // names: the bone of each capsule.
vector<Rival> rivals(int from,int count){
 const int home=who;vector<Rival> out;
 others([&](int i){const auto known=boneIndex();if(!known.count("pelvis")||!known.count("spine_03")||!known.count("ball_l"))return; // Only bodies the physics knows.
    Rival r{i,shapesOf(),{},{}};for(auto& s:r.shapes)r.names.push_back(bones[s.bone].name);r.at=tracked(r.shapes,from,count,home);update(frame);out.push_back(move(r));});
 return out;
}
bool parentOfTip(int bone,int tip){for(;bone>=0;bone=bones[bone].parent)if(bone==tip)return true;return false;}
const char* const strikers[]={"hand_l","hand_r","foot_l","foot_r"};
// Which of these limbs a bone strikes with, or -1. A shin hits like its foot.
int strikes(const string& bone,const string& with){
 for(int k=0;k<4;k++)if((with=="any"||with==strikers[k])&&(bone==strikers[k]||(k>1&&bone==string("calf")+(k==2?"_l":"_r"))))return k;
 return -1;
}
struct Blow{int frame;string limb,bone;V impulse;};
// Watches the attacker's fists and feet during the simulation: each arrival is one blow, felt where it lands.
struct Blows{
 static constexpr float fast=150,closing=120; // cm/s.
 vector<Rival>* foes=nullptr;const Model* self=nullptr;vector<Shape> shapes;vector<Span> release;string with;int attacker=-1;float gain=1; // release: where the capsules are on this body when it is let go.
 vector<Blow> landed;bool busy[4]{},grazed[4]{};float since[4]{}; // A limb in the way is brushed aside once: the same fist or foot can still reach the trunk.
 struct Push{int part;V force;int steps;};vector<Push> pushes;
 // Fast enough, and going out: coming back it only brushes past. from: the hips of the one who strikes.
 static bool arrives(V v,float arriving,V p,const Span& from){return Vector3Length(v)>=fast&&arriving>=closing&&Vector3DotProduct(v,p-(from[0]+from[1])*.5f)>=0;}
 void operator()(dynamics::Step& s){
    const double now=s.time*30;const int f=int(now+1e-6);const float u=float(now-f);
    vector<Span> mine;for(int i=0;i<len(shapes);i++){auto& b=s.bodies[shapes[i].part];const Q q{b.q[1],b.q[2],b.q[3],b.q[0]};const V p{float(b.p[0]*100),float(b.p[1]*100),float(b.p[2]*100)},home=self->parts[shapes[i].part].at;mine.push_back({p+rotateV(q,release[i][0]-home),p+rotateV(q,release[i][1]-home)});}
    const V drift{float(s.velocity[0]*100),float(s.velocity[1]*100),float(s.velocity[2]*100)};
    int mover=0;
    for(auto& foe:*foes){
       auto &a=foe.at[min(f,len(foe.at)-1)],&b=foe.at[min(f+1,len(foe.at)-1)];
       bool clear[4]={true,true,true,true};
       for(int i=0;i<len(foe.shapes);i++,mover++){
          const V v0=(b[i][0]-a[i][0])*30,v1=(b[i][1]-a[i][1])*30,v=Vector3Length(v0)>Vector3Length(v1)?v0:v1;const float speed=Vector3Length(v);
          const int k=foe.actor==attacker?strikes(foe.names[i],with):-1;
          // What flies past is felt as a blow, what stays is an obstacle.
          s.solid[mover]=speed<(k<0&&foe.actor==attacker?3*fast:fast)&&!(k>=0&&(busy[k]||grazed[k]));
          if(k<0)continue;
          const Span at={Vector3Lerp(a[i][0],b[i][0],u),Vector3Lerp(a[i][1],b[i][1],u)};
          int hit=-1;Near best{{},{},busy[k]||grazed[k]?3.f:0.f};bool body=false;
          for(int j=0;j<len(mine);j++){const Near n=nearest(at,foe.shapes[i].r,mine[j],shapes[j].r);const bool deep=shapes[j].part==Hips||(shapes[j].part>=Spine1&&shapes[j].part<=Head);if(n.gap<best.gap&&(n.gap>0||deep||!body)||(n.gap<0&&deep&&!body)){best=n;hit=j;body=deep;}}
          if(hit<0)continue;
          clear[k]=false;if(busy[k]||best.gap>0||(grazed[k]&&!body))continue;
          const V n=unit(best.q-best.p);const float arriving=Vector3DotProduct(v-drift,n);
          const bool deep=body&&best.gap<-2.5f&&arrives(v,closing,best.p,a[0]);if(!deep&&!arrives(v,arriving,best.p,a[0]))continue;
          (body?busy:grazed)[k]=true;since[k]=0;land(k,shapes[hit].part,unit(unit(v)+n)*min(k>1?190.f:135.f,max(arriving,deep?speed*.6f:0.f)*(k>1?.33f:.22f)),f);
       }
       if(foe.actor==attacker)for(int k=0;k<4;k++)if((busy[k]||grazed[k])&&(since[k]+=1/360.f)>.2f&&clear[k])busy[k]=grazed[k]=false;
    }
    for(auto& p:pushes)if(p.steps-->0)for(int i=0;i<3;i++)s.blows[p.part][i]+=(&p.force.x)[i];
 }
 // Newton seconds, over 25 ms. A guard gives way and hands the blow on to the chest; a head turns with its neck.
 void land(int k,int part,V impulse,int f){
    impulse=impulse*gain;
    auto push=[&](int p,float share){pushes.push_back({p,impulse*(share*40),9});};
    if(part>=ClavL)push(part,.05f),push(Chest,.45f);
    else if(part==Head||part==Neck)push(Head,.16f),push(Chest,.45f);
    else if(part>=ThighL&&part<=FootR)push(part,.25f),push(Hips,.35f);
    else push(part,1);
    landed.push_back({f,strikers[k],bones[self->parts[part].bone].name,impulse});
 }
};
// A motion often comes from a slimmer body: keeps the hands and forearms of the selected character out of its own thighs, in the edited layer.
// Returns the deepest crossing before and after.
pair<float,float> clearThighs(int start,int end){
 const auto at=boneIndex();for(string b:{"pelvis","spine_03","thigh_l","thigh_r","calf_l","calf_r","ball_l","ball_r","hand_l","hand_r"})if(!at.count(b))return {0,0}; // Only bodies the physics knows.
 const auto mine=shapesOf();const int n=end-start+1;float before=0,after=0;
 for(string k:{"_l","_r"}){
    const int tip=at.at("hand"+k),leg=at.at("thigh"+k),other=at.at(k=="_l"?"thigh_r":"thigh_l");const auto path=chain(tip);vector<const Shape*> arm,thigh;
    for(auto& s:mine){if(s.bone==leg)thigh.push_back(&s);else if(s.bone==path[1]||parentOfTip(s.bone,tip))arm.push_back(&s);}
    // Deepest crossing and the way out: away from the bone, more and more sideways as the hand gets near it, never toward the other leg.
    auto worst=[&]{float deep=0;V out{};const V side=unit(bones[leg].pos-bones[other].pos);
       for(auto a:arm)for(auto b:thigh){const Near c=nearest(spanOf(*a),a->r,spanOf(*b),b->r);if(c.gap>=deep)continue;
          deep=c.gap;V away=c.p-c.q;away=away-side*min(0.f,Vector3DotProduct(away,side));out=unit(away*(1/(a->r+b->r))+side*1.5f)*(-c.gap);}
       return pair{deep,out};};
    vector<V> off(n);
    // The shoulder swings the arm aside and the elbow keeps its bend.
    auto swung=[&](V base,V o){const V root=worldPos(path[0]);return root+unit(base+o*(1/factor)-root)*Vector3Distance(base,root);};
    auto move=[&](int f){if(Vector3Length(off[f])>.05f)solve(tip,swung(worldPos(tip),off[f]),bendOf(tip),bones[tip].orientation);};
    for(int round=0;round<3;round++){
       for(int f=0;f<n;f++){update(start+f);if(!round)before=max(before,-worst().first);
          const V base=worldPos(tip),pole=bendOf(tip);const Q turned=bones[tip].orientation;
          for(int pass=0;pass<24;pass++){if(pass||Vector3Length(off[f])>.05f)solve(tip,swung(base,off[f]),pole,turned);const auto [gap,out]=worst();if(gap>-.1f)break;off[f]=body::bounded(off[f]+out*1.02f,30);}}
       if(round<2)for(int pass=0;pass<6;pass++){const auto o=off;for(int f=0;f<n;f++)off[f]=(o[max(0,f-1)]+o[f]*2+o[min(n-1,f+1)])*.25f;} // Ease in and out, then clear what is left.
    }
    for(int f=0;f<n;f++){update(start+f);move(f);after=max(after,-worst().first);if(Vector3Length(off[f])>.05f)for(int i:path)poseKey(bones[i],start+f,shownPose(i,baseSample(bones[i],start+f)));}
 }
 return {before,after};
}
// Keep the arms and raised legs of the selected character out of everyone else, on a layer of their own.
J separate(int start,int end){
 validTime(start);validTime(end);if(end<start)fail("Plage invalide");
 if(cast.size()<2)fail("Ajoute d'abord un deuxième personnage");
 const auto mine=shapesOf();float ground[2];for(int k:{0,1})ground[k]=bones[findBone(strikers[2+k])].pos.y;
 const int n=end-start+1;const auto foes=rivals(start,n);
 const string name=freeName("Contacts",layers);
 struct Limb{int tip;array<int,3> path;vector<const Shape*> shapes;vector<V> off;bool pinned=false;};vector<Limb> limbs;
 for(auto t:strikers){Limb l{findBone(t),chain(findBone(t)),{},vector<V>(n)};for(auto& s:mine)if(s.bone==l.path[1]||s.bone==l.tip||(s.bone>=0&&parentOfTip(s.bone,l.tip)))l.shapes.push_back(&s);limbs.push_back(l);}
 float before=0,after=0;int crossed=0;J skipped=J::array();
 for(auto& l:limbs)for(int t=start;t<=end&&!l.pinned;t++)for(int i:l.path)if(holder(i,t)>=0){l.pinned=true;skipped.push_back(bones[l.tip].name);break;}
 // Deepest crossing of a limb at a frame, and the way out for its hand or foot.
 auto worst=[&](Limb& l,int f){
    Near deep{{},{},0};V out{};const V root=bones[l.path[0]].pos;
    for(auto s:l.shapes){const Span at=spanOf(*s);for(auto& foe:foes)for(int j=0;j<len(foe.shapes);j++){
       const Near c=nearest(at,s->r,foe.at[f][j],foe.shapes[j].r);if(c.gap>=deep.gap)continue;
       deep=c;const V home=unit(root-c.p);out=unit(c.p-c.q);
       if(Vector3Distance(c.p,c.q)<.5f||Vector3DotProduct(out,home)<-.1f)out=home; // Never out through the other side.
       // Near the shoulder the hand has to travel further to move the arm.
       out=out*(-c.gap/clamp(Vector3Distance(c.p,root)/max(1.f,Vector3Distance(bones[l.tip].pos,root)),.4f,1.f));
    }}
    return pair{deep.gap,out};
 };
 // First the limb stops where it arrives: from its last free pose it goes toward the animation's until something is in the way.
 // Only poses between two of the animation's are used, so no joint opens the wrong way and nothing comes out behind the other body.
 using Pose3=array<Q,3>;
 vector<array<Pose3,4>> own(n),held(n);vector<array<bool,4>> free(n),stopped(n);
 for(int f=0;f<n;f++){update(start+f);for(int k=0;k<4;k++){auto& l=limbs[k];stopped[f][k]=false;free[f][k]=!l.pinned&&(k<2||bones[l.tip].pos.y>ground[k-2]+5);for(int i=0;i<3;i++)own[f][k][i]=bones[l.path[i]].local.rotation;}} // A planted foot stays: the other body gives way.
 held=own;
 for(int k=0;k<4;k++){
    auto& l=limbs[k];int from=-1;float was=1;
    auto show=[&](const Pose3& a,const Pose3& b,float u){for(int i=0;i<3;i++)bones[l.path[i]].local.rotation=ufbx_quat_slerp(a[i],b[i],u);forward();};
    for(int f=0;f<n;f++){
       update(start+f);const float d=-worst(l,f).first;before=max(before,d);if(d>.1f)crossed++;
       if(!free[f][k]){from=-1;was=1;continue;}
       if(from<0){if(d<=.1f)continue;from=f-1;was=1;}
       // The free pose itself may be reached by the other: go back to an earlier one, folded further.
       int back=max(from,0);while(back>=0&&from-back<14&&free[back][k]){show(own[back][k],own[back][k],0);if(worst(l,f).first>-.1f)break;back--;}
       if(back<0||from-back>=14||!free[back][k]){from=-1;was=1;continue;} // Nowhere to wait: pushed aside below.
       from=back;
       float u=0;for(int i=1;i<=24;i++){show(own[from][k],own[f][k],i/24.f);if(worst(l,f).first<-.1f)break;u=i/24.f;}
       u=min(u,was+.34f);was=u;
       for(int i=0;i<3;i++)held[f][k][i]=ufbx_quat_slerp(own[from][k][i],own[f][k][i],u);
       stopped[f][k]=true;if(u>=1){from=-1;was=1;}
    }
 }
 // Slow down before the stop and leave it gently: a limb never jumps to where it waits. Again only between real poses, so the knee stays a hinge.
 auto apart=[](const Pose3& a,const Pose3& b){float most=0;for(int i=0;i<3;i++)most=max(most,degreesOf(mul(a[i],invQ(b[i]))));return most;};
 for(int k=0;k<4;k++)for(int way:{-1,1})for(int j=1;j<n;j++){
    const int f=way>0?j:n-1-j,from=f-way;if(!free[f][k]||!free[from][k]||!stopped[from][k])continue;
    const float w=.72f*min(1.f,apart(held[from][k],own[from][k])/25);Pose3 eased;for(int i=0;i<3;i++)eased[i]=ufbx_quat_slerp(own[f][k][i],held[from][k][i],w);
    if(const float far=apart(eased,own[f][k]);far>1&&far>apart(held[f][k],own[f][k]))held[f][k]=eased,stopped[f][k]=true;
 }
 auto rest=[&](int f){update(start+f);for(int k=0;k<4;k++)if(stopped[f][k])for(int i=0;i<3;i++)bones[limbs[k].path[i]].local.rotation=held[f][k][i];forward();};
 // Then what stays in the way of someone moving in is pushed aside, a little.
 for(int round=0;round<3;round++){
    for(int f=0;f<n;f++){
       rest(f);
       for(int k=0;k<4;k++){
          auto& l=limbs[k];if(!free[f][k])continue;
          const V base=worldPos(l.tip),pole=bendOf(l.tip);const Q turned=bones[l.tip].orientation;
          for(int pass=0;pass<24;pass++){
             if(pass||Vector3Length(l.off[f])>.01f)solve(l.tip,base+l.off[f]*(1/factor),pole,turned);
             const auto [gap,out]=worst(l,f);if(gap>-.05f)break;
             l.off[f]=body::bounded(l.off[f]+out*1.02f,k<2?20.f:8.f);
          }
       }
    }
    if(round<2)for(auto& l:limbs)for(int pass=0;pass<2;pass++){auto o=l.off;for(int f=0;f<n;f++)l.off[f]=(o[max(0,f-1)]+o[f]*2+o[min(n-1,f+1)])*.25f;} // Ease in and out, then clear what is left.
 }
 bool any=false;for(auto& l:limbs)for(V o:l.off)any=any||Vector3Length(o)>.05f;for(auto& f:stopped)for(bool b:f)any=any||b;
 J report={{"crossed_before_cm",before},{"crossed_frames",crossed}};if(!skipped.empty())report["skipped_pinned"]=skipped;
 if(any){
    vector<array<vector<ufbx_transform>,4>> solved(n);
    for(int t=start;t<=end;t++){const int f=t-start;rest(f);for(int k=0;k<4;k++){auto& l=limbs[k];if(Vector3Length(l.off[f])>.01f)solve(l.tip,worldPos(l.tip)+l.off[f]*(1/factor),bendOf(l.tip),bones[l.tip].orientation);for(int i:l.path)solved[f][k].push_back(bones[i].local);}}
    const int was=active;putLayer({name,start,end,0,0,true,false});
    for(int t=start;t<=end;t++){const int f=t-start;update(t);
       for(int k=0;k<4;k++){auto& l=limbs[k];bool near=false;for(int d:{-1,0,1}){const int g=clamp(f+d,0,n-1);near=near||stopped[g][k]||Vector3Length(l.off[g])>.01f;}if(!near)continue;
          for(int j=0;j<3;j++){bones[l.path[j]].local=solved[f][k][j];poseKey(bones[l.path[j]],t,shownPose(l.path[j],baseSample(bones[l.path[j]],t)));}}}
    report["layer"]=name;active=was;
 }
 for(int t=start;t<=end;t++){update(t);for(auto& l:limbs)after=max(after,-worst(l,t-start).first);}
 report["crossed_after_cm"]=after;update(frame);return report;
}
