// Whole-body poses: solved local offsets for every bone, in bone order.
void faceKey(string event,int t,double strength){
 validTime(t);
 if(!isfinite(strength)||strength<0||strength>1)fail("Face intensity 0-1");
 const bool blink=event=="blink";
 if(blink&&t+6>last)fail(english?"Leave six frames for a blink":"Prévoir six images pour cligner");
 auto ids=boneIndex();bool found=false;
 for(string name:{"blink_l","blink_r","brows","smile","press"}){
 bool eye=name.rfind("blink",0)==0;
 if(event!="neutral"&&event!=name&&!(blink&&eye))continue;
 if(event=="neutral"&&!ids.count("Face_"+name))continue;
 int i=findBone("Face_"+name);auto& b=bones[i];found=true;
 if(blink){
 for(auto [dt,v]:vector<pair<int,double>>{{0,0},{2,1},{3,1},{6,0}})setKey(b,t+dt,P{90*strength*v});
 }else{
 if(t>0&&track(b).empty())setKey(b,0,P{});
 setKey(b,t,P{event=="neutral"?0.:90.*strength});
 }
 }
 if(!found)fail(english?"No face controls":"Aucune commande faciale");
 update(frame);
}
using Pose=vector<P>;
struct Copied{Pose pose;int from=0;string source;};
Pose capture(int t){
 update(t);Pose out;
 for(int i=0;i<len(bones);i++)out.push_back(shownPose(i,sample(bones[i],t)));
 update(frame);return out;
}
// thigh_l, l_thigh, Thigh.L and mixamorig:LeftUpLeg all map to their right-hand names.
string otherSide(string n){
 n=lower(n);
 for(auto [a,b]:{pair<string,string>{"left","right"},{"right","left"}}){
 auto at=n.find(a);if(at!=string::npos)return n.replace(at,a.size(),b);
 }
 auto edge=[&](size_t i){return i>=n.size()||string("_.- :").find(n[i])!=string::npos;};
 for(size_t i=0;i<n.size();i++)if((n[i]=='l'||n[i]=='r')&&edge(i-1)&&edge(i+1)){n[i]=n[i]=='l'?'r':'l';break;}
 return n;
}
vector<int> twins(){
 map<string,int> lookup;vector<int> out;
 for(int i=0;i<len(bones);i++)lookup[lower(bones[i].name)]=i;
 for(int i=0;i<len(bones);i++){auto it=lookup.find(otherSide(bones[i].name));out.push_back(it==lookup.end()?i:it->second);}
 return out;
}
// Reflect each bone's change from rest in rig space, so joints with flipped local axes stay correct.
Pose mirrored(const Pose& in){
 const int n=bones.size();auto twin=twins();
 update(0,true);
 vector<JointPose> rest;
 for(int i=0;i<n;i++){rest.push_back({worldPos(i),bones[i].orientation});}
 V span{};for(int i=0;i<n;i++){V d=rest[i].pos-rest[twin[i]].pos;span=span+V{abs(d.x),abs(d.y),abs(d.z)};}
 if(Vector3Length(span)<.01f){update(frame);fail("Miroir : aucun os gauche/droite reconnu");}
 const int axis=span.x>=span.y&&span.x>=span.z?0:span.z>=span.y?2:1;
 auto restParent=[&](int i){int p=bones[i].parent;return p<0?Q{0,0,0,1}:rest[p].q;};
 for(int i=0;i<n;i++)bones[i].local=placed(bones[i],in.at(i));
 forward();
 vector<Q> turned;vector<V> moved;
 for(int i=0;i<n;i++){
 Q q=mul(bones[i].orientation,invQ(rest[i].q));
 V v=rotateV(restParent(i),part(in[i],3));
 for(int j=0;j<3;j++)if(j!=axis)q.v[j]*=-1;
 (axis==0?v.x:axis==1?v.y:v.z)*=-1;
 turned.push_back(q);moved.push_back(v);
 }
 for(int i=0;i<n;i++){
 auto& b=bones[i];V v=rotateV(invQ(restParent(i)),moved[twin[i]]);
 setWorld(i,mul(turned[twin[i]],rest[i].q));
 b.local.translation={b.rest.translation.x+v.x,b.rest.translation.y+v.y,b.rest.translation.z+v.z};
 refresh(i);
 }
 forward();
 follow();
 Pose out;
 for(int i=0;i<n;i++)out.push_back(shownPose(i,in[i]));
 update(frame);return out;
}
// Key the pose at one frame. Returns the locked bones that will keep their own position.
J paste(const Copied& c,int t,bool mirror){
 validTime(t);editable(t);
 if(c.pose.empty())fail("Copier d'abord une pose");
 if(c.source!=source||c.pose.size()!=bones.size())fail("La pose copiée vient d'un autre squelette");
 auto pose=mirror?mirrored(c.pose):c.pose;
 J locked=J::array();int keyed=0;
 for(int i=0;i<len(bones);i++){
 auto& b=bones[i];P p=pose[i],near=sample(b,t);
 if(activePin(i,t))locked.push_back(b.name);
 for(int j=0;j<3;j++)p[j]=nearTurn(p[j],near[j]);
 // A bone still at rest stays so at the start and at the copied frame.
 if(active<0&&b.keys.empty()){b.keys[0]={};if(c.from<=last)b.keys[c.from]={};}
 setKey(b,t,p);keyed++;
 }
 update(frame);return {{"keyed",keyed},{"locked",locked}};
}
// Where every finger joint bends, read from the shape of the hand itself: any body with these bones will do.
struct Finger{int bone,side,finger,rank;V axis,fan;float bent;}; // From index to pinky, then the thumb. Axes are those of the rest pose; bent: degrees it is already closed there.
vector<Finger> fingersOf(vector<Q>& rest){
 static const char* names[]={"index_0","middle_0","ring_0","pinky_0","thumb_0"};
 auto find=[](const string& n){for(int i=0;i<len(bones);i++)if(bones[i].name==n)return i;return -1;};
 vector<Finger> all;update(frame,true);rest.clear();for(auto& b:bones)rest.push_back(b.orientation);
 for(int k=0;k<2;k++){
 const string side=k?"_r":"_l";const int hand=find("hand"+side),first=find("index_01"+side),last=find("pinky_01"+side);if(hand<0||first<0||last<0)continue;
 const V across=unit(bones[first].pos-bones[last].pos); // From the little finger to the index.
 const V flat=unit(Vector3CrossProduct(across,unit(bones[first].pos-bones[hand].pos)))*(k?1.f:-1.f);
 for(int f=0;f<5;f++)for(int j=0;j<3;j++){
 const int i=find(names[f]+to_string(j+1)+side),next=find(names[f]+to_string(j+2)+side);if(i<0)continue;
 const V along=unit(f==4&&next>=0?bones[next].pos-bones[i].pos:bones[i].pos-bones[bones[i].parent].pos);
 const V palm=f==4?unit(flat*.5f-across):unit(Vector3CrossProduct(across,along))*(k?1.f:-1.f); // The thumb closes across the palm.
 const V axis=unit(Vector3CrossProduct(along,palm));float bent=!all.empty()&&j==2?all.back().bent*.6f:0; // The last joint has nothing beyond it to measure.
 if(j<2&&next>=0){const V from=perpendicularTo(bones[i].pos-bones[bones[i].parent].pos,axis),to=perpendicularTo(bones[next].pos-bones[i].pos,axis);bent=atan2f(Vector3DotProduct(Vector3CrossProduct(from,to),axis),Vector3DotProduct(from,to))*RAD2DEG;}
 all.push_back({i,k,f,j,axis,unit(Vector3CrossProduct(along,across)),clamp(bent,0.f,45.f)});
 }
 }
 update(frame);return all;
}
// Hand shapes. On the player rig local Z bends every finger toward the palm on both sides.
struct Hand{array<double,4> curl;array<P,3> thumb;}; // Curl from index to pinky: -1 straight, 0 rest, 1 closed.
const map<string,Hand> hands={
 {"relaxed",{{.08,.14,.2,.28},{}}},
 {"open",{{-1,-1,-1,-1},{{{0,-18,-14},{0,0,-12},{0,0,-12}}}}},
 {"fist",{{1,1,1,1},{{{0,0,14},{0,0,15},{0,0,8}}}}},
 {"grip",{{.62,.62,.62,.62},{{{0,-6,4},{0,0,8},{0,0,4}}}}},
 {"point",{{-1,1,1,1},{{{0,0,14},{0,0,15},{0,0,8}}}}},
};
// In a fist the thumb lies across the middle joints of the first two fingers. Small turns are tried until it does.
void foldThumb(const vector<Q>& rest,const vector<Finger>& joints,int side,map<int,P>& hand){
 array<const Finger*,3> thumb{};int id[2][2]{{-1,-1},{-1,-1}};V axis[2]{};
 for(auto& f:joints)if(f.side==side){if(f.finger==4)thumb[f.rank]=&f;else if(f.finger<2&&f.rank){id[f.finger][f.rank-1]=f.bone;axis[f.finger]=f.axis;}}
 for(auto* t:thumb)if(!t)return;for(auto& f:id)if(f[0]<0||f[1]<0)return;
 update(frame,true);for(auto& [i,p]:hand)bones[i].local=placed(bones[i],p);forward();
 V goal[2];for(int f=0;f<2;f++){const V a=bones[id[f][0]].pos,b=bones[id[f][1]].pos,along=b-a;goal[f]=(a+b)*.5f+unit(Vector3CrossProduct(along,axis[f]))*(.8f*Vector3Length(along));}
 array<double,4> turns{20,0,20,15};const array<double,4> lo{-25,-60,0,0},hi{75,60,65,60};
 auto score=[&](const array<double,4>& a){
 float e=0;for(int j=0;j<3;j++){
 auto& t=*thumb[j];const Q q=j?turn(t.axis,a[1+j]):mul(turn(t.axis,a[0]),turn(t.fan,a[1]));
 hand[t.bone]=offsets(t.bone,mul(invQ(rest[bones[t.bone].parent]),mul(q,rest[t.bone])),{});bones[t.bone].local=placed(bones[t.bone],hand[t.bone]);refresh(t.bone);e+=float(a[j]*a[j])*2e-5f;}
 const V p=bones[thumb[2]->bone].pos,tip=p+(p-bones[thumb[1]->bone].pos)*.8f;return e+Vector3DistanceSqr(p,goal[0])+Vector3DistanceSqr(tip,goal[1]);
 };
 float best=score(turns);
 for(double step:{20.,10.,5.,2.,1.})for(bool moved=true;moved;){moved=false;for(int k=0;k<4;k++)for(int way:{-1,1}){auto next=turns;next[k]=clamp(next[k]+way*step,lo[k],hi[k]);const float e=score(next);if(e<best-1e-5f){best=e;turns=next;moved=true;}}}
 score(turns);
}
map<int,P> shaped(const string& shape,const string& side,const vector<Q>& rest,const vector<Finger>& joints){
 auto& hand=hands.at(shape);map<int,P> out;
 for(auto& [bone,k,f,j,axis,fan,bent]:joints)if((k?"r":"l")==side){
 auto& b=bones[bone];
 P& p=out[bone];
 if(source!=playerProfile){
 static const double closed[5][3]={{82,96,38},{84,98,40},{84,98,40},{82,94,38},{58,24,14}},opened[]={6,8,5};
 const double c=f==4?(shape=="fist"||shape=="point"?1:shape=="grip"?.5:shape=="open"?-1:.2):hand.curl[f];
 p=offsets(bone,mul(invQ(rest[b.parent]),mul(turn(axis,c>0?c*(closed[f][j]-(f<4?bent:0)):c*opened[j]),rest[bone])),{});
 }
 else if(f==4)p=hand.thumb[j];
 else p[2]=hand.curl[f]*(hand.curl[f]>0?array<double,3>{72,66,48}:array<double,3>{10,35,22})[j];
 }
 if(source!=playerProfile&&(shape=="fist"||shape=="point"))foldThumb(rest,joints,side=="r",out);
 return out;
}
// Change over the blend frames before t, then hold. The first shape of a hand covers the whole clip.
void setHand(const string& shape,const string& side,int t,int blend){
 validTime(t);editable(t);
 if(blend<0||blend>last)fail("blend doit être entre 0 et "+to_string(last));
 if(!hands.count(shape)||(side!="l"&&side!="r"))fail("Pose de main inconnue");
 vector<Q> rest;const auto joints=fingersOf(rest);if(joints.empty())fail("Ce corps n'a pas de doigts");
 for(auto& [bone,p]:shaped(shape,side,rest,joints)){
 auto& b=bones[bone];int from=max(0,t-blend);
 if(active<0&&!b.keys.empty()&&from<t)b.keys[from]=baseSample(b,from);
 setKey(b,t,p);
 }
 update(frame);
}
