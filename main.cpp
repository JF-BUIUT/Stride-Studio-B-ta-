#include "bridge.hpp"
#include "graph.hpp"
#include "panels.hpp"
#include "stage.hpp"
#include "credits.hpp"
#include "tests.hpp"
int askSave(void* window);
string askFile(void* window,bool saving,string name);
void reveal(string path);
vector<string> arguments();
void runBlender(const fs::path&,const fs::path&,bool);
double speed=1;
const char* rescue="exports/Recuperation.stride";
// Ctrl S writes over the open project; the first time, ask where.
bool saveFile(bool elsewhere=false){
 string path=doc->file;
 if(path.empty()||elsewhere)path=IsWindowHidden()?fresh("Motion",".stride"):askFile(GetWindowHandle(),true,doc->name);
 if(path.empty())return false;
 doc->file=save(path);doc->name=fs::u8path(path).stem().u8string();fs::remove(rescue);return true;
}
bool mayClose(){
 if(IsWindowHidden()||!unsaved())return true;
 int answer=askSave(GetWindowHandle());
 return answer>0?saveFile():answer==0;
}
// Dropped or opened files: an FBX animation is read at once.
void openFile(string path){
 loadFile(path);
 if(!scene||source!=path||!scene->anim_stacks.count)return;
 if(attempt([&]{loadFile(path,true);}))say("Animation chargée   /   clique sur Vers Fortnite pour la mettre sur le joueur");
}
void topBar(int W){
 box(0,0,W,54,ink);
 for(int i=0;i<3;i++)DrawRectanglePro({float(21+i*8),float(18-i*2),5,20},{},19,col(mint));
 label("STRIDE",50,12,white,23,1);
 int x=140;auto item=[&](const char* name,int w,Look look,const char* help){x+=w+6;return button(name,x-w-6,11,w,look,help);};
 if(item("Nouveau",80,Plain,fs::exists(playerProfile)?"Scène vide avec le joueur Fortnite. Ctrl Z pour revenir":"Scène de démonstration. Ctrl Z pour revenir"))later([]{newScene(fs::exists(playerProfile));say("Nouvelle scène   /   Ctrl Z pour revenir");});
 if(item("Ouvrir",66,Plain,"Ctrl O. Projet .stride ou animation .fbx")||letter(KEY_O,true))later([]{if(IsWindowHidden())return;string path=askFile(GetWindowHandle(),false,"");if(!path.empty())openFile(path);});
 if(item("Enregistrer",98,Plain,"Ctrl S. Avec Maj : enregistrer sous un autre nom")||letter(KEY_S,true))later([]{saveFile(fine());});
 if(item("Annuler",76,history.empty()?Off:Plain,"Ctrl Z")||(!fine()&&letter(KEY_Z,true)))later([]{travel(history,future);});
 if(item("Rétablir",76,future.empty()?Off:Plain,"Ctrl Y")||letter(KEY_Y,true)||(fine()&&letter(KEY_Z,true)))later([]{travel(future,history);});
 if(button("Exporter FBX",W-122,11,110,Main,"Écrit l'animation du personnage choisi dans le dossier exports"))later([]{exportClip("");});
 if(item("Auto-rig",76,Quiet,english?"T- or A-pose mesh via Blender. FBX, OBJ, GLB":"Maillage en T ou en A via Blender. FBX, OBJ, GLB"))later([]{
 if(IsWindowHidden())return;
 auto path=askFile(GetWindowHandle(),false,"<rig>");if(path.empty())return;
 string dest=fresh("Rig",".fbx");runBlender(fs::u8path(path),fs::u8path(dest),true);loadFile(dest);
 });
 if(item(english?"FR":"EN",40,Plain,english?"Français":"English"))setEnglish(!english);
 if((W>1210&&item("F8",40,sense::hud?On:Quiet,english?"Live joint angles":"Angles des articulations en direct"))||pressed(KEY_F8))sense::hud=!sense::hud;
 if(item(english?"Play  F9":"Jouer  F9",84,steer::live?On:Quiet,english?"Move the character from the keyboard, recorded as you go. With two characters: a fight":"Dirige le personnage au clavier, tout est enregistré. À deux personnages : un combat")||IsKeyPressed(KEY_F9))later([]{if(steer::live)steer::stop();else steer::start();});
 int right=W-134;
 if(source!=playerProfile&&fs::exists(playerProfile)){right-=122;if(button("Vers Fortnite",right,11,116,Quiet,"T. Met cette animation sur le squelette du joueur Fortnite")||letter(KEY_T))later([]{retarget();});}
 if(GetTime()-connected<15&&right>x+40){right-=34;DrawCircle(right+8,27,4,col(mint));label("IA",right+16,18,mint,15,1);}
 if(right>x+32)clipped(doc->name+(unsaved()?"   (non enregistré)":""),x+8,17,right-x-16,unsaved()?gold:white,16,1);
}
void boneList(int L,int B){
 static int scroll=0,seen=-1;static string shape;
 box(0,54,L,B-54,panel);
 textField(query,14,64,L-28,"Chercher un os");
 const char* names[]={"Corps","Doigts","Tous"};
 for(int i=0;i<3;i++)if(button(names[i],14+73*i,102,67,query.empty()&&listed==i?On:Plain)){listed=i;query="";scroll=0;}
 vector<int> list; // Each bone is followed by its children.
 auto walk=[&](auto& self,int parent)->void{for(int i=parent+1;i<len(bones);i++)if(bones[i].parent==parent){if(query.empty()?shownBone(i):matches(i))list.push_back(i);self(self,i);}};
 walk(walk,-1);
 const int top=142,rows=max(1,(B-top-6)/23),most=max(0,len(list)-rows);
 if(hit(0,top,L,B-top))scroll-=int(GetMouseWheelMove()*3);
 if(sel!=seen){ // Bring a bone picked in the view into sight.
 seen=sel;auto at=find(list.begin(),list.end(),sel);
 if(at!=list.end()){int i=int(at-list.begin());if(i<scroll||i>=scroll+rows)scroll=i-rows/2;}
 }
 scroll=clamp(scroll,0,most);
 if(list.empty())label("Aucun os de ce nom",20,top+4,gray,15);
 for(int r=scroll;r<min(len(list),scroll+rows);r++){
 const int i=list[r],y=top+(r-scroll)*23;auto& b=bones[i];int d=0;
 for(int k=b.parent;k>=0;k=bones[k].parent)d+=shownBone(k);
 const int x=18+min(8,d)*7;const bool over=hit(6,y,L-12,23);
 if(over&&click())seen=sel=i;
 if(i==sel||over)box(8,y,L-16,23,i==sel?0x20433f:edge,4);
 DrawCircle(x+2,y+11,3,col(i==sel?mint:gray));clipped(french(b.name),x+13,y+3,L-44-x,i==sel?mint:0xc2cbd8,15);
 if(!track(b).empty())DrawRectanglePro({float(L-22),float(y+11),6,6},{3,3},45,col(track(b).count(frame)?gold:0x556272));
 }
 if(most){const int h=B-top-8;box(L-5,top+h*scroll/len(list),3,h*rows/len(list),0x465360,1);}
}
// Frames where any bone has a key in the edited layer.
const vector<char>& keyed(){
 static vector<char> marks;marks.assign(last+1,0);
 for(auto& b:bones){for(auto& k:track(b))marks[k.first]=1;if(int(track(b).size())>last)break;}
 return marks;
}
void timeline(int L,int B,int W,int H,double& part){
 box(0,B,W,H-B,panel);box(0,B,W,1,edge);
 auto& marks=keyed();auto& bone=bones[sel];
 auto go=[&](int t){playing=false;frame=clamp(t,0,last);part=0;};
 auto jump=[&](int way){int t=frame+way;while(t>0&&t<last&&!marks[t])t+=way;go(t);};
 auto arrow=[&](int k){return !focus&&!IsMouseButtonDown(0)&&(IsKeyPressed(k)||IsKeyPressedRepeat(k));};
 for(int way:{-1,1})if(arrow(way<0?KEY_LEFT:KEY_RIGHT)){if(control())jump(way);else go(frame+way);}
 if(pressed(KEY_HOME))go(0);if(pressed(KEY_END))go(last);
 if(button("|<",14,B+8,34,Plain,"Première image (touche Début)"))go(0);
 if(button("< Clé",54,B+8,54,Plain,"Clé précédente (Ctrl et flèche gauche)"))jump(-1);
 if(button(playing?"Pause":"Lire",114,B+8,62,Main,"Espace")||pressed(KEY_SPACE)){playing=!playing;part=0;}
 if(button("Clé >",182,B+8,54,Plain,"Clé suivante (Ctrl et flèche droite)"))jump(1);
 const string now=to_string(frame);label(now,L+14,B+12,mint,20,2);
 label("/ "+to_string(last),L+22+int(textWidth(now,20,2)),B+15,gray,16,2);
 static int length=last;length=last;const int shortest=max(1,sceneEnd());
 if(number("Durée",L+106,B+9,112,length,.5,shortest,3600,Undoable,shortest>1?"30 images par seconde. La dernière clé est à l'image "+to_string(shortest)+" : pour raccourcir plus, Couper après":"30 images par seconde")){last=length;frame=min(frame,last);}
 label(TextFormat("%.1f s",last/30.),L+226,B+15,gray,15,2);
 const Look inside=frame>0&&frame<last?Plain:Off;
 if(button("Couper avant",L+282,B+8,102,inside,inside==Off?"Va d'abord à l'image où couper":"Efface tout ce qui précède cette image"))act([]{trim(frame,last);say("Début coupé   /   Ctrl Z pour revenir");});
 if(button("Couper après",L+390,B+8,102,inside,inside==Off?"Va d'abord à l'image où couper":"L'animation s'arrête à cette image, la suite est effacée"))act([]{trim(0,frame);say("Fin coupée   /   Ctrl Z pour revenir");});
 if(button("Boucle",L+498,B+8,68,looping?On:Plain,"Marche, course, attente : la fin rejoint le début sans ralentir"))act([]{setLoop(!looping);say(looping?"Boucle : la dernière image reprend la première":"Boucle désactivée");});
 if(button(TextFormat("x%g",speed),L+572,B+8,54,speed<1?On:Plain,"Vitesse de lecture, pour mieux voir. L'export ne change pas"))speed=speed>.3?speed/2:1;
 if(button("Courbes   G",W-124,B+8,112,graph?On:Plain,"Règle finement la vitesse entre deux clés")||letter(KEY_G))graph=!graph;
 if(H-B==300){curveEditor(B,W,H);return;}
 const int start=L+20,width=W-start-34;
 auto px=[&](double t){return start+int(t*width/last);};
 const int here=clamp(int(round((mouse().x-start)*double(last)/width)),0,last);
 // Drag a key of the lower row for one bone, of the upper row for the whole pose.
 static int held=-1;static bool whole=false,scrub=false;static float moved=0;
 if(click()&&hit(start-9,B+49,width+18,113)){
 whole=mouse().y<B+124;held=-1;moved=0;float best=9;
 if(mouse().y>=B+86)for(int t=0;t<=last;t++)if(whole?marks[t]:track(bone).count(t)){float d=abs(px(t)-mouse().x);if(d<best){best=d;held=t;}}
 scrub=held<0;if(held>=0)go(held);
 }
 if(scrub&&IsMouseButtonDown(0))go(here);
 if(held>=0){
 moved+=abs(mouseMove().x);
 if(IsMouseButtonDown(0)){if(moved>4)go(here);}
 else{
 if(moved>4&&here!=held){
 vector<int> which;if(whole)for(int i=0;i<len(bones);i++)which.push_back(i);else which=group();
 act([which,from=held,to=here]{moveKeys(which,from,to);frame=to;});
 }
 held=-1;
 }}else if(!IsMouseButtonDown(0))scrub=false;
 if(fine()&&pressed(KEY_DELETE)&&marks[frame])act([]{for(auto& b:bones)dropKey(b,frame);say("Pose effacée à l'image "+to_string(frame));});
 box(0,B+49,W,119,ink);box(0,B+85,W,37,0x202731);box(0,B+124,W,38,0x1b2029);
 clipped(active<0?"Pose entière":layers[active].name,19,B+94,L-30,active<0?white:mint,16);
 clipped(french(bone.name)+(group().size()>1?"  (tout le membre)":""),19,B+134,L-30,mint,16);
 const int step=timeStep();
 for(int t=0;t<=last;t+=max(1,step/5)){
 int x=px(t);if(t%step==0){box(x,B+80,1,81,0x313947);label(to_string(t),x-5,B+58,gray,14,2);}
 else box(x,B+78,1,4,gray);}
 for(auto& pin:bone.pins)box(px(pin.start),B+156,px(pin.end)-px(pin.start)+1,4,mint);
 if(active>=0)for(int x=start;x<=start+width;x++){
 int h=int(35*weight(layers[active],(x-start)*double(last)/width));
 if(h)box(x,B+121-h,1,h,layers[active].on?0x28594f:0x3a3f47);
 }
 // Neighbouring keys closer than a diamond are drawn as one bar.
 const bool tight=double(width)/last<8;
 for(int row:{0,1}){
 auto has=[&](int t){return t>=0&&t<=last&&(row?track(bone).count(t)>0:marks[t]>0);};
 for(int t=0;t<=last;t++)if(has(t)){
 const int c=t==held&&whole==!row?gold:row?mint:gray;
 if(tight&&has(t+1))box(px(t),B+100+39*row,px(t+1)-px(t)+1,6,c);
 if(!tight||!has(t-1)||!has(t+1))DrawRectanglePro({float(px(t)),float(B+103+39*row),10,10},{5,5},45,col(c));
 }}
 if(held>=0&&moved>4)DrawRectanglePro({float(px(here)),float(B+103+39*!whole),12,12},{6,6},45,col(gold));
 box(px(frame)-1,B+72,2,91,gold);box(px(frame)-15,B+53,30,22,gold,4);
 string at=to_string(frame);label(at,px(frame)-int(textWidth(at,14,2))/2,B+56,ink,14,2);
 if(tip.empty()&&hit(0,B+86,W,76))tip=mouse().y<B+124?"Glisse un losange pour déplacer toute la pose dans le temps. Maj Suppr : effacer la pose":group().size()>1?"Glisse un losange pour déplacer la clé de tout le membre. Suppr : l'effacer":"Glisse un losange pour déplacer la clé de cet os. Suppr : l'effacer";
}
void editor(){
 unitSize=clamp(min(GetScreenWidth()/1650.f,GetScreenHeight()/950.f),1.f,2.f);SetMouseScale(1/unitSize,1/unitSize);
 if(focus&&!focusDrawn)focus=0;
 focusDrawn=false;
 const int W=wide(),H=high(),L=250,R=W-268,B=H-(graph?300:200);
 static double part=0;
 // An automatic layer only serves its own frames: leaving them returns to the base.
 static int here=0;if(here!=frame&&!playing){here=frame;if(retouch(active)&&(frame<layers[active].start||frame>layers[active].end))active=-1;}
 if(playing){part+=GetFrameTime()*30*speed;frame=(frame+int(part))%last;part-=int(part);}
 if(IsFileDropped()){auto files=LoadDroppedFiles();string path=files.paths[0];UnloadDroppedFiles(files);later([path]{openFile(path);});}
 if(letter(KEY_C,true))copyPose();
 if(letter(KEY_V,true)&&!clipboard.pose.empty())pastePose(false);
 if(letter(KEY_I)){const string why=blocked();if(why.empty())keyBone(sample(bones[sel],frame));else say(why,true);}
 if(pressed(KEY_DELETE)&&!fine()&&track(bones[sel]).count(frame))dropBone();
 if(steer::live&&(playing||!attempt([]{shown=steer::play();})))steer::stop();
 if(!steer::live)shown=playing?min(double(last),frame+part):frame;
 if(steer::live||playing)followRoots(shown);
 update(shown);tip="";
 sense::record();
 BeginMode2D({{},{},0,unitSize});
 attempt([&]{sidePanel(R,W,B);}); // First: a value being typed belongs to the bone still selected.
 attempt([&]{if(about)showCredits(L,R,B);else viewport(L,R,B);});
 if(steer::live)steer::help(L,B);else if(!about)sense::overlay(L,B);
 attempt([&]{boneList(L,B);topBar(W);timeline(L,B,W,H,part);});
 bool empty=cast.size()==1;for(auto& b:bones)empty=empty&&b.keys.size()<2&&b.over.empty();
 if(empty&&R-L>700&&!sense::hud&&!steer::live&&!about){
 const char* steps[]={"1.  Clique sur un point du corps","2.  Glisse un anneau (R) ou place une main (K)","3.  Avance dans le temps et recommence","Espace pour lire"};
 box(L+16,B-138,330,104,0x161e28,9);for(int i=0;i<4;i++)label(steps[i],L+30,B-128+22*i,i<3?white:mint,15);
 }
 const double age=GetTime()-noticed;const bool link=!folder.empty();
 if(age<(alarm||link?8:4)&&!notice.empty()){
 const int w=min(R-L-40,int(textWidth(notice,15,1))+36+(link?150:0)),x=(L+R-w)/2;
 box(x-1,107,w+2,42,alarm?gold:0x3a8f80,9);box(x,108,w,40,0x141a22,8);clipped(notice,x+16,119,w-32-(link?150:0),alarm?gold:white,15,1);
 if(link&&button("Voir le fichier",x+w-134,112,126,Quiet))later([path=folder]{if(!IsWindowHidden())reveal(path);});
 }
 const string credit=english?"About":"À propos";const int from=W-16-int(textWidth(credit,14,1)); // In the status bar, where every window size has room.
 const bool over=hit(from-8,H-30,W-from,30);if(over){tip=english?"Whose work Stride uses":"Les auteurs dont Stride utilise le travail";if(click())about=!about;}
 label(credit,from,H-25,about||over?mint:gray,14,1);
 label(tip.empty()?"Espace   Lire      I   Poser une clé      Ctrl C / V   Copier, coller la pose      V   Tourner la vue":tip,16,H-25,tip.empty()?0x78869a:white,14);
 EndMode2D();
}
// Every two minutes, keep a copy of unsaved work in case the program or the PC stops.
void autosave(){
 static double next=120;static long done=0;
 if(GetTime()<next||IsMouseButtonDown(0)||playing)return;
 next=GetTime()+120;if(!unsaved()||done==revision)return;
 const string temp=string(rescue)+".tmp"; // A power cut while writing keeps the previous copy.
 {ofstream out(temp);out.exceptions(ios::badbit|ios::failbit);out<<sceneData().dump();}
 fs::rename(temp,rescue);done=revision;
}
void openWindow(bool hidden){
 SetConfigFlags(FLAG_MSAA_4X_HINT|FLAG_WINDOW_RESIZABLE|FLAG_WINDOW_ALWAYS_RUN|(hidden?FLAG_WINDOW_HIDDEN:0));
 InitWindow(1360,860,"Stride Studio  /  Animation 3D");SetWindowMinSize(1090,840);SetTargetFPS(60);SetExitKey(KEY_NULL);
 if(!hidden){ // Four fifths of the screen, centred.
 const int m=GetCurrentMonitor(),W=GetMonitorWidth(m),H=GetMonitorHeight(m),w=max(1360,W*4/5),h=max(860,H*4/5);
 if(w<=W&&h<=H){SetWindowSize(w,h);SetWindowPosition((W-w)/2,(H-h)/2);}
 }
 auto font=[](const char* path){Font f=LoadFontEx(path,40,nullptr,250);GenTextureMipmaps(&f.texture);SetTextureFilter(f.texture,TEXTURE_FILTER_TRILINEAR);return f;};
 regular=font("C:/Windows/Fonts/segoeui.ttf");bold=font("C:/Windows/Fonts/segoeuib.ttf");mono=font("C:/Windows/Fonts/consola.ttf");
 // Start ready to animate; without the player files, on the mannequin.
 attempt([]{newScene(fs::exists(playerProfile));});history.clear();doc->saved=revision;
}
void drawFrame(const char* shot=nullptr){
 BeginDrawing();ClearBackground(col(ink));editor();
 if(shot){rlDrawRenderBatchActive();TakeScreenshot(shot);}
 EndDrawing();
 if(pending){auto f=move(pending);pending=nullptr;const bool was=bool(steer::live);attempt(f);if(was&&steer::live)steer::stop();}
}
int main(){
 const auto argv=arguments();const int argc=len(argv);
 ChangeDirectory(GetApplicationDirectory());
 string lang;ifstream("language.txt")>>lang;english=lang=="en";
 fs::create_directories("exports");fs::create_directories(".bridge-player");
 demo();
 string mode=argc>1?argv[1]:"";
 auto batch=[](const char* log,auto f){try{f();return 0;}catch(exception& e){ofstream(log)<<e.what();return 1;}};
 if(mode=="--player"&&argc==4)return batch("player_error.log",[&]{
 loadFile(argv[2]);auto report=retarget();string path=argv[3];
 exportFBX(path+".fbx");check(path+".fbx");
 ofstream(fs::u8path(path+".stride"))<<sceneData().dump();
 ofstream(fs::u8path(path+".json"))<<report.dump(2);});
 if(mode=="--render"&&argc==3)return renderStream(argv[2]);
 if((mode=="--contacts"||mode=="--contacts-legacy")&&argc==4)return batch("contacts.log",[&]{
    clothFloor=mode=="--contacts";
    loadFile(argv[2]);ofstream out(fs::u8path(argv[3]));
    if(!out)fail("Cannot open contact report");
    out<<"actor,frame,min_y_cm,bone,below_ground\n";
    everyone([&](int actor){
       const Skin* s=scene?&sceneSkin():source==playerProfile?playerSkin():nullptr;
       if(!s||s->binds.empty())fail("No character mesh");
       vector<V> verts,normals;
       for(int t=0;t<=last;t++){
          update(t);clothTime=float(t);placeSkin(*s,verts,normals);drape(*s,verts,normals,actor);surfacePass(*s,verts,normals,actor);
          int low=0,under=0;
          for(int i=0;i<len(verts);i++){if(verts[i].y<verts[low].y)low=i;if(verts[i].y<-.001f)under++;}
          const int b=s->slots[s->binds[s->verts[low].first].slot].bone;
          out<<actor<<","<<t<<","<<verts[low].y<<","<<(b<0?"?":bones[b].name)<<","<<under<<"\n";
       }
    });
 });
 if((mode=="--mesh-review"||mode=="--mesh-scan")&&argc==8){
    surface::review=stoi(argv[6]);surface::logFile.open(fs::u8path(argv[7]));
    surface::logFile<<"frame,actor,triangles,fabric_vertices,before,cloth_before,after,cloth_after\n";
 }
 if(mode=="--mesh-scan"&&argc==8)return batch("surface.log",[&]{
    loadFile(argv[2]);int start=stoi(argv[3]),end=stoi(argv[4]);if(end<0)end=last;
    validTime(start);validTime(end);if(start>end||!surface::logFile)fail("Invalid surface scan");
    const Skin* s=scene?&sceneSkin():source==playerProfile?playerSkin():nullptr;
    if(!s||s->binds.empty())fail("No character mesh");
    vector<V> p,n;for(int f=0;f<=end;f++){
       update(f);clothTime=float(f);placeSkin(*s,p,n);drape(*s,p,n,who);
       if(f>=start)surfacePass(*s,p,n,who);
    }
 });
 if(((mode=="--review"||mode=="--review-follow")&&argc==6)||surface::review)return batch("review.log",[&]{
 reviewFollow=mode=="--review-follow"||surface::review;
 reviewYaw=stof(argv[3])*DEG2RAD;reviewHeight=stof(argv[4]);reviewAim=stof(argv[5]);
 if(!isfinite(reviewYaw)||!isfinite(reviewHeight)||!isfinite(reviewAim)||reviewHeight<5||reviewHeight>2000)fail("Invalid camera");
 if(renderStream(argv[2]))fail("Review render failed");
 });
 if(mode=="--render-studio"&&argc==3)return renderStream(argv[2],true);
 if(mode=="--verify"&&argc==4)return batch("verify.log",[&]{loadFile(argv[2]);check(argv[3]);});
 if(mode=="--test")return batch("test.log",testMotion);
 const bool preview=mode=="--preview",film=(mode=="--film"||mode=="--film-live")&&argc==5,hidden=preview||mode=="--rpc-test"||film;
 sense::hud=mode=="--film-live";
 if(film){SetTraceLogLevel(LOG_NONE);_setmode(_fileno(stdout),_O_BINARY);}
 openWindow(hidden);
 if(film){
 return batch("film.log",[&]{
 loadFile(argv[2]);sel=findBone(argv[3]);tool=Rotate;graph=true;skeleton=true;playing=false;noticed=-100;zoom=.88f;
 for(int i=0;i<stoi(argv[4]);i++){
 frame=i%last;BeginDrawing();ClearBackground(col(ink));editor();rlDrawRenderBatchActive();
 Image im=LoadImageFromScreen();ImageFormat(&im,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
 bool ok=im.width==1360&&im.height==860&&fwrite(im.data,4,1360*860,stdout)==1360*860;
 UnloadImage(im);EndDrawing();if(!ok)fail("Film output");
 }CloseWindow();});
 }
 // Requests left by an earlier session must not edit this one.
 for(auto& f:fs::directory_iterator(".bridge-player"))if(fs::file_time_type::clock::now()-f.last_write_time()>10s)fs::remove(f.path());
 if(preview){
 tool=Rotate;graph=true;sel=findBone("upperarm_l");drawFrame();drawFrame("Studio.png");
 tool=IK;graph=false;side=1;if(fs::exists("Animations/Duel.stride"))attempt([]{loadFile("Animations/Duel.stride");});sel=findBone("hand_r");drawFrame();drawFrame("Profil.png");
 CloseWindow();return 0;
 }
 if(!mode.empty()&&!hidden){
 const bool lost=fs::exists(rescue);const string kept=fresh("Recuperation_gardee",".stride");if(lost)fs::rename(rescue,kept);
 attempt([&]{openFile(mode);history.clear();if(lost)say("Un travail non enregistré a été gardé dans "+kept);});
 if(argc==3&&argv[2]=="--play"){playing=true;skeleton=false;yaw=.22;zoom=.82;slide={0,15,0};}
 }else if(!hidden&&fs::exists(rescue)&&attempt([]{loadFile(rescue);})){
 newDocument("Travail récupéré","",false);say("Stride s'est fermé sans enregistrer : voici ton travail récupéré");
 }
 while(true){
 bool leave=false;attempt([&]{leave=WindowShouldClose()&&mayClose();});if(leave)break;
 attempt(rpc);drawFrame();
 if(!hidden)attempt(autosave);
 }
 if(!hidden)fs::remove(rescue);
 CloseWindow();
}
