// One Fortnite clip plays on every outfit: the same angles on other bone lengths and other volumes. What goes wrong, outfit by outfit.
namespace wear{
struct Seen{selfcontact::Log limbs;vector<array<float,2>> sole;vector<array<V,2>> toe;vector<float> hands;vector<array<int,2>> held;};
Seen watch(int start,int end){
 Seen out;selfcontact::Solver solver(.4f);const Skin& s=*playerSkin();
 const int toe[]={findBone("ball_l"),findBone("ball_r")},hand[]={findBone("hand_l"),findBone("hand_r")};
 vector<vector<int>> shoe(2);
 for(int i=0;i<len(s.verts);i++)for(int k:{0,1})for(int b=s.slots[s.binds[s.verts[i].first].slot].bone;b==toe[k]||b==bones[toe[k]].parent;b=-1)shoe[k].push_back(i);
 vector<selfcontact::Pose> poses;const auto& p=solver.verts;
 for(int t=start;t<=end;t++){
    poses.push_back(solver.capture(t,0));array<float,2> low{1e6f,1e6f};
    for(int k:{0,1})for(int i:shoe[k])low[k]=min(low[k],p[i].y);
    out.sole.push_back(low);out.toe.push_back({worldPos(toe[0]),worldPos(toe[1])});out.hands.push_back(Vector3Distance(worldPos(hand[0]),worldPos(hand[1])));
 }
 out.held=selfcontact::holds(solver,poses);const auto legs=selfcontact::legsAtRest(poses);
 for(int i=0;i<len(poses);i++){selfcontact::Solver::rest(poses[i],out.held[i],legs[i]);out.limbs.add(solver.score(poses[i],{}),start+i);}
 return out;
}
struct Back{string was=outfit;~Back(){dress(was);update(frame);}};
J check(int start,int end){
 validTime(start);validTime(end);if(start>end)fail("Plage invalide");
 if(source!=playerProfile||!playerSkin())fail("The usual Fortnite player and its skin are needed first");
 Back back;
 dress("");const Seen usual=watch(start,end);J out={{"outfits",J::array()}};
 auto cm=[](float v){char s[24];snprintf(s,sizeof s,"%.1f cm",v);return string(s);};
 auto all=outfits();all.insert(all.begin(),"");
 for(auto& name:all){
    dress(name);const Seen it=name.empty()?usual:watch(start,end);J says=J::array();
    if(it.limbs.count){auto d=it.limbs.data();says.push_back(d["parts"][0].get<string>()+" goes "+cm(it.limbs.worst.peak)+" into "+d["parts"][1].get<string>()+" at frame "+to_string(it.limbs.at)+", "+to_string(it.limbs.count)+" frames in all");}
    float low=-1.5f,apart=4,slide=2;int at=-1,far=-1,slid=-1,foot=0;array<int,2> from{-1,-1};
    for(int i=0;i<len(it.sole);i++){
       for(int k:{0,1}){
          if(it.sole[i][k]<low)low=it.sole[i][k],at=start+i;
          // Away from where it was put down, while it stays down on the usual player.
          auto flat=[&](const Seen& s,int j){return hypotf(s.toe[i][k].x-s.toe[j][k].x,s.toe[i][k].z-s.toe[j][k].z);};
          if(!i||usual.sole[i][k]>1.5f||flat(usual,i-1)>.3f)from[k]=i;
          else if(const float d=flat(it,from[k]);d>slide)slide=d,slid=start+i,foot=k;
       }
       // Hands that hold one thing on the usual player.
       if(usual.hands[i]<17&&abs(it.hands[i]-usual.hands[i])>apart)apart=abs(it.hands[i]-usual.hands[i]),far=start+i;
    }
    if(at>=0)says.push_back("a shoe goes "+cm(-low)+" under the floor at frame "+to_string(at));
    if(slid>=0)says.push_back(string(foot?"right":"left")+" foot slides "+cm(slide)+" while planted, until frame "+to_string(slid));
    if(far>=0)says.push_back("the hands that work together are "+cm(it.hands[far-start])+" from each other at frame "+to_string(far)+", "+cm(usual.hands[far-start])+" on the usual player");
    out["outfits"].push_back({{"outfit",name.empty()?"usual":name},{"limbs",it.limbs.data()},{"says",says}});
 }
 return out;
}
// The game plays one clip on everybody: the limbs are cleared on each outfit in turn, the most sunk first, then all are looked at again.
J mend(int start,int end){
 const J before=check(start,end);vector<pair<int,string>> order;J made=J::array();
 auto sunk=[](const J& j){int n=0;for(auto& o:j.at("outfits"))n+=o["limbs"]["frames"].get<int>();return n;};
 for(auto& o:before["outfits"])if(const int n=o["limbs"]["frames"])order.push_back({-n,o["outfit"]=="usual"?"":o["outfit"].get<string>()});
 sort(order.begin(),order.end());
 {Back back;dress("");const auto grip=watch(start,end).held; // A club held on the usual player is held on all.
 for(auto& [n,name]:order){dress(name);if(J r=selfcontact::fix(start,end,.4f,0,&grip);r["satisfied"])made.push_back(r["layer"]);}}
 const J after=check(start,end);J worse=J::array();
 for(int i=0;i<len(after["outfits"]);i++){auto& a=before["outfits"][i];auto& b=after["outfits"][i];if(b["limbs"]["peak_cm"].get<float>()>a["limbs"]["peak_cm"].get<float>()+.5f)worse.push_back(b["outfit"]);}
 J out={{"outfits_before",before["outfits"]},{"outfits",after["outfits"]},{"sunk_frames",{sunk(before),sunk(after)}},{"deeper_on",worse},{"layers",made},{"satisfied",sunk(after)<sunk(before)}};
 if(!out["satisfied"])out["reason"]="No correction helps the outfits as a whole";
 return out;
}
}
