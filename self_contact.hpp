// Self contact in display centimetres. The body stays kinematic: project
// collisions onto rotations, never stretch a bone or translate the pelvis.
namespace selfcontact {
using namespace rag;
using Angles=array<V,6>;
int limb(int p){
 if(p>=ArmL&&p<=HandL)return 0;
 if(p>=ArmR&&p<=HandR)return 1;
 if(p>=ThighL&&p<=FootL)return 2;
 if(p>=ThighR&&p<=FootR)return 3;
 return -1;
}
bool eligible(int a,int b){
 int x=limb(a),y=limb(b);
 if(x==y)return false;
 if(x<0){swap(a,b);swap(x,y);}
 if(y>=0)return true;
 // Sharing a shoulder or a hip isn't a collision.
 if(a==ArmL||a==ArmR)return b!=Chest&&b!=Neck&&b!=ClavL&&b!=ClavR&&b!=Spine2;
 if(a==ThighL||a==ThighR)return b!=Hips&&b!=Spine1;
 return true;
}
struct Pair{int a,b;float allowed;};
struct Score{
 float energy=0,peak=0;int a=-1,b=-1;
};
struct Log{
 float energy=0;Score worst;int at=-1,count=0;
 void add(Score s,int t){
    energy+=s.energy;if(s.peak>.1f)count++;
    if(s.peak>worst.peak){worst=s;at=t;}
 }
 J data()const{
    J j={{"frames",count},{"peak_cm",sense::neat(worst.peak)},{"frame",at}};
    if(at>=0)j["parts"]={bones[worst.a].name,bones[worst.b].name};
    return j;
 }
};
Q rotation(V angle){
 float size=Vector3Length(angle);
 return size<1e-6f?Q{0,0,0,1}:turn(Vector3Scale(angle,1/size),size*RAD2DEG);
}
struct Joint{
 V pivot,axis;bool locked=false,stance=false,hinge=false;
 float lo=0,hi=0,ease=1; // ease: 0 on a frame where the hand or foot must stay, back to 1 a few frames away.
 V limit(V angle)const{
    if(locked)return {};
    if(hinge)return axis*clamp(Vector3DotProduct(angle,axis),lo*ease,hi*ease);
    const float free=stance?0:ease;const V swing=axis*Vector3DotProduct(angle,axis);
    return body::bounded(swing+(angle-swing)*free,Lerp(.32f,.56f,free));
 }
};
// The real surface, skin and clothes, in eight rigid pieces: trunk, head, upper arms, forearms with their hands, legs.
// A point of one piece is inside another when it lies behind the triangles nearest to it.
struct Flesh{
 enum{Trunk,Head,UpperL,UpperR,LowerL,LowerR,LegL,LegR,Count};
 struct Sample{int vertex,piece;bool hand;float allowed=0;};
 struct Grid{V lo{},hi{};int x=0,y=0,z=0;vector<int> from,verts;};
 struct Frame{array<Grid,Count> grid;unordered_map<int,pair<V,V>> at;vector<V> points;};
 const Skin* skin=nullptr;vector<int> piece;vector<char> outer,hand,rim;vector<Sample> samples;vector<vector<int>> around;
 static constexpr float cell=3,reach=10;
 // Neighbouring pieces share a joint: only the far part of a limb can hit them.
 static bool meets(int a,int b){
    auto side=[](int p){return p>=UpperL?p%2:-1;};
    if(a==b||(a<UpperL&&b<UpperL)||(a>=UpperL&&a<LegL&&b>=UpperL&&b<LegL&&side(a)==side(b)))return false;
    return true;
 }
 static int limbOf(int p){return p<UpperL?-1:p<LegL?p%2:2+p%2;}
 bool ready()const{return !samples.empty();}
 Flesh(){
    skin=scene?&sceneSkin():source==playerProfile?playerSkin():nullptr;if(!skin||skin->binds.empty())return;
    vector<int> part(bones.size());
    for(int i=0;i<len(bones);i++){
       const string& n=bones[i].name;part[i]=bones[i].parent<0?0:part[bones[i].parent];
       if(n=="neck_01"||n=="head")part[i]=Head;
       for(int k:{0,1}){const string d=k?"_r":"_l";if(n=="upperarm"+d)part[i]=UpperL+k;if(n=="lowerarm"+d)part[i]=LowerL+k;if(n=="thigh"+d)part[i]=LegL+k;}
    }
    vector<V> p,n;placeSkin(*skin,p,n);const auto ids=boneIndex(); // The caller shows the bind pose.
    surfacePass(*skin,p,n,who,true);
    around.resize(p.size());for(int t=0;t<len(skin->tris);t++)around[skin->tris[t]].push_back(t/3);
    set<array<int,4>> taken;
    for(int v=0;v<len(p);v++){
       auto& vertex=skin->verts[v];const int b=vertex.count?skin->slots[skin->binds[vertex.first].slot].bone:-1;
       const int k=b<0?0:part[b];piece.push_back(k);hand.push_back(false);
       for(int i=b;i>=0&&k>=LowerL&&k<=LowerR;i=bones[i].parent)if(bones[i].name.rfind("hand_",0)==0)hand[v]=true;
       outer.push_back(b>=0&&skin->surface[v]!=64&&!(k==Head&&skin->surface[v]==255&&!skin->fabric.empty())&&!skin->tree->covered[v]&&!around[v].empty());
       if(!outer[v]||k<UpperL)continue;
       const string d=k%2?"_r":"_l";const V a=bones[ids.at((k<LegL?"upperarm":"thigh")+d)].pos,c=bones[ids.at((k<LegL?"lowerarm":"calf")+d)].pos;
       if(k!=LowerL&&k!=LowerR&&Vector3DotProduct(p[v]-a,c-a)<.45f*Vector3LengthSqr(c-a))continue; // Armpit and hip fold on themselves.
       const float size=hand[v]?1.1f:1.8f;const V q=p[v]*(1/size);
       if(taken.insert({k,int(floorf(q.x)),int(floorf(q.y)),int(floorf(q.z))}).second)samples.push_back({v,k,bool(hand[v])});
    }
    rim.resize(p.size());for(int v=0;v<len(p);v++)for(int t:around[v])for(int k=0;k<3;k++)if(piece[skin->tris[3*t+k]]!=piece[v])rim[v]=true;
    // What already overlaps at rest, like a pouch on a thigh, is no contact.
    const Frame rest=read(p,n);for(auto& s:samples)for(int b=0;b<Count;b++)if(meets(s.piece,b))s.allowed=max(s.allowed,depth(rest,b,p[s.vertex],nullptr));
    for(auto& s:samples)if(!s.hand)s.allowed+=1; // Arms and thighs press softly, the display flattens them.
 }

