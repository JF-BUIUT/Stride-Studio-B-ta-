int channel=0;
// Frames between two numbers on a time axis: about ten round ones, whatever the length.
int timeStep(){for(int s:{1,5,10,15,30,60,150})if(last<=13*s)return s;return 300;}
void curveEditor(int B,int W,int H){
 auto& b=bones[sel];
 const int x0=303,x1=W-41,y0=B+83,y1=H-52;
 static int held=0,index=-1,key=-1;static bool armed=false;
 static double lo,hi;
 if(!IsMouseButtonDown(0)||index!=sel||key!=frame)held=0;
 int c=axisColors[channel%3];
 box(0,B+49,W,H-B-78,ink);
 box(0,B+49,250,H-B-78,0x1b2029);
 for(int i=0;i<6;i++){
 int color=axisColors[i%3];
 const int x=16+71*(i%3),y=B+60+(i/3)*36;
 if(button("",x,y,65,Plain,i<3?"Rotation de l'os sur cet axe":"Position de l'os sur cet axe"))channel=i;
 if(i==channel)box(x,y,65,32,color,6);label(string(i<3?"Rot. ":"Pos. ")+"XYZ"[i%3],x+12,y+7,i==channel?ink:color,15,1);
 }
 label("APRÈS CETTE CLÉ",18,B+140,gray,13,1);
 const string ids[]={"smooth","linear","step","cubic"},names[]={"Lissé","Droit","Palier","Libre"},helps[]={"Mouvement fluide, sans dépasser","Vitesse constante","Reste immobile puis saute","Règle la courbe avec les poignées orange"};
 auto current=[&](){return b.curves.count(frame)?b.curves.at(frame)[channel]:Tangent{};};
 for(int i=0;i<4;i++){
 bool selected=ids[i]==current().mode&&b.keys.count(frame);
 if(button(names[i],16+107*(i%2),B+163+36*(i/2),101,!b.keys.count(frame)?Off:selected?On:Plain,b.keys.count(frame)?helps[i]:"Va d'abord sur une clé, un point de la courbe")){
 remember();auto tan=current();tan.mode=ids[i];
 setCurve(b,frame,channel,tan);
 }}
 P now=baseSample(b,frame);
 if(number(channel<3?"Degrés":"Cm",16,B+238,208,now[channel],channel<3?.5:.1,-1e5,1e5,2,Undoable,"",c)){if(b.keys.empty()&&frame)b.keys[0]={};b.keys[frame]=now;}
 if(!held){
 lo=hi=0;
 auto include=[](double v){lo=min(lo,v);hi=max(hi,v);};
 for(auto& k:b.keys)include(k.second[channel]);
 for(int x=0;x<=x1-x0;x+=2)include(baseSample(b,double(x)*last/(x1-x0))[channel]);
 double pad=max(channel<3?10.:2.,(hi-lo)*.22);lo-=pad;hi+=pad;
 }
 auto X=[&](double t){return float(x0+(x1-x0)*t/last);};
 auto Y=[&](double v){return float(y1-(y1-y0)*(v-lo)/(hi-lo));};
 auto value=[&](){return lo+(hi-lo)*(y1-clamp(mouse().y,float(y0),float(y1)))/(y1-y0);};
 auto time=[&](){return clamp(int(round(double(mouse().x-x0)*last/(x1-x0))),0,last);};
 for(int i=0;i<=4;i++){
 double val=lo+(hi-lo)*i/4;
 label(TextFormat("%.1f",val),256,Y(val)-7,gray,13,2);
 box(x0,Y(val),x1-x0,1,edge);
 }
 box(x0,Y(0),x1-x0,1,0x495567);
 for(int t=0;t<=last;t+=timeStep()){
 box(X(t),y0,1,y1-y0,edge);
 label(to_string(t),X(t)-6,B+57,gray,14,2);
 }
 if(holder(sel,frame)>=0)label("L'appui au sol modifie ce mouvement",x0+10,y0+4,gold,14);
 else if(!layers.empty())label("Courbe de la base, sans les calques",x0+10,y0+4,gold,14);
 clip(x0-10,y0-11,x1-x0+20,y1-y0+22);
 for(int x=x0;x<x1;x++){
 auto point=[&](int pos){return Vector2{float(pos),Y(baseSample(b,double(pos-x0)*last/(x1-x0))[channel])};};
 DrawLineEx(point(x),point(x+1),2.6f,col(c));
 }
 box(X(frame),y0-9,2,y1-y0+18,gold);
 int nearKey=-1;float best=10;
 for(auto& [t,p]:b.keys){
 Vector2 pt{X(t),Y(p[channel])};
 float d=Vector2Distance(mouse(),pt);if(d<best){best=d;nearKey=t;}
 static float drawn=0;if(&p!=&b.keys.begin()->second&&t!=frame&&pt.x-drawn<4)continue; // Dense keys would cover the curve.
 drawn=pt.x;DrawCircleV(pt,6,col(ink));DrawCircleV(pt,t==frame?5:3.8f,col(t==frame?gold:c));
 }
 auto tan=current();
 if(b.keys.count(frame)&&tan.mode=="cubic"){
 Vector2 pt{X(frame),Y(b.keys.at(frame)[channel])};
 for(int side:{-1,1}){
 if(frame==(side<0?0:last))continue;
 float offset=side*min(65.f,side<0?pt.x-x0:x1-pt.x);
 double dt=offset*last/(x1-x0);
 Vector2 handle{pt.x+offset,Y(b.keys.at(frame)[channel]+dt*(side<0?tan.in:tan.out))};
 Vector2 delta=handle-pt;
 if(Vector2Length(delta)>76)handle=pt+Vector2Normalize(delta)*76;
 if(handle.y<y0||handle.y>y1)handle=pt+(handle-pt)*((clamp(handle.y,float(y0),float(y1))-pt.y)/(handle.y-pt.y));
 DrawLineEx(pt,handle,1.8f,col(gold));DrawCircleV(handle,4.5f,col(gold));
 if(click()&&Vector2Distance(handle,mouse())<8){
 armed=true;held=side;index=sel;key=frame;}
 }}
 EndScissorMode();
 box(X(frame)-19,B+53,39,22,gold,4);label(to_string(frame),X(frame)-10,B+56,ink,14,2);
 if(!held&&click()&&hit(x0-9,B+50,x1-x0+18,y1-B-39)){
 playing=false;
 if(nearKey>=0||fine()){
 armed=nearKey>=0;key=frame=nearKey>=0?nearKey:time();index=sel;held=2;
 if(nearKey<0){remember();P p=baseSample(b,key);p[channel]=value();b.keys[key]=p;}
 }else{held=3;index=sel;key=frame=time();}
 }
 if(held==3)key=frame=time();
 if(armed&&held&&held!=3&&Vector2Length(mouseMove())>0){remember();armed=false;}
 if(held&&held!=3&&!armed&&!click()&&b.keys.count(key)){
 auto& v=b.keys.at(key)[channel];
 if(held==2)v=clamp(value(),-1e6,1e6);
 else{
 double dt=(mouse().x-X(key))*last/(x1-x0);
 if(held*dt>.02){
 auto& h=b.curves[key][channel];
 double slope=clamp((value()-v)/dt,-1e5,1e5);
 if(held<0)h.in=slope;else h.out=slope;
 }
 }}
}
