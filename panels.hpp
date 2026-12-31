// The right column: one tab at a time, so nothing covers the characters.
int side=0,x0=0; // Open tab and left edge of its content.
Copied clipboard;P boneCopy{};bool boneCopied=false;
int footIndex(const string& suffix){
 for(int i=0;i<len(bones);i++){auto n=plain(bones[i].name);if(n.size()>=suffix.size()&&n.substr(n.size()-suffix.size())==suffix)return i;}
 return -1;
}
bool cell(string name,int k,int n,int y,Look look=Plain,string help=""){
 const int w=(232-8*(n-1))/n;return button(name,x0+k*(w+8),y,w,look,help);
}
void title(string s,int y){label(s,x0,y,gray,13,1);}
void keyBone(P p){act([=]{autoLayer();poseKey(bones[sel],frame,p);});}
void dropBone(){act([]{for(int i:group())dropKey(bones[i],frame);});}
void bonePanel(int y){
 auto& b=bones[sel];const string why=blocked();const bool ok=why.empty(),keyed=track(b).count(frame);
 clipped(french(b.name),x0,y,232,mint,20,1);clipped(b.name,x0,y+24,232,gray,13,2);
 P p=sample(b,frame);
 for(int i=0;i<6;i++){
 const int at=y+66+(i%3)*34+(i/3)*126;
 if(i%3==0)title(i?"POSITION  (cm)":"ROTATION  (degrés)",at-20);
 double v=p[i];
 if(number(string(1,"XYZ"[i%3]),x0,at,232,v,i<3?.5:.1,-1e5,1e5,2,ok?Undoable:Locked,why,axisColors[i%3])){autoLayer();p[i]=v;poseKey(b,frame,p);}
 }
 y+=306;
 if(cell(keyed?"Clé posée":"+   Poser une clé   I",0,1,y,!ok?Off:keyed?On:Quiet,ok?"Garde cette position de l'os à cette image":why))keyBone(p);
 y+=40;
 if(cell("Copier",0,2,y,Plain,"Copie les six valeurs de cet os")){boneCopy=p;boneCopied=true;say("Os copié");}
 if(cell("Coller",1,2,y,ok&&boneCopied?Plain:Off,!ok?why:boneCopied?"Colle les six valeurs copiées":"Copie d'abord un os"))keyBone(boneCopy);
 y+=40;
 if(cell("Effacer la clé",0,2,y,keyed?Plain:Off,keyed?"Suppr. Avec Maj : efface la clé de tous les os à cette image":"Cet os n'a pas de clé à cette image"))dropBone();
 if(cell("Pose de repos",1,2,y,ok?Plain:Off,ok?"Remet l'os comme sur le squelette d'origine":why))keyBone({});
 if(holder(sel,frame)>=0)label("Tenu par un appui au sol",x0,y+34,gold,14);
}
void copyPose(){clipboard={capture(frame),frame,source};say("Pose entière copiée   /   image "+to_string(frame));}
void pastePose(bool mirror){
 act([=]{
 auto result=paste(clipboard,frame,mirror);
 say(string(mirror?"Pose en miroir":"Pose collée")+"   /   image "+to_string(frame)+(result["locked"].empty()?"":"   /   les appuis au sol sont gardés"));
 });
}
void posePanel(int y){
 const string why=blocked();const bool ok=why.empty(),copied=ok&&!clipboard.pose.empty();
 if(cell("Poses",0,3,y-10,Quiet,"20 poses de combat, de danse et de héros"))side=8;
 if(cell("Ragdoll",1,3,y-10,Quiet)){side=6;graph=false;}
 if(cell(english?"Body IK":"IK corps",2,3,y-10,Quiet,english?"Body physics and coordinated IK":"Physique et IK du corps")){side=5;graph=false;}
 y+=28;
 if(cell("Copier",0,3,y,Plain,"Ctrl C. Copie tout le corps à cette image"))copyPose();
 for(bool mirror:{false,true})if(cell(mirror?"Miroir":"Coller",1+mirror,3,y,copied?Plain:Off,!ok?why:clipboard.pose.empty()?"Copie d'abord une pose":mirror?"Colle en échangeant la gauche et la droite":"Ctrl V. Colle tout le corps à cette image"))pastePose(mirror);
 y+=40;
 const bool player=source==playerProfile;
 if(boneIndex().count("Face_smile")){
 title(english?"FACE":"VISAGE",y);y+=24;
 static double intensity=1;
 number(english?"Strength":"Intensité",x0,y,232,intensity,.01,0,1,2,Live,"0 - 1");y+=40;
 const char* ids[]={"blink","smile","brows","press","neutral"};
 const char* fr[]={"Cligner","Sourire","Sourcils","Lèvres","Neutre"};
 const char* en[]={"Blink","Smile","Brows","Lips","Neutral"};
 for(int j=0;j<5;j++)if(cell(english?en[j]:fr[j],j%3,3,y+40*(j/3),ok?Quiet:Off,why)){
 string name=ids[j];act([=]{faceKey(name,frame,intensity);});
 }
 y+=100;
 }else{
 if(cell("Attente du jeu",0,2,y,ok&&player&&hasIdle()?Plain:Off,!player?"Clique d'abord sur Vers Fortnite":!hasIdle()?"Exporte d'abord l'animation d'attente avec Fortnite Porting":"Pose normale de Fortnite : mets-la au début et à la fin pour un enchaînement sans coupure"))
 act([=]{paste({idlePose(),frame,source},frame,false);say("Pose d'attente de Fortnite   /   image "+to_string(frame));});
 static const auto skins=outfits();
 if(cell(outfit.empty()?"Skin":outfit,1,2,y,player&&!skins.empty()?outfit.empty()?Plain:On:Off,!player?"Clique d'abord sur Vers Fortnite":skins.empty()?"Exporte d'abord un skin avec Fortnite Porting, voir le guide":"Essaie l'animation sur un autre skin. Le FBX exporté ne change pas"))
 act([]{auto next=find(skins.begin(),skins.end(),outfit);next=next==skins.end()?skins.begin():next+1;dress(next==skins.end()?"":*next);update(frame);say("Skin   /   "+(outfit.empty()?"Joueur":outfit));});
 y+=52;title("MAINS",y);
 static bool on[]={true,true};y+=20;const bool fingers=any_of(bones.begin(),bones.end(),[](const Bone& b){return b.name=="index_01_l";});
 for(int j:{0,1})if(cell(j?"Droite":"Gauche",j,2,y,on[j]?On:Plain,"Mains à modifier"))on[j]=!on[j];
 const char* shapes[][2]={{"relaxed","Repos"},{"open","Ouverte"},{"fist","Poing"},{"point","Pointer"},{"grip","Saisir"}};
 for(int k=0;k<5;k++)if(cell(shapes[k][1],k%3,3,y+40+40*(k/3),ok&&fingers&&(on[0]||on[1])?Plain:Off,!ok?why:!fingers?"Ce corps n'a pas de doigts":on[0]||on[1]?"La main change pendant les 6 images d'avant":"Choisis d'abord une main"))
 act([=]{for(int j:{0,1})if(on[j])setHand(shapes[k][0],j?"r":"l",frame,min(6,last));say(string("Main   /   ")+shapes[k][1]+"   /   image "+to_string(frame));});
 y+=132;
 }
 title("APPUI AU SOL",y);y+=20;
 static int until=-1;
 for(int j:{0,1}){
 int i=footIndex(j?"foot_r":"foot_l");
 if(cell(j?"Pied droit":"Pied gauche",j,2,y,i<0?Off:sel==i?On:Plain,i<0?"Choisis la cheville dans la liste":"Choisit ce pied"))sel=i;
 }
 y+=40;
 const Pin* pin=activePin(sel,frame);const bool limb=bones[sel].parent>=0&&bones[bones[sel].parent].parent>=0;
 int end=pin?pin->end:until<frame?last:min(until,last);
 if(!pin){if(number("Jusqu'à",x0,y,112,end,.2,frame,last,limb?Live:Locked,"Dernière image où l'os reste fixé"))until=end;}
 else{double h=pin->target.y;if(number("Hauteur",x0,y,112,h,.1,-1e4,1e4,1,Undoable,"Hauteur de la cheville"))for(auto& p:bones[sel].pins)if(&p==pin)p.target.y=float(h);}
 if(button(pin?"Libérer":"Fixer",x0+120,y,112,pin?Warn:limb?Quiet:Off,!limb?"Choisis d'abord un pied ou une main":pin?"Libère l'os à partir de cette image":"L'os reste au même endroit, le reste du corps peut bouger"))
 act([=]{
 const Pin* pin=activePin(sel,frame);const bool held=pin;
 if(!held)plant(sel,frame,end);
 else{
 // The leg keeps the pose seen here, instead of jumping back to the one hidden by the lock.
 const bool stay=frame>pin->start&&active<0;const auto path=chain(sel);array<P,3> seen;
 for(int j=0;j<3;j++)seen[j]=shownPose(path[j],sample(bones[path[j]],frame));
 unpin(sel,frame,end);
 for(int j=0;j<3;j++)if(stay&&!bones[path[j]].keys.count(frame+1))poseKey(bones[path[j]],frame,seen[j]);
 }
 say(french(bones[sel].name)+(held?" libéré":" fixé")+"   /   images "+to_string(frame)+" à "+to_string(end));
 });
}
void layerPanel(int y){
 static int first=0,seen=-1;
 title("CALQUES",y+8);
 if(button("+ Calque",x0+130,y,102,Quiet,"Un calque corrige l'animation sans toucher à ses clés")){
 act([=]{putLayer({freeName("Calque",layers),max(0,frame-5),min(last,frame+5)});});
 }
 y+=42;const int all=len(layers)+1,rows=min(7,all);
 if(hit(x0,y,232,26*rows))first-=int(GetMouseWheelMove());if(active!=seen){seen=active;first=clamp(first,active+2-rows,active+1);} // Keep the chosen layer in sight.
 first=clamp(first,0,all-rows);
 for(int r=0;r<rows;r++,y+=26){
 int i=first+r-1;const bool over=hit(x0,y,232,26),eye=i>=0&&hit(x0+166,y,66,26);
 if(i==active||over)box(x0,y,232,26,i==active?0x20433f:edge,4);
 clipped(i<0?"Base   (animation d'origine)":layers[i].name,x0+9,y+4,i<0?214:150,i==active?mint:0xc2cbd8,15);
 if(i>=0)label(layers[i].on?"visible":"masqué",x0+172,y+5,eye?white:layers[i].on?gray:gold,14);
 if(!over||!click())continue;
 if(eye)act([=]{layers[i].on=!layers[i].on;});else{playing=false;active=i;}
 }
 y+=12;
 if(active<0){for(auto s:{"Les modifications vont dans la base.","Pour corriger une animation importée,","ajoute un calque à l'image voulue."})label(s,x0,y,gray,14),y+=20;return;}
 title("PLEIN EFFET",y);title("TRANSITION",y+58);y+=20;
 auto& l=layers[active];
 if(number("Début",x0,y,112,l.start,.2,0,last,Undoable,"Première image où la correction est complète"))l.end=max(l.end,l.start);
 if(number("Fin",x0+120,y,112,l.end,.2,0,last,Undoable,"Dernière image où la correction est complète"))l.start=min(l.start,l.end);
 number("Entrée",x0,y+58,112,l.in,.2,0,3600,Undoable,"Nombre d'images pour arriver à la correction");
 number("Sortie",x0+120,y+58,112,l.out,.2,0,3600,Undoable,"Nombre d'images pour revenir à l'animation");
 if(cell("Supprimer le calque",0,1,y+102))act([=]{say(layers[active].name+" supprimé   /   Ctrl Z pour le retrouver");dropLayer(active);});
}
void castPanel(int y){
 title("PERSONNAGES",y+8);
 if(button("+ Bot",x0+130,y,102,cast.size()<8?Quiet:Off,cast.size()<8?"Ajoute un personnage en face de celui choisi":"Huit personnages au maximum"))act([=]{
 const string name=freeName("Bot",cast);
 const int from=who;const float was=cast[who].yaw;addActor(name,false);placeFacing(cast[who],cast[from]);standReady();turnView(was);say(name+" ajouté");
 });
 y+=42;
 for(int i=0;i<len(cast);i++,y+=26){
 bool over=hit(x0,y,232,26);
 if(i==who||over)box(x0,y,232,26,i==who?0x20433f:edge,4);
 clipped(cast[i].name,x0+9,y+4,214,i==who?mint:0xc2cbd8,15);
 if(over&&click()&&i!=who)switchTo(i);
 }
 y+=12;title("PLACE DANS LA SCÈNE",y);y+=20;
 auto& a=cast[who];double v[]={a.x,a.z,a.yaw};const char* names[]={"Côté","Avant","Angle"};
 const char* helps[]={"Gauche ou droite, en cm","Devant ou derrière, en cm","En degrés. 0 regarde vers l'avant"};
 for(int k=0;k<3;k++)if(number(names[k],x0+(k==1)*120,y+(k==2)*38,112,v[k],k==2?3:1,-1e4,1e4,0,Undoable,helps[k])){float was=a.yaw;place(a,v[0],v[1],v[2]);turnView(was);}
 if(button("Retirer",x0+120,y+38,112,cast.size()>1?Plain:Off,cast.size()>1?"Enlève ce personnage":"Il faut garder un personnage"))act([=]{
 string name=cast[who].name;float was=cast[who].yaw;removeActor(who);showBone();turnView(was);say(name+" retiré   /   Ctrl Z pour le retrouver");});
 y+=88;if(button("Séparer les corps",x0,y,232,cast.size()>1?Quiet:Off,"Écarte ses bras et ses jambes levées des autres personnages"))act([]{
 auto r=rag::separate(0,last);say(r.contains("layer")?"Contacts   /   "+to_string(int(r.at("crossed_before_cm").get<float>()+.5f))+" -> "+to_string(int(r.at("crossed_after_cm").get<float>()+.5f))+" cm":"Rien à séparer");});
 y+=38;if(cell(english?"All outfits":"Tous les skins",1,2,y,source==playerProfile&&!outfits().empty()?Quiet:Off,english?"Clear the limbs on every outfit at once. Up to a minute":"Écarte les membres pour tous les skins à la fois. Jusqu'à une minute"))later([]{
    auto r=command({{"op","check_outfits"},{"start",0},{"end",last},{"fix",true}});auto& n=r.at("sunk_frames");
    say(!r.at("satisfied")?english?"Nothing to improve on the outfits":"Rien à améliorer sur les skins":(english?"All outfits   /   sunk frames   ":"Tous les skins   /   images enfoncées   ")+n[0].dump()+" -> "+n[1].dump());
 });
 if(cell(english?"Self collisions":"Auto-collisions",0,2,y,Quiet,english?"Keep limbs outside the body on a new layer":"Écarte les membres du corps sur un calque séparé"))later([]{
    auto r=command({{"op","self_contact"},{"start",0},{"end",last},{"revision",nullptr},{"preserve",J::array()},{"tolerance_cm",.4},{"preview",false}});
    auto cm=[&](const char* key){int d=int(r.at(key).at("peak_cm").get<float>()*10+.5f);return to_string(d/10)+"."+to_string(d%10);};
    say(string(english?"Self contact   ":"Auto-collisions   ")+cm("before")+" -> "+cm("after")+" cm");
 });
 y+=42;for(auto s:{"La place sert à tester un contact.","Chaque personnage s'exporte seul."})label(s,x0,y,gray,14),y+=20;
}
void clothPanel(int y){
 title(english?"CLOTHING":"VÊTEMENTS",y);y+=26;
 auto& mesh=cast[who].cloth;
 if(cell(english?"Mesh collisions":"Collisions du maillage",0,1,y,mesh.triangles?On:Plain))
    act([]{auto& m=cast[who].cloth;m.triangles=!m.triangles;});
 y+=38;
 if(cell(english?"Show crossings":"Afficher les croisements",0,1,y,mesh.highlight?On:Plain))
    act([]{auto& m=cast[who].cloth;m.highlight=!m.highlight;});
 y+=42;
 if(!scene||sceneSkin().fabric.empty()){
    title(english?"No garment detected":"Aucun vêtement détecté",y);
    title("StrideRig + Shirt / Vest / Coat",y+30);return;
 }
 auto& cfg=cast[who].cloth;
 const char* names[]={"off","light","standard","stiff"};
 const char* fr[]={"Sans","Léger","Standard","Rigide"};
 const char* en[]={"Off","Light","Standard","Stiff"};
 for(int i=0;i<4;i++){
    string value=names[i];
    if(cell(english?en[i]:fr[i],i%2,2,y+40*(i/2),cfg.preset==value?On:Plain))
       act([value]{cast[who].cloth.preset=value;});
 }
 y+=92;
 if(cell(english?"Layer collisions":"Contact entre couches",0,1,y,cfg.layers?On:Plain))
    act([]{auto& c=cast[who].cloth;c.layers=!c.layers;});
 y+=42;
 number(english?"Gap (cm)":"Écart (cm)",x0,y,232,cfg.gap,.01,.1,1.5,2,Undoable,"0.1 - 1.5 cm");
 y+=44;
 if(cell(english?"Reset":"Réinitialiser",0,1,y,Quiet))act([]{cast[who].cloth=FabricSettings{};});
 y+=48;title(english?"GARMENT / LAYER":"VÊTEMENT / COUCHE",y);y+=26;
 for(auto& line:sceneSkin().garments){if(y>500)break;clipped(line,x0,y,230,mint,14,1);y+=22;}
}
void organicPanel(int y){
 title(english?"ORGANIC MOTION":"MOUVEMENT NATUREL",y+7);
 if(button(english?"Back":"Retour",x0+160,y,72,Plain))side=5;
 static bool hold=true,details=true;
 y+=49;number(english?"Intensity":"Intensité",x0,y,232,organicAmount,.01,0,1,2,Live);
 y+=43;title(english?"IK  /  PHYSICS  /  RAGDOLL":"IK  /  PHYSIQUE  /  RAGDOLL",y);
 y+=31;
 if(cell(english?"Preserve wrists":"Garder les poignets",0,1,y,hold?On:Plain))hold=!hold;
 y+=39;
 if(cell(english?"Blink and relax fingers":"Yeux et doigts",0,1,y,details?On:Plain))details=!details;
 y+=49;title(english?"EXISTING MOTION":"ANIMATION EXISTANTE",y);y+=25;
 if(cell(english?"Apply to clip end":"Appliquer jusqu’à la fin",0,1,y,Main)){
    body::Request q{};q.start=frame;q.end=last;q.limit=8;q.organic=organicAmount;
    q.polish=true;q.preserve=hold;q.details=details;
    act([q]{auto r=body::bakeMotion(q);say(r.at("layer").get<string>()+"   /   "+to_string(r.at("max_error_cm").get<float>())+" cm");});
 }
}
void ragdollPanel(int y){
 title("RAGDOLL",y+7);
 if(button(english?"Back":"Retour",x0+138,y,94,Plain))side=1;
 y+=42;
 static double force[3]={5,4,-56},velocity[3]={0,0,0},gain=1;
 static double pos[3]={0,24,-95},size[3]={150,48,50};
 auto row=[&](string heading,double *values,double low,double high){
    title(heading,y);y+=19;
    for(int k=0;k<3;k++)number(string(1,"XYZ"[k]),x0+79*k,y,74,values[k],1,low,high,0,Live);
    y+=35;
 };
 auto vec3=[](double *values){return V{float(values[0]),float(values[1]),float(values[2])};};
 row(english?"BOX CENTER  /  cm":"CENTRE BOÎTE  /  cm",pos,-999,999);
 row(english?"BOX SIZE  /  cm":"TAILLE BOÎTE  /  cm",size,1,999);
 if(cell(english?"Add box":"Ajouter",0,2,y,Quiet)){
    Solid box{vec3(pos),vec3(size)};
    act([box]{if(cast[who].solids.size()>=32)fail("32 boxes max");cast[who].solids.push_back(box);});
 }
 if(cell(english?"Clear boxes":"Effacer",1,2,y,cast[who].solids.empty()?Off:Plain))
    act([]{cast[who].solids.clear();});
 y+=40;
 row(english?"IMPACT  /  N.s":"CHOC  /  N.s",force,-250,250);
 row(english?"VELOCITY  /  cm/s":"VITESSE  /  cm/s",velocity,-650,650);
 static int mode=0;mode=min(mode,len(cast)-1);
 vector<string> names={english?"Manual":"Manuel"};
 for(int i=0;i<len(cast);i++)if(i!=who)names.push_back(cast[i].name);
 title(english?"IMPACT SOURCE":"SOURCE DU CHOC",y);y+=19;
 if(cell(names[mode],0,1,y,Quiet))mode=(mode+1)%len(names);
 y+=36;static int limb=0;
 static const char* limbs[][3]={{"any","Tous ses coups","Every blow"},{"hand_l","Poing G","L fist"},{"hand_r","Poing D","R fist"},{"foot_l","Pied G","L foot"},{"foot_r","Pied D","R foot"}};
 if(cell(limbs[limb][english?2:1],0,1,y,mode?Quiet:Off))limb=(limb+1)%5;
 y+=36;
 static bool alive=true,rise=true;static double balance=1;
 number("Gain",x0,y,112,gain,.01,0,3,2,mode?Live:Locked);
 number(english?"Balance":"Équilibre",x0+120,y,112,balance,.01,0,1,2,alive?Live:Locked);
 y+=36;
 if(cell(english?"Active":"Actif",0,2,y,alive?On:Plain))alive=!alive;
 if(cell(english?"Get up":"Se relever",1,2,y,!alive?Off:rise?On:Plain))rise=!rise;
 y+=39;
 if(cell(english?"Bake to clip end":"Simuler jusqu'à la fin",0,1,y,frame<last?Main:Off)){
    rag::Options q{};q.start=frame;q.end=last;q.kick=vec3(force);q.speed=vec3(velocity);
    if(mode){q.attacker=names[mode];q.hand=limbs[limb][0];q.gain=gain;}
    q.active=alive;q.rise=rise;q.balance=float(balance);q.organic=organicAmount;
    act([q]{auto r=rag::bake(q);say("Ragdoll   /   "+to_string(r.at("start").get<int>())+" - "+to_string(r.at("end").get<int>()));});
 }
}
void bodyPanel(int y){
 title(english?"BODY PHYSICS":"PHYSIQUE",y+6);
 if(button(english?"Back":"Retour",x0+146,y,86,Plain))side=1;
 static double freq=3,damping=.72,limit=22,hit[3]={0,-140,0},offset[3]={0,0,15};
 static int span=30;static bool keep=true;
 y+=42;
 number(english?"Frames":"Images",x0,y,112,span,.25,1,3601,Live);
 number("Max cm",x0+120,y,112,limit,.25,0,60,1,Live);y+=37;
 if(cell(english?"Keep feet":"Pieds fixes",0,2,y,keep?On:Plain))keep=!keep;
 if(cell(english?"Organic":"Naturel",1,2,y,Quiet))side=7;
 y+=40;
 number("Hz",x0,y,100,freq,.02,1,8,2,Live);
 number(english?"Damping":"Frein",x0+106,y,126,damping,.01,.15,2,2,Live);
 auto vectorRow=[&](double* values,string name,double range){
    y+=39;title(name,y);y+=20;
    for(int i=0;i<3;i++)number(string(1,"XYZ"[i]),x0+i*79,y,74,values[i],.5,-range,range,0,Live);
    y+=36;
 };
 vectorRow(hit,english?"IMPULSE   /   cm/s":"IMPULSION   /   cm/s",500);
 body::Request q{};q.start=frame;q.end=min(last,frame+span-1);q.feet=keep;q.limit=limit;q.organic=organicAmount;
 auto run=[](body::Request q){act([q]{
    auto result=body::bakeMotion(q);
    say(result.at("layer").get<string>()+"   /   "+to_string(q.start)+" - "+to_string(q.end)+
        (english?"   /   Max error ":"   /   Erreur max ")+to_string(result.at("max_error_cm").get<float>())+" cm");
 });};
 if(cell(english?"Bake physics":"Calculer la physique",0,1,y,Quiet)){
    q.dynamic=true;q.hz=freq;q.damping=damping;
    q.impulse={float(hit[0]),float(hit[1]),float(hit[2])};run(q);
 }
 static int tip=0;static bool holdHands=false;
 const char* names[]={"hand_l","hand_r","foot_l","foot_r"};
 const char* fr[]={"Main G","Main D","Pied G","Pied D"};
 const char* en[]={"L hand","R hand","L foot","R foot"};
 y+=38;
 if(cell(english?"Hold hand angle":"Garder la rotation",0,1,y,holdHands?On:Plain))holdHands=!holdHands;
 q.holdHands=holdHands;y+=35;
 for(int i=0;i<4;i++)if(cell(english?en[i]:fr[i],i%2,2,y+36*(i/2),tip==i?On:Plain))tip=i;
 y+=33;vectorRow(offset,english?"TARGET OFFSET   /   cm":"DÉCALAGE CIBLE   /   cm",200);
 if(cell(english?"Bake reach":"Calculer la portée",0,1,y,Quiet)){
    string name=names[tip];V delta={float(offset[0]),float(offset[1]),float(offset[2])};
    act([q,name,delta]()mutable{
       update(q.start);int i=findBone(name);q.targets[i]={worldPos(i)+delta,{}};
       auto r=body::bakeMotion(q);say(string(english?"Body IK   /   Max error ":"IK corps   /   Erreur max ")+to_string(r.at("max_error_cm").get<float>())+" cm");
    });
 }
}
void strikePanel(int y){
 const string why=blocked();static bool mirror=false;title("POSES",y+7);
 if(button(english?"Back":"Retour",x0+138,y,94,Plain))side=1;
 y+=42;if(cell("Miroir",0,1,y,mirror?On:Plain,"Échange la gauche et la droite de la pose"))mirror=!mirror;
 y+=42;int j=0;
 for(auto& [id,s]:poses::all){
  const string name=id,label=s.label;
  if(cell(label,j%2,2,y+36*(j/2),why.empty()?Plain:Off,why.empty()?"Le corps y arrive en 10 images, sur le calque Poses":why))act([=]{poses::strike(name,frame,mirror);say("Pose   /   "+tr(label)+"   /   image "+to_string(frame));});
  j++;
 }
}
void sidePanel(int R,int W,int B){
 x0=R+18;box(R,54,W-R,B-54,panel);
 const char* names[]={"Os","Geste","Calques","Persos",english?"Cloth":"Tissu"};
 void (*panels[])(int)={bonePanel,posePanel,layerPanel,castPanel,clothPanel,bodyPanel,ragdollPanel,organicPanel,strikePanel};
 panels[side](side>=5?98:110);
 for(int i=0;i<5;i++){
 const int w[]={27,44,59,54,46},x[]={0,28,73,133,188};bool over=hit(x0+x[i]-2,62,w[i],34);
 label(names[i],x0+x[i]+4,69,i==side?white:over?0xc2cbd8:gray,13,1);
 if(i==side)box(x0+x[i]+4,92,w[i]-10,3,mint);
 if(over&&click()){side=i;focus=0;}
 }
 box(x0,95,232,1,edge);
}