 Frame read(const vector<V>& p,const vector<V>& n)const{
    Frame f;for(auto& s:samples)f.points.push_back(p[s.vertex]);
    array<vector<int>,Count> mine;
    for(int v=0;v<len(p);v++)if(outer[v])mine[piece[v]].push_back(v);
    for(int b=0;b<Count;b++){
       auto& g=f.grid[b];g.lo={1e9f,1e9f,1e9f};g.hi=g.lo*(-1.f);for(int v:mine[b])g.lo=Vector3Min(g.lo,p[v]),g.hi=Vector3Max(g.hi,p[v]);
       if(mine[b].empty())continue;
       // Only the part of it that something may touch is kept.
       V lo{1e9f,1e9f,1e9f},hi=lo*(-1.f);bool near=false;
       for(auto& s:samples)if(meets(s.piece,b)){const V q=p[s.vertex];if(q.x>g.lo.x-6&&q.x<g.hi.x+6&&q.y>g.lo.y-6&&q.y<g.hi.y+6&&q.z>g.lo.z-6&&q.z<g.hi.z+6){lo=Vector3Min(lo,q);hi=Vector3Max(hi,q);near=true;}}
       if(!near){g.x=0;continue;}
       const V pad{14,14,14};g.lo=Vector3Max(g.lo,lo-pad);g.hi=Vector3Min(g.hi,hi+pad);
       g.x=int((g.hi.x-g.lo.x)/cell)+1;g.y=int((g.hi.y-g.lo.y)/cell)+1;g.z=int((g.hi.z-g.lo.z)/cell)+1;if(g.x<1||g.y<1||g.z<1){g.x=0;continue;}
       vector<pair<int,int>> in;for(int v:mine[b]){const V q=(p[v]-g.lo)*(1/cell);if(q.x<0||q.y<0||q.z<0||q.x>=g.x||q.y>=g.y||q.z>=g.z)continue;in.push_back({int(q.x)+g.x*(int(q.y)+g.y*int(q.z)),v});}
       sort(in.begin(),in.end());g.from.assign(g.x*g.y*g.z+1,0);for(auto& [c,v]:in){g.from[c+1]++;g.verts.push_back(v);for(int t:around[v])for(int k=0;k<3;k++){const int u=skin->tris[3*t+k];f.at.emplace(u,pair{p[u],n[u]});}}
       for(int c=0;c<g.x*g.y*g.z;c++)g.from[c+1]+=g.from[c];
    }
    return f;
 }
 // The vertex of piece b nearest to q, -1 when none is within reach.
 int nearest(const Frame& f,int b,V q,float& near)const{
    auto& g=f.grid[b];int best=-1;near=reach*reach;if(!g.x)return best;
    const V c=(q-g.lo)*(1/cell);const int x=clamp(int(c.x),0,g.x-1),y=clamp(int(c.y),0,g.y-1),z=clamp(int(c.z),0,g.z-1);
    for(int ring=0;ring*cell<reach&&(best<0||(ring-1)*cell*((ring-1)*cell)<near);ring++)
       for(int k=max(0,z-ring);k<=min(g.z-1,z+ring);k++)for(int j=max(0,y-ring);j<=min(g.y-1,y+ring);j++)for(int i=max(0,x-ring);i<=min(g.x-1,x+ring);i++){
          if(max({abs(i-x),abs(j-y),abs(k-z)})!=ring)continue;
          const int at=i+g.x*(j+g.y*k);for(int u=g.from[at];u<g.from[at+1];u++){const float d=Vector3DistanceSqr(f.at.at(g.verts[u]).first,q);if(d<near)near=d,best=g.verts[u];}
       }
    return best;
 }
 // The pieces a hand touches, as bits. One that is buried in a piece does not count: it has to come out.
 int touches(const Frame& f,int k)const{
    int out=0;
    for(int b=0;b<Count;b++)if(meets(LowerL+k,b)){
       bool touch=false,buried=false;
       for(int i=0;i<len(samples);i++)if(samples[i].hand&&samples[i].piece==LowerL+k){
          float near;const int v=nearest(f,b,f.points[i],near);touch|=v>=0&&near<2.25f;
          buried|=b!=LowerR-k&&depth(f,b,f.points[i],nullptr)>4;
       }
       if(touch&&!buried)out|=1<<b;
    }
    return out;
 }
 // How deep q is inside piece b, 0 outside, and the shortest way out. touched: the vertex next to it.
 float depth(const Frame& f,int b,V q,V* out,int* touched=nullptr)const{
    auto& g=f.grid[b];if(!g.x||q.x<g.lo.x||q.y<g.lo.y||q.z<g.lo.z||q.x>g.hi.x||q.y>g.hi.y||q.z>g.hi.z)return 0;
    float near;const int best=nearest(f,b,q,near);
    if(best<0||rim[best])return 0; // Where a piece is cut open there is no inside.
    if(Vector3DotProduct(q-f.at.at(best).first,f.at.at(best).second)>-.4f*sqrtf(near))return 0;
    // From the nearest point to the nearest triangle around it.
    V hit=f.at.at(best).first;float d=near;
    for(int t:around[best]){
       auto& [pa,na]=f.at.at(skin->tris[3*t]);auto& [pb,nb]=f.at.at(skin->tris[3*t+1]);auto& [pc,nc]=f.at.at(skin->tris[3*t+2]);
       const V u=pb-pa,v=pc-pa,m=Vector3CrossProduct(u,v),w=q-pa;const float mm=Vector3LengthSqr(m);if(mm<1e-9f)continue;
       const float r=Vector3DotProduct(Vector3CrossProduct(w,v),m)/mm,s=Vector3DotProduct(Vector3CrossProduct(u,w),m)/mm;
       if(r<0||s<0||r+s>1)continue;const V e=pa+u*r+v*s;if(const float l=Vector3DistanceSqr(e,q);l<d)d=l,hit=e;
    }
    if(out)*out=hit-q;if(touched)*touched=best;return sqrtf(d);
 }
};
struct Pose{
 Flesh::Frame flesh;
 bool legsTouch=false,legsHold=false;V feet{}; // feet: the right one seen from the left one.
 array<int,2> touch{},hold{}; // Per hand, the pieces it touches and those it rests on.
 array<vector<V>,2> seen; // Each hand as seen from the bones it may rest on.
 array<Joint,6> joint;
 vector<Span> original;
 array<Span,Flesh::Count> core; // The bone line inside each piece.
 Angles angle{};
 Score before;
};
struct Solver{
 vector<Shape> shapes;
 vector<Pair> pairs;
 vector<Span> loc;
 int root[4],tip[4];float ground[2];vector<sense::Sole> soles;
 Flesh flesh;float skinGap=.4f;vector<V> verts,normals;
 // tolerance is for the real surface; the rounded volumes of a body without one need more.
 Solver(float tolerance):shapes(shapesOf()),flesh(),skinGap(tolerance){
    tolerance=tolerance+.85f;
    // Bind individual phalanges instead of moving a single rigid proxy
    // with the middle finger. Curling fingers now changes the envelope.
    vector<Q> restTurns;auto digits=fingersOf(restTurns);
    update(0,true); // fingersOf restores the cursor. Calibrate only on bind pose.
    auto ids=boneIndex();
    for(auto& d:digits){
       int i=d.bone;
       shapes.erase(remove_if(shapes.begin(),shapes.end(),[&](const Shape& s){return s.bone==i;}),shapes.end());
       int next=d.rank<2?firstChild(i):-1;
       V direction=next>=0?bones[next].pos-bones[i].pos:
          (bones[i].pos-bones[bones[i].parent].pos)*.72f;
       if(Vector3Length(direction)<.01f)continue;
       string suffix=d.side?"_r":"_l";
       float width=Vector3Distance(bones[ids.at("index_01"+suffix)].pos,bones[ids.at("pinky_01"+suffix)].pos);
       float radius=clamp(width*.16f,.6f,1.35f)*(d.finger==4?1.12f:1.f);
       shapes.push_back({d.side?HandR:HandL,i,{},rotateV(invQ(restTurns[i]),direction),radius});
    }
    loc.resize(shapes.size());
    for(int k=0;k<4;k++){
       string side=k%2?"_r":"_l";
       tip[k]=findBone((k<2?"hand":"foot")+side);
       root[k]=chain(tip[k])[0];
       if(k>=2){
          ground[k-2]=bones[tip[k]].pos.y;
          soles.emplace_back(tip[k]);
       }
    }
    for(int i=0;i<len(shapes);i++)for(int j=0;j<i;j++){
       auto& a=shapes[i];auto& b=shapes[j];
       if(!eligible(a.part,b.part)||a.bone==b.bone)continue;
       auto rest=nearest(spanOf(a),a.r,spanOf(b),b.r);
       // Rounded joint ends can overlap at rest. Only excess counts.
       // A fingertip may be thinner than the body contact tolerance.
       float allowance=min(tolerance,.4f*min(a.r,b.r));
       pairs.push_back({i,j,max(0.f,-rest.gap)+allowance});
    }
 }
 // What a hand can rest on: the other arm first, then the legs, the head and the trunk.
 vector<pair<int,int>> supports(int k)const{
    vector<pair<int,int>> out;const string d=k?"_l":"_r";using F=Flesh;
    for(auto& [n,piece]:vector<pair<string,int>>{{"hand"+d,F::LowerR-k},{"lowerarm"+d,F::LowerR-k},{"upperarm"+d,F::UpperR-k},{"thigh_l",F::LegL},{"calf_l",F::LegL},{"thigh_r",F::LegR},{"calf_r",F::LegR},{"head",F::Head},{"spine_03",F::Trunk},{"pelvis",F::Trunk}})out.push_back({findBone(n),piece});
    return out;
 }
 // A resting hand stays where it is: only the elbow swings around the line from the shoulder to the wrist.
 static void rest(Pose& p,array<int,2> hold,bool legs){
    p.hold=hold;p.legsHold=legs;for(int k:{0,1})if(hold[k]){p.joint[k].stance=true;p.joint[4+k].locked=true;}
 }
 Pose capture(int t,int preserve){
    update(t);Pose p;
    for(auto& s:shapes)p.original.push_back(spanOf(s));
    auto line=[&](int b,const string& x,const string& y){p.core[b]={bones[findBone(x)].pos,bones[findBone(y)].pos};};
    line(Flesh::Trunk,"pelvis","neck_01");line(Flesh::Head,"neck_01","head");
    for(int k:{0,1}){const string d=k?"_r":"_l";line(Flesh::UpperL+k,"upperarm"+d,"lowerarm"+d);line(Flesh::LowerL+k,"lowerarm"+d,"hand"+d);line(Flesh::LegL+k,"thigh"+d,"calf"+d);}
    if(flesh.ready()){placeSkin(*flesh.skin,verts,normals);p.flesh=flesh.read(verts,normals);
       for(int k:{0,1})p.touch[k]=flesh.touches(p.flesh,k);
       for(int i=0;i<len(flesh.samples);i++)if(flesh.samples[i].piece==Flesh::LegL)p.legsTouch|=flesh.depth(p.flesh,Flesh::LegR,p.flesh.points[i],nullptr)>0;}
    p.feet=rotateV(invQ(bones[tip[2]].orientation),bones[tip[3]].pos-bones[tip[2]].pos);
    for(int k:{0,1})for(auto [b,piece]:supports(k)){auto& a=bones[b];p.seen[k].push_back(rotateV(invQ(a.orientation),bones[tip[k]].pos-a.pos));}
    for(int k=0;k<4;k++){
       auto& j=p.joint[k];j.pivot=bones[root[k]].pos;
       j.axis=unit(bones[tip[k]].pos-j.pivot);
       j.locked=(preserve&(1<<k))||holder(tip[k],t)>=0;
       if(k<2)j.stance=bones[tip[k]].pos.y<7; // It leans on the floor.
       if(k>=2){
          j.stance=bones[tip[k]].pos.y<=ground[k-2]+8;
          for(auto v:soles[k-2].read())if(v.y*factor<2.5f)j.stance=true;
       }
       if(k<2){
          auto& elbow=p.joint[4+k];
          elbow.pivot=bones[chain(tip[k])[1]].pos;
          V upper=unit(elbow.pivot-j.pivot),lower=unit(bones[tip[k]].pos-elbow.pivot);
          V axis=Vector3CrossProduct(upper,lower);
          elbow.axis=unit(axis);elbow.hinge=true;
          elbow.locked=j.locked||j.stance||Vector3Length(axis)<.03f;
          float flex=acosf(clamp(Vector3DotProduct(upper,lower),-1.f,1.f));
          elbow.lo=max(-.55f,-flex);elbow.hi=max(0.f,min(.55f,2.52f-flex));
       }
    }
    return p;
 }
 // Compute a simultaneous angular correction with the point Jacobian
 // (lever cross normal). Resolve both sides together to avoid order bias.
 Score score(const Pose& p,const Angles& ang,Angles* step=nullptr){
    Q q[6];for(int k=0;k<6;k++)q[k]=rotation(ang[k]);
    for(int i=0;i<len(shapes);i++){
       int k=limb(shapes[i].part);loc[i]=p.original[i];
       if(k<0)continue;
       if(p.joint[k].stance&&(shapes[i].part==FootL||shapes[i].part==FootR))continue;
       if(k<2&&shapes[i].part!=ArmL&&shapes[i].part!=ArmR){
          V e=p.joint[4+k].pivot;
          for(V& v:loc[i])v=e+rotateV(q[k+4],v-e);
       }
       V home=p.joint[k].pivot;
       for(V& v:loc[i])v=home+rotateV(q[k],v-home);
    }
    Score s;float denom[6]{};
    // One contact: the way out turns the joints of its limb.
    auto push=[&](int k,bool lower,V at,V dir,float d){
       if(k<0)return;
       auto& l=p.joint[k];if(l.locked)return;
       V arm=at-l.pivot,g=Vector3CrossProduct(arm,dir);
       if(k<2&&lower&&!p.joint[k+4].locked){
          auto& elbow=p.joint[4+k];
          V e=l.pivot+rotateV(q[k],elbow.pivot-l.pivot);
          float gradient=Vector3DotProduct(rotateV(q[k],elbow.axis),Vector3CrossProduct(at-e,dir));
          (*step)[k+4]+=elbow.axis*(d*d*gradient*.75f);
          denom[k+4]+=d*(gradient*gradient+64);
       }
       if(l.stance)g=l.axis*Vector3DotProduct(l.axis,g);
       else if(k<2&&!lower){const V swing=l.axis*Vector3DotProduct(l.axis,g);g=swing+(g-swing)*.3f;} // The elbow gives way before the hand leaves its path.
       float norm=Vector3DotProduct(g,g);
       if(norm<1.f)return;
       (*step)[k]+=g*(d*d);denom[k]+=d*(norm+16);
    };
    auto finish=[&]{if(step)for(int k=0;k<6;k++)(*step)[k]=body::bounded(Vector3Scale((*step)[k],1/max(.001f,denom[k])),.14f);return s;};
    if(flesh.ready()){
       using F=Flesh;
       auto shown=[&](int piece,V v){const int k=F::limbOf(piece);if(k<0)return v;if(piece==F::LowerL||piece==F::LowerR){V e=p.joint[4+k].pivot;v=e+rotateV(q[k+4],v-e);}return p.joint[k].pivot+rotateV(q[k],v-p.joint[k].pivot);};
       auto back=[&](int piece,V v){const int k=F::limbOf(piece);if(k<0)return v;v=p.joint[k].pivot+rotateV(invQ(q[k]),v-p.joint[k].pivot);if(piece==F::LowerL||piece==F::LowerR){V e=p.joint[4+k].pivot;v=e+rotateV(invQ(q[k+4]),v-e);}return v;};
       static const char* names[]={"spine_03","head","upperarm_l","upperarm_r","hand_l","hand_r","calf_l","calf_r"};
       for(int i=0;i<len(flesh.samples);i++){
          auto& m=flesh.samples[i];const V at=shown(m.piece,p.flesh.points[i]);
          for(int b=0;b<F::Count;b++)if(F::meets(m.piece,b)){
             V out;int touched=0;const float d=flesh.depth(p.flesh,b,back(b,at),&out,&touched)-m.allowed-skinGap;
             if(d<=0)continue;
             if(p.legsHold&&m.piece>=F::LegL&&b>=F::LegL)continue;
             auto rests=[&](int arm,bool hand,int on){return (arm==F::LowerL||arm==F::LowerR)&&(hand||on>=F::LegL)&&p.hold[arm-F::LowerL]&(1<<on);};
             if(rests(m.piece,m.hand,b)||rests(b,flesh.hand[touched],m.piece))continue;
             s.energy+=d*d;if(d>s.peak){s.peak=d;s.a=findBone(names[m.piece]);s.b=findBone(names[b]);}
             if(!step)continue;
             // Out by the nearest skin, and away from the bone inside: all the points of a sunken limb leave by the same side.
             V to=back(b,at)+out;to=shown(b,to)-at;V core=away(p,b,back(b,at));core=shown(b,back(b,at)+core)-at;
             const V n=unit(unit(to)+core*.8f);
             push(F::limbOf(m.piece),m.piece==F::LowerL||m.piece==F::LowerR,at,n,d);push(F::limbOf(b),b==F::LowerL||b==F::LowerR,at,n*(-1.f),d);
          }
       }
       return finish();
    }
    for(auto [i,j,allow]:pairs){
       auto& a=shapes[i];auto& b=shapes[j];
       float margin=a.r+b.r-allow;
       if(margin<=0)continue;
       auto apart=[&](float x,float y,float u,float v){
          return max(x,y)+margin<min(u,v)||max(u,v)+margin<min(x,y);
       };
       auto& x=loc[i];auto& y=loc[j];
       if(apart(x[0].y,x[1].y,y[0].y,y[1].y)||apart(x[0].x,x[1].x,y[0].x,y[1].x)||
          apart(x[0].z,x[1].z,y[0].z,y[1].z))continue;
       auto c=nearest(loc[i],a.r,loc[j],b.r);
       float d=-c.gap-allow;if(d<=0)continue;
       s.energy+=d*d;
       if(d>s.peak){s.peak=d;s.a=a.bone;s.b=b.bone;}
       if(!step)continue;
       V n=c.p-c.q;
       if(Vector3Length(n)<.05f){
          n=Vector3CrossProduct(loc[i][1]-loc[i][0],loc[j][1]-loc[j][0]);
          if(Vector3Length(n)<.01f)n={0,0,1};
          if(n.z<0)n=n*(-1.f);
       }
       n=unit(n);
       auto lower=[](int part){return part!=ArmL&&part!=ArmR;};
       push(limb(a.part),lower(a.part),c.p,n,d);push(limb(b.part),lower(b.part),c.q,n*(-1.f),d);
    }
    return finish();
 }
 // From the bone inside piece b to v, as a direction.
 V away(const Pose& p,int b,V v)const{
    auto& c=p.core[b];const V d=c[1]-c[0];const float u=clamp(Vector3DotProduct(v-c[0],d)/max(1e-4f,Vector3LengthSqr(d)),0.f,1.f);return unit(v-c[0]-d*u);
 }
 void relax(Pose& p,int iterations){
    for(int pass=0;pass<iterations;pass++){
       Angles step{};Score old=score(p,p.angle,&step);
       if(old.peak<.06f)return;
       bool changed=false;
       for(float gain:{1.f,.5f,.2f}){
          Angles next;
          for(int k=0;k<6;k++)next[k]=p.joint[k].limit(p.angle[k]+step[k]*gain);
          auto test=score(p,next);
          if(test.energy<old.energy-.0001f&&test.peak<=old.peak+.05f){
             p.angle=next;changed=true;break;
          }
       }
       if(!changed)return;
    }
 }
};
// Frames of a path that stays put for half a second.
vector<char> steady(const vector<V>& path){
 const int n=len(path);vector<char> out(n,true);
 for(int i=0;i<n;i++)for(int j=max(0,i-7);j<=min(n-1,i+7);j++)if(Vector3Distance(path[j],path[i])>3.5f)out[i]=false;
 return out;
}
// Frames where the legs rest on each other: soles together, ankles crossed.
vector<char> legsAtRest(const vector<Pose>& poses){
 const int n=len(poses);vector<V> path;for(auto& p:poses)path.push_back(p.feet);
 auto out=steady(path);
 for(int i=0;i<n;i++){bool touch=false;for(int j=max(0,i-7);j<=min(n-1,i+7);j++)touch|=poses[j].legsTouch;if(!touch)out[i]=false;}
 return out;
}
// Per frame, what each hand rests on: a club held with the other hand, a foot, a knee, a hip.
vector<array<int,2>> holds(const Solver& solver,const vector<Pose>& poses){
 const int n=len(poses);vector<array<int,2>> out(n);
 for(int k:{0,1}){
    const auto on=solver.supports(k);
    for(int b=0;b<len(on);b++){
       vector<V> path;for(auto& p:poses)path.push_back(p.seen[k][b]);
       const auto still=steady(path);const int bit=1<<on[b].second;
       if(!b)for(int i=0;i<n;i++){ // Two hands on one club shift a little in a fast swing.
          int apart=0;for(int j=max(0,i-7);j<=min(n-1,i+7);j++)apart+=Vector3Length(path[j])>=17;
          if(apart<3)out[i][k]|=bit; // A filmed grip opens for a frame or two at the impact.
       }
       for(int i=0;i<n;i++)if(still[i]){
          bool near=false;
          for(int j=max(0,i-7);j<=min(n-1,i+7);j++)near|=(poses[j].touch[k]&bit)!=0;
          if(near)out[i][k]|=bit;
       }
    }
 }
 for(auto& h:out)if((h[0]>>Flesh::LowerR|h[1]>>Flesh::LowerL)&1)h[0]|=1<<Flesh::LowerR,h[1]|=1<<Flesh::LowerL; // Holding hands is mutual.
 return out;
}
// Each correction holds for a tenth of a second around its frame, fades over a fifth, then the whole curve is rounded.
void smooth(vector<Angles>& a){
 const int n=len(a);auto wide=a;
 for(int i=0;i<n;i++)for(int k=0;k<6;k++){
    float best=0;for(int j=max(0,i-8);j<=min(n-1,i+8);j++){const float g=clamp((9-abs(i-j))/6.f,0.f,1.f),l=Vector3Length(a[j][k])*g;if(l>best)best=l,wide[i][k]=a[j][k]*g;}
 }
 for(int round=0;round<8;round++){
    const auto old=wide;for(int i=0;i<n;i++)for(int k=0;k<6;k++)wide[i][k]=(old[max(0,i-1)][k]+old[i][k]*2.f+old[min(n-1,i+1)][k])*.25f;
 }
 a=wide;
}
// grip: the frames where both hands hold one thing, when another body has already told.
J fix(int start,int end,float tolerance,int preserve=0,const vector<array<int,2>>* grip=nullptr){
 validTime(start);validTime(end);if(start>end||!isfinite(tolerance)||tolerance<0||tolerance>5)fail("Invalid interval or contact tolerance");
 sense::RestorePose reset;
 Solver solver(tolerance);
 vector<Pose> poses;Log before,after;
 int n=end-start+1;
 for(int t=start;t<=end;t++){
    poses.push_back(solver.capture(t,preserve));
 }
 auto held=holds(solver,poses);if(grip)for(int i=0;i<n;i++)for(int k:{0,1})held[i][k]|=(*grip)[i][k]&(1<<Flesh::LowerL|1<<Flesh::LowerR);
 const auto legs=legsAtRest(poses);for(int i=0;i<n;i++)Solver::rest(poses[i],held[i],legs[i]);
 for(int i=0;i<n;i++)for(int k=0;k<4;k++)if(poses[i].joint[k].stance||poses[i].joint[k].locked)for(int j=max(0,i-9);j<=min(n-1,i+9);j++){
    const float e=abs(i-j)/10.f;auto& o=poses[j].joint;o[k].ease=min(o[k].ease,e);if(k<2)o[k+4].ease=min(o[k+4].ease,e);
 }
 for(int t=start;t<=end;t++){
    auto& p=poses[t-start];
    p.before=solver.score(p,p.angle);before.add(p.before,t);
    if(p.before.peak>.1f){
       // Use the previous exit direction through a crossing if it still
       // improves this pose. Otherwise solve from the unmodified pose.
       if(t>start){
          Angles seed=poses[t-start-1].angle;
          for(int k=0;k<6;k++)seed[k]=p.joint[k].limit(seed[k]*.75f);
          auto test=solver.score(p,seed);
          if(test.energy<p.before.energy&&test.peak<p.before.peak)p.angle=seed;
       }
       solver.relax(p,14);
    }
 }
 J out={{"before",before.data()},{"after",before.data()},{"satisfied",false},{"tolerance_cm",tolerance}};
 if(!before.count){out["reason"]="No penetration above tolerance";return out;}
 // A limb clears a contact a little before it happens and comes back a little after, without a jerk.
 vector<Angles> done(n);
 for(int pass=0;pass<2;pass++){
    vector<Angles> more(n);
    for(int i=0;i<n;i++){
       auto& p=poses[i];
       if(pass)solver.relax(p,6);
       else for(float g:{.35f,.6f,.8f}){ // As little as it takes.
          Angles less=p.angle;for(auto& v:less)v=v*g;
          if(solver.score(p,less).peak<=max(.3f,solver.score(p,p.angle).peak+.1f)){p.angle=less;break;}
       }
       for(int k=0;k<6;k++)more[i][k]=p.angle[k]-done[i][k];
    }
    smooth(more);
    for(int i=0;i<n;i++)for(int k=0;k<6;k++)done[i][k]=poses[i].angle[k]=poses[i].joint[k].limit(done[i][k]+more[i][k]);
 }
 string name=freeName("Self contact",layers);int was=active;
 putLayer({name,start,end,0,0,true,false});int changed=0;
 bool used[4]{};
 auto turned=[](const Pose& p,int k){return Vector3Length(p.angle[k])>.0001f||(k<2&&Vector3Length(p.angle[k+4])>.0001f);};
 for(auto& p:poses)for(int k=0;k<4;k++)if(turned(p,k))used[k]=true;
 // The skin bends where the solver turns rigid pieces. Around a frame that ends up worse the turn fades to a half, then to nothing; the others keep theirs.
 bool safe=true;
 for(int round=0;round<7;round++){
    changed=0;after=Log{};safe=true;
    for(int i=0;i<n;i++){
       int t=start+i;auto& p=poses[i];layers[active].on=false;update(t);layers[active].on=true;
       bool touched=false;
       for(int k=0;k<4;k++)if(used[k]){
          int a=solver.root[k],c=solver.tip[k];
          int mid=chain(c)[1];
          if(turned(p,k)&&!p.joint[k].locked){
             Q held=bones[c].orientation;
             if(k<2)setWorld(mid,mul(rotation(p.angle[k+4]),bones[mid].orientation));
             setWorld(a,mul(rotation(p.angle[k]),bones[a].orientation));forward();
             if(p.joint[k].stance){setWorld(c,held);forward();}
             touched=true;
          }
          for(int j:{a,mid,c}){
             if(p.joint[k].locked)editTrack(bones[j])[t]=P{};
             else poseKey(bones[j],t,shownPose(j,baseSample(bones[j],t)));
          }
       }
       changed+=touched;
    }
    // Verify baked local keys including locks and other layers.
    vector<char> bad(n);
    for(int i=0;i<n;i++){
       auto p=solver.capture(start+i,preserve);Solver::rest(p,held[i],legs[i]);auto s=solver.score(p,p.angle);after.add(s,start+i);
       if(s.peak>max(.8f,poses[i].before.peak+.13f)){bad[i]=true;safe=false;} // Under a centimetre the flesh gives way.
    }
    if(safe)break;
    for(int i=0;i<n;i++){
       float drop=0;for(int j=max(0,i-9);j<=min(n-1,i+9);j++)if(bad[j])drop=max(drop,min(1.f,(10-abs(i-j))/7.f));
       for(V& v:poses[i].angle)v=v*(1-drop*(round>1?1.f:.5f));
    }
 }
 if(!safe||!changed||after.energy>=before.energy-.01f){
    dropLayer(active);active=was;out["reason"]="No safe improvement within joint and lock limits";return out;
 }
 out["layer"]=name;out["after"]=after.data();out["satisfied"]=true;out["corrected_frames"]=changed;
 out["resolved"]=after.count==0;return out;
}
J request(const J& req){
 if(!req.at("revision").is_null()&&req["revision"]!=revision)fail("Observe the new revision first");
 if(!req.value("actor","").empty()&&req.at("actor")!=cast[who].name)fail("Selected character changed");
 int mask=0;for(auto& v:req.at("preserve")){
    string s=v;int k=s=="hand_l"?0:s=="hand_r"?1:s=="foot_l"?2:s=="foot_r"?3:-1;
    if(k<0)fail("Unknown limb");mask|=1<<k;
 }
 return fix(req.at("start"),req.at("end").is_null()?last:req.at("end").get<int>(),req.at("tolerance_cm"),mask);
}
}
