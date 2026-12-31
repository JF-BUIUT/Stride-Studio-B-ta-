// Several characters share the timeline. The globals always hold the selected one; the others wait here.
struct FabricSettings{
 string preset="standard";
 double gap=.48;
 bool layers=true,triangles=true,highlight=false;
 J data() const{return {{"preset",preset},{"gap_cm",gap},{"layers",layers},{"triangles",triangles},{"highlight",highlight}};}
 void read(const J& j){
    if(!j.is_object())fail("Expected cloth settings");
    preset=j.value("preset",preset);gap=j.value("gap_cm",gap);layers=j.value("layers",layers);
    triangles=j.value("triangles",true);highlight=j.value("highlight",false);
    if(!set<string>{"off","light","standard","stiff"}.count(preset)||!isfinite(gap)||gap<.1||gap>1.5)
       fail("Invalid cloth settings");
 }
};
struct Solid{V center,size;};
vector<Solid> readSolids(const J& j){
 if(!j.is_array()||j.size()>32)fail("Expected up to 32 collision boxes");
 vector<Solid> out;
 for(auto& item:j){
    V c=readVec(item.at("center")),s=readVec(item.at("size"));
    if(Vector3Length(c)>10000||min({s.x,s.y,s.z})<1||max({s.x,s.y,s.z})>5000)fail("Invalid collision box");
    out.push_back({c,s});
 }
 return out;
}
struct Actor{
 vector<Solid> solids;
 FabricSettings cloth;
 string name="Joueur";float x=0,z=0,yaw=0; // Placement in the scene, cm and degrees. Each clip stays relative to its own root.
 vector<Bone> bones;vector<Layer> layers;int active=-1,sel=0;
 string outfit;string source;Scene scene;map<ufbx_node*,int> ids;float factor=1;V center{};
};
vector<Actor> cast(1);
int who=0;
void swapActor(Actor& a){
 swap(bones,a.bones);swap(layers,a.layers);swap(active,a.active);swap(sel,a.sel);
 swap(outfit,a.outfit);swap(source,a.source);swap(scene,a.scene);swap(ids,a.ids);swap(factor,a.factor);swap(center,a.center);
}
void selectActor(int i){
 if(i<0||i>=len(cast))fail("Personnage inconnu");
 swapActor(cast[who]);who=i;swapActor(cast[who]);
}
int findActor(const string& name){
 for(int i=0;i<len(cast);i++)if(cast[i].name==name)return i;
 fail("Personnage inconnu : "+name);
}
// Run f as every other character, then come back to the selected one, even after an error.
template<class F> void others(F f){
 struct Back{int home=who;~Back(){if(who!=home)selectActor(home);}} back;
 for(int i=0;i<len(cast);i++)if(i!=back.home){selectActor(i);f(i);}
}
template<class F> void everyone(F f){f(who);others(f);}
// From character a's own space to character b's.
V across(const Actor& a,const Actor& b,V p){
 const V up{0,1,0};
 p=rotateV(turn(up,a.yaw),p)+V{a.x-b.x,0,a.z-b.z};
 return rotateV(turn(up,-b.yaw),p);
}
// Middle of the scene in the selected character's space.
V castCenter(){
 V mid{};for(auto& a:cast)mid=mid+across(a,cast[who],{0,0,0});return mid*(1.f/cast.size());
}
int sceneEnd(){int end=1;everyone([&](int){end=max(end,minDuration());});return end;}
// Loading a clip into one character must not cut the others short.
void fitScene(int before){if(cast.size()>1)last=max({last,before,sceneEnd()});}
void place(Actor& a,float x,float z,float yaw){
 for(float v:{x,z,yaw})if(!isfinite(v)||abs(v)>1e4)fail("Placement invalide");
 a.x=x;a.z=z;a.yaw=remainder(yaw,360.f);
}
// Exports are named after characters, so names from a file are checked too.
void newName(const string& name){
 if(name.empty()||name.size()>24||name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-")!=string::npos)fail("Nom de personnage invalide : 1 à 24 lettres sans accent, chiffres, espaces, - ou _");
 for(auto& a:cast)if(a.name==name)fail("Personnage en double : "+name);
}
// New character on the selected skeleton: at rest, or with the same animation. It becomes the selected one.
void addActor(const string& name,bool copy){
 newName(name);
 if(cast.size()>=8)fail("8 personnages au maximum");
 Actor a;a.cloth=cast[who].cloth;a.bones=bones;a.layers=layers;a.outfit=outfit;a.source=source;a.scene=scene;a.ids=ids;a.factor=factor;a.center=center;a.name=name;
 if(!copy){a.layers.clear();for(auto& b:a.bones)b.clear();}
 cast.push_back(move(a));selectActor(len(cast)-1);
}
void removeActor(int i){
 if(cast.size()<2)fail("Il faut garder un personnage");
 int next=i==who?(i?i-1:1):who;
 selectActor(next);cast.erase(cast.begin()+i);if(who>i)who--;
}
// A free place 120 cm from the selected character: in front if possible, looking at it.
void placeFacing(Actor& a,const Actor& other){
 for(float side:{0.f,90.f,-90.f,180.f,45.f,-45.f,135.f,-135.f}){
 V spot=across(other,Actor{},rotateV(turn({0,1,0},side),{0,0,120}));
 bool open=true;for(auto& o:cast)open=open&&(&o==&a||hypotf(o.x-spot.x,o.z-spot.z)>60);
 if(open||side==-135){place(a,spot.x,spot.z,other.yaw+side+180);return;}
 }
}
// The selected character keeps the single-character file layout.
void dress(const string& name);bool hasOutfit(const string& name);
J sceneData(){
 auto one=[](int i){J j=project();auto& a=cast[i];j["cloth"]=a.cloth.data();for(auto& b:a.solids)j["boxes"].push_back({{"center",xyz(b.center)},{"size",xyz(b.size)}});j["name"]=a.name;if(!outfit.empty())j["outfit"]=outfit;j["place"]={a.x,a.z,a.yaw};return j;};
 J j=one(who);j["who"]=who;j["others"]=J::array();
 others([&](int i){j["others"].push_back(one(i));});
 return j;
}
void restoreScene(const J& j){
 const J rest=j.value("others",J::array());const int at=j.value("who",0),n=len(rest)+1;
 if(n>8||at<0||at>=n)fail("Scene invalide");
 swapActor(cast[who]);cast=vector<Actor>(n);who=0;for(auto& a:cast)a.name.clear();
 for(int i=0;i<n;i++){
 const J& one=i==at?j:rest[i<at?i:i-1];
 if(i)selectActor(i);
 restore(one);if(string o=one.value("outfit","");hasOutfit(o))dress(o);if(one.contains("boxes"))cast[i].solids=readSolids(one.at("boxes"));if(one.contains("cloth"))cast[i].cloth.read(one.at("cloth"));string name=one.value("name",i?"Bot "+to_string(i):"Joueur");newName(name);cast[i].name=name;
 array<float,3> p=one.value("place",array<float,3>{0,0,0});place(cast[i],p[0],p[1],p[2]);
 }
 selectActor(at);last=j.at("end");frame=j.at("frame");looping=j.value("loop",false);
 if(sceneEnd()>last)fail("Durée invalide");
}
// The open project: its name, the file Ctrl S writes over, and the revision that file holds.
struct Document{string name="Course",file;long saved=0;};
shared_ptr<Document> doc=make_shared<Document>();
// Everything an edit can change. Copies share the FBX scenes, and undoing past Ouvrir returns to the earlier document.
struct State{vector<Actor> cast;int who,last,frame;bool looping;long revision;shared_ptr<Document> doc;size_t keys=0;};
long revision=0; // Names the content: undoing back to what was saved counts as saved.
State state(){
 swapActor(cast[who]);State s{cast,who,last,frame,looping,revision,doc};swapActor(cast[who]);
 for(auto& a:s.cast)for(auto& b:a.bones)s.keys+=b.keys.size();
 return s;
}
void recall(State s){
 swapActor(cast[who]);cast=move(s.cast);who=s.who;last=s.last;frame=s.frame;looping=s.looping;revision=s.revision;doc=s.doc;swapActor(cast[who]);
}
