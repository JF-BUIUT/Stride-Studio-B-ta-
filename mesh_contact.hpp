// Final surface pass, in display cm, after skeleton and fabric simulation.
// Each layer of clothing is laid over what it covers, then what it covered at rest and still comes through is drawn back under it.
namespace surface {
int review=0; // 1 original, 2 corrected, 3/4 with intersections highlighted
ofstream logFile;
struct Box {
 V lo{INFINITY,INFINITY,INFINITY},hi{-INFINITY,-INFINITY,-INFINITY};
 void add(V p){lo=Vector3Min(lo,p);hi=Vector3Max(hi,p);}
 bool overlaps(const Box& b)const{
    return lo.x<=b.hi.x&&hi.x>=b.lo.x&&lo.y<=b.hi.y&&hi.y>=b.lo.y&&lo.z<=b.hi.z&&hi.z>=b.lo.z;
 }
};
struct Node{int from,to,l=-1,r=-1;Box box;};
struct Hit{int a,b;};
struct Tree{
 vector<int> order,group,rank,roots,region; // region: 0 trunk, 1 head, 2 and 3 arms, 4 and 5 legs.
 vector<Node> nodes;
 vector<Box> boxes;
 vector<array<int,3>> faces;
 vector<Hit> hits;
 vector<vector<int>> neighbours;
 vector<char> covered,tucked; // At rest: under a higher layer, or behind bare skin like a shirt behind an open collar.
 vector<float> creased; // How far a point is in the crease of a bent hip, which has already given way.
 vector<float> pressed; // How deep a point already is in another part of the body at rest.
 vector<float> facing; // Which side of each triangle is out, from the rest pose.
 int split(int a,int b){
    int id=len(nodes);nodes.push_back({a,b});
    if(b-a>5){
       Box bound;
       for(int i=a;i<b;i++){auto& box=boxes[order[i]];bound.add(box.lo);bound.add(box.hi);}
       V d=bound.hi-bound.lo;
       auto key=[&](int t){V p=boxes[t].lo+boxes[t].hi;return d.x>d.y&&d.x>d.z?p.x:d.y>d.z?p.y:p.z;};
       int m=(a+b)/2;
       nth_element(order.begin()+a,order.begin()+m,order.begin()+b,[&](int x,int y){return key(x)<key(y);});
       int l=split(a,m),r=split(m,b);nodes[id].l=l;nodes[id].r=r;
    }
    return id;
 }
 void build(const Skin& s,const vector<V>& pos){
    rank.resize(pos.size());neighbours.resize(pos.size());
    for(int i=0;i<len(s.fabric);i++)rank[s.fabric[i]]=s.rank[i];
    vector<int> regions(bones.size());
    for(int i=0;i<len(bones);i++){
       string n=bones[i].name;
       int r=bones[i].parent<0?0:regions[bones[i].parent];
       if(n=="head"||n=="neck_01")r=1;
       if(n=="upperarm_l")r=2;if(n=="upperarm_r")r=3;
       if(n=="thigh_l")r=4;if(n=="thigh_r")r=5;
       regions[i]=r;
    }
    for(auto& v:s.verts){
       int b=v.count?s.slots[s.binds[v.first].slot].bone:-1;
       region.push_back(b<0?0:regions[b]);
    }
    map<int,vector<int>> buckets;
    for(int i=0;i+2<len(s.tris);i+=3){
       int a=s.tris[i],b=s.tris[i+1],c=s.tris[i+2];
       int g=region[b]==region[c]?region[b]:region[a];
       int id=len(faces);
       faces.push_back({a,b,c});group.push_back(g);
       buckets[rank[a]*8+g].push_back(id);
       boxes.emplace_back();for(int v:{a,b,c})boxes.back().add(pos[v]);
       for(auto [x,y]:{pair{a,b},pair{b,c},pair{c,a}}){neighbours[x].push_back(y);neighbours[y].push_back(x);}
    }
    // An edge seen once is a hem: its points only follow each other, so it stays a clean line.
    vector<vector<int>> hem(pos.size());
    for(int v=0;v<len(neighbours);v++)for(int u:neighbours[v])if(count(neighbours[v].begin(),neighbours[v].end(),u)==1)hem[v].push_back(u);
    for(int v=0;v<len(hem);v++)if(rank[v]&&!hem[v].empty())neighbours[v]=hem[v];
    for(auto& [key,ids]:buckets){
       int l=len(order);order.insert(order.end(),ids.begin(),ids.end());roots.push_back(split(l,len(order)));
    }
 }
 // Proper, non-coplanar segment/triangle crossing. Ignore touching edges.
 bool cut(const vector<V>& p,int i,int j)const{
    auto [a,b,c]=faces[i];auto [u,v,w]=faces[j];
    V x=p[v]-p[u],y=p[w]-p[u],axis=Vector3CrossProduct(x,y);
    float aa=Vector3DotProduct(p[a]-p[u],axis),bb=Vector3DotProduct(p[b]-p[u],axis),cc=Vector3DotProduct(p[c]-p[u],axis);
    if(min({aa,bb,cc})>=0||max({aa,bb,cc})<=0)return false;
    auto edge=[&](int k,int l,float r,float s){
       if(r*s>=0)return false;
       V d=Vector3Lerp(p[k],p[l],r/(r-s))-p[u];
       float e=Vector3DotProduct(Vector3CrossProduct(d,y),axis),f=Vector3DotProduct(Vector3CrossProduct(x,d),axis);
       return e>0&&f>0&&e+f<Vector3DotProduct(axis,axis);
    };
    return edge(a,b,aa,bb)||edge(b,c,bb,cc)||edge(c,a,cc,aa);
 }
 void visit(const vector<V>& p,int i,int j){
    auto& a=nodes[i];auto& b=nodes[j];if(!a.box.overlaps(b.box))return;
    if(i==j&&a.l>=0){visit(p,a.l,a.l);visit(p,a.l,a.r);visit(p,a.r,a.r);return;}
    if(a.l>=0&&(b.l<0||a.to-a.from>=b.to-b.from)){visit(p,a.l,j);visit(p,a.r,j);return;}
    if(b.l>=0){visit(p,i,b.l);visit(p,i,b.r);return;}
    for(int u=a.from;u<a.to;u++)for(int v=i==j?u+1:b.from;v<b.to;v++){
       int x=order[u],y=order[v];if(!boxes[x].overlaps(boxes[y]))continue;
       auto& f=faces[x];auto& g=faces[y];
       bool adjacent=false;for(int k:f)for(int l:g)adjacent|=k==l;
       if(adjacent)continue;
       if(cut(p,x,y)||cut(p,y,x))hits.push_back({x,y});
    }
 }
 int rankOf(int node)const{return rank[faces[order[nodes[node].from]][0]];}
 // All of it, or the triangles of one rank.
 void refit(const vector<V>& p,int only=-1){
    for(int i=0;i<len(faces);i++)if(only<0||rank[faces[i][0]]==only){boxes[i]=Box{};for(int v:faces[i])boxes[i].add(p[v]);}
    for(int i=len(nodes)-1;i>=0;i--)if(only<0||rankOf(i)==only){
       auto& a=nodes[i];a.box=Box{};
       if(a.l<0)for(int u=a.from;u<a.to;u++){auto& b=boxes[order[u]];a.box.add(b.lo);a.box.add(b.hi);}
       else for(int k:{a.l,a.r}){a.box.add(nodes[k].box.lo);a.box.add(nodes[k].box.hi);}
    }
 }

