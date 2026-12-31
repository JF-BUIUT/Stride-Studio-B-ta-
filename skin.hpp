#include <unordered_map>
// Skinned bodies: the mesh of an imported FBX, or the player skin bound to FortnitePlayer.rig by bone name.
namespace surface{struct Tree;}
struct Skin{
 mutable shared_ptr<surface::Tree> tree;
 struct Edge{int a,b;float length,amount;};
 vector<Edge> shoulders,weave;
 struct Fold{int vertex,twin;float amount,left;vector<int> near;V bump,grain;}; // Skin near a hip. twin: the same point across a seam, or -1. left: how much it follows the left hip and not the right one.
 vector<Fold> folds;array<array<int,2>,2> hips{{{-1,-1},{-1,-1}}}; // Thigh and calf, left then right.
 vector<int> fabric,rank;
 struct Contact{int vertex,a,b,c;V bary;bool reverse;int layer;bool fitted;};
 vector<Contact> lining;
 vector<string> garments;
 int highest=0;
 struct History{string config;int tick=-10;vector<V> target,prev,now;};
 mutable map<int,History> history;
 vector<unsigned char> surface;
 struct Delta{int vertex;V offset;};
 map<int,vector<Delta>> face;
 struct Bind{int slot;float w;};
 struct Vertex{int first,count;V p,n;}; // At rest, in the space of its mesh.
 // What moves the skin: a bone, or one of the stations along a limb without twist bones of its own.
 struct Slot{int bone,limb;float place;ufbx_matrix rest;};
 vector<Slot> slots;vector<Twisted> limbs;
 map<int,ufbx_transform> joints; // An outfit keeps its own rest pose.
 vector<Bind> binds;vector<Vertex> verts;vector<int> tris;vector<Vector2> uv; // Three per triangle.
 vector<Color> paint;vector<int> image; // One per triangle, image -1 for a plain colour.
 struct Picture{string type,bytes,path;Texture2D gpu{};bool tried=false;};
 mutable vector<Picture> pictures;
};
V sun={-0.45f,.8f,.39f};
// Slide every point of the folds towards the middle of its neighbours, as far as it is in the fold.
void smoothFolds(const Skin& s,vector<V>& a,int rounds){
 static vector<V> next;next.resize(s.folds.size());
 while(rounds-->0){
 for(int i=0;i<len(s.folds);i++)if(auto& f=s.folds[i];f.twin<0){V sum{};for(int v:f.near)sum+=a[v];next[i]=Vector3Lerp(a[f.vertex],sum*(1.f/f.near.size()),f.amount);}
 for(int i=0;i<len(s.folds);i++)if(s.folds[i].twin<0)a[s.folds[i].vertex]=next[i];
 }
}
constexpr int foldRounds=30,grainRounds=8;
// The folds of the mesh that begins at base: full where trunk and thigh share the skin, gone half a thigh further.
void learnFolds(Skin& s,int base,size_t firstTri){
 map<array<float,3>,int> same;vector<int> twin;map<int,vector<pair<int,float>>> links;map<int,array<float,2>> amounts;auto ids=boneIndex();
 for(int v=base;v<len(s.verts);v++){auto& p=s.verts[v].p;twin.push_back(same.emplace(array<float,3>{p.x,p.y,p.z},v).first->second);}
 for(int k:{0,1}){
 const string side=k?"_r":"_l";if(!ids.count("thigh"+side)||!ids.count("calf"+side))continue;
 const int hip=ids["thigh"+side],calf=ids["calf"+side];
 const ufbx_matrix* fit=nullptr;for(auto& a:s.slots)if(a.bone==hip)fit=&a.rest;if(!fit)continue;
 s.hips[k]={hip,calf};links.clear();
 auto at=[&](int v){auto& p=s.verts[v].p;return vec(ufbx_transform_position(fit,ufbx_vec3{p.x,p.y,p.z}))*(1/Vector3Length(vec(bones[calf].rest.translation)));}; // In thigh lengths.
 auto link=[&](int a,int b,float d){links[a].push_back({b,d});links[b].push_back({a,d});};
 for(size_t t=firstTri;t<s.tris.size();t++)if(const int a=twin[s.tris[t]-base],b=twin[s.tris[t%3==2?t-2:t+1]-base];a!=b)link(a,b,Vector3Distance(at(a),at(b)));
 // Layers worn over one another fold as one: near points that face the same way are neighbours too, and so are a cloth and its lining, back to back.
 constexpr float reach=.05f;map<array<int,3>,vector<int>> cells;auto cell=[&](V p){return array<int,3>{int(floorf(p.x/reach)),int(floorf(p.y/reach)),int(floorf(p.z/reach))};};
 vector<int> mine;for(auto& [v,_]:links){mine.push_back(v);cells[cell(at(v))].push_back(v);}
 for(int v:mine){
 const V p=at(v);const auto c=cell(p);vector<pair<float,int>> found;const auto& a=s.verts[v];
 for(int x:{-1,0,1})for(int y:{-1,0,1})for(int z:{-1,0,1})if(auto it=cells.find({c[0]+x,c[1]+y,c[2]+z});it!=cells.end())for(int u:it->second){
 const auto& b=s.verts[u];const float facing=Vector3DotProduct(a.n,b.n),d=Vector3Distance(at(u),p);
 if(u!=v&&d<reach&&(facing>.5f||(facing<-.5f&&Vector3DotProduct(b.p-a.p,a.n)<0)))found.push_back({d,u});
 }
 sort(found.begin(),found.end());for(int i=0;i<min(6,len(found));i++)link(v,found[i].second,found[i].first);
 }
 set<pair<float,int>> queue;map<int,float> far;
 for(auto& [v,_]:links){
 float leg=0;for(int j=0;j<s.verts[v].count;j++){auto& b=s.binds[s.verts[v].first+j];for(int i=s.slots[b.slot].bone;i>=0;i=bones[i].parent)if(i==hip)leg+=b.w;}
 if(leg>.04f&&leg<.96f)far[v]=0,queue.insert({0,v});
 }
 while(!queue.empty()){
 auto [d,v]=*queue.begin();queue.erase(queue.begin());if(d>far[v])continue;
 for(auto [u,l]:links[v])if(const float e=d+l;e<.5f&&(!far.count(u)||e<far[u]))far[u]=e,queue.insert({e,u});
 }
 for(auto [v,d]:far)amounts[v][k]=clamp((.5f-d)/.35f,.001f,1.f);
 }
 const int first=len(s.folds);
 for(int v=base;v<len(s.verts);v++)if(auto it=amounts.find(twin[v-base]);it!=amounts.end()){
 const auto [l,r]=it->second;const int one=it->first;set<int> near;if(one==v)for(auto [u,_]:links[v])near.insert(u);
 s.folds.push_back({v,one==v?-1:one,max(l,r),l/(l+r),{near.begin(),near.end()}});
 }
 // What the smoothing takes from the shape at rest is given back once posed.
 vector<V> p,n;for(auto& v:s.verts)p.push_back(v.p),n.push_back(v.n);
 smoothFolds(s,p,foldRounds);smoothFolds(s,n,grainRounds);
 for(int i=first;i<len(s.folds);i++){auto& f=s.folds[i];const int v=f.twin<0?f.vertex:f.twin;f.bump=s.verts[v].p-p[v];f.grain=s.verts[f.vertex].n-n[v];}
}
// How far each thigh comes up in front of the belly: a leg that opens sideways has no crease.
array<float,2> hipBend(const Skin& s){
 array<float,2> out{};if(s.hips[0][0]<0||s.hips[1][0]<0)return out;
 const V across=unit(vec(bones[s.hips[0][0]].world.cols[3])-vec(bones[s.hips[1][0]].world.cols[3]));
 auto smooth=[](float x){x=clamp(x,0.f,1.f);return x*x*(3-2*x);};
 for(int k:{0,1}){
 auto& hip=bones[s.hips[k][0]];auto& calf=bones[s.hips[k][1]];if(hip.parent<0)continue;
 const V now=unit(vec(calf.world.cols[3])-vec(hip.world.cols[3])),rest=unit(rotateV(mul(bones[hip.parent].orientation,hip.rest.rotation),vec(calf.rest.translation)));
 out[k]=smooth((.5f-Vector3DotProduct(now,rest))/.4f)*smooth((.85f-fabsf(Vector3DotProduct(now,across)))/.35f);
 }
 return out;
}
float foldNow(const Skin::Fold& f,const array<float,2>& bend){return bend[0]*f.left+bend[1]*(1-f.left);}
template<class F> Skin buildSkin(const ufbx_scene* sc,F boneOf,Color plain){
 Skin s;
 vector<V> restCloth;
 for(auto m:sc->meshes){
 if(!m->skin_deformers.count||!m->instances.count)continue;
 auto node=m->instances[0];
 string part=node->name.data;
 transform(part.begin(),part.end(),part.begin(),[](unsigned char c){return tolower(c);});
 bool cloth=false;
 for(string key:{"suit","shirt","pants","cloth","jacket","trouser","jeans","vest","hoodie","sweater","skirt","dress","coat","blouse","pullover","shorts","tunic","scarf"})if(part.find(key)!=string::npos)cloth=true;
 int material=part=="body"||part=="skin"?128:part=="high-poly"||part=="eyes"?64:255;
 s.surface.insert(s.surface.end(),m->num_vertices,material);
 // Exported levels of detail overlap: keep the first.
 if(node->parent&&node->parent->attrib_type==UFBX_ELEMENT_LOD_GROUP&&node->parent->children[0]!=node)continue;
 auto skin=m->skin_deformers[0];if(skin->vertices.count<m->num_vertices)continue;
 vector<uint32_t> indices(m->max_face_triangles*3);vector<V> normal(m->num_vertices);
 const int base=len(s.verts);size_t firstTri=s.tris.size();
 map<const ufbx_texture*,int> known;
 auto at=[&](int v){return vec(m->vertices[v]);};
 for(size_t f=0;f<m->faces.count;f++){
 Color c=plain;int picture=-1;
 if(m->face_material.count&&m->face_material[f]<m->materials.count){
 auto mat=m->materials[m->face_material[f]];auto& map=mat->pbr.base_color;auto v=map.value_vec3;
 bool grey=abs(v.x-v.y)<.01&&abs(v.x-v.z)<.01&&v.x>.45;
 if(auto tex=m->vertex_uv.exists?map.texture:nullptr){
 if(!known.count(tex)){
 string path(tex->filename.data,tex->filename.length);const char* type=GetFileExtension(path.c_str());
 known[tex]=len(s.pictures);s.pictures.push_back({type?type:"",string((const char*)tex->content.data,tex->content.size),path});
 }
 picture=known[tex];c=WHITE;
 }else if(map.has_value&&!map.texture&&!grey){auto g=[](double x){return (unsigned char)(255*pow(clamp(x,0.,1.),1/2.2));};c={g(v.x),g(v.y),g(v.z),255};}
 }
 auto count=ufbx_triangulate_face(indices.data(),indices.size(),m,m->faces[f]);
 for(unsigned j=0;j<count*3;j+=3){
 int t[3];for(int k=0;k<3;k++)t[k]=m->vertex_indices[indices[j+k]];
 V n=Vector3CrossProduct(at(t[1])-at(t[0]),at(t[2])-at(t[0]));
 for(int k=0;k<3;k++){
 int i=indices[j+k],v=t[k];Vector2 uv{};
 if(m->vertex_normal.exists)n=vec(ufbx_get_vertex_vec3(&m->vertex_normal,i));
 if(m->vertex_uv.exists){auto p=ufbx_get_vertex_vec2(&m->vertex_uv,i);uv={float(p.x),float(1-p.y)};}
 normal[v]=normal[v]+n;s.tris.push_back(base+v);s.uv.push_back(uv);
 }
 s.paint.push_back(c);s.image.push_back(picture);
 }}
 vector<int> index;for(auto cl:skin->clusters)index.push_back(cl->bone_node?boneOf(cl->bone_node):-1);
 static const int stations=5;const int firstSlot=len(s.slots);
 for(size_t c=0;c<index.size();c++){
 const int b=index[c];auto limb=b<0?nullopt:limbOf(b);
 for(auto& other:bones)if(limb&&other.parent==b&&other.name.find("_twist_")!=string::npos)limb.reset();
 for(int k=0;k<stations;k++)s.slots.push_back({b,limb?len(s.limbs):-1,k/(stations-1.f),skin->clusters[c]->geometry_to_bone});
 if(limb)s.limbs.push_back(*limb);
 }
 for(auto d:m->blend_deformers)for(auto channel:d->channels){
 auto target=channel->target_shape;if(!target)continue;
 string name=channel->name.data;
 if(name.rfind("Face_",0)!=0)continue;
 int control=-1;
 for(auto n:sc->nodes)if(n->bone&&name==n->name.data){control=boneOf(n);break;}
 if(control<0)continue;
 for(size_t j=0;j<target->num_offsets;j++){
 const auto v=target->offset_vertices[j];
 if(v<m->num_vertices)s.face[control].push_back({base+int(v),vec(target->position_offsets[j])});
 }
 }
 bool lost=false;
 for(size_t i=0;i<m->num_vertices;i++){
 auto v=skin->vertices[i];int first=len(s.binds);float sum=0;
 for(size_t j=0;j<v.num_weights;j++){
 auto w=skin->weights[v.weight_begin+j];int b=index[w.cluster_index];if(b<0||w.weight<=0)continue;
 const int slot=firstSlot+int(w.cluster_index)*stations;sum+=float(w.weight);
 if(s.slots[slot].limb<0){s.binds.push_back({slot,float(w.weight)});continue;}
 const V a=vec(bones[s.limbs[s.slots[slot].limb].child].rest.translation),p=vec(ufbx_transform_position(&s.slots[slot].rest,m->vertices[i]));
 const float place=clamp(Vector3DotProduct(p,a)/Vector3LengthSqr(a),0.f,1.f)*(stations-1);const int k=min(int(place),stations-2);
 s.binds.push_back({slot+k,float(w.weight)*(1-place+k)});s.binds.push_back({slot+k+1,float(w.weight)*(place-k)});
 }
 if(sum<=0)lost=true;else for(size_t j=first;j<s.binds.size();j++)s.binds[j].w/=sum;
 sort(s.binds.begin()+first,s.binds.end(),[](auto& a,auto& b){return a.w>b.w;});
 s.verts.push_back({first,len(s.binds)-first,at(int(i)),unit(normal[i])});
 }
 if(lost){s.tris.resize(firstTri);s.uv.resize(firstTri);s.paint.resize(firstTri/3);s.image.resize(firstTri/3);}
 // Only Stride human rigs from before flesh_weights opt in. Cache bind lengths once, in cm.
 if(!lost)learnFolds(s,base,firstTri);
 vector<V> joints;
 for(auto cl:skin->clusters)if(auto n=cl->bone_node){
 string name=n->name.data;
 if(name!="upperarm_l"&&name!="upperarm_r")continue;
 auto p=n;while(p->parent&&!p->parent->is_root)p=p->parent;
 if(string(p->name.data)=="StrideRig"&&!ufbx_find_int(&p->props,"flesh_weights",0))joints.push_back(vec(n->node_to_world.cols[3]));
 }
 if(!lost&&cloth){
    bool stride=false;for(auto p=node;p;p=p->parent)if(string(p->name.data)=="StrideRig")stride=true;
    for(auto cl:skin->clusters)for(auto p=cl->bone_node;p;p=p->parent)if(string(p->name.data)=="StrideRig")stride=true;
    if(stride){
    int layer=1;
    for(string word:{"vest","hoodie","sweater","pullover","tunic"})if(part.find(word)!=string::npos)layer=2;
    for(string word:{"jacket","coat","scarf"})if(part.find(word)!=string::npos)layer=3;
    s.highest=max(s.highest,layer);
    s.garments.push_back(string(node->name.data)+"  /  "+to_string(layer));
    set<pair<int,int>> links;
    auto world=[&](int i){return vec(ufbx_transform_position(&node->geometry_to_world,m->vertices[i-base]));};
    for(int i=base;i<len(s.verts);i++){restCloth.push_back(world(i));s.fabric.push_back(i);s.rank.push_back(layer);s.surface[i]=254;}
    for(size_t t=firstTri;t<s.tris.size();t++){
       int a=s.tris[t],b=s.tris[t%3==2?t-2:t+1];
       if(a>b)swap(a,b);
       if(links.insert({a,b}).second)s.weave.push_back({a,b,Vector3Distance(world(a),world(b)),1});
    }
 }
 }
 if(!lost&&!joints.empty()){
 vector<V> rest;for(auto v:m->vertices)rest.push_back(vec(ufbx_transform_position(&node->geometry_to_world,v)));
 set<pair<int,int>> seen;
 for(size_t t=firstTri;t<s.tris.size();t++){
 int a=s.tris[t],b=s.tris[t%3==2?t-2:t+1];
 if(a>b)swap(a,b);
 V u=rest[a-base],v=rest[b-base];float d=1e6f;
 for(auto p:joints)d=min(d,Vector3Distance((u+v)*.5f,p));
 float l=Vector3Distance(u,v);
 if(d<18&&l>.01f&&l<9&&seen.insert({a,b}).second)
 s.shoulders.push_back({a,b,l,clamp((18-d)/7,0.f,1.f)});
 }
 }
 }
 // Build skin-to-garment correspondences once in the bind pose. Both
 // directions are needed: a lining vertex can pierce a large outer face.
 if(s.highest>1){
    vector<int> idx(s.verts.size(),-1);
    for(int i=0;i<len(s.fabric);i++)idx[s.fabric[i]]=i;
    auto cell=[](V p){
       return (long long)floor(p.x/6)+65536LL*(long long)floor(p.y/6)+4294967296LL*(long long)floor(p.z/6);
    };
    unordered_map<long long,vector<int>> nearby;
    for(int t=0;t<len(s.tris);t+=3){
       int a=idx[s.tris[t]],b=idx[s.tris[t+1]],c=idx[s.tris[t+2]];
       if(a<0||b<0||c<0)continue;
       nearby[cell((restCloth[a]+restCloth[b]+restCloth[c])*(1.f/3))].push_back(t);
    }
    for(int i=0;i<len(s.fabric);i++){
       V p=restCloth[i];auto key=cell(p);
       float best[4]={0,8,8,8};Skin::Contact closest[4]{};
       for(int z=-1;z<=1;z++)for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
          auto bucket=nearby.find(key+x+65536LL*y+4294967296LL*z);
          if(bucket==nearby.end())continue;
          for(int t:bucket->second){
             int a=s.tris[t],b=s.tris[t+1],c=s.tris[t+2],layer=s.rank[idx[a]];
             if(layer==s.rank[i])continue;
             V origin=restCloth[idx[a]],u=restCloth[idx[b]]-origin,v=restCloth[idx[c]]-origin,d=p-origin;
             auto dot=[](V a,V b){return Vector3DotProduct(a,b);};
             float uu=dot(u,u),uv=dot(u,v),vv=dot(v,v),du=dot(d,u),dv=dot(d,v);
             float det=uu*vv-uv*uv;if(det<1e-8f)continue;
             auto test=[&](float x,float y){
                float dist=Vector3LengthSqr(d-u*x-v*y);
                if(dist>=best[layer])return;
                best[layer]=dist;
                closest[layer]={s.fabric[i],a,b,c,{1-x-y,x,y},layer>s.rank[i],max(layer,s.rank[i]),dist<1.f};
             };
             float r=(du*vv-dv*uv)/det,q=(dv*uu-du*uv)/det;
             if(r>=0&&q>=0&&r+q<=1)test(r,q);
             else{
                test(clamp(du/uu,0.f,1.f),0);test(0,clamp(dv/vv,0.f,1.f));
                float e=clamp((dv-du+uu-uv)/max(1e-8f,uu+vv-2*uv),0.f,1.f);test(1-e,e);
             }
          }
       }
       for(int l=1;l<=3;l++)if(best[l]<8)s.lining.push_back(closest[l]);
    }
    stable_sort(s.lining.begin(),s.lining.end(),[](auto& a,auto& b){return a.layer<b.layer;});
 }
 return s;
}
// Stateless distance constraints distribute extreme stretch on sleeves and
// shoulders. Alternate traversal to avoid a directional bias when scrubbing.
void settleShoulders(const Skin& s,vector<V>& pos){
 for(int pass=0;pass<6;pass++)for(int k=0;k<len(s.shoulders);k++){
 auto& e=s.shoulders[pass%2?len(s.shoulders)-1-k:k];
 V delta=pos[e.b]-pos[e.a];float l=Vector3Length(delta),target=e.length*factor;
 if(l<1e-6f)continue;
 float error=l-clamp(l,.96f*target,1.04f*target);
 V correction=delta*(.32f*e.amount*error/l);
 pos[e.a]=pos[e.a]+correction;pos[e.b]=pos[e.b]-correction;
 }
}
// Positions are in normalized, centimetre-scale display space. Keep independent
// histories per actor and discard momentum on seeks or loop boundaries.
float clothTime=0;
bool clothFloor=true;
V sight={0,0,1};
void drape(const Skin& s,vector<V>& pos,const vector<V>& normal,int actor){
 if(s.fabric.empty())return;
 auto& cfg=cast[actor].cloth;
 auto& h=s.history[actor];
 string signature=cfg.data().dump();
 if(h.config!=signature){h=Skin::History{};h.config=signature;}
 if(cfg.preset=="off")return;
 bool light=cfg.preset=="light",stiff=cfg.preset=="stiff";
 float give=light?.88f:stiff?.64f:.80f;
 float stiffness=light?.19f:stiff?.36f:.26f;
 float inertia=light?.76f:stiff?.43f:.66f;
 int tick=int(floor(clothTime+.0001f));
 vector<V> target;target.reserve(s.fabric.size());
 for(int v:s.fabric)target.push_back(pos[v]);
 if(tick==h.tick && h.target.size()==target.size() && equal(target.begin(),target.end(),h.target.begin(),[](V a,V b){return Vector3DistanceSqr(a,b)<1e-8f;})){
    for(int i=0;i<len(target);i++)pos[s.fabric[i]]=h.now[i];
    return;
 }
 bool advance=tick==h.tick+1 && h.now.size()==target.size();
 bool partial=tick==h.tick && h.now.size()==target.size();
 auto id=boneIndex();
 struct Capsule{V a,axis;float inv,r,dr;};
 vector<Capsule> body;
 auto limb=[&](string a,string b,float r,float end){
    if(!id.count(a)||!id.count(b))return;
    V p=bones[id[a]].pos,d=bones[id[b]].pos-p;
    body.push_back({p,d,1.f/max(.001f,Vector3LengthSqr(d)),r,end-r});
 };
 limb("pelvis","spine_01",9,8);
 limb("spine_01","spine_02",8,8.5);
 limb("spine_02","spine_03",8.5,9);
 limb("spine_03","neck_01",9,6);
 for(string side:{"_l","_r"}){
    limb("upperarm"+side,"lowerarm"+side,4.7,3.2);
    limb("lowerarm"+side,"hand"+side,3.2,2);
    limb("thigh"+side,"calf"+side,7.2,4.6);
    limb("calf"+side,"foot"+side,4.6,2.7);
 }
 // Contact with exposed skin. Hash nearby surface samples once per pose.
 // Reject opposing surfaces (e.g. a hand moving past the shirt).
 unordered_map<long long,vector<int>> cells;
 auto cell=[](V p){
    return (long long)floor(p.x/4)+(long long)floor(p.y/4)*65536+(long long)floor(p.z/4)*4294967296LL;
 };
 for(int i=0;i<len(pos);i++)if(s.surface[i]==128)cells[cell(pos[i])].push_back(i);
 vector<V> skinOffset(target.size());
 if(!cells.empty())for(int i=0;i<len(target);i++){
    V p=target[i],n=normal[s.fabric[i]];
    long long key=cell(p);
    float deepest=0;
    for(int z=-1;z<=1;z++)for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
       auto it=cells.find(key+x+y*65536+z*4294967296LL);
       if(it==cells.end())continue;
       for(int j:it->second){
          V d=pos[j]-p;
          float d2=Vector3LengthSqr(d);
          if(d2>16||Vector3DotProduct(n,normal[j])<.45f)continue;
          float a=Vector3DotProduct(d,n);
          float lift=(a+.52f-.13f*max(0.f,d2-a*a))*clamp((16-d2)*.14f,0.f,1.f);
          deepest=max(deepest,lift);
       }
    }
    // Keep fitted collars close to their animated neckline.
    float limit=2.6f;
    if(id.count("neck_01")){
       float radius=Vector3Distance(p,bones[id["neck_01"]].pos);
       limit=.22f+2.38f*clamp((radius-10.f)/6.f,0.f,1.f);
    }
    skinOffset[i]=n*min(limit,deepest);
 }
 auto project=[&](V& p,bool apply){
    float depth=0;
    for(auto& c:body){
       float t=clamp(Vector3DotProduct(p-c.a,c.axis)*c.inv,0.f,1.f);
       V d=p-(c.a+c.axis*t);
       float r=c.r+c.dr*t+.18f,l2=Vector3LengthSqr(d);
       if(l2>=r*r)continue;
       float l=sqrtf(l2);depth=max(depth,r-l);
       if(apply)p=p+(l>1e-5f?d*(1/l):V{0,0,1})*(r-l);
    }
    return depth;
 };
 static const bool audit=getenv("STRIDE_CLOTH_STATS")!=nullptr;
 int before=0,after=0;float worst=0,peak=0;
 for(int i=0;i<len(target);i++){
    V& p=pos[s.fabric[i]];
    if(audit){float d=project(p,false);before+=d>.01f;worst=max(worst,d);}
    // Damped Verlet predictor with moving attachments and gravity at 30 Hz.
    if(partial && Vector3DistanceSqr(p,h.target[i])<4){
       p=p+(h.now[i]-h.target[i])*.8f;
    }else if(advance && Vector3DistanceSqr(p,h.target[i])<225){
       V travel=p-h.target[i];
       p=h.now[i]+(h.now[i]-h.prev[i])*inertia+travel*(1-inertia);
    }
    p.y-=.24f;
 }
 // Project the outer mesh only. The inner garment retains its own drape.
 vector<pair<const Skin::Contact*,V>> contacts;
 if(cfg.layers||audit)for(auto& c:s.lining){
    V n=normal[c.a]*c.bary.x+normal[c.b]*c.bary.y+normal[c.c]*c.bary.z;
    if(Vector3DotProduct(n,normal[c.vertex])<.28f)continue;
    contacts.push_back({&c,unit(n+normal[c.vertex])});
 }
 // At an armhole the opposing arm and rib cage move toward each other.
 // Keep fitted rim vertices registered to the underlying triangle, and
 // project the clearance along its deformed normal instead of a bind normal.
 vector<float> fold(pos.size());
 vector<int> inner;
 vector<V> relief;
 vector<float> amount;
 if(!contacts.empty())for(string side:{"_l","_r"}){
    auto joint=id.find("upperarm"+side);
    if(joint==id.end())continue;
    V pivot=bones[joint->second].pos;
    for(int v:s.fabric)fold[v]=max(fold[v],clamp((26.f-Vector3Distance(pos[v],pivot))/13.f,0.f,1.f));
 }
 if(!contacts.empty()&&cfg.layers){
    relief.resize(pos.size());amount.resize(pos.size());
    for(int i=0;i<len(target);i++)if(s.rank[i]==1&&fold[s.fabric[i]]>0)inner.push_back(s.fabric[i]);
 }
 auto roundFolds=[&]{
    if(inner.empty())return;
    // Relax local curvature before fitting a second layer. Keep seams
    // continuous by using only real mesh edges for this pass.
    for(int v:inner){relief[v]={};amount[v]=0;}
    for(auto& e:s.weave)if(fold[e.a]>0||fold[e.b]>0){
       float w=1.f/max(.5f,e.length*factor);
       relief[e.a]=relief[e.a]+pos[e.b]*w;amount[e.a]+=w;
       relief[e.b]=relief[e.b]+pos[e.a]*w;amount[e.b]+=w;
    }
    for(int v:inner)if(amount[v]>0){
       V d=relief[v]*(1.f/amount[v])-pos[v];
       pos[v]=pos[v]+d*(.52f*fold[v]);
       project(pos[v],true);
    }
 };
 auto layerSolve=[&](bool apply){
    int hits=0;
    for(auto& contact:contacts){
       auto& c=*contact.first;V n=contact.second,w=c.bary;
       V d=pos[c.vertex]-(pos[c.a]*w.x+pos[c.b]*w.y+pos[c.c]*w.z);
       float influence=c.fitted?fold[c.vertex]:0.f;
       if(influence>0&&apply&&cfg.layers&&!c.reverse){
          V face=unit(Vector3CrossProduct(pos[c.b]-pos[c.a],pos[c.c]-pos[c.a]));
          if(Vector3DotProduct(face,n)<0)face=face*(-1.f);
          V axis=unit(n+face*influence);
          V slide=d-axis*Vector3DotProduct(axis,d);
          V correction=slide*min(.66f*influence,1.3f/max(.001f,Vector3Length(slide)));
          pos[c.vertex]=pos[c.vertex]-correction;
          d=d-correction;
       }
       float delta=float(cfg.gap)+(apply?.44f*influence:0.f)-(c.reverse?-1:1)*Vector3DotProduct(d,n);
       if(delta>.01f)hits++;
       if(!apply||!cfg.layers||delta<=0)continue;
       V push=n*min(delta,1.8f);
       if(!c.reverse)pos[c.vertex]=pos[c.vertex]+push;
       else{
          push=push*(.85f/max(.33f,Vector3LengthSqr(w)));
          pos[c.a]=pos[c.a]+push*w.x;pos[c.b]=pos[c.b]+push*w.y;pos[c.c]=pos[c.c]+push*w.z;
       }
    }
    return hits;
 };
 int conflicts=audit?layerSolve(false):0;
 for(int pass=0;pass<5;pass++){
    for(int k=0;k<len(s.weave);k++){
       auto& e=s.weave[pass%2?k:len(s.weave)-1-k];
       V d=pos[e.b]-pos[e.a];float l=Vector3Length(d);
       float rest=e.length*factor;
       if(l<1e-5f)continue;
       V move=d*(stiffness*(l-clamp(l,.94f*rest,1.04f*rest))/l);
       pos[e.a]=pos[e.a]+move;pos[e.b]=pos[e.b]-move;
    }
    for(int i=0;i<len(target);i++){
       V& p=pos[s.fabric[i]];
       V anchor=target[i]+skinOffset[i];
       V d=p-anchor;
       p=anchor+d*min(give,(light?2.3f:stiff?1.f:1.55f)/max(.001f,Vector3Length(d)));
       if(pass==2||pass==4){
          V n=normal[s.fabric[i]];
          if(Vector3LengthSqr(skinOffset[i])>0)p=p+n*max(0.f,Vector3DotProduct(anchor-p,n)*.86f);
          project(p,true);
       }
    }
    roundFolds();
    layerSolve(true);
    if(pass==4&&cfg.layers&&!contacts.empty()){
       // Use deformed surface normals around folded sleeves. A compressed
       // armhole needs extra clearance for the triangles between samples.
       for(auto& contact:contacts){
          auto& c=*contact.first;
          if(c.reverse||!c.fitted||fold[c.vertex]<=0)continue;
          V w=c.bary,n=contact.second;
          V base=pos[c.a]*w.x+pos[c.b]*w.y+pos[c.c]*w.z;
          V face=unit(Vector3CrossProduct(pos[c.b]-pos[c.a],pos[c.c]-pos[c.a]));
          if(Vector3DotProduct(face,n)<0)face=face*(-1.f);
          float weight=fold[c.vertex];
          V out=unit(n+face*.65f);
          V ideal=base+out*(float(cfg.gap)+.50f*weight);
          pos[c.vertex]=Vector3Lerp(pos[c.vertex],ideal,.85f*weight);
       }
       // Alternate the body and layer projections at pinched seams.
       for(int k=0;k<3;k++){
          for(int i=0;i<len(target);i++)if(s.rank[i]>1)project(pos[s.fabric[i]],true);
          layerSolve(true);
       }
       for(int i=0;i<len(target);i++)if(s.rank[i]>1)project(pos[s.fabric[i]],true);
    }
 }
 // The fabric solve can leave the skin envelope. Resolve floor contact
 // before recording history, including on fractional frames.
 if(clothFloor)for(int v:s.fabric)pos[v].y=max(0.f,pos[v].y);
 if(audit&&!contacts.empty())fprintf(stderr,"layers,%d,%d,%d,%d\n",tick,len(contacts),conflicts,layerSolve(false));
 if(partial)return; // Subframe draws must not consume the next physics step.
 h.prev=advance?h.now:target;
 h.target=move(target);h.now.resize(h.target.size());h.tick=tick;
 for(int i=0;i<len(s.fabric);i++){
    V p=pos[s.fabric[i]];
    if(audit){float d=project(p,false);after+=d>.01f;peak=max(peak,d);}
    h.now[i]=p;
 }
 if(audit)fprintf(stderr,"cloth,%d,%d,%d,%d,%.4f,%.4f\n",tick,len(s.fabric),before,after,worst,peak);
}
// Loaded at the first drawing: tests build skins without a window.
unsigned gpuImage(Skin::Picture& p){
 if(!p.tried){
 p.tried=true;Image im=p.bytes.empty()?LoadImage(p.path.c_str()):LoadImageFromMemory(p.type.c_str(),(const unsigned char*)p.bytes.data(),len(p.bytes));
 if(im.data){p.gpu=LoadTextureFromImage(im);GenTextureMipmaps(&p.gpu);SetTextureFilter(p.gpu,TEXTURE_FILTER_TRILINEAR);UnloadImage(im);}
 p.bytes.clear();
 }
 return p.gpu.id?p.gpu.id:rlGetTextureIdDefault();
}
constexpr float skinMix=.5f; // Turning alone swells the inside of a bend, averaging alone crushes it: half of each deforms least.
// Where the pose brings every point of the skin, before cloth.
void placeSkin(const Skin& s,vector<V>& pos,vector<V>& normals){
 // Each slot as a turn, a size and a shift, blended as dual quaternions: a twisted wrist or a bent hip keeps its volume.
 struct M{Vector4 turn,shift;float size;};static vector<M> mats;mats.resize(s.slots.size());
 for(size_t k=0;k<s.slots.size();k++){
 auto& a=s.slots[k];if(a.bone<0)continue;
 auto m=bones[a.bone].world;
 if(a.limb>=0){auto& l=s.limbs[a.limb];ufbx_transform twist{{0,0,0},turn(limbAxis(l),limbTwist(l,a.place)),{1,1,1}};auto r=ufbx_transform_to_matrix(&twist);m=ufbx_matrix_mul(&m,&r);}
 m=ufbx_matrix_mul(&m,&a.rest);const auto t=ufbx_matrix_to_transform(&m);const auto& q=t.rotation;const auto& v=t.translation;
 mats[k]={{float(q.x),float(q.y),float(q.z),float(q.w)},{float(.5*(v.x*q.w+v.y*q.z-v.z*q.y)),float(.5*(v.y*q.w+v.z*q.x-v.x*q.z)),float(.5*(v.z*q.w+v.x*q.y-v.y*q.x)),float(-.5*(v.x*q.x+v.y*q.y+v.z*q.z))},float(cbrt(abs(t.scale.x*t.scale.y*t.scale.z)))};
 }
 static vector<pair<Vector4,float>> turns;turns.resize(s.verts.size());
 static vector<V> morph;pos.resize(s.verts.size());normals.resize(s.verts.size());
 if(!s.face.empty()){
 morph.assign(s.verts.size(),V{});
 for(auto& [control,changes]:s.face){
 float weight=clamp(float(shownPose(control,P{})[0]/90.),0.f,1.f);
 if(weight>0)for(auto& d:changes)morph[d.vertex]=morph[d.vertex]+d.offset*weight;
 }}
 for(size_t i=0;i<s.verts.size();i++){
 const auto& vertex=s.verts[i];Vector4 q{},e{};float size=0;
 for(int j=0;j<vertex.count;j++){
 auto& b=s.binds[vertex.first+j];auto& m=mats[b.slot];const auto& a=m.turn;const auto& f=mats[s.binds[vertex.first].slot].turn;
 const float w=a.x*f.x+a.y*f.y+a.z*f.z+a.w*f.w<0?-b.w:b.w;
 q={q.x+a.x*w,q.y+a.y*w,q.z+a.z*w,q.w+a.w*w};e={e.x+m.shift.x*w,e.y+m.shift.y*w,e.z+m.shift.z*w,e.w+m.shift.w*w};size+=m.size*b.w;
 }
 const float k=1/max(1e-9f,sqrtf(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w));const V u{q.x*k,q.y*k,q.z*k},d{e.x*k,e.y*k,e.z*k};const float w=q.w*k;
 V flat{};for(int j=0;j<vertex.count;j++){ // The plain average, for the part of it that rounds a bend better.
 auto& b=s.binds[vertex.first+j];auto& m=mats[b.slot];const V r{m.turn.x,m.turn.y,m.turn.z},h{m.shift.x,m.shift.y,m.shift.z},v=(s.face.empty()?vertex.p:vertex.p+morph[i])*m.size;
 flat=flat+(v+Vector3CrossProduct(r,Vector3CrossProduct(r,v)+v*m.turn.w)*2+(h*m.turn.w-r*m.shift.w+Vector3CrossProduct(r,h))*2)*b.w;
 }
 auto turned=[&](V v){return v+Vector3CrossProduct(u,Vector3CrossProduct(u,v)+v*w)*2;};
 V p=turned((s.face.empty()?vertex.p:vertex.p+morph[i])*size)+(d*w-u*(e.w*k)+Vector3CrossProduct(u,d))*2,n=turned(vertex.n);
 p=Vector3Lerp(flat,p,skinMix);normals[i]=n;pos[i]=p*factor-center;turns[i]={{u.x,u.y,u.z,w},size};
 }
 if(const auto bend=hipBend(s);!s.folds.empty()&&max(bend[0],bend[1])>0){ // A raised thigh and the belly run into one another: smoothed together, they meet in a crease.
 static vector<V> axis,real,was,grain;axis.resize(pos.size());real.resize(pos.size());was=pos;grain=normals;
 const Vector4 way=turns[s.folds[0].vertex].first;
 auto turnOf=[&](int v){const auto& q=turns[v].first;const float k=q.x*way.x+q.y*way.y+q.z*way.z+q.w*way.w<0?-1:1;axis[v]={q.x*k,q.y*k,q.z*k};real[v]={q.w*k,0,0};};
 for(auto& f:s.folds)if(f.twin<0){turnOf(f.vertex);for(int u:f.near)turnOf(u);}
 for(auto a:{&pos,&axis,&real})smoothFolds(s,*a,foldRounds);
 smoothFolds(s,normals,grainRounds);
 static vector<array<V,2>> put;put.clear();
 for(auto& f:s.folds){
 const int v=f.twin<0?f.vertex:f.twin;const float k=1/max(1e-6f,sqrtf(Vector3LengthSqr(axis[v])+real[v].x*real[v].x)),w=real[v].x*k,part=foldNow(f,bend);const V u=axis[v]*k;
 auto turned=[&](V a){return a+Vector3CrossProduct(u,Vector3CrossProduct(u,a)+a*w)*2;};
 put.push_back({Vector3Lerp(was[f.vertex],pos[v]+turned(f.bump)*(turns[v].second*factor),part),unit(Vector3Lerp(grain[f.vertex],unit(normals[v]+turned(f.grain)),part))});
 }
 for(int i=0;i<len(s.folds);i++)pos[s.folds[i].vertex]=put[i][0],normals[s.folds[i].vertex]=put[i][1];
 }
 settleShoulders(s,pos);
}
#include "mesh_contact.hpp"
// learn: only study the clothes at rest, which the first call always does.
void surfacePass(const Skin& s,vector<V>& pos,vector<V>& normals,int team,bool learn=false){
 const auto& cfg=cast[team].cloth;
 if(!learn&&!surface::review&&!cfg.triangles&&!cfg.highlight)return;
 if(!s.tree){
    s.tree=make_shared<surface::Tree>();s.tree->build(s,pos);
    vector<ufbx_transform> now;for(auto& b:bones){now.push_back(b.local);b.local=b.rest;}
    vector<V> p,n;forward();placeSkin(s,p,n);
    // Eyes and hair move freely over the clothes.
    vector<char> loose(p.size());for(int v=0;v<len(p);v++)loose[v]=s.surface[v]==64||(s.surface[v]==255&&s.tree->region[v]==1);
    s.tree->learn(p,n,s.highest,loose);
    for(int i=0;i<len(bones);i++)bones[i].local=now[i];forward();
 }
 if(learn)return;
 auto& tree=*s.tree;const bool fix=surface::review?surface::review%2==0:cfg.triangles,look=surface::review||cfg.highlight;
 int initial=0,fabric=0;if(surface::logFile){tree.scan(pos);initial=len(tree.hits);fabric=tree.fabricHits();}
 if(fix){const auto bend=hipBend(s);tree.creased.assign(pos.size(),0);for(auto& f:s.folds)tree.creased[f.vertex]=f.amount*foldNow(f,bend);tree.lay(pos,normals,cfg.gap);}
 if(look)tree.scan(pos);
 if(surface::logFile)surface::logFile<<int(clothTime)<<","<<team<<","<<tree.faces.size()<<","<<s.fabric.size()<<","<<initial<<","<<fabric<<","<<tree.hits.size()<<","<<tree.fabricHits()<<"\n";
}
// Characters after the first are tinted, so each one stays recognisable.
void drawSkin(const Skin& s,int team){
 static vector<V> pos,normals;static vector<float> light;placeSkin(s,pos,normals);light.resize(s.verts.size());
 for(size_t i=0;i<s.verts.size();i++){const V n=normals[i];
 light[i]=.56f+.24f*(n.y*.5f+.5f)+.6f*max(0.f,Vector3DotProduct(n,sun));
 if(!s.pictures.empty()){
 float key=max(0.f,Vector3DotProduct(n,unit(sun+V{0,0,.32f})));
 float rim=max(0.f,Vector3DotProduct(n,V{.84f,.30f,-.45f}));
 light[i]=.53f+.09f*n.y+.59f*key+.38f*rim*rim;
 }
 }
 drape(s,pos,normals,team);
 surfacePass(s,pos,normals,team);
 if(!s.fabric.empty()&&cast[team].cloth.preset!="off"){
    for(int i:s.fabric)normals[i]={};
    for(int t=0;t<len(s.tris);t+=3){
       int a=s.tris[t],b=s.tris[t+1],c=s.tris[t+2];
       V n=Vector3CrossProduct(pos[b]-pos[a],pos[c]-pos[a]);
       for(int i:{a,b,c})if(s.surface[i]==254)normals[i]=normals[i]+n;
    }
    for(int i:s.fabric){
       V n=unit(normals[i]);
       float rim=max(0.f,Vector3DotProduct(n,V{.84f,.30f,-.45f}));
       light[i]=.53f+.09f*n.y+.59f*max(0.f,Vector3DotProduct(n,unit(sun+V{0,0,.32f})))+.38f*rim*rim;
    }
 }
 const Color tint=array<Color,3>{Color{255,255,255,255},{165,200,255,255},{255,180,165,255}}[team%3];
 int bound=-2;
 // Cutouts must not write invisible depth over the eye, eyebrows or hair.
 static Shader cutout{};
 if(!s.pictures.empty()){
 if(!cutout.id)cutout=LoadShaderFromMemory(nullptr,R"GLSL(#version 330
 in vec2 fragTexCoord;
 in vec4 fragColor;
 uniform sampler2D texture0;
 uniform vec3 viewDir;
 out vec4 finalColor;
 void main(){
     vec4 albedo=texture(texture0,fragTexCoord);
     if(albedo.a<0.16) discard;
     if(fragColor.a<.85){
        vec3 n=normalize(fragColor.rgb*2.-1.);
        vec3 L=normalize(vec3(-.48,.78,.70));
        vec3 H=normalize(L+viewDir);
        float nh=max(dot(n,H),0.);
        float nv=clamp(dot(n,viewDir),0.,1.);
        float nd=dot(n,L);
        vec3 a=albedo.rgb;
        if(fragColor.a<.35){
           // Softbox reflection and a weaker fill on the cornea.
           float glint=pow(nh,170.)+.36*pow(max(dot(n,normalize(viewDir+vec3(.39,.14,.12))),0.),460.);
           a=mix(a,vec3(dot(a,vec3(.30,.59,.11))),.28);
           a*=vec3(.90,.99,1.05)*(.68+.32*max(nd,0.));
           a+=vec3(.94,.98,1.)*(glint+.06*pow(1.-nv,3.));
        }else{
           // Channel-specific wrap approximates diffusion across the terminator.
           vec3 wrap=vec3(.43,.29,.23);
           vec3 diffuse=max((nd+wrap)/(1.+wrap),vec3(0.));
           float edge=pow(1.-nv,3.);
           a=a*(vec3(.49,.50,.54)+.075*n.y+vec3(.62,.60,.56)*diffuse);
           a+=vec3(1.,.93,.84)*(.055*pow(nh,22.)+.03*pow(nh,92.));
           a+=vec3(.08,.095,.12)*edge;
        }
        finalColor=vec4(clamp(a,0.,1.),albedo.a);
     }else finalColor=albedo*fragColor;
 }
 )GLSL");
 BeginShaderMode(cutout);
 SetShaderValue(cutout,GetShaderLocation(cutout,"viewDir"),&sight,SHADER_UNIFORM_VEC3);
 }
 for(size_t t=0;t<s.paint.size();t++){
 Color c=s.paint[t];c.r=c.r*tint.r/255;c.g=c.g*tint.g/255;c.b=c.b*tint.b/255;
 if(s.image[t]!=bound){
 // rlBegin resets the texture and rlSetTexture may open a batch in another mode, so both sides are needed.
 if(bound!=-2)rlEnd();
 bound=s.image[t];unsigned id=bound<0?rlGetTextureIdDefault():gpuImage(s.pictures[bound]);
 rlSetTexture(id);rlBegin(RL_TRIANGLES);rlSetTexture(id);
 }
 for(int k=0;k<3;k++){
 int v=s.tris[3*t+k];float l=light[v];auto g=[&](int x){return (unsigned char)min(255.f,x*l);};
 if(bound>=0&&s.surface[v]<200){
    V n=normals[v];rlColor4ub((n.x+1)*127.5f,(n.y+1)*127.5f,(n.z+1)*127.5f,s.surface[v]);
 }else rlColor4ub(g(c.r),g(c.g),g(c.b),255);rlTexCoord2f(s.uv[3*t+k].x,s.uv[3*t+k].y);rlVertex3f(pos[v].x,pos[v].y,pos[v].z);
 }}
 if(bound!=-2)rlEnd();
 rlSetTexture(rlGetTextureIdDefault());
 if(!s.pictures.empty())EndShaderMode();
 if(s.tree&&(surface::review?surface::review>=3:cast[team].cloth.highlight)){
    for(auto h:s.tree->hits)for(int f:{h.a,h.b}){
       auto [a,b,c]=s.tree->faces[f];V off=sight*.12f;
       DrawTriangle3D(pos[a]+off,pos[b]+off,pos[c]+off,Color{255,54,30,255});
    }
 }
}
// Skin written by fortnite_porting.py. Null without the file: the player is then drawn from plain shapes.
const fs::path wardrobe="exports/fortnite/skins";
vector<string> outfits(){
 vector<string> out;error_code e;for(auto& f:fs::directory_iterator(wardrobe,e))if(f.path().extension()==".fbx")out.push_back(f.path().stem().u8string());
 sort(out.begin(),out.end());return out;
}
bool hasOutfit(const string& name){const auto all=outfits();return find(all.begin(),all.end(),name)!=all.end();}
const Skin* playerSkin(){
 static map<string,Skin> worn;auto found=worn.find(outfit);
 if(found==worn.end()){
 found=worn.emplace(outfit,Skin{}).first;auto& skin=found->second;const auto index=boneIndex();
 auto at=[&](const ufbx_node* n){auto it=n?index.find(n->name.data):index.end();return it==index.end()?-1:it->second;};
 if(Scene sc=readFBX(outfit.empty()?"FN_Mannequin.fbx":(wardrobe/(outfit+".fbx")).u8string().c_str())){
 skin=buildSkin(sc.get(),at,{190,190,190,255});
 if(!outfit.empty())for(auto n:sc->nodes)if(at(n)>=0&&at(n->parent)>=0)skin.joints[at(n)]=n->local_transform;
 }}
 return found->second.tris.empty()?nullptr:&found->second;
}
// Show the selected Fortnite player in another outfit, or in the usual one with no name. The animation does not change.
void dress(const string& name){
 if(source!=playerProfile)fail("Clique d'abord sur Vers Fortnite");
 if(!name.empty()&&!hasOutfit(name))fail("Skin absent : "+name);
 outfit=name;for(auto& b:bones)b.fit=0;
 if(auto s=playerSkin())for(auto& [i,own]:s->joints){
 auto& b=bones[i];const V usual=vec(b.rest.translation),mine=vec(own.translation);
 if((!b.parent&&b.name!="pelvis")||b.name.rfind("ik_",0)==0||Vector3Length(usual)<.01f||Vector3Length(mine)<.01f)continue; // Helpers follow the clip alone.
 b.fitTurn=alignV(usual,mine);b.fit=Vector3Length(mine)/Vector3Length(usual);
 }
}
const Skin& sceneSkin(){
 static deque<pair<Scene,Skin>> cache;
 for(auto& c:cache)if(c.first==scene)return c.second;
 if(cache.size()>=8){for(auto& p:cache.front().second.pictures)if(p.gpu.id)UnloadTexture(p.gpu);cache.pop_front();}
 cache.emplace_back(scene,buildSkin(scene.get(),[](const ufbx_node* n){auto it=ids.find(const_cast<ufbx_node*>(n));return it==ids.end()?-1:it->second;},{192,207,223,255}));
 return cache.back().second;
}
