// Handles drawn over the 3D view.
double organicAmount=.8;
V elbowDirection(int hand,V target,V prior,float amount){
 int shoulder=chain(hand)[0];
 V axis=unit(target-worldPos(shoulder));
 Q facing=level(mul(parentQ(shoulder),invQ(restQ(bones[shoulder].parent))));
 V natural=perpendicularTo(rotateV(facing,{bones[hand].name=="hand_l"?.53f:-.53f,-1,-.38f}),axis);
 if(Vector3Length(natural)<.03f)return prior;
 V d=Vector3Lerp(unit(perpendicularTo(prior,axis)),unit(natural),amount);
 return Vector3Length(d)>.02f?unit(d):prior;
}
const int axisColors[]={0xff8279,0x5de6ac,0x75b4ff};
// A hand or a foot moves with its two parents. The pelvis and other joints near the root move alone.
bool limb(int i){const int up=bones[i].parent;return up>=0&&bones[up].parent>=0;}
// The bones whose keys belong together: a limb posed with Placer, or the selected bone.
vector<int> group(){
 if(tool!=IK||!limb(sel))return {sel};
 auto path=chain(sel);return {path.begin(),path.end()};
}
bool retouch(int layer){return layer>=0&&layers[layer].name.rfind("Retouche",0)==0;}
// A clip baked on every frame hides a one-frame change: put the correction in a layer that fades in and out.
void autoLayer(){
 if(active>=0||frame<1||frame>=last)return;
 bool dense=false;for(int i:group()){auto& k=bones[i].keys;dense=dense||(k.count(frame-1)&&k.count(frame)&&k.count(frame+1));}
 if(!dense)return;
 for(int i=0;i<len(layers);i++)if(retouch(i)&&layers[i].on&&frame>=layers[i].start&&frame<=layers[i].end){active=i;return;}
 putLayer({freeName("Retouche",layers),max(0,frame-5),min(last,frame+5)});
 say("Ta correction est dans le calque "+layers[active].name+", l'original reste intact");
}
// Why the selected bone cannot be edited here, or nothing.
string blocked(){
 for(int i:group())if(holder(i,frame)>=0)return "Tenu par un appui au sol : libère-le dans l'onglet Geste";
 try{editable(frame);return "";}catch(exception& e){return e.what();}
}
// Before dragging: refuse what a drag cannot change, then open one undo step.
void grab(){
 const string why=blocked();if(!why.empty())fail(why);
 State before=state();autoLayer();remember(move(before));
}
bool manipulate(Camera3D cam,float scale,V right,V up,V dir,bool over,int pick){
 static int held=-1,which=-1,at=-1;static bool armed=false;static float moved=0; // Armed until the mouse really moves: a click alone edits nothing.
 static V goal{},pole{};
 static bool explicitPole=false;
 static Vector2 along{};
 static P initial[3];
 if(!IsMouseButtonDown(0)||sel!=which||frame!=at)held=-1;
 auto screen=[&](V v){return onScreen(v,cam);};
 if(click())moved=0;
 // Opens the undo step once, and lets go of the handle when the edit is refused.
 auto start=[&]{
 if(!armed||(moved+=Vector2Length(mouseMove()))<4)return !armed;
 const int h=held;held=-1;grab();held=h;armed=false;return true;
 };
 if(tool==Rotate){
 int hover=-1;float best=8;
 Vector2 tangent{};
 V center3=bones[sel].pos;
 for(int k=0;k<3;k++){
 V a=axisV((k+1)%3),b=axisV((k+2)%3);
 if(!worldMode){a=rotateV(bones[sel].orientation,a);b=rotateV(bones[sel].orientation,b);}
 auto point=[&](int j){float t=j*2*PI/96;return (a*cosf(t)+b*sinf(t))*scale*61;};
 for(int j=0;j<96;j++){
 V v=point(j);Vector2 p=screen(center3+v),q=screen(center3+point(j+1));
 float dist=Vector2Distance((p+q)*.5f,mouse());
 if(dist<best&&Vector2Length(q-p)>.35f){best=dist;hover=k;tangent=Vector2Normalize(q-p);}
 bool front=Vector3DotProduct(v,dir)>0;
 DrawLineEx(p,q,held==k?4:front?2.8f:1.6f,col(held==k?gold:axisColors[k],front||held==k?255:125));
 }}
 if(over&&click()&&hover>=0){
 armed=true;held=hover;which=sel;at=frame;along=tangent;
 }
 if(held>=0&&held<3){
 auto delta=mouseMove();
 if(start())rotateBone(sel,frame,held,Vector2DotProduct(delta,along)*(fine()?.12:.85),worldMode);
 }
 if(hover>=0||held>=0){
 int k=held>=0?held:hover;
 if(k<3)label(string("Rotation ")+"XYZ"[k],mouse().x+16,mouse().y-22,axisColors[k],16,1);
 return true;
 }
 }
 if(tool==IK){
 if(click()&&over&&pick>=0){
 armed=true;which=sel=pick;held=limb(sel)?3:4;at=frame;update(frame);
 goal=worldPos(sel);explicitPole=false;
 if(held==3){pole=bendOf(sel)*100;auto path=chain(sel);for(int j=0;j<3;j++)initial[j]=sample(bones[path[j]],frame);}
 }
 if(held>=3){
 V delta=(right*mouseMove().x-up*mouseMove().y)*(scale/factor);
 if(start()){
 if(fine())goal=goal+dir*(mouseMove().y*scale/factor);
 else if(IsKeyDown(KEY_LEFT_ALT)){pole=pole+delta;explicitPole=true;}
 else goal=goal+delta;
 if(held==4){
 auto& b=bones[sel];V local=b.parent<0?goal:rotateV(invQ(parentQ(sel)),goal-worldPos(b.parent));
 P p=sample(b,frame);for(int j=0;j<3;j++)p[3+j]=xyz(local)[j]-b.rest.translation.v[j];
 poseKey(b,frame,p);update(frame);
 }else{
 auto path=chain(sel);
 for(int j=0;j<3;j++)poseKey(bones[path[j]],frame,initial[j]);
 bool hand=bones[sel].name=="hand_l"||bones[sel].name=="hand_r";
 V direction=hand&&!explicitPole&&organicAmount>0?elbowDirection(sel,goal,pole,float(organicAmount)):pole;
 float error=reach(sel,frame,goal,direction,{},bones[sel].name.rfind("hand",0)==0);
 if(error>.5f)say(TextFormat("Trop loin de %.0f cm : le membre est tendu au maximum",error));
 }}
 Vector2 t=screen(goal*factor-center);
 DrawLineEx(screen(bones[sel].pos),t,2,col(gold));DrawCircleLinesV(t,9,col(gold));
 }
 auto pt=screen(bones[sel].pos);
 DrawRectangleLines(pt.x-14,pt.y-14,28,28,col(mint));
 if(held>=3)return true;
 }
 return false;
}
void drawLocks(Camera3D cam,int x,int y){
 for(int i=0;i<len(bones);i++)if(auto pin=activePin(i,frame)){
 Vector2 t=onScreen(pin->at(frame)*factor-center,cam);
 float error=Vector3Distance(worldPos(i),pin->at(frame));
 int c=error>.05f?gold:mint;
 DrawLineEx(onScreen(bones[i].pos,cam),t,2,col(c));
 DrawCircleLinesV(t,14,col(c));DrawLineEx(t+Vector2{-13,14},t+Vector2{13,14},3,col(c));
 string tag=error>.05f?TextFormat("Hors portée  %.1f cm",error):"Fixé";
 label(french(bones[i].name)+"   /   "+tag,x,y,c,15,1);y+=21;
 }}
