// Whose work Stride uses. CREDITS.md holds the same list with the licence texts, testCredits() keeps them together.
struct Credit{const char *name,*fr,*en,*due,*url;};
const vector<Credit> credits={
 {"Booca All Sports","2129 mouvements de 411 sports, convertis à 30 images par seconde","2129 motions of 411 sports, converted to 30 fps","Booca, CC BY 4.0","https://booca.org"},
 {"CMU Graphics Lab Motion Capture Database","Captures de marche, course et combat","Walk, run and fight captures","mocap.cs.cmu.edu, NSF EIA-0196217. BVH: Bruce Hahne / cgspeed","https://mocap.cs.cmu.edu"},
 {"Handcraft","64 animations de mains, converties","64 hand animations, converted","(c) 2026 Kevin Ngo, MIT","https://github.com/kevintngo/handcraft"},
 {"Kimodo","Crée un mouvement à partir d'une phrase","Makes a motion from a sentence","(c) 2026 NVIDIA, Apache 2.0. Licensed by NVIDIA Corporation under the NVIDIA Open Model License","https://github.com/nv-tlabs/kimodo"},
 {"Qwen3-Embedding, kimodo-qwen3-adapter","Lisent la phrase pour Kimodo","Read the sentence for Kimodo","Qwen (Alibaba Cloud), ubaada, Apache 2.0","https://huggingface.co/ubaada/kimodo-qwen3-0.6b-adapter"},
 {"WaveSpeed AI Pose Gallery","20 poses refaites à la main d'après ses mannequins","20 poses remade by hand after its figures","WaveSpeed AI","https://wavespeed.ai/free-tools/ai-pose-gallery"},
 {"MuJoCo, raylib, ufbx, JSON for Modern C++","Physique, affichage, lecture FBX, données","Physics, display, FBX reading, data","Google DeepMind (Apache 2.0), Ramon Santamaria (zlib), Samuli Raivio (MIT), Niels Lohmann (MIT)","https://github.com/google-deepmind/mujoco"},
};
bool about=false;
void showCredits(int L,int R,int B){
 box(L,54,R-L,B-54,0x141a22);
 label(english?"About Stride":"À propos de Stride",L+24,70,white,22,1);
 label(english?"Stride uses the work of these authors. Click a name to visit them.":"Stride utilise le travail de ces auteurs. Clique sur un nom pour les voir.",L+24,100,gray,14);
 if(button(english?"Close":"Fermer",R-104,68,80)||pressed(KEY_ESCAPE))about=false;
 const int step=min(66,(B-134)/len(credits));
 for(int i=0;i<len(credits);i++){
  auto& c=credits[i];const int y=128+step*i;const bool over=hit(L+16,y-4,R-L-32,step-4);
  if(over){box(L+16,y-4,R-L-32,step-4,edge,6);tip=c.url;if(click())OpenURL(c.url);}
  clipped(c.name,L+26,y,R-L-52,mint,16,1);clipped(english?c.en:c.fr,L+26,y+19,R-L-52,white,14);clipped(c.due,L+26,y+36,R-L-52,gray,13);
 }
}
