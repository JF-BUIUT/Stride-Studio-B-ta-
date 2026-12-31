#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "ufbx.h"
#include "json.hpp"
#include <fstream>
#include <filesystem>
#include <set>
#include <memory>
#include <deque>
#include <functional>
#include <algorithm>
using namespace std;
namespace fs=std::filesystem;
using J=nlohmann::json;
using V=Vector3;
using P=array<double,6>;
using Q=ufbx_quat;
[[noreturn]] void fail(const string& why){throw runtime_error(why);}
template<class C> int len(const C& items){return int(items.size());}
struct Tangent{
 string mode="smooth";
 double in=0,out=0;
};
struct Pin{
 int start,end;
 V target,bend; // bend: the way the knee points, so that the body can travel over the foot.
 Q rotation;
 V drift{}; // cm per frame: the ground of an in-place walk slides under the body.
 V at(double t)const{return target+drift*float(t-start);}
 // The same pin, starting later.
 Pin from(int t)const{return {t,end,at(t),bend,rotation,drift};}
};
using Track=map<int,P>;
using Curves=map<int,array<Tangent,6>>;
struct Bone{
 string name; int parent; ufbx_transform rest;
 Track keys;
 ufbx_matrix world{};
 V pos{};
 Curves curves;
 vector<Pin> pins;
 map<string,Track> over; // Layer name to its keys.
 ufbx_transform local{};
 Q orientation{};
 Q fitTurn{0,0,0,1};double fit=0; // What a Fortnite outfit makes of the offset from its parent: a turn and a scale, 0 for the usual player.
 void clear(){keys.clear();curves.clear();pins.clear();over.clear();}
};
vector<Bone> bones;
string outfit;bool worn=true; // The Fortnite outfit of the selected character, empty for the usual player, and whether the pose shows it.
int frame=0,last=60,sel=0;
bool looping=false; // The end flows into the start: keys see each other across the seam.
string source;
float factor=1;
V center{};
using Scene=shared_ptr<ufbx_scene>;
Scene scene;
map<ufbx_node*,int> ids;
int findBone(string name){
 for(int i=0;i<len(bones);i++)if(bones[i].name==name)return i;
 fail("Os inconnu : "+name);
}
map<string,int> boneIndex(){map<string,int> at;for(int i=0;i<len(bones);i++)at[bones[i].name]=i;return at;}
string lower(string s){transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return tolower(c);});return s;}
// The same angle, at most half a turn from ref.
double nearTurn(double angle,double ref){return angle+360*round((ref-angle)/360);}
// Slope of a smooth key: keep moving through it, but rest at peaks, holds and ends so values never overshoot.
double flow(const Track& keys,const Curves& curves,Track::const_iterator k,int j,bool loop=looping){
 const bool first=k==keys.begin(),final=next(k)==keys.end();
 if((first||final)&&(!loop||keys.size()<2))return 0;
 auto a=first?prev(keys.end()):prev(k),z=final?keys.begin():next(k);
 // A last key that repeats the first is the same moment of the loop.
 const bool twice=keys.begin()->first==0&&keys.rbegin()->first==last;
 const double lap=keys.rbegin()->second[j]-keys.begin()->second[j],whole=j<3?360*round(lap/360):0; // Full turns made over the loop.
 if(twice&&(keys.size()<3||((first||final)&&abs(lap-whole)>.01)))return 0;
 if(twice&&first)a=prev(a);if(twice&&final)z=next(z);
 auto c=curves.find(a->first);if(c!=curves.end()&&c->second[j].mode=="step")return 0;
 double h=k->first-a->first+(first?last:0),g=z->first-k->first+(final?last:0);
 double d=(k->second[j]-a->second[j]+(first?whole:0))/h,e=(z->second[j]-k->second[j]+(final?whole:0))/g;
 return d*e<=0?0:3*(h+g)/((2*g+h)/d+(g+2*h)/e);
}
P between(const Track& keys,const Curves& curves,double t,bool loop=looping){
 if(keys.empty())return {};
 auto r=keys.lower_bound(int(ceil(t)));
 const bool after=r==keys.end(),before=!after&&r==keys.begin()&&r->first>t;
 if((after||before)&&(!loop||keys.size()<2))return after?keys.rbegin()->second:r->second;
 if(!after&&!before&&r==keys.begin())return r->second;
 auto l=after||before?prev(keys.end()):prev(r);if(after)r=keys.begin();
 const double dt=r->first-l->first+(after||before?last:0),u=(t-l->first+(before?last:0))/dt;
 auto a=curves.find(l->first),z=curves.find(r->first);
 P p;
 for(int j=0;j<6;j++){
 const static Tangent smooth{};
 const auto& left=a==curves.end()?smooth:a->second[j];
 const auto& right=z==curves.end()?smooth:z->second[j];
 double v=l->second[j],w=r->second[j];if((after||before)&&j<3)w=nearTurn(w,v);
 if(left.mode=="step")p[j]=u<1?v:w;
 else if(left.mode=="linear")p[j]=v+(w-v)*u;
 else {
 double m=left.mode=="cubic"?left.out:flow(keys,curves,l,j,loop);
 double n=right.mode=="cubic"?right.in:right.mode=="smooth"?flow(keys,curves,r,j,loop):0;
 p[j]=v+(w-v)*u*u*(3-2*u)+dt*u*(1-u)*((1-u)*m-u*n);
 }
 }
 return p;
}
P baseSample(const Bone& b,double t){return between(b.keys,b.curves,t);}
#include "layers.hpp"
ufbx_transform placed(const Bone& b,const P& p){
 auto a=b.rest;
 a.rotation=ufbx_quat_mul(a.rotation,ufbx_euler_to_quat({p[0],p[1],p[2]},UFBX_ROTATION_ORDER_XYZ));
 for(int j=0;j<3;j++)a.translation.v[j]+=p[3+j];
 return a;
}
ufbx_transform pose(const Bone& b,double t){return placed(b,sample(b,t));}
V display(ufbx_vec3 v){return V{float(v.x),float(v.y),float(v.z)}*factor-center;}
struct Key{int bone,frame;P values;};
P toBody(int i,const P& local);
P fromBody(int i,const P& body);
// Values are offsets from the local rest, or with body in the character's own axes, as if the parents stood at rest.
// With added they come on top of the pose shown now. null keeps the current value.
vector<Key> readKeys(const J& a,bool body=false,bool added=false){
 if(!a.is_array())fail("Liste attendue");
 vector<Key> out;map<int,P> latest;
 for(auto& k:a){
 int i=findBone(k.at("bone"));int t=k.at("frame");const J& v=k.at("values");
 const string where=bones[i].name+" à l'image "+to_string(t);
 if(t<0||t>last)fail("Clé hors plage : "+where+", la dernière image est "+to_string(last)+". Allonger d'abord avec set_duration");
 if(!v.is_array()||v.size()!=6)fail("Clé invalide : "+where+", six valeurs attendues");
 const P now=added||any_of(v.begin(),v.end(),[](auto& x){return x.is_null();})?active<0?baseSample(bones[i],t):sample(bones[i],t):P{};
 P p=added?P{}:body?toBody(i,now):now;
 for(int j=0;j<6;j++)if(!v[j].is_null()){p[j]=v[j];if(!isfinite(p[j])||abs(p[j])>1e6)fail("Valeur invalide : "+where);}
 if(body)p=fromBody(i,p);
 if(added){Q q=body?ufbx_quat_mul(quatOf(p),quatOf(now)):ufbx_quat_mul(quatOf(now),quatOf(p));P sum=now;for(int j=3;j<6;j++)sum[j]+=p[j];p=nearEuler(q,sum);}
 else if(body){ // Turn the short way from the key before.
 P near=p;auto& k=track(bones[i]);auto n=k.upper_bound(t);
 if(latest.count(i))near=latest[i];else if(n!=k.begin())near=prev(n)->second;
 copy_n(p.begin()+3,3,near.begin()+3);p=latest[i]=nearEuler(quatOf(p),near);
 }
 out.push_back({i,t,p});
 }
 return out;
}
#include "motion.hpp"
// A new skeleton for the selected character, at rest.
void setRig(vector<Bone> rig,string path,Scene file={},map<ufbx_node*,int> nodes={}){
 dropLayers();bones=rig;source=path;scene=file;ids=nodes;factor=1;center={};sel=frame=0;last=60;outfit.clear();
}
void demo(){
 setRig({},"");frame=15;
 auto add=[](string name,int parent,double x,double y,double z){
 bones.push_back({name,parent,{{x,y,z},{0,0,0,1},{1,1,1}}});};
 add("root",-1,0,0,0);add("pelvis",0,0,98,0);add("spine_01",1,0,16,0);
 add("spine_02",2,0,18,0);add("spine_03",3,0,15,0);add("neck_01",4,0,9,0);
 add("head",5,0,12,0);
 for(int s:{1,-1}){
 string d=s==1?"_l":"_r";int i=bones.size();
 add("clavicle"+d,4,6*s,0,0);add("upperarm"+d,i,16*s,0,0);
 add("lowerarm"+d,i+1,3*s,-30,0);add("hand"+d,i+2,0,-26,0);
 add("thigh"+d,1,10*s,-2,0);add("calf"+d,i+4,0,-45,0);
 add("foot"+d,i+5,0,-43,0);add("ball"+d,i+6,0,-4,16);
 for(int t:{0,15,30,45,60}){
 int k=t==15?1:t==45?-1:0;
 double v=k*s;
 bones[i+1].keys[t]={35*v,0.,s*10.};
 bones[i+2].keys[t]={-60.+30*v};
 bones[i+4].keys[t]={-36*v-12,0.,5.*s};
 bones[i+5].keys[t]={v<0?62.:v>0?12.:24.};
 bones[i+6].keys[t]={v<0?0.:v>0?34.:-12.};
 bones[1].keys[t]={0,8.*k,0,0,k?-3.:-1.,0};
 bones[3].keys[t]={10,-18.*k};
 }}
 sel=8;
}
const string playerProfile="FortnitePlayer.rig";
void loadPlayer(){
 ifstream input(playerProfile);
 if(!input)fail("Profil FortnitePlayer.rig absent");
 auto data=J::parse(input);
 vector<Bone> rig;
 map<string,int> indices{{"None",-1}};
 vector<V> pos;vector<Q> rot;
 for(auto& row:data.at("bones")){
 string name=row.at("name");int parent=indices.at(row.at("parent").get<string>());
 if(indices.count(name)||((parent<0)!=rig.empty()))fail("Profil de squelette invalide");
 V v=readVec(row.at("position"));
 array<double,4> q=row.at("xyzw");
 Q world=ufbx_quat_normalize({q[0],q[1],q[2],q[3]});
 Q inverse=parent<0?Q{0,0,0,1}:invQ(rot.at(parent));
 V local=parent<0?v:rotateV(inverse,v-pos.at(parent));
 indices[name]=len(rig);pos.push_back(v);rot.push_back(world);
 rig.push_back({name,parent,{{local.x,local.y,local.z},mul(inverse,world),{1,1,1}}});
 }
 if(rig.size()!=105)fail("Profil incomplet");
 setRig(rig,playerProfile);
 findHelpers();update(0);
}
Scene readFBX(const char* path){
 ufbx_load_opts o{};o.target_axes=ufbx_axes_right_handed_y_up;o.target_unit_meters=.01;
 o.space_conversion=UFBX_SPACE_CONVERSION_MODIFY_GEOMETRY;
 return Scene(ufbx_load_file(path,&o,nullptr),ufbx_free_scene);
}
void importRig(string path){
 if(path==playerProfile){loadPlayer();return;}
 Scene sc=readFBX(path.c_str());
 if(!sc)fail("FBX illisible");
 set<ufbx_node*> needed;
 for(auto n:sc->nodes)if(n->bone)for(auto p=n;p&&!p->is_root;p=p->parent)needed.insert(p);
 if(needed.empty())fail("Aucun os FBX");
 vector<Bone> rig;map<ufbx_node*,int> index;set<string> names;
 for(auto n:sc->nodes)if(needed.count(n)){
 string name=n->name.data;
 if(!names.insert(name).second||name.find_first_of("\"\r\n")!=string::npos)fail("Nom d'os invalide ou duplique");
 index[n]=rig.size();
 rig.push_back({name,n->parent->is_root?-1:index.at(n->parent),n->local_transform});
 }
 // Stride's own exports wrap the rig in a 100x node that Unreal ignores.
 float top=0;for(auto n:sc->nodes)if(n->bone)top=max(top,float(n->node_to_world.cols[3].y));
 if(top>1000&&!rig[0].name.empty()&&abs(rig[0].rest.scale.x-100)<.01)rig[0].rest.scale={1,1,1};
 setRig(rig,path,sc,index);update(0);
 V lo=bones[0].pos,hi=lo;
 for(auto& b:bones){lo=Vector3Min(lo,b.pos);hi=Vector3Max(hi,b.pos);}
 factor=170/max(1.f,hi.y-lo.y);center=V{(lo.x+hi.x)/2,lo.y,(lo.z+hi.z)/2}*factor;
}
// A track that never leaves the rest pose is not worth keeping.
void dropStill(Bone& b){
 for(auto& k:b.keys)for(double v:k.second)if(abs(v)>1e-5)return;
 b.keys.clear();
}
void importClip(){
 if(!scene||!scene->anim_stacks.count)fail("Pas d'animation FBX");
 auto stack=scene->anim_stacks[0];
 double duration=30*(stack->time_end-stack->time_begin);
 if(!isfinite(duration)||duration<.5||duration>3600.01)fail("Duree FBX hors plage");
 int end=lround(duration);
 auto next=bones;
 for(auto [node,i]:ids){
 auto& b=next[i];b.clear();
 for(int t=0;t<=end;t++){
 auto tr=ufbx_evaluate_transform(stack->anim,node,stack->time_begin+t/30.);
 auto e=eulerOf(ufbx_quat_mul(invQ(b.rest.rotation),tr.rotation));
 P p{};
 for(int j=0;j<3;j++){
 p[j]=t?nearTurn(e.v[j],b.keys[t-1][j]):e.v[j];
 p[j+3]=tr.translation.v[j]-b.rest.translation.v[j];
 }
 b.keys[t]=p;
 }
 dropStill(b);
 }
 dropLayers();bones.swap(next);last=end;frame=0;
}
J tracks(){
 J a=J::array();for(auto& b:bones)for(auto& [t,p]:b.keys)a.push_back({{"bone",b.name},{"frame",t},{"values",p}});return a;
}
// Base tracks. clear also removes curves, locks and layers.
void applyKeys(const vector<Key>& keys,bool clear){
 if(clear){dropLayers();for(auto& b:bones)b.clear();}
 for(auto& k:keys)bones[k.bone].keys[k.frame]=k.values;
}
J project(){return {{"source",source},{"end",last},{"frame",frame},{"loop",looping},{"keys",tracks()},{"motion",motionData()}};}
void restore(const J& j){
 string path=j.at("source");if(path.empty())demo();else importRig(path);
 last=j.at("end");frame=j.at("frame");if(last<1||last>3600||frame<0||frame>last)fail("Durée invalide");
 applyKeys(readKeys(j.at("keys")),true);
 loadMotion(j.value("motion",J::object()));
}
#include "actors.hpp"
