#include "language.hpp"
// Immediate-mode widgets shared by every panel.
Color col(int n,int a=255){return {(unsigned char)(n>>16),(unsigned char)(n>>8),(unsigned char)n,(unsigned char)a};}
const int mint=0x5de6c6,ink=0x101318,panel=0x181c23,edge=0x2a303a,white=0xe6edf5,gray=0x94a2b6,gold=0xffb269;
Font regular,bold,mono;
Font& fontOf(int weight){return weight==2?mono:weight?bold:regular;}
float textWidth(const string& s,int size,int weight){return MeasureTextEx(fontOf(weight),tr(s).c_str(),size,0).x;}
void label(string s,int x,int y,int c=white,int size=16,int weight=0){
 DrawTextEx(fontOf(weight),tr(s).c_str(),{float(x),float(y)},size,0,col(c));
}
// Text cut to a width, so a long name never runs over its neighbour.
void clipped(string s,int x,int y,int w,int c=white,int size=16,int weight=0){
 s=tr(s);if(textWidth(s,size,weight)>w){
 while(!s.empty()&&textWidth(s+"...",size,weight)>w)do s.pop_back();while(!s.empty()&&(s.back()&0xC0)==0x80);
 if(!s.empty()&&(s.back()&0x80))s.pop_back();s+="...";
 }
 label(s,x,y,c,size,weight);
}
Rectangle rect(int x,int y,int w,int h){return {float(x),float(y),float(w),float(h)};}
void box(int x,int y,int w,int h,int c,int radius=0){
 if(radius)DrawRectangleRounded(rect(x,y,w,h),2.f*radius/min(w,h),6,col(c));
 else DrawRectangle(x,y,w,h,col(c));
}
// Coordinates are in units of this scale, so text stays readable on a large screen.
float unitSize=1;
int wide(){return int(GetScreenWidth()/unitSize);}
int high(){return int(GetScreenHeight()/unitSize);}
Vector2 mouse(){return GetMousePosition()*(1/unitSize);}
Vector2 mouseMove(){return GetMouseDelta()*(1/unitSize);}
Vector2 onScreen(V v,const Camera3D& cam){return GetWorldToScreen(v,cam)*(1/unitSize);}
void clip(int x,int y,int w,int h){BeginScissorMode(int(x*unitSize),int(y*unitSize),int(w*unitSize),int(h*unitSize));}
bool hit(int x,int y,int w,int h){return CheckCollisionPointRec(mouse(),rect(x,y,w,h));}
bool click(){return IsMouseButtonPressed(0);}
bool fine(){return IsKeyDown(KEY_LEFT_SHIFT)||IsKeyDown(KEY_RIGHT_SHIFT);}
string notice,folder;double noticed=-100;bool alarm=false; // Last message, and the file it can reveal.
void say(string s,bool bad=false){notice=s;noticed=GetTime();alarm=bad;folder="";}
template<class F> bool attempt(F f){try{f();return true;}catch(exception& e){say(e.what(),true);return false;}}
// Buttons only note what to do: it runs once the frame is drawn, so nothing changes under the code drawing it.
function<void()> pending;
void later(function<void()> f){pending=move(f);}
string tip; // Help of the widget under the mouse, shown in the status bar.
int focus=0;bool focusDrawn=false; // Field being typed into. Shortcuts wait meanwhile.
string typed;
bool control(){return IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_CONTROL);}
bool pressed(int key){return !focus&&!IsMouseButtonDown(0)&&IsKeyPressed(key);} // Never in the middle of a drag.
extern "C" const char* glfwGetKeyName(int key,int scancode);
// raylib names keys by US position. Match the letter printed on the active layout.
bool letter(int key,bool ctrl=false){
 if(ctrl!=control())return false;
 for(int k=KEY_A;k<=KEY_Z;k++){
 auto name=glfwGetKeyName(k,0);
 if(name&&toupper((unsigned char)*name)==key)return pressed(k);
 }
 return pressed(key);
}
enum Look {Plain,On,Main,Off,Warn,Quiet};
bool button(string name,int x,int y,int w,Look look=Plain,string help=""){
 const int back[]={0x272d37,0x275048,mint,0x1c2129,gold,0x235049},text[]={white,mint,ink,0x5f6b7d,ink,mint};
 bool over=hit(x,y,w,32);if(over)tip=help;
 over=over&&look!=Off;
 box(x,y,w,32,over?look==Main?0x8ff2dc:look==Warn?0xffcc99:look==On||look==Quiet?0x35695f:0x3c5059:back[look],6);
 label(name,x+(w-int(textWidth(name,15,1)))/2,y+7,over&&look!=Main&&look!=Warn?white:text[look],15,1);
 return over&&click();
}
// Characters typed this frame, for the field that has the focus.
void typing(){
 focusDrawn=true;
 for(int c;(c=GetCharPressed());){int n=0;const char* s=CodepointToUTF8(c,&n);typed.append(s,n);}
 if(IsKeyPressed(KEY_BACKSPACE)||IsKeyPressedRepeat(KEY_BACKSPACE))while(!typed.empty()){bool more=(typed.back()&0xC0)==0x80;typed.pop_back();if(!more)break;}
}
bool entered(bool over){return IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_KP_ENTER)||IsKeyPressed(KEY_TAB)||(click()&&!over);}
void remember();
enum Entry {Locked,Live,Undoable};
// A number to drag sideways, scroll, or click then type. True when it changed; Undoable makes one undo step per gesture.
bool number(string name,int x,int y,int w,double& v,double rate,double lo,double hi,int decimals=0,Entry entry=Undoable,string help="",int c=gray){
 static int held=0,latest=0;static float moved=0;static double exact=0,tick=-1;static long step=0;
 const int id=x*10000+y;const bool over=hit(x,y,w,30),enabled=entry!=Locked;double next=v;
 if(!enabled&&focus==id)focus=0;
 if(over)tip=(help.empty()?"":help+"   /   ")+string(enabled?"Glisse ou molette pour ajuster, Maj pour affiner, clic pour écrire":"");
 if(focus==id){
 typing();
 if(IsKeyPressed(KEY_ESCAPE))focus=0;
 else if(entered(over)){
 focus=0;replace(typed.begin(),typed.end(),',','.');char* end;double n=strtod(typed.c_str(),&end);
 if(!typed.empty()&&!*end&&isfinite(n)){next=n;if(n<lo||n>hi)say(TextFormat("Valeur possible : de %g à %g",lo,hi));}
 else if(!typed.empty())say("Écris un nombre",true);
 }
 }else if(enabled&&over&&click()){held=id;moved=0;exact=v;}
 else if(held==id){
 moved+=abs(mouseMove().x);
 if(!IsMouseButtonDown(0)){held=0;if(moved<4){focus=id;typed="";focusDrawn=true;}}
 else if(moved>=4){exact+=mouseMove().x*rate*(fine()?.1:1);next=exact;tick=GetTime();}
 }else if(enabled&&over&&GetMouseWheelMove()!=0)next=v+GetMouseWheelMove()*(decimals?rate*(fine()?1:10):fine()?1:max(1.,round(5*rate)));
 const double unit=pow(10,decimals);
 if(next!=v)next=clamp(round(next*unit)/unit,lo,hi);
 box(x,y,w,30,focus==id?0x14181f:(over||held==id)&&enabled?0x354352:0x242b35,5);
 if(focus==id)DrawRectangleRoundedLinesEx(rect(x,y,w,30),.33f,6,1.5f,col(mint));
 label(name,x+9,y+6,c,15,1);
 string text=focus==id?typed+(int(GetTime()*2)%2?"|":" "):TextFormat(("%."+to_string(decimals)+"f").c_str(),round(next*unit)/unit+0.);
 label(text,x+w-9-int(textWidth(text,15,2)),y+7,enabled?white:0x5f6b7d,15,2);
 if(next==v)return false;
 if(entry==Undoable&&(latest!=id||step!=revision||GetTime()-tick>.8)){remember();step=revision;}
 latest=id;tick=GetTime();v=next;return true;
}
bool number(string name,int x,int y,int w,int& v,double rate,int lo,int hi,Entry entry=Undoable,string help=""){
 double d=v;if(!number(name,x,y,w,d,rate,lo,hi,0,entry,help))return false;v=int(d);return true;
}
// Free text, updated while typing.
void textField(string& value,int x,int y,int w,const char* hint){
 const int id=x*10000+y;const bool over=hit(x,y,w,30);
 if(focus==id){typing();value=typed;if(IsKeyPressed(KEY_ESCAPE)){value="";focus=0;}else if(entered(over))focus=0;}
 else if(over&&click()){focus=id;typed=value;focusDrawn=true;}
 box(x,y,w,30,focus==id?0x14181f:over?0x2c3541:0x20262f,5);
 if(focus==id)DrawRectangleRoundedLinesEx(rect(x,y,w,30),.33f,6,1.5f,col(mint));
 clipped(value.empty()&&focus!=id?hint:value+(focus==id&&int(GetTime()*2)%2?"|":""),x+10,y+6,w-20,value.empty()&&focus!=id?gray:white,15);
}
// Everyday French name of a standard joint. Unknown joints keep their technical name.
string french(const string& bone){
 if(english){string name=bone;replace(name.begin(),name.end(),'_',' ');return name;}
 static const map<string,string> names={{"pelvis","Bassin"},{"spine","Dos"},{"neck","Cou"},{"head","Tête"},{"clavicle","Épaule"},{"upperarm","Bras"},{"lowerarm","Avant-bras"},{"hand","Main"},{"thigh","Cuisse"},{"calf","Jambe"},{"foot","Pied"},{"ball","Orteils"},{"thumb","Pouce"},{"index","Index"},{"middle","Majeur"},{"ring","Annulaire"},{"pinky","Auriculaire"}};
 vector<string> part;for(size_t a=0,b;a<=bone.size();a=b+1){b=min(bone.find('_',a),bone.size());part.push_back(bone.substr(a,b-a));}
 auto it=names.find(part[0]);if(it==names.end())return bone;
 string out=it->second;
 for(size_t i=1;i<part.size();i++){
 if(part[i]=="l")out+=" gauche";
 else if(part[i]=="r")out+=set<string>{"clavicle","hand","thigh","calf"}.count(part[0])?" droite":" droit";
 else if(part[i]=="metacarpal")out+=" base";
 else if(part[i].size()==2&&part[i][0]=='0')out+=string(" ")+part[i][1];
 else return bone;
 }
 return out;
}
bool finger(const string& bone){for(string f:{"thumb_","index_","middle_","ring_","pinky_"})if(bone.rfind(f,0)==0)return true;return false;}
// Lower case without accents, to search "tete" or "epaule".
string plain(string s){
 for(auto [a,b]:{pair<string,string>{"é","e"},{"ê","e"},{"É","e"},{"è","e"}})for(size_t i;(i=s.find(a))!=string::npos;)s.replace(i,a.size(),b);
 return lower(s);
}