 void scan(const vector<V>& p){
    refit(p);hits.clear();
    for(int i=0;i<len(roots);i++)for(int j=0;j<=i;j++){
       if(i==j&&!rankOf(roots[i]))continue;
       visit(p,roots[i],roots[j]);
    }
 }
 int fabricHits()const{
    int n=0;for(auto h:hits)n+=rank[faces[h.a][0]]||rank[faces[h.b][0]];return n;
 }
 // Neck and trunk always touch: only limbs press on something.
 static bool meets(int a,int b){return a!=b&&(a>1||b>1);}
 // How far along d is a surface of the ranks lo to hi that faces the same way as n: the first, or the last. -1 when there is none within reach. apart: leave out this part of the body.
 float ray(const vector<V>& p,V o,V d,float reach,int lo,int hi,V n,bool first,int apart=-1)const{
    float best=first?reach:-1;const V end=o+d*reach;const V a=Vector3Min(o,end),b=Vector3Max(o,end);
    auto go=[&](auto& self,int i)->void{
       auto& node=nodes[i];auto& box=node.box;
       if(box.lo.x>b.x||box.hi.x<a.x||box.lo.y>b.y||box.hi.y<a.y||box.lo.z>b.z||box.hi.z<a.z)return;
       if(node.l>=0){self(self,node.l);self(self,node.r);return;}
       for(int u=node.from;u<node.to;u++){
          const int f=order[u];auto [i,j,k]=faces[f];const V x=p[j]-p[i],y=p[k]-p[i],h=Vector3CrossProduct(d,y);
          const float det=Vector3DotProduct(x,h);if(fabsf(det)<1e-7f)continue;
          const V q=o-p[i];const float s=Vector3DotProduct(q,h)/det;if(s<-.01f||s>1.01f)continue;
          const V r=Vector3CrossProduct(q,x);const float t=Vector3DotProduct(d,r)/det,l=Vector3DotProduct(y,r)/det;
          if(t<-.01f||s+t>1.01f||l<0||l>reach||(first?l>=best:l<=best))continue;
          if(Vector3DotProduct(unit(Vector3CrossProduct(x,y)),n)*facing[f]>.2f)best=l;
       }
    };
    for(int root:roots)if(const int r=rankOf(root);r>=lo&&r<=hi&&(apart<0||meets(group[order[nodes[root].from]],apart)))go(go,root);
    return first&&best>=reach?-1:best;
 }
 void learn(const vector<V>& p,const vector<V>& normal,int top,const vector<char>& loose){
    for(auto [a,b,c]:faces)facing.push_back(Vector3DotProduct(Vector3CrossProduct(p[b]-p[a],p[c]-p[a]),normal[a]+normal[b]+normal[c])<0?-1:1);
    refit(p);covered.assign(p.size(),0);tucked=covered;creased.assign(p.size(),0);
    for(int v=0;v<len(p);v++){
       if(rank[v]<top&&!loose[v])covered[v]=ray(p,p[v],normal[v],5,rank[v]+1,top,normal[v],true)>=0;
       pressed.push_back(max(0.f,sunk(p,normal,v)));
       if(rank[v])tucked[v]=ray(p,p[v],normal[v],3.5f,0,0,normal[v],true)>.3f;
    }
 }
 float sunk(const vector<V>& p,const vector<V>& normal,int v)const{return ray(p,p[v],normal[v]*(-1.f),3,0,9,normal[v]*(-1.f),false,region[v]);}
 // Where an arm presses on the chest or a thigh on the belly, flesh and clothes give way: half on each side.
 void press(vector<V>& p,const vector<V>& normal){
    vector<V> move(p.size());bool any=false;
    for(int v=0;v<len(p);v++)if(!neighbours[v].empty())if(const float d=sunk(p,normal,v)-pressed[v];d>0){move[v]=normal[v]*(-.55f*d*(1-creased[v]));any=true;}
    if(!any)return;
    ease(move,[](int){return true;});for(int v=0;v<len(p);v++)p[v]=p[v]+move[v];refit(p);
 }
 // Cloth crumpled on itself turns some triangles inside out: smooth it there until it lies flat again.
 void unfold(vector<V>& p,const vector<V>& normal)const{
    vector<float> soft(p.size());bool any=false;
    for(int f=0;f<len(faces);f++)if(auto [a,b,c]=faces[f];rank[a]&&Vector3DotProduct(unit(Vector3CrossProduct(p[b]-p[a],p[c]-p[a])),unit(normal[a]+normal[b]+normal[c]))*facing[f]<.15f){soft[a]=soft[b]=soft[c]=1;any=true;}
    if(!any)return;
    for(int round=0;round<4;round++){const auto old=soft;for(int v=0;v<len(p);v++)if(rank[v])for(int u:neighbours[v])soft[v]=max(soft[v],old[u]-.25f);}
    vector<int> which;for(int v=0;v<len(p);v++)if(soft[v]>0)which.push_back(v);
    for(int round=0;round<12;round++){const auto old=p;for(int v:which){V sum{};for(int u:neighbours[v])sum+=old[u];p[v]=Vector3Lerp(old[v],sum*(1.f/neighbours[v].size()),.6f*soft[v]);}}
 }
 // Neighbours follow a moved vertex, less and less: a fold and not a spike.
 template<class F> void ease(vector<V>& move,F may)const{
    for(int round=0;round<3;round++){
       const auto old=move;
       for(int v=0;v<len(move);v++)if(may(v)&&len(neighbours[v])){
          V sum{};for(int u:neighbours[v])sum+=old[u];
          sum=sum*(.85f/neighbours[v].size());if(Vector3LengthSqr(sum)>Vector3LengthSqr(old[v]))move[v]=sum;
       }
    }
 }
 void lay(vector<V>& p,const vector<V>& normal,float gap){
    int top=0;for(int r:rank)top=max(top,r);
    if(top)unfold(p,normal);
    refit(p);press(p,normal);if(!top)return;
    vector<V> move(p.size());
    for(int layer=1;layer<=top;layer++){
       // Deeper than that the garment stays tucked: pulling half of a strap out from under a raised sleeve tears it.
       bool any=false;auto above=[&](int v){return rank[v]==layer;};
       for(int v=0;v<len(p);v++)if(above(v)&&!tucked[v])if(const float l=ray(p,p[v]-normal[v]*gap,normal[v],1.6f+gap,0,layer-1,normal[v],false);l>0){move[v]=normal[v]*l;any=true;}
       if(any){ease(move,above);for(int v=0;v<len(p);v++)if(above(v))p[v]=p[v]+move[v];refit(p,layer);fill(move.begin(),move.end(),V{});}
       any=false;auto below=[&](int v){return covered[v]&&rank[v]<layer;};
       for(int v=0;v<len(p);v++)if(below(v))if(const float l=ray(p,p[v]+normal[v]*5,normal[v]*(-1.f),11,layer,layer,normal[v],true);l>5){move[v]=normal[v]*(5-l-gap);any=true;}
       if(any){ease(move,below);for(int v=0;v<len(p);v++)if(below(v))p[v]=p[v]+move[v];for(int r=0;r<layer;r++)refit(p,r);fill(move.begin(),move.end(),V{});}
    }
 }
};
}
