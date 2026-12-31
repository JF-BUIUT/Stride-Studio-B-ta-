#include "export.hpp"
#include "skin.hpp"
#include "ui.hpp"
void tri(V a,V b,V c,int color){
 V normal=unit(Vector3CrossProduct(b-a,c-a));
 float light=.48f+.52f*max(0.f,Vector3DotProduct(normal,sun));
 Color q=col(color);q.r*=light;q.g*=light;q.b*=light;
 DrawTriangle3D(a,b,c,q);
}
void segment(V a,V b,float r,float s,int color,float depth=1){
 V d=unit(b-a),x=unit(Vector3CrossProduct(d,abs(d.z)>.94?V{0,1,0}:V{0,0,1})),z=Vector3CrossProduct(d,x)*depth;
 auto ring=[&](int i){float t=2*PI*i/16;return x*cosf(t)+z*sinf(t);};
 for(int i=0;i<16;i++){
 V u=ring(i),v=ring(i+1);
 tri(a+u*r,a+v*r,b+u*s,color);tri(b+u*s,a+v*r,b+v*s,color);
 tri(a,a+v*r,a+u*r,color);tri(b,b+u*s,b+v*s,color);
 }}
void fingers(string side,int palm,int color){
 auto at=[&](string n){return bones[findBone(n+side)].pos;};
 V wrist=at("hand");
 for(string f:{"index","middle","ring","pinky","thumb"}){
 V a=at(f+"_01"),b=at(f+"_02"),c=at(f+"_03"),tip=c+rotateV(bones[findBone(f+"_03"+side)].orientation,{side=="_l"?1.f:-1.f,0,0})*2.2f;
 float r=f=="thumb"?1.15f:f=="pinky"?.8f:.95f;
 segment(wrist,a,1.9f,f=="thumb"?1.3f:1.5f,palm);
 segment(a,b,r*1.1f,r,color);segment(b,c,r,r*.9f,color);segment(c,tip,r*.9f,r*.7f,color);
 for(V v:{a,b,c})DrawSphereEx(v,r*1.05f,8,10,col(palm));
 }}
bool studioRender=false;
void model(){
 const bool player=source==playerProfile;
 static const string names[]={"root","pelvis","spine_02","spine_04","spine_05","neck_01","head","clavicle_l","upperarm_l","lowerarm_l","hand_l","thigh_l","calf_l","foot_l","ball_l","clavicle_r","upperarm_r","lowerarm_r","hand_r","thigh_r","calf_r","foot_r","ball_r"};
 auto id=[&](int i){return player?findBone(names[i]):i;};auto p=[&](int i){return bones[id(i)].pos;};
 const int shell=studioRender?(who?0xffab68:0xc9f7f4):0xd9e4f3,dark=studioRender?0x273753:0x48576c;
 segment(p(1)-V{0,5,0},p(2),16,12,dark,.72);
 segment(p(2),p(3),12,18,shell,.74);
 segment(p(3),p(4),18,21,shell,.65);
 segment(p(4),p(5),21,8,shell,.59);
 segment(p(5),p(6),6,6,dark);
 auto head=[&](double y){return player?p(6)+unit(p(6)-p(5))*float(y+4):display(ufbx_transform_position(&bones[6].world,{0,y,0}));};
 segment(head(-8),head(1),7,10,shell,1.1);segment(head(1),head(6),10,10,dark,1.1);
 segment(head(6),head(12),10,8,shell,1.1);segment(head(12),head(14),8,5,shell);
 for(int i:{8,16}){
 for(int j:{0,1,3,4}){
 V a=p(i+j),b=p(i+j+1);float w=j==3?10:j==4?7:6;
 DrawSphereEx(a,w*.84,12,16,col(0x394659));
 segment(a,b,w*.64,w*.5,dark);
 int color=id(i+j)==sel?mint:shell;
 segment(Vector3Lerp(a,b,.09),Vector3Lerp(a,b,.29),w*.92,w,color);
 segment(Vector3Lerp(a,b,.29),Vector3Lerp(a,b,.88),w,w*.64,color);
 segment(Vector3Lerp(a,b,.79),Vector3Lerp(a,b,.83),w*.73,w*.7,studioRender&&who?0xff683a:0x409f9a);
 }
 V a=p(i+2);
 if(player)fingers(i==8?"_l":"_r",dark,shell);
 else segment(a,a+unit(a-p(i+1))*11,4,4.6,dark);
 segment(p(i+5)-V{0,2,4},p(i+6),6,5,dark);
 }}
