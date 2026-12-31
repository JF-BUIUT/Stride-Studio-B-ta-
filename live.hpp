// Observe the solved displayed pose. Bounded and idle when unused. Clients
// keep their own sequence numbers, so reading never consumes another feed.
namespace sense {
struct Tick{
 long seq=0,rev=-1;string actor;double time=0;
 array<V,4> tips{};float knee[2]{},elbow[2]{},height=0;bool valid=false;
};
deque<Tick> buffer;
long seq=0;
double until=-1;
bool hud=false;
void record(){
 if(!hud&&GetTime()>until)return;
 if(!buffer.empty()){
    auto& p=buffer.back();
    if(p.rev==revision&&p.actor==cast[who].name&&p.time==shown)return;
 }
 Tick p;p.actor=cast[who].name;p.time=shown;p.rev=revision;p.seq=++seq;
 auto at=boneIndex();
 if(at.count("pelvis")&&at.count("hand_l")&&at.count("hand_r")&&at.count("foot_l")&&at.count("foot_r")){
    p.valid=true;p.height=worldPos(at.at("pelvis")).y;
    int j=0;
    for(string k:{"hand_l","hand_r","foot_l","foot_r"}){
       int c=at.at(k),b=bones[c].parent,a=b<0?-1:bones[b].parent;
       if(a<0){p.valid=false;break;}
       p.tips[j]=worldPos(c);
       (j<2?p.elbow[j]:p.knee[j-2])=angle(worldPos(a),worldPos(b),worldPos(c));
       ++j;
    }
 }
 buffer.push_back(move(p));if(buffer.size()>240)buffer.pop_front();
}
bool adjacent(const Tick& a,const Tick& b){
 return a.valid&&b.valid&&a.actor==b.actor&&a.rev==b.rev&&b.time>a.time&&b.time-a.time<=3;
}
J feed(long after){
 until=GetTime()+30;
 J out=cursor();out["seq"]=seq;out["lease_seconds"]=30;
 if(buffer.empty()||after==seq){out["samples"]=0;return out;}
 bool restarted=after>seq;
 if(restarted)after=0;
 const auto& p=buffer.back();int count=0;float peaks[4]{};int gaps=0;
 for(int i=0;i<len(buffer);i++){
    auto& b=buffer[i];if(b.seq<=after||b.actor!=p.actor||b.rev!=p.rev)continue;
    count++;if(!i)continue;
    const auto& a=buffer[i-1];if(!adjacent(a,b)){gaps++;continue;}
    for(int k=0;k<4;k++)peaks[k]=max(peaks[k],Vector3Distance(a.tips[k],b.tips[k])*float(30/(b.time-a.time)));
 }
 out["samples"]=count;out["breaks"]=gaps;out["overrun"]=restarted||after+1<buffer.front().seq;
 out["sample_revision"]=p.rev;out["sample_actor"]=p.actor;out["sample_frame"]=neat(float(p.time));
 if(!p.valid){out["unavailable"]="Requires standard humanoid joints";return out;}
 out["knees_lr_deg"]={neat(p.knee[0]),neat(p.knee[1])};out["elbows_lr_deg"]={neat(p.elbow[0]),neat(p.elbow[1])};
 out["pelvis_y_cm"]=neat(p.height);
 int k=0;for(auto bone:{"hand_l","hand_r","foot_l","foot_r"}){
    out["tips"][bone]={{"cm",point(p.tips[k])},{"peak_cm_s",neat(peaks[k])}};k++;
 }
 return out;
}
void overlay(int left,int bottom){
 if(!hud||buffer.empty())return;
 auto& p=buffer.back();const int x=left+14,y=bottom-104;
 box(x,y,242,84,0x101923,8);
 label(english?"MOTION    /    LIVE":"MOUVEMENT    /    DIRECT",x+12,y+7,mint,14,1);
 if(!p.valid){label(english?"Humanoid required":"Humanoïde requis",x+12,y+38,white,15);return;}
 label(TextFormat(english?"Knees      L %3.0f     R %3.0f":"Genoux     G %3.0f     D %3.0f",p.knee[0],p.knee[1]),x+12,y+31,white,15,2);
 label(TextFormat(english?"Elbows     L %3.0f     R %3.0f":"Coudes     G %3.0f     D %3.0f",p.elbow[0],p.elbow[1]),x+12,y+55,white,15,2);
}
}
