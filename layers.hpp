// Additive layers. Each stores per-bone changes, composed after the base track in local space.
struct Layer{
 string name;int start=0,end=0,in=10,out=10;bool on=true,releasePins=false;
};
vector<Layer> layers;
int active=-1; // Edited layer, or -1 for the base track.
struct Change{Q q{0,0,0,1};array<double,3> v{};};
Q quatOf(const P& p){return ufbx_euler_to_quat({p[0],p[1],p[2]},UFBX_ROTATION_ORDER_XYZ);}
ufbx_vec3 eulerOf(Q q){return ufbx_quat_to_euler(q,UFBX_ROTATION_ORDER_XYZ);}
Q invQ(Q q){return {-q.x,-q.y,-q.z,q.w};}
// Of the two XYZ triplets for a rotation (in body axes, the angles of heading), return the one nearest ref, keeping ref's translation.
P nearEuler(Q q,const P& ref,bool body=false){
 auto e=ufbx_quat_to_euler(ufbx_quat_normalize(q),body?UFBX_ROTATION_ORDER_ZXY:UFBX_ROTATION_ORDER_XYZ);P best=ref;double gap=INFINITY;
 for(int flip:{0,1}){
 P p=ref;double d=0;
 for(int j=0;j<3;j++){
 p[j]=nearTurn(flip?(j==(body?0:1)?180-e.v[j]:180+e.v[j]):e.v[j],ref[j]);d+=(p[j]-ref[j])*(p[j]-ref[j]);
 }
 if(d<gap){gap=d;best=p;}
 }
 return best;
}
double weight(const Layer& l,double t){
 double u=t<l.start?(l.in?1-(l.start-t)/l.in:0):t>l.end?(l.out?1-(t-l.end)/l.out:0):1;
 u=clamp(u,0.,1.);return u*u*(3-2*u);
}
// What a layer adds to a bone, or nothing where it has no effect.
optional<Change> changeAt(const Bone& b,const Layer& l,double t){
 auto it=b.over.find(l.name);double w=l.on?weight(l,t):0;
 if(w<=0||it==b.over.end()||it->second.empty())return {};
 P p=between(it->second,{},t,looping&&l.start<=0&&l.end>=last); // Only a layer over the whole loop flows across the seam.
 Change c;c.q=ufbx_quat_slerp({0,0,0,1},quatOf(p),w);
 for(int j=0;j<3;j++)c.v[j]=w*p[3+j];
 return c;
}
// Final authored value: base track plus every visible layer, before foot locks.
P sample(const Bone& b,double t){
 P p=baseSample(b,t);Q q=quatOf(p);bool changed=false;
 if(!b.over.empty())for(auto& l:layers)if(auto c=changeAt(b,l,t)){
 q=ufbx_quat_mul(q,c->q);changed=true;
 for(int j=0;j<3;j++)p[3+j]+=c->v[j];
 }
 return changed?nearEuler(q,p):p;
}
bool animated(const Bone& b){
 if(!b.keys.empty())return true;
 for(auto& [name,keys]:b.over)if(!keys.empty())return true;
 return false;
}
const Track& track(const Bone& b){
 static const Track none;
 if(active<0)return b.keys;
 auto it=b.over.find(layers[active].name);return it==b.over.end()?none:it->second;
}
Track& editTrack(Bone& b){return active<0?b.keys:b.over[layers[active].name];}
// Below full strength a key could not hold the requested pose.
void editable(int t){
 if(active<0)return;
 auto& l=layers[active];
 if(!l.on)fail("Le calque "+l.name+" est masqué : réaffiche-le pour le modifier");
 if(t<l.start||t>l.end)fail(l.name+" agit de l'image "+to_string(l.start)+" à "+to_string(l.end)+" : change ses bornes, ou choisis la base");
}
// Key the pose p, as seen with all layers, into the edited track.
void setKey(Bone& b,int t,const P& p){
 editable(t);
 Q below{0,0,0,1},above=below;P key=p;bool plain=active<0;
 if(!plain){
 auto base=baseSample(b,t);below=quatOf(base);
 for(int j=3;j<6;j++)key[j]-=base[j];
 }
 for(int i=0;i<len(layers);i++)if(i!=active)if(auto c=changeAt(b,layers[i],t)){
 auto& side=i<active?below:above;side=ufbx_quat_mul(side,c->q);plain=false;
 for(int j=0;j<3;j++)key[3+j]-=c->v[j];
 }
 if(!plain){
 Q q=ufbx_quat_mul(ufbx_quat_mul(invQ(below),quatOf(p)),invQ(above));
 if(active>=0){ // Same turn as the neighbouring key, so the layer takes the short way between them.
 auto& keys=track(b);auto n=keys.lower_bound(t);P near{};
 if(!keys.empty())near=(n==keys.begin()?n:prev(n))->second;
 copy_n(near.begin(),3,key.begin());
 }
 key=nearEuler(q,key);
 }
 editTrack(b)[t]=key;
}
// A first key after the start would hold over the whole clip: begin at rest.
void poseKey(Bone& b,int t,const P& p){
 if(active<0&&b.keys.empty()&&t>0)b.keys[0]={};
 setKey(b,t,p);
}
void dropKey(Bone& b,int t){editTrack(b).erase(t);if(active<0)b.curves.erase(t);}
// Move the keys of these bones in time, with their curves.
void moveKeys(vector<int> which,int from,int to){
 editable(to);
 which.erase(remove_if(which.begin(),which.end(),[&](int i){return !track(bones[i]).count(from);}),which.end());
 for(int i:which)if(track(bones[i]).count(to))fail("L'image "+to_string(to)+" a déjà une clé");
 auto shift=[&](auto& m){if(auto n=m.extract(from)){n.key()=to;m.insert(move(n));}};
 for(int i:which){shift(editTrack(bones[i]));if(active<0)shift(bones[i].curves);}
}
// "Base", then "Base 2", "Base 3"... until no item has that name.
template<class C> string freeName(const string& base,const C& items){
 for(int n=1;;n++){
 string name=n>1?base+" "+to_string(n):base;bool taken=false;for(auto& i:items)taken=taken||i.name==name;
 if(!taken)return name;
 }
}
int findLayer(const string& name){
 for(int i=0;i<len(layers);i++)if(layers[i].name==name)return i;
 fail("Calque inconnu : "+name);
}
// Create or update by name, then make it the edited layer.
void putLayer(const Layer& l){
 if(l.name.empty()||l.name.size()>40||l.name=="Base")fail("Nom de calque invalide");
 if(l.start<0||l.end<l.start||l.end>last||min(l.in,l.out)<0||max(l.in,l.out)>3600)fail("Plage de calque invalide");
 for(active=0;active<len(layers);active++)if(layers[active].name==l.name){layers[active]=l;return;}
 layers.push_back(l);
}
void dropLayer(int i){
 for(auto& b:bones)b.over.erase(layers.at(i).name);
 layers.erase(layers.begin()+i);active=-1;
}
void dropLayers(){layers.clear();active=-1;}
void selectLayer(const string& name){active=name.empty()?-1:findLayer(name);}