// The selected character, in its own space.
bool skinned(){return scene?!sceneSkin().tris.empty():source==playerProfile&&playerSkin();}
void drawEnvironment(){
 for(auto& a:cast)for(auto& b:a.solids){
    V p=across(a,cast[who],b.center);
    rlPushMatrix();rlTranslatef(p.x,p.y,p.z);rlRotatef(a.yaw-cast[who].yaw,0,1,0);
    DrawCubeV({},b.size,col(0x415879));
    DrawCubeV({0,b.size.y*.5f-.5f,0},{b.size.x+.3f,1,b.size.z+.3f},col(0x5bcfbc));
    DrawCubeWiresV({},b.size,col(0x86a8b8));rlPopMatrix();
 }
}
void drawBody(){
 if(scene)drawSkin(sceneSkin(),who);
 else if(skinned())drawSkin(*playerSkin(),who);
 else model();
}
V shade={.39f,0,-.55f}; // Ground shadow per cm of height.
// Run f for every character at time t, with the drawing matrix and light set for its place in the scene.
template<class F> void eachBody(double t,F f){
 f();const int home=who;
 others([&](int i){
 update(t);
 V o=across(cast[i],cast[home],{0,0,0});float angle=cast[i].yaw-cast[home].yaw;
 V light=sun,cover=shade,eyeBefore=sight;Q back=turn({0,1,0},-angle);sight=rotateV(back,sight);sun=rotateV(back,sun);shade=rotateV(back,shade);
 int s=sel;if(!scene)sel=-1;
 rlPushMatrix();rlTranslatef(o.x,o.y,o.z);rlRotatef(angle,0,1,0);f();rlPopMatrix();
 sel=s;sun=light;shade=cover;sight=eyeBefore;
 });
}
float yaw=.59,pitch=.15,zoom=1;
V slide{},led{}; // Camera offset from the scene centre, and how far the characters have walked from it.
double shown=0;
enum Tool {Pick,Rotate,IK};
Tool tool=Pick;
bool worldMode=false,graph=false;
int listed=0; // Joints shown in the list and the view: body, fingers, or all.
string query;
bool shownBone(int i){
 auto& n=bones[i].name;
 static string known;static bool standard=false; // Other rigs have no French names: list them whole.
 if(const string rig=source+to_string(bones.size());known!=rig){known=rig;standard=false;for(auto& b:bones)standard=standard||french(b.name)!=b.name;}
 return listed==2||!standard||(french(n)!=n&&finger(n)==(listed==1));
}
bool matches(int i){auto& n=bones[i].name;for(auto& s:{n,french(n)})if(plain(s).find(plain(query))!=string::npos)return true;return false;}
void showBone(){for(int i=0;i<len(bones)&&!shownBone(sel);i++)if(shownBone(i))sel=i;} // Rigs start on a helper bone.
bool playing=false;
void remember(State before);
#include "gizmos.hpp"
bool skeleton=true;
void drawWorld(double t,bool solo=false){
 clothTime=t;
 for(int i=-24;i<=24;i++){
 int c=i%5?0x303d49:0x435262;const float ox=125*roundf(led.x/125),oz=125*roundf(led.z/125),x=ox+i*25.f,z=oz+i*25.f; // The ground goes on wherever they walk.
 DrawLine3D({x,0,oz-600},{x,0,oz+600},col(x?c:0x42698a));
 DrawLine3D({ox-600,0,z},{ox+600,0,z},col(z?c:0x824c54));}
 DrawCircle3D({0,0,0},77,{1,0,0},90,col(0x468478));
 rlDisableBackfaceCulling();
 drawEnvironment();
 if(solo)drawBody();else eachBody(t,drawBody);
 rlDrawRenderBatchActive();rlEnableBackfaceCulling();
}
// The view keeps looking at the same place while the reference character changes or turns.
void turnView(float was){float angle=was-cast[who].yaw;yaw+=angle*DEG2RAD;for(V* v:{&slide,&led})*v=rotateV(turn({0,1,0},angle),*v);}
// The camera walks along with root bones that travel.
void followRoots(double t){
 V to{};const int home=who;everyone([&](int i){update(t);V at=worldPos(0);at.y=0;to+=(across(cast[i],cast[home],at)-across(cast[i],cast[home],{}))*(1.f/cast.size());});
 led=Vector3Length(to-led)>200?to:led+(to-led)*.12f;
}
void switchTo(int i){float was=cast[who].yaw;selectActor(i);showBone();update(shown);turnView(was);say(cast[who].name+" choisi");}
void resetView(){yaw=.59;pitch=.15;zoom=1;slide={};}
void viewport(int L,int R,int B){
 const int H=high(),W=wide();
 const bool over=hit(L,100,R-L,B-100);
 if(over){
 zoom=clamp(zoom*(1+GetMouseWheelMove()*.08f),.25f,8.f);
 if(IsMouseButtonDown(1)){yaw-=mouseMove().x*.01f;pitch=clamp(pitch+mouseMove().y*.007f,-1.45f,1.45f);}
 }
 V target=castCenter()+led+slide+V{0,90,0};
 V dir={sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch)},right{cosf(yaw),0,-sinf(yaw)};
 V up=unit(Vector3CrossProduct(dir,right));
 float scale=226.f/(B-95)/zoom;
 if(over&&IsMouseButtonDown(2)){V move=(up*mouseMove().y-right*mouseMove().x)*scale;slide=slide+move;target=target+move;}
 target=target-up*(H*.5f-(B+95)*.5f)*scale+right*(W-L-R)*.5f*scale;
 Camera3D cam{target+dir*550,target,up,H*scale,CAMERA_ORTHOGRAPHIC};
 clip(L,54,R-L,B-54);
 DrawRectangleGradientV(L,54,R-L,B-54,col(0x283545),col(0x121921));
 EndMode2D();BeginMode3D(cam);sight=unit(cam.position-cam.target);
 drawWorld(shown);
 EndMode3D();BeginMode2D({{},{},0,unitSize});
 if(over&&click()&&tool!=Pick)playing=false;
 float dist=13;int pick=-1;
 for(int pass:{0,1})for(int i=0;i<len(bones);i++){
 auto& b=bones[i];if(i!=sel&&!shownBone(i))continue;
 Vector2 a=onScreen(b.pos,cam);
 if(!pass){
 if(skeleton&&b.parent>=0&&shownBone(b.parent))DrawLineEx(onScreen(bones[b.parent].pos,cam),a,2,col(0x46dfbd,175));
 continue;}
 float d=Vector2Distance(a,mouse());if(d<dist){dist=d;pick=i;}
 if(skeleton||i==sel){
 DrawCircleV(a,i==sel?7:4,col(ink));DrawCircleV(a,i==sel?5:2.6,col(i==sel?gold:mint));
 if(i==sel)DrawCircleLinesV(a,11,col(gold));}
 }
 if(over&&pick>=0&&!IsMouseButtonDown(0)&&!IsMouseButtonDown(1)){
 auto name=french(bones[pick].name);int w=int(textWidth(name,14,1));
 box(mouse().x+14,mouse().y+12,w+16,24,ink,5);label(name,mouse().x+22,mouse().y+16,white,14,1);
 }
 if(!manipulate(cam,scale,right,up,dir,over,pick)&&over&&click()){
 // No joint there: take the limb under the mouse, else another character.
 float near=14*factor/scale;int body=who;
 const int home=who;auto limbs=[&](int k){
 auto at=[&](int i){return onScreen(across(cast[k],cast[home],bones[i].pos),cam);};
 for(int i=0;i<len(bones);i++)if(int p=bones[i].parent;p>=0&&shownBone(i)&&shownBone(p)){
 Vector2 a=at(p),d=at(i)-a;float n=Vector2DotProduct(d,d),u=n>0?clamp(Vector2DotProduct(mouse()-a,d)/n,0.f,1.f):0;
 float gap=Vector2Distance(mouse(),a+d*u);if(gap<near){near=gap;body=k;pick=p;}
 }};
 if(pick<0)limbs(who);
 if(pick<0)others([&](int k){update(shown);limbs(k);});
 if(pick>=0){if(body!=who)switchTo(body);sel=pick;}
 }
 drawLocks(cam,L+20,110);
 const char* tools[]={"Choisir   Q","Tourner   R","Placer   K"};
 const char* helps[]={"Clique sur un point du corps pour le choisir","Glisse un anneau autour de l'os choisi pour le tourner. Maj affine","Glisse une main, un pied ou le bassin : le reste du membre suit"};
 for(int i:{Pick,Rotate,IK})if(button(tools[i],L+14+98*i,62,92,tool==i?Main:Plain,helps[i])||letter("QRK"[i]))tool=Tool(i);
 if(tool==Rotate&&button(worldMode?"Monde":"Local",L+308,62,62,Plain,"Axes des anneaux : ceux de l'os, ou ceux de la scène"))worldMode=!worldMode;
 static int side=0;
 if(button("Vue",R-236,62,46,Plain,"Tourne la caméra : face, côté, dos, trois quarts")||letter(KEY_V)){side=(side+1)%4;yaw=array<float,4>{.59f,0,PI/2,PI}[side];pitch=.08f;}
 if(button("Recentrer",R-184,62,84,Plain,"Remet la caméra au départ")){side=0;resetView();}
 if(button("Squelette",R-94,62,80,skeleton?On:Plain,"Affiche ou cache les points du squelette"))skeleton=!skeleton;
 const char* hint=tool==Rotate?"Maj  Précision":tool==IK?"Maj  Profondeur     Alt  Coude ou genou":"Clic droit  Tourner la vue     Molette  Zoom     Clic molette  Déplacer";
 box(L+8,B-30,int(MeasureTextEx(regular,hint,14,0).x)+16,24,0x161d26,5);label(hint,L+16,B-26,gray,14);
 EndScissorMode();
}
// Contact sheet of (frame, view) cells as a base64 PNG, independent of the editor camera. focus frames one bone closely.
string sheet(const vector<pair<int,string>>& shots,int W,int H,int columns,int focus=-1,bool solo=false){
 struct View{V eye;const char* name;};
 const map<string,View> views={{"front",{{0,76,545},"FACE"}},{"side",{{545,76,0},"PROFIL GAUCHE"}},{"back",{{0,76,-545},"DOS"}},{"three_quarter",{{400,130,385},"TROIS QUARTS"}}};
 V lo{INFINITY,0,INFINITY},hi{-INFINITY,0,-INFINITY};
 auto grow=[&](V p){lo=Vector3Min(lo,p);hi=Vector3Max(hi,p);};
 vector<pair<V,V>> own;float near=226; // The box of each frame: a character that travels is followed.
 for(auto& [t,name]:shots){
 const V low=lo,high=hi;lo={INFINITY,0,INFINITY};hi={-INFINITY,0,-INFINITY};
 if(!views.count(name))fail("Vue inconnue : "+name);
 update(t);for(auto& b:bones)grow(b.pos);
 const int home=who;if(!solo)others([&](int i){update(t);for(auto& b:bones)grow(across(cast[i],cast[home],b.pos));});
 own.push_back({lo,hi});near=max({near,hi.y-lo.y+56,(max(hi.x-lo.x,hi.z-lo.z)+60)*H/W});lo=Vector3Min(lo,low);hi=Vector3Max(hi,high);
 }
 float height=max({226.f,hi.y-lo.y+56,(max(hi.x-lo.x,hi.z-lo.z)+60)*H/W});
 const bool follow=height>1.35f*near;if(follow)height=near;
 V look{(lo.x+hi.x)/2,lo.y-24+height/2,(lo.z+hi.z)/2};
 columns=min(columns,len(shots));const int selected=sel,rows=(len(shots)+columns-1)/columns;
 if(!scene)sel=-1;
 auto target=LoadRenderTexture(2*W,2*H);
 Image page=GenImageColor(columns*W,rows*H,BLACK);
 for(int k=0;k<len(shots);k++){
 auto& [t,name]=shots[k];auto& view=views.at(name);update(t);
 if(follow)look={(own[k].first.x+own[k].second.x)/2,look.y,(own[k].first.z+own[k].second.z)/2};
 if(focus>=0){look=bones[focus].pos;height=50;}
 Camera3D cam{look+view.eye,look,{0,1,0},height,CAMERA_ORTHOGRAPHIC};
 BeginTextureMode(target);ClearBackground(col(k%2?0x1b2530:0x202c39));
 BeginMode3D(cam);sight=unit(cam.position-cam.target);drawWorld(t,solo);EndMode3D();
 auto at=[&](int i){return GetWorldToScreenEx(bones[i].pos,cam,2*W,2*H);};
 if(!skinned())for(int i=0;i<len(bones);i++){
 int p=bones[i].parent;if(p<0||(!scene&&p==0)||bones[i].name.rfind("ik_",0)==0)continue;
 DrawLineEx(at(p),at(i),3,col(mint,190));DrawCircleV(at(i),5,col(gold));
 }
 label(TextFormat("%s   %d / %d",view.name,t,last),36,28,white,40,1);
 EndTextureMode();
 Image cell=LoadImageFromTexture(target.texture);
 ImageFlipVertical(&cell);ImageFormat(&cell,PIXELFORMAT_UNCOMPRESSED_R8G8B8);ImageResize(&cell,W,H);
 ImageDraw(&page,cell,{0,0,float(W),float(H)},{float(k%columns*W),float(k/columns*H),float(W),float(H)},WHITE);
 UnloadImage(cell);
 }
 UnloadRenderTexture(target);sel=selected;update(frame);
 ImageFormat(&page,PIXELFORMAT_UNCOMPRESSED_R8G8B8);
 int size=0,length=0;auto png=ExportImageToMemory(page,".png",&size);UnloadImage(page);
 if(!png)fail("Image PNG impossible");
 auto text=EncodeDataBase64(png,size,&length);MemFree(png);
 string out(text,length);MemFree(text);return out;
}
