#include "rig.hpp"
// Solved local transforms of every bone, frame by frame.
vector<vector<ufbx_transform>> bake(){
 vector<vector<ufbx_transform>> out(bones.size());
 for(int t=0;t<=last;t++){update(t);for(int i=0;i<len(bones);i++)out[i].push_back(bones[i].local);}
 update(frame);return out;
}
// Bones to export: with keys, or moved by a foot lock.
set<int> moving(){
 set<int> out;
 for(int i=0;i<len(bones);i++){if(animated(bones[i]))out.insert(i);if(!bones[i].pins.empty())for(int k:chain(i))out.insert(k);}
 return out;
}
void encodePlayer(const fs::path& input,const fs::path& output);
void exportPlayer(const string& path){
 J clip={{"source",source},{"end",last},{"keys",J::array()}};
 auto wanted=moving();wanted.insert(findBone("root"));for(auto& h:helpers)wanted.insert(h.bone);for(auto& t:twists)wanted.insert(t.bone);
 for(int t=0;t<=last;t++){
 update(t);
 for(int i:wanted)clip["keys"].push_back({{"bone",bones[i].name},{"frame",t},{"values",shownPose(i,sample(bones[i],t))}});
 }
 update(frame);
 const auto temp=fs::u8path(path+".bake.json");
 struct Clean{const fs::path& p;~Clean(){error_code e;fs::remove(p,e);}} clean{temp};
 ofstream out(temp);out.exceptions(ios::badbit|ios::failbit);out<<clip;out.close();
 encodePlayer(temp,fs::u8path(path));
}
void exportFBX(string path){
 if(source==playerProfile){{Usual player;exportPlayer(path);}update(frame);return;} // The game fits it to each outfit.
 const auto baked=bake();const auto wanted=moving();
 ofstream out(fs::u8path(path),ios::binary);
 out.exceptions(ios::failbit|ios::badbit);
 long long tick=46186158000LL/30,stop=tick*last;
 out.precision(12);
 out<<R"(; FBX 7.4.0 project file
FBXHeaderExtension: {
 FBXHeaderVersion: 1003
 FBXVersion: 7400
 Creator: "Stride Studio"
}
GlobalSettings: {
 Version: 1000
 Properties70: {
 P: "UpAxis","int","Integer","",1
 P: "UpAxisSign","int","Integer","",1
 P: "FrontAxis","int","Integer","",2
 P: "FrontAxisSign","int","Integer","",1
 P: "CoordAxis","int","Integer","",0
 P: "CoordAxisSign","int","Integer","",1
 P: "UnitScaleFactor","double","Number","",1
 P: "TimeMode","enum","","",6
 P: "TimeSpanStart","KTime","Time","",0
 P: "TimeSpanStop","KTime","Time","",)"<<stop<<R"(
 }
}
Objects: {
 AnimationStack: 1,"AnimStack::Stride","" {
 Properties70: {
 P: "LocalStart","KTime","Time","",0
 P: "LocalStop","KTime","Time","",)"<<stop<<R"(
 P: "ReferenceStart","KTime","Time","",0
 P: "ReferenceStop","KTime","Time","",)"<<stop<<R"(
 }
 }
 AnimationLayer: 2,"AnimLayer::Base","" {}
)";
 ostringstream links;links<<" C: \"OO\",2,1\n";
 for(int i=0;i<len(bones);i++){
 auto& b=bones[i];const int id=100+20*i;
 auto prop=[&](string n,ufbx_vec3 v){out<<" P: \"Lcl "<<n<<"\",\"Lcl "<<n<<"\",\"\",\"A\","<<v.x<<","<<v.y<<","<<v.z<<"\n";};
 out<<" Model: "<<id<<",\"Model::"<<b.name<<"\",\"LimbNode\" {\n Version: 232\n Properties70: {\n";
 prop("Translation",b.rest.translation);prop("Rotation",eulerOf(b.rest.rotation));prop("Scaling",b.rest.scale);
 out<<" }\n }\n NodeAttribute: "<<id+1<<",\"NodeAttribute::"<<b.name<<"\",\"LimbNode\" {\n TypeFlags: \"Skeleton\"\n }\n";
 links<<" C: \"OO\","<<id<<","<<(b.parent<0?0:100+20*b.parent)<<"\n C: \"OO\","<<id+1<<","<<id<<"\n";
 if(!wanted.count(i))continue;
 vector<P> values;
 for(auto& tr:baked[i]){
 auto e=eulerOf(tr.rotation);P p{e.x,e.y,e.z,tr.translation.x,tr.translation.y,tr.translation.z};
 if(!values.empty())for(int j=0;j<3;j++)p[j]=nearTurn(p[j],values.back()[j]);
 values.push_back(p);
 }
 for(int k:{0,1}){
 int node=id+2+4*k;
 out<<" AnimationCurveNode: "<<node<<",\"AnimCurveNode::"<<(k?"T":"R")<<"\",\"\" {\n Properties70: {\n";
 for(int j=0;j<3;j++)out<<" P: \"d|"<< "XYZ"[j]<<"\",\"Number\",\"\",\"A\","<<values[0][3*k+j]<<"\n";
 out<<" }\n }\n";
 links<<" C: \"OO\","<<node<<",2\n C: \"OP\","<<node<<","<<id<<",\"Lcl "<<(k?"Translation":"Rotation")<<"\"\n";
 for(int j=0;j<3;j++){
 int n=node+1+j;
 links<<" C: \"OP\","<<n<<","<<node<<",\"d|"<< "XYZ"[j]<<"\"\n";
 out<<" AnimationCurve: "<<n<<",\"AnimCurve::\",\"\" {\n Default: 0\n KeyVer: 4008\n KeyTime: *"<<last+1<<" {\n a: ";
 for(int t=0;t<=last;t++)out<<(t?",":"")<<tick*t;
 out<<"\n }\n KeyValueFloat: *"<<last+1<<" {\n a: ";
 for(int t=0;t<=last;t++)out<<(t?",":"")<<values[t][3*k+j];
 out<<"\n }\n KeyAttrFlags: *1 { a: 4 }\n KeyAttrDataFloat: *4 { a: 0,0,0,0 }\n KeyAttrRefCount: *1 { a: "<<last+1<<" }\n }\n";
 }}}
 out<<"}\nConnections: {\n"<<links.str()<<"}\nTakes: {\n Current: \"Stride\"\n Take: \"Stride\" {\n LocalTime: 0,"<<stop<<"\n ReferenceTime: 0,"<<stop<<"\n }\n}\n";
 out.close();
}
void check(string path){
 Usual player;
 Scene sc(ufbx_load_file(path.c_str(),nullptr,nullptr),ufbx_free_scene);
 if(!sc||sc->bones.count!=bones.size()||sc->anim_stacks.count!=1)fail("FBX structure");
 if(source==playerProfile){
 // UEFN discards Blender's Armature wrapper. Normalize its uniform display
 // scale for this independent world-space check, retaining axis conversion.
 auto root=ufbx_find_node(sc.get(),"root");
 if(!root||!root->parent||string(root->parent->name.data)!="Armature")fail("Racine FBX");
 double wrapper=ufbx_matrix_to_transform(&root->parent->node_to_world).scale.x;
 if(!(wrapper>0))fail("Echelle FBX");
 if(abs(sc->anim_stacks[0]->time_end-last/30.)>.001)fail("Duree FBX");
 for(int t=0;t<=last;t++){
 update(t);
 Scene evaluated(ufbx_evaluate_scene(sc.get(),sc->anim,t/30.,nullptr,nullptr),ufbx_free_scene);
 if(!evaluated)fail("Lecture FBX");
 for(auto& b:bones){
 auto n=ufbx_find_node(evaluated.get(),b.name.c_str());
 if(!n||(b.parent>=0&&bones[b.parent].name!=n->parent->name.data))fail("Hierarchie "+b.name);
 for(int j=0;j<12;j++)if(abs(n->node_to_world.v[j]/wrapper-b.world.v[j])>(j<9?.001:.025))
 fail("Ecart FBX "+b.name+" image "+to_string(t)+" composante "+to_string(j)+" lu "+to_string(n->node_to_world.v[j])+" attendu "+to_string(b.world.v[j]));
 }}
 update(frame);return;
 }
 const auto baked=bake();
 for(int i=0;i<len(bones);i++){
 auto& b=bones[i];auto n=ufbx_find_node(sc.get(),b.name.c_str());if(!n)fail(b.name);
 if(b.parent<0?!n->parent->is_root:bones[b.parent].name!=n->parent->name.data)fail("Hierarchy: "+b.name);
 for(int t=0;t<=last;t++){
 auto a=ufbx_evaluate_transform(sc->anim,n,t/30.);auto m=ufbx_transform_to_matrix(&a);
 auto x=ufbx_transform_to_matrix(&baked[i][t]);
 for(int j=0;j<12;j++)if(abs(m.v[j]-x.v[j])>.001)fail(b.name+" frame "+to_string(t));
 }}
}
