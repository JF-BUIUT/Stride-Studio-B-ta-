// Hands that live. 64 hand motions in hands.bin, made by research/build_hands.py from Handcraft (c) kevintngo, MIT License.
namespace hand{
using Row=array<int16_t,49>; // The directions of 15 finger segments in the frame of the hand, index to pinky then thumb, and the turn of the wrist.
using Shape=array<V,15>;
struct Clip{string name,what,group;int frames,at;bool loop;};
struct Pack{string source;vector<Clip> clips;vector<Row> rows;};
const Pack& pack(){
 static const Pack all=[]{
  ifstream f("hands.bin",ios::binary);char magic[4]{};uint32_t size=0;f.read(magic,4);f.read((char*)&size,4);if(!f||string(magic,4)!="HAN1"||size>1<<20)fail("Missing or unreadable hands.bin beside Stride.exe");
  string text(size,0);f.read(text.data(),size);const J j=J::parse(text);Pack p;p.source=j.at("source");for(Row r;f.read((char*)r.data(),sizeof r);)p.rows.push_back(r);
  for(auto& c:j.at("clips")){Clip x{c.at("name"),c.at("what"),c.at("group"),c.at("frames"),c.at("at"),c.at("loop")};if(x.frames<2||x.at<0||x.at+x.frames>len(p.rows))fail("Damaged hands.bin");p.clips.push_back(x);}
  return p;
 }();return all;
}
const Clip& named(const string& name){string all;for(auto& c:pack().clips){if(c.name==name)return c;all+=" "+c.name;}fail("Unknown hand motion "+name+". There are:"+all);}
Shape shapeOf(const Row& r){Shape s;for(int i=0;i<15;i++)s[i]={r[3*i]/32767.f,r[3*i+1]/32767.f,r[3*i+2]/32767.f};return s;}
// The fingers of one side of the selected character, whatever its proportions.
struct Fit{
 int side,hand=-1;vector<Q> rest;vector<Finger> joints;V along,across,out;array<V,15> straight;array<V,3> thumb; // The thumb of a fist, folded over the fingers of this very hand.
 explicit Fit(int k):side(k){
  for(auto& f:fingersOf(rest))if(f.side==k)joints.push_back(f);if(joints.size()!=15){joints.clear();return;}
  update(0,true);auto at=[&](int f,int j){return bones[joints[3*f+j].bone].pos;};hand=findBone(k?"hand_r":"hand_l");
  along=unit(at(1,0)-bones[hand].pos);across=unit(perpendicularTo(at(0,0)-at(3,0),along));out=Vector3CrossProduct(along,across)*(k?-1.f:1.f);
  for(int i=0;i<15;i++)straight[i]=i%3<2?unit(bones[joints[i+1].bone].pos-bones[joints[i].bone].pos):rotateV(turn(joints[i].axis,joints[i].bent),straight[i-1]);
  for(auto& [i,p]:shaped("fist",k?"r":"l",rest,joints))bones[i].local=placed(bones[i],p);forward();
  for(int j=0;j<3;j++){const int b=joints[12+j].bone;const V d=rotateV(mul(bones[b].orientation,invQ(rest[b])),straight[12+j]);thumb[j]={Vector3DotProduct(d,along),Vector3DotProduct(d,across),Vector3DotProduct(d,out)};}
  update(frame);
 }
 V in(V v) const{return along*v.x+across*v.y+out*v.z;}
 // Every segment takes its direction by the shortest way from where the one before leaves it.
 void key(int t,const Shape& s) const{
  Q before;for(int i=0;i<15;i++){const int b=joints[i].bone;if(i%3==0)before={0,0,0,1};const Q now=mul(alignV(rotateV(before,straight[i]),in(s[i])),before);
   poseKey(bones[b],t,offsets(b,mul(invQ(mul(before,rest[bones[b].parent])),mul(now,rest[b])),baseSample(bones[b],t)));before=now;}
 }
};
// How far each finger is closed for a shape the rest of Stride knows, and how much more it closes under effort: -1 flat, 0 at rest, 1 clenched.
struct Hold{array<float,5> closed;float effort;};
const map<string,Hold> holds={{"open",{{-.9f,-.9f,-.9f,-.9f,-.8f},.05f}},{"relaxed",{{.02f,.03f,.05f,.07f,.02f},.22f}},{"grip",{{.5f,.52f,.54f,.56f,.5f},.12f}},{"fist",{{.66f,.7f,.73f,.76f,.68f},.3f}},{"point",{{-.75f,.7f,.74f,.78f,.62f},.2f}}};
// From flat (Halt) through rest to clenched (Resolve), each finger on its own.
Shape blend(const array<float,5>& closed,const array<V,3>& thumb){
 static const array<Shape,2> flat=[]{auto open=[](const Row& r){int s=0;for(int f=0;f<4;f++)s+=r[9*f]+r[9*f+3];return s;};const Clip& c=named("Halt");auto* r=&pack().rows[c.at];return array<Shape,2>{shapeOf(*max_element(r,r+c.frames,[&](auto& a,auto& b){return open(a)<open(b);})),shapeOf(pack().rows[named("Resolve").at+20])};}();
 const Row* close=&pack().rows[named("Resolve").at+20];Shape s; // Closes over 36 frames from there.
 for(int f=0;f<5;f++){const float c=clamp(closed[f],-1.f,1.f),u=max(0.f,c)*36;const int k=min(35,int(u));const Shape a=shapeOf(close[k]),b=shapeOf(close[k+1]);
  for(int i=3*f;i<3*f+3;i++)s[i]=unit(c<0?flat[1][i]*(1+c)-flat[0][i]*c:a[i]*(1-u+k)+b[i]*(u-k));}
 const float c=max(0.f,closed[4]);for(int j=0;j<3;j++)s[12+j]=unit(s[12+j]*(1-c*c)+thumb[j]*(c*c));
 return s;
}
// Fingers never hold still: they tighten when the arm is thrown or stopped, trail behind the palm, close from the little finger on, and breathe.
// shapes: the hold from each frame on, for this side; the change takes 8 frames.
void live(int side,int from,int to,const map<int,string>& shapes){
 const Fit fit(side);if(fit.joints.empty()||shapes.empty())return;
 const int hip=findBone("pelvis"),n=to-from+1;vector<V> at,out;vector<float> effort(n),drag(n);
 for(int t=from;t<=to;t++){update(t);at.push_back((worldPos(fit.hand)-worldPos(hip))*factor);out.push_back(rotateV(mul(bones[fit.hand].orientation,invQ(fit.rest[fit.hand])),fit.out));}
 for(int i=2;i<n-2;i++){const V a=(at[i+2]-at[i]*2+at[i-2])*(900/4.f);const float e=clamp((Vector3Length(a)-700)/4300,0.f,1.f);effort[i]=e*e*(3-2*e);drag[i]=clamp(Vector3DotProduct(a,out[i])/20000,-.12f,.12f);}
 for(int i=n-2;i>=0;i--)effort[i]=max(effort[i],effort[i+1]*.6f); // The hand gets ready a little before,
 for(int i=1;i<n;i++)effort[i]=max(effort[i],effort[i-1]*.88f); // and lets go slowly.
 auto of=[&](const vector<float>& v,float i){i=clamp(i,0.f,n-1.f);const int k=min(int(i),n-2);return n<2?v[0]:v[k]+(v[k+1]-v[k])*(i-k);};
 for(int t=from;t<=to;t++){
  auto next=shapes.upper_bound(t);const Hold& now=holds.at((next==shapes.begin()?next:prev(next))->second);array<float,5> closed;
  for(int f=0;f<5;f++){
   const float late=f==4?1.f:1.8f-.6f*f,i=t-from-late,beat=t*.033f+side*2.1f+f*.45f;float c=now.closed[f],gain=now.effort;
   if(next!=shapes.end()&&next!=shapes.begin()&&next->first-t<8){float u=(8-(next->first-t))/8.f;u=u*u*(3-2*u);const Hold& then=holds.at(next->second);c+=(then.closed[f]-c)*u;gain+=(then.effort-gain)*u;}
   closed[f]=c+gain*of(effort,i)-of(drag,i-1)*gain*3+(c<-.5f?.02f:.045f)*(sinf(2.1f*beat)+.6f*sinf(3.7f*beat+1));
  }
  fit.key(t,blend(closed,fit.thumb));
 }
 update(frame);
}
// One of the 64 motions, or "alive" with a shape to come back to, on one or both hands, as a layer.
J play(const J& req){
 const string name=req.at("motion"),side=req.at("side"),shape=req.at("shape");const bool alive=name=="alive";const int start=req.at("start");validTime(start);
 if(!holds.count(shape))fail("Unknown hand shape "+shape);const Clip* c=alive?nullptr:&named(name);
 const int end=req.at("end").is_null()?alive?last:min(last,start+c->frames-1):req.at("end").get<int>();validTime(end);if(end-start<8)fail("A hand motion needs at least 9 frames: "+to_string(end-start+1)+" fit here");
 const int fade=min(6,(end-start)/3);putLayer({freeName("Hand "+name,layers),start,end,start?fade:0,end<last?fade:0,true,true});const string layer=layers[active].name;
 for(int k:{0,1})if(side=="both"||side==(k?"right":"left")){
  const Fit fit(k);if(fit.joints.empty())fail("Ce corps n'a pas de doigts");
  if(alive){live(k,start,end,{{start,shape}});continue;}
  for(int t=start;t<=end;t++){
   const Row& r=pack().rows[c->at+(c->loop?(t-start)%c->frames:min(t-start,c->frames-1))];
   // The wrist turns on top of what the arm does.
   update(t);const Q now=bones[fit.hand].orientation,way=mul(now,invQ(fit.rest[fit.hand]));const V axis=rotateV(way,fit.in({r[45]/32767.f,r[46]/32767.f,r[47]/32767.f}))*(k?-1.f:1.f);
   const Q turned=mul({axis.x,axis.y,axis.z,r[48]/32767.f},now);poseKey(bones[fit.hand],t,offsets(fit.hand,mul(invQ(bones[bones[fit.hand].parent].orientation),turned),baseSample(bones[fit.hand],t)));
   fit.key(t,shapeOf(r));
  }
 }
 frame=start;update(frame);J out={{"layer",layer},{"start",start},{"end",end}};if(c){out["what"]=c->what;if(c->loop)out["loops"]=true;out["source"]=pack().source;}return out;
}
}
