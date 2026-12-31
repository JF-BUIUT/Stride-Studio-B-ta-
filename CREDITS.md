# Crédits

Stride utilise le travail de ces auteurs. La même liste est dans l'application, en bas à droite : **À propos**.

| Œuvre | Usage dans Stride | Auteur et licence |
| --- | --- | --- |
| [Booca All Sports](https://booca.org) ([dépôt](https://github.com/marcohildebrandmh-ops/booca-all-sports)) | `sports.bin` : 2129 mouvements de 411 sports. **Modifiés** : ramenés à 22 os et à 30 images par seconde, noms traduits | Booca, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| [CMU Graphics Lab Motion Capture Database](https://mocap.cs.cmu.edu) | `motions.bin`, profils de marche et de course, captures reprises par Booca | mocap.cs.cmu.edu, créée avec le soutien NSF EIA-0196217. Conversions BVH : Bruce Hahne / cgspeed |
| [Handcraft](https://github.com/kevintngo/handcraft) | `hands.bin` : 64 animations de mains, converties | Copyright (c) 2026 Kevin Ngo, MIT (texte plus bas) |
| [Kimodo](https://github.com/nv-tlabs/kimodo) | Crée un mouvement à partir d'une phrase. Installé à part dans `deps/kimodo` | Code : Copyright (c) 2026 NVIDIA CORPORATION & AFFILIATES, [Apache 2.0](https://www.apache.org/licenses/LICENSE-2.0). Modèle Kimodo-SOMA-RP-v1.2 : *Licensed by NVIDIA Corporation under the [NVIDIA Open Model License](https://www.nvidia.com/en-us/agreements/enterprise-software/nvidia-open-model-license/)* |
| [Qwen3-Embedding-0.6B](https://huggingface.co/Qwen/Qwen3-Embedding-0.6B) et [kimodo-qwen3-0.6b-adapter](https://huggingface.co/ubaada/kimodo-qwen3-0.6b-adapter) | Lisent la phrase pour Kimodo | Qwen (Alibaba Cloud) et ubaada, Apache 2.0 |
| [AI Pose Gallery](https://wavespeed.ai/free-tools/ai-pose-gallery) | `poses.hpp` : 20 poses refaites à la main en regardant ses mannequins. Aucune image ni donnée du site n'est dans Stride | WaveSpeed AI. Le site annonce ses poses libres, usage commercial compris |
| [MuJoCo](https://github.com/google-deepmind/mujoco) | Physique | Google DeepMind, Apache 2.0 |
| [raylib](https://www.raylib.com) | Affichage | Ramon Santamaria, zlib |
| [ufbx](https://github.com/ufbx/ufbx) | Lecture des FBX | Samuli Raivio, MIT |
| [JSON for Modern C++](https://github.com/nlohmann/json) | Données | Copyright (c) 2013-2025 Niels Lohmann, MIT |
| [MCP Python SDK](https://github.com/modelcontextprotocol/python-sdk) | Liaison avec les IA | Anthropic, PBC, MIT |

## Si tu publies

- Une animation qui contient un mouvement de sport : « Motions: Booca All Sports, booca.org, CC BY 4.0 (modified) ». Pour un mouvement `captured`, ajoute « mocap.cs.cmu.edu, NSF EIA-0196217 ».
- Une animation faite avec Kimodo : NVIDIA ne réclame aucun droit dessus.
- Stride lui-même : garde ce fichier avec.
- Le personnage Fortnite et l'attente du jeu appartiennent à Epic Games : ils restent sur ton PC.

## Licence MIT de Handcraft

```text
MIT License

Copyright (c) 2026 Kevin Ngo

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```
