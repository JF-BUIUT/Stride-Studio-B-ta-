# Stride Studio · Windows x64

> **Version publique.** Compile d'abord Stride avec `build.ps1` (voir [README.md](README.md)). Les fichiers d'Epic n'y sont pas : ni le squelette **FortnitePlayer.rig**, ni les skins, ni l'attente du jeu. Stride s'ouvre alors sur un mannequin, et les boutons Fortnite restent éteints. Le dossier **Animations**, `mcp.json`, `fortnite_porting.py`, `example.py`, `dance.py` et `test_mcp.py`, cités plus bas, ne sont pas fournis non plus. Pour l'IA, suis « Connect an AI assistant » dans README.md.

## Première animation

Ouvre **Stride.exe** dans le dossier du projet. Le joueur Fortnite est là, dans la pose d'attente du jeu. En bas de la fenêtre, une ligne explique le bouton que tu survoles.

1. Clique sur une partie du corps pour la choisir, ou sur son nom dans la liste de gauche.
2. Avance dans le temps en cliquant sur la frise du bas, ou avec les flèches du clavier.
3. **Placer (K)** : glisse une main, un pied ou le bassin, le reste du membre suit. **Tourner (R)** : glisse un anneau. Une clé (un losange) se pose toute seule.
4. Recommence plus loin dans le temps, puis appuie sur **Espace** pour lire.
5. **Ctrl S** enregistre le projet. **Exporter FBX** écrit l'animation pour UEFN dans le dossier exports.

Vue : clic droit pour tourner, molette pour zoomer, clic molette pour déplacer, **V** pour passer de face, de profil et de dos, **Recentrer** pour revenir au personnage.

Toutes les deux minutes, Stride garde une copie du travail non enregistré. Après un plantage, elle s'ouvre au démarrage suivant.

## Raccourcis

| Touche | Effet |
| --- | --- |
| Espace | Lire, arrêter |
| Flèches, Ctrl + flèches | Image par image, clé par clé |
| Q, R, K | Choisir, Tourner, Placer |
| Maj pendant un geste | Tourner : plus fin. Placer : profondeur |
| Alt pendant Placer | Oriente le coude ou le genou |
| I, Suppr, Maj Suppr | Poser une clé, l'effacer, effacer toute la pose |
| Ctrl C, Ctrl V | Copier et coller la pose entière |
| Ctrl Z, Ctrl Y | Annuler, rétablir (60 étapes) |
| Ctrl S, Ctrl Maj S, Ctrl O | Enregistrer, enregistrer sous, ouvrir |
| V, G, T | Vue, courbes, vers Fortnite |
| F9 | Jouer : diriger le personnage au clavier |

## Le dossier Animations

**Ouvrir** commence dans ce dossier. Chaque animation existe en **.stride** pour la modifier et en **.fbx** pour UEFN. Celles à deux ont un FBX par personnage.

| Seul | À deux |
| --- | --- |
| Marche, Course, Saut, Danse, Esquive, Salut, Demi_tour | Duel, Tape_main, Poignee_de_main, Coup_de_pied, Coups_de_poing |

Elles partent de la pose d'attente du jeu et y reviennent, sauf Marche et Course qui tournent en boucle, et Demi_tour qui finit un mètre plus loin (le déplacement est dans le bassin, pas dans la racine). Elles contiennent cette pose, qui appartient à Epic : Git ignore ce dossier.

## La frise

- Glisse un losange de la ligne **Pose entière** pour déplacer tout le corps dans le temps, ou de la ligne du bas pour l'os choisi seulement. Avec **Placer**, la ligne du bas déplace tout le membre. Une image déjà occupée est refusée.
- **Durée** : glisse, utilise la molette, ou clique et tape un nombre. 30 images font une seconde.
- **Couper avant** et **Couper après** gardent seulement un morceau, pour tous les personnages.
- **Boucle** : pour une marche, une course ou une attente. La fin rejoint le début sans ralentir.
- **x1** ralentit la lecture pour mieux voir. L'export ne change pas.

## Jouer en direct · F9

**Jouer** te laisse diriger le personnage choisi. La marche et la course reprennent l'allure des clips **Marche** et **Course** du dossier Animations, avec de vrais pas dans les virages. S'il fait demi-tour en courant, il freine, se retourne debout en quelques pas, puis repart. En combat, Stride pioche à chaque instant dans de vraies captures de boxe. Tout s'enregistre sur la frise.

| Touche | Seul | À deux |
| --- | --- | --- |
| Flèches ou WASD | Marcher, tourner, faire demi-tour | Avancer, reculer, tourner autour |
| Maj | Courir | Plus vite. Avec J ou K : frapper au corps |
| J, K, L | | Gauche, droite, coup de pied |
| U, I | | Parer, esquiver |
| F9 | Arrêter | Arrêter |

- La direction suit la caméra. Les touches gardent leur place sur le clavier : WASD correspond à ZQSD en AZERTY.
- Avec deux personnages ou plus, le plus proche se met en garde et répond tout seul.
- Le résultat est un calque **Direct** ou **Combat**. S'il y a déjà une animation, l'enregistrement continue après sa dernière image. Ctrl Z l'efface d'un coup.
- Le pied posé reste fixe au sol. L'os **root** avance avec le personnage : dans UEFN, active le root motion, ou retire ce déplacement si ton code déplace déjà le joueur.

## Panneau de droite

**Os** : les valeurs exactes de l'os choisi. Glisse, molette, ou clique et tape. **Pose de repos** le remet à zéro.

**Geste**
- Copier, coller ou coller en **miroir** la pose entière. Pour une marche, colle le premier pas en miroir un demi-cycle plus loin.
- **Attente du jeu** : la pose normale de Fortnite. Mets-la au début et à la fin d'une emote pour qu'elle s'enchaîne sans coupure.
- **Poses** : 20 poses prêtes de combat, de danse et de héros (atterrissage, garde, coup de poing, arabesque, freeze…). Va à l'image voulue et clique : le corps y arrive en 10 images et y reste jusqu'à la pose suivante. **Miroir** échange la gauche et la droite. Tout va sur le calque **Poses**, que tu peux masquer ou supprimer.
- **Mains** : Repos, Ouverte, Poing, Pointer, Saisir. La main change pendant les 6 images d'avant. Pour affiner, choisis un doigt dans la liste **Doigts** et tourne-le sur Z.
- **Appui au sol** : va à l'image où le pied se pose, choisis le pied, règle **Jusqu'à**, puis **Fixer**. Le pied reste en place et à plat pendant que le corps bouge. Si la cible devient orange, elle est trop loin : baisse ou rapproche le bassin.

**Geste → IK corps → Naturel** règle l’intensité pour les prochaines simulations de physique, l’IK du corps, les coudes lors du déplacement manuel des mains et le ragdoll actif. La valeur de départ est 0,8. À zéro, le moteur reprend son comportement précédent. Alt permet de choisir la direction du coude.

Pour une animation existante, place le curseur au début, choisis le personnage puis clique sur **Appliquer jusqu’à la fin**. Le nouveau calque **Organic** ajoute une répartition du poids sur les appuis, des rotations du buste et de la tête et, si disponibles, des clignements et des flexions de doigts sans clés existantes. Garde les poignets pour préserver une interaction ou désactive cette option pour laisser les bras accompagner le mouvement. Masque le calque avant de répéter l’opération. Vérifie les contacts sur le maillage, en particulier lors des chutes.

Le MCP propose `humanize_motion` sur une plage d’images. Pour suivre un autre acteur de la tête, indique son nom dans `partner`. La valeur `organic` de 0 à 1 est également disponible dans `solve_ik`, `solve_ik_track`, `solve_body_ik`, `bake_body_physics` et `bake_ragdoll`. Choisis `every=1` pour les arcs de la main sur une trajectoire et `active=true` pour le ragdoll. Le MCP démarre avec ses propres valeurs par défaut. Redémarre le client après la mise à jour.

**Calques** : un calque corrige une animation sans toucher à ses clés. Sur une animation importée, Stride en crée un tout seul dès que tu bouges un os. Règle les images de plein effet et les transitions, clique sur **visible** pour comparer. Quand tu quittes ses images, Stride revient à la base.

**Persos** : jusqu'à huit personnages sur la même frise. **+ Bot** en ajoute un face à celui choisi. Clique sur un personnage dans la vue pour l'animer. Sa place dans la scène sert à tester un contact, elle n'est pas exportée : dans UEFN, c'est ton code qui place les personnages, et chacun joue son propre FBX. Le dossier **Animations** contient des exemples à deux.

**Ragdoll** (dans **Geste**) : le corps obéit à la physique à partir de l'image affichée.
- **Actif** : le personnage a des muscles. Il garde l'équilibre, fait des pas pour se rattraper, tend les mains vers le sol ou un mur, puis reprend son animation. Éteint, il tombe comme un corps inerte.
- Le corps suit l'anatomie : masses et limites de chaque articulation d'un adulte, épaules mobiles, muscles qui réagissent après un dixième de seconde, respiration, doigts détendus qui s'ouvrent pour se protéger. Pour se relever, les mains poussent sur le sol puis sur le genou.
- La peau suit en douceur : la torsion du poignet se répartit sur tout l'avant-bras, et les plis gardent mieux leur volume.
- **Équilibre** : de 0 (tombe tout de suite) à 1 (résiste au maximum). **Se relever** le remet debout après une chute.
- **Choc** pousse le torse. Ou choisis un autre personnage dans **Source du choc** : chaque poing et chaque pied qui arrive donne un coup, et **Gain** règle la force. Le bouton dessous garde tous ses coups ou un seul membre. Vers 0,4 il recule et tient, au-delà de 1 il tombe le plus souvent.
- Celui qui frappe réagit aussi. Son buste et ses hanches encaissent chaque coup sur un calque **Recul**. Après un dernier coup de pied, ou quand l'autre tombe, un calque **Ragdoll** lui fait reprendre l'équilibre et se remettre en garde au lieu de frapper dans le vide. Il peut faire quelques pas, parfois tomber.
- Les corps ne se traversent plus : les autres personnages sont solides pour celui qui est simulé, et leurs bras et jambes levées s'arrêtent au contact sur un calque **Contacts**, sans plier un genou à l'envers ni passer derrière l'autre. **Persos > Séparer les corps** fait la même chose sans simulation. Les pieds posés et le tronc ne bougent pas : si deux personnages sont trop proches, éloigne-les.
- Si le clip est trop court pour se relever, Stride l'allonge. Le résultat est un calque : cache-le pour comparer, Ctrl Z pour revenir.

## Courbes · G

Choisis Rot. ou Pos. et un axe. Clique pour te déplacer, Maj + clic crée une clé, glisse un point pour changer sa valeur.

- **Lissé** traverse la clé sans ralentir et se pose sur les sommets. C'est le mode de départ.
- **Droit** relie les points en ligne droite. **Palier** garde la valeur jusqu'à la clé suivante.
- **Libre** donne des poignées orange à glisser. À plat, elles marquent un arrêt.

## Animations et skins de Fortnite

Glisse un FBX dans la fenêtre ou utilise **Ouvrir**, puis clique sur **Vers Fortnite** pour le mettre sur le squelette du joueur. Le transfert reconnaît les noms d'os Unreal et Mixamo. Garde le FBX d'origine à sa place : un projet qui n'est pas encore passé par **Vers Fortnite** le relit.

Avec Fortnite Porting :

1. Choisis **Export to Assets Folder**, puis exporte une tenue (Recrue, Peely, Miaousclé, Midas, Lynx ou Ravage) ou une animation (onglet Files).
2. Lance dans ce dossier `blender -b --factory-startup --python fortnite_porting.py`, avec le chemin de ton Blender. Le script refait **FN_Mannequin.fbx** avec la Recrue, met les autres skins dans **exports/fortnite/skins** et convertit les nouvelles animations dans **exports/fortnite**.

Pour un autre skin, ajoute une ligne à `SKINS` en haut du script : son nom et ses maillages. Relance ensuite Stride.

**Essayer sur plusieurs skins.** Dans l’onglet **Geste**, le bouton **Skin** fait défiler les tenues. Chacune garde ses propres proportions, avec la même règle que le jeu. Le FBX exporté reste le même quel que soit le skin affiché. **Tous les skins**, dans l’onglet **Persos**, écarte les mains et les jambes qui s'enfoncent, pour toutes les tenues à la fois. Pour une IA : `set_outfit`, puis `check_outfits` avant l'export. Les queues de Miaousclé et de Lynx ne sont pas affichées. Un pied peut glisser de quelques centimètres sur un skin aux hanches plus larges : l'outil le signale, sans le corriger.

Les animations additives sont ignorées. **Attente du jeu** utilise `exports/fortnite/NoWep_Stand_Idle_Loop.fbx`. Le skin et les animations appartiennent à Epic : garde-les sur ton PC, sans les redistribuer. Git les ignore. Sans FN_Mannequin.fbx, Stride dessine un corps simple.

## Dans UEFN

Importe le FBX, animation seule, sur **Fortnite_M_Avg_Player_Skeleton**. Stride passe par Blender pour l'écrire : garde **FortnitePlayer.rig** et **player_export.py** à côté de l'exécutable, et corrige **blender.path** si Blender change de dossier. Les os que le jeu lit pour les mains et les pieds (ik_hand, ik_foot) suivent toujours les vrais. L'import a été testé sur la séquence Sideglow, pas en session de jeu.

Sur un autre squelette, l'export est un FBX sans géométrie, à 30 images par seconde. Les échelles animées, les morph targets et les textures ne sont pas pris en charge.

En ligne de commande :

```powershell
./Stride.exe --player Sideglow.stride exports/Essai
```

## Piloter Stride avec une IA

Garde une seule fenêtre Stride ouverte. Le serveur **stride** (stride_mcp.py) est décrit dans mcp.json, à importer dans ton client MCP. Il travaille sur le projet affiché, sans port réseau : chaque action de l'IA s'annule avec Ctrl Z.

> Crée un salut de 60 images qui part de l'attente du jeu et y revient. Regarde le résultat avec view_motion, corrige-le, puis enregistre.

| Pour | Outils |
| --- | --- |
| Démarrer | new_scene, load_rig, save_project, export_fbx, retarget_fortnite, render_preview |
| Voir | view_pose, view_motion, inspect_rig, sample_motion, locate_character, seek |
| Vérifier | check_motion : liste les défauts en phrases, du pire au moins grave, avec le réglage conseillé (genou ou coude à l'envers, poignet cassé, membre qui saute ou passe derrière l'autre, corps qui se traversent, pieds qui glissent, déséquilibre), puis les mesures : coups qui ratent, à-coups, raccord de boucle |
| Animer avec des mots | act : « main droite à la tempe à l'image 15, puis révérence à l'image 60 ». 29 endroits pour les mains, les jambes, le regard, le buste, sans coordonnées ni angles |
| Prendre une pose forte | strike_pose : 20 poses prêtes, par leur nom. « Atterrissage de héros à l'image 12, puis poings sur les hanches à l'image 40 » |
| Donner un but | set_goals : ce que l'animation doit réussir (le poing touche la tête de Bot à l'image 40, les pieds restent au sol, il regarde Bot). Chaque modification répond ensuite « 2 sur 3 atteints », avec la distance et le sens qui manquent, et ce qui vient d'être cassé |
| Savoir ce qui a changé | Automatique : chaque modification répond ce qui a bougé, de combien, dans quel sens, les contacts gagnés ou perdus et les nouveaux défauts |
| Avis d'animateur | critique_motion : compare les gestes à ceux de vraies personnes filmées (tronc figé, pas d'élan, arrêt trop net, trajet tout droit, deux mains pareilles, statue). C'est un avis, pas une règle |
| Chercher un sport | find_motion : 2 129 mouvements de 411 sports, en anglais (judo throw, handstand…) |
| Jouer un sport | play_motion : pose le mouvement sur le personnage dans un calque ; partner donne le deuxième rôle à un autre personnage |
| Lire en phrases | describe_motion : la pose au début et à la fin, puis chaque événement avec ses images, sa distance et sa vitesse |
| Créer un mouvement avec une phrase | create_motion : Kimodo (NVIDIA) invente le mouvement sur ton PC, sans Internet, et le pose dans un calque. La phrase est en anglais : ton IA la traduit |
| Donner vie aux mains | hand_motion : « alive » fait vivre les doigts (ils se serrent dans l’effort, traînent derrière la paume, ne sont jamais jumeaux), ou une des 64 animations de mains : Wave, Point, Halt, Beckon, Catch… |
| Poser | set_keys, rotate_bone, idle_pose, hand_pose, copy_pose, delete_keys, edit_curve |
| Mains et pieds | solve_ik, solve_ik_track, lock_foot, unlock_foot, step_foot |
| Temps | set_duration, trim, undo, redo |
| Déplacements et combats | steer_motion : une liste d'allures et de directions, et une liste de coups avec leur image d'arrivée et la réponse de l'autre (touché, paré, esquivé) |
| Skins de Fortnite | set_outfit, check_outfits : ce qui cloche sur chaque tenue, et la correction pour toutes |
| Calques | set_layer, select_layer, delete_layer |
| Personnages | set_character, select_character, delete_character |

**auto_rig** donne un squelette à un personnage qui n'en a pas (FBX, GLB ou OBJ, debout, bras écartés ou à demi baissés), doigts compris. Il répond avec le nombre de doigts trouvés à chaque main : 5 et 5 quand le maillage est propre.

Chaque outil explique ses réglages à l'IA. Cinq conseils font gagner du temps :

- Commence par `act` : il place les coudes, les doigts, l'équilibre et la vitesse, puis répond par des phrases qui décrivent le résultat. Nommer seulement `right_hand` fait saluer un personnage pendant qu'il marche. Le calque **Acting** se corrige ensuite avec tous les autres outils.
- `set_keys` avec `space="body"` tourne n'importe quel os selon les axes du corps, sans connaître le squelette.
- `solve_ik` avec `pivot="ball"` ou `"heel"` pose le pied sur le sol, et `near="Bot/head"` vise un autre personnage.
- Pour déplacer le corps : `lock_foot` sur les deux pieds pour tout le clip, puis un `step_foot` par pas.
- `solve_ik_track` avec `every=1` garde une main sur ce qui bouge, ou un pied qui se déroule sans glisser.

## Crédits

Stride utilise les mouvements de **Booca All Sports** (booca.org, CC BY 4.0), de la CMU, de Handcraft et le modèle Kimodo de NVIDIA. La liste complète, les licences et la phrase à citer quand tu publies sont dans [CREDITS.md](CREDITS.md).

## Développement

C++17 et Python. Le dossier deps contient w64devkit 2.2, raylib 5.5, ufbx 0.17.1, nlohmann/json 3.12 et le SDK MCP 2.4.1. Ferme Stride avant de recompiler.

| Fichier | Rôle |
| --- | --- |
| rig, layers, motion, goals | Os, clés, calques, cinématique inverse, trajets des mains et des pieds |
| pose, retarget, export, check | Poses et mains, transfert, FBX, contrôle du mouvement |
| actors, skin, stage, view | Personnages, dessin, caméra |
| body, organic, ragdoll, balance, dynamics | Physique du corps, ragdoll et muscles (MuJoCo) |
| words | Endroits du corps en mots : jouer une scène, raconter un mouvement |
| coach | Buts vérifiés, bilan de chaque modification et avis d'animateur |
| fingers, hands.bin, research/build_hands.py | Mains vivantes et 64 animations de mains, tirées de Handcraft (© kevintngo, licence MIT, github.com/kevintngo/handcraft) |
| sports, sports.bin, research/build_sports.py | Mouvements de 411 sports. Crédit à citer si tu publies : « Motions: Booca All Sports, booca.org, CC BY 4.0 » ; captures : mocap.cs.cmu.edu, NSF EIA-0196217 |
| kimodo_motion.py, deps/kimodo | Mouvement à partir d'une phrase. deps/kimodo contient env (Python 3.11, PyTorch CUDA 12.8, transformers 5.1.0, peft, scipy, hydra-core), src (nv-tlabs/kimodo au commit e1c219c, avec motion_correction compilé par w64devkit) et models (nvidia/Kimodo-SOMA-RP-v1.2, Qwen/Qwen3-Embedding-0.6B dans qwen, ubaada/kimodo-qwen3-0.6b-adapter dans adapter) |
| credits, CREDITS.md | Auteurs et licences, aussi dans l'app : À propos, en bas à droite |
| matching, steer, gaits, motions.bin | Captures CMU, allures de marche et de course, déplacements en direct et combats à deux |
| ui, gizmos, panels, graph, main | Fenêtre et manipulation |
| bridge, stride_mcp.py | Annulation, fichiers, commandes de l'IA |

```powershell
./build.ps1
./Stride.exe --test | Out-Null
$LASTEXITCODE
./deps/env/Scripts/python.exe test_mcp.py
```

Le test MCP lance une copie isolée et invisible de l'éditeur. `--preview` refait Studio.png et Profil.png. **example.py** et **dance.py** montrent comment animer par script.

### Combat et contrôle du sol

Quand un autre acteur fournit le coup, chaque arrivée d'un poing ou d'un pied devient une impulsion, et un calque **Contacts** écarte ses membres du corps simulé. Un membre verrouillé est ignoré. Depuis le MCP, `bake_ragdoll` avec `attacker` liste les coups dans `blows` l'écart dans `contacts` et la réaction de celui qui frappe dans `attacker` (`attacker_reacts=false` laisse son animation intacte) ; `separate_bodies` fait le calque seul. `crossed_before_cm` et `crossed_after_cm` mesurent des volumes ajustés à la peau, pas la peau elle-même.

Le moteur calcule la physique à 1 440 Hz, commande les muscles à 360 Hz et enregistre 30 poses par seconde. La profondeur `peak_overlap_cm` concerne les volumes physiques. Pour contrôler le maillage et les vêtements, exécuter `Stride.exe --contacts projet.stride sol.csv`. Les chemins relatifs partent du dossier du logiciel. Le contrôle compte les sommets qui passent à plus de 0,001 cm sous le sol à chaque image. La simulation des vêtements reste propre à Stride.

### Observer et corriger sans captures intermédiaires

La touche **F8** affiche la flexion des coudes et des genoux. Redémarre Stride et le client MCP après une mise à jour. Le projet reste local.

- Appelle `observe_motion` avec `follow=true`, un os dans `focus` et éventuellement une cible dans `target`. Les éditions et déplacements du curseur renvoient les mesures et leurs variations. Pour une analyse des autres personnages, ajoute `diagnose=true`. La comparaison avec les cycles de marche et de course CMU est indicative.
- Appelle `live_motion` pendant la lecture. Repasse le dernier `seq` dans `after`. Stride conserve jusqu’à 240 poses affichées en mémoire. La collecte dure 30 secondes après chaque demande ou tant que F8 reste actif. Le client doit demander les résultats.
- Utilise `animate_gesture` pour atteindre une position en centimètres dans les axes du personnage. Choisis `reach`, `lift`, `jab` ou `strike`. Indique l’image d’arrivée avec `arrive`, ou laisse le moteur estimer la durée. Pour les frappes, pars d’une garde et utilise `hand_pose` pour le poing. La cible désigne le poignet. Passe `actor` et `revision` pour éviter de modifier une autre prise par erreur.
- Utilise `repair_footwork` sur des pas involontairement glissés au sol. Le mode par défaut simule la correction. `preview=false` ajoute un calque annulable si les mesures s’améliorent. Évite les glissades volontaires et le tapis roulant. Le seuil de contact concerne les points estimés du pied.
- Termine par `view_motion` aux images suggérées dans `review_frames` pour vérifier la silhouette, les mains et les vêtements. Sur une image unique, choisis `view_pose`. Désactive le suivi avec `follow=false`.

Les méthodes et les sources sont détaillées dans [les notes de recherche](research/README.md).

## Appuis et suivi de caméra par MCP

- `play_motion` conserve le mouvement source par défaut (`feet="original"`). Utilise `feet="plant"` sur une animation solo au sol. Le mode `feet="travel"` transforme un cycle sur place en déplacement rectiligne. Exemple avec quatre cycles de marche : `play_motion(motion="gh_wett", times=4, feet="travel")`. Ne pas utiliser pour du patinage, un tapis roulant volontaire, des accessoires ou des duos.
- `create_motion` active `plant` par défaut. Utilise `original` pour garder la gestuelle brute. Si la scène est modifiée ou le personnage sélectionné change pendant le calcul, la génération est abandonnée.
- Vérifie `support.applied`. Le moteur compare les contacts avant et après sur le calque, garde les clés initiales si les mesures ne progressent pas et indique la raison. `shoe_depth_candidate_cm` mesure la pénétration estimée des sommets principalement liés aux pieds et aux orteils avant la simulation du tissu. Le contrôle `--contacts` reste utile pour les autres sommets et les vêtements.
- `render_preview(follow=True, yaw_deg=-65)` suit le bassin sur une grille fixe de 50 cm. Pour contrôler un glissement, observe le mouvement du pied par rapport au quadrillage. La grille change uniquement le rendu de contrôle.

## Auto-collisions du personnage

Dans **Persos → Auto-collisions**, Stride analyse le personnage sélectionné sur la durée du clip. Une correction utile ajoute un calque **Self contact**. Masque-le dans **Calques** pour comparer ou annule avec Ctrl+Z. La base et la trajectoire du bassin restent intactes.

Stride teste des points des bras, des mains et des jambes contre les vrais triangles de la peau et des vêtements. Un corps sans maillage utilise des volumes arrondis. Ce qui se touche déjà au repos est ignoré.

La correction respecte le geste :

- Le coude s'écarte avant que la main quitte sa trajectoire.
- Une main posée une demi-seconde sur un pied, un genou, une hanche ou l'autre main reste en place. Deux mains sur un club de golf ne se séparent pas.
- Des jambes appuyées l'une sur l'autre restent dans leur pose.
- Le membre s'écarte un peu avant le contact et revient un peu après, sans à-coup.
- Une chaîne verrouillée ne bouge pas. Près du sol, la jambe pivote sans déplacer la cheville.

### Avec une IA

1. Appelle `resolve_self_collisions(start=0, end=60)` pour simuler sans modifier le projet.
2. Lis `before`, `after`, `parts`, `frame` et `peak_cm`. La profondeur est en cm d'affichage, au-delà du chevauchement de repos, de la tolérance (0,4 cm par défaut) et de 1 cm de souplesse pour les bras et les cuisses. Le compteur « frames » retient un excès supérieur à 0,1 cm et « resolved » indique que ce compteur est nul. Une valeur de zéro ne garantit pas la séparation de chaque triangle.
3. Répète avec `preview=False` et la même `revision`. Pour garder la main droite sur la poitrine, utilise `preserve=["hand_r"]` aux deux appels. Les autres choix sont `hand_l`, `foot_l` et `foot_r`.
4. Contrôle `committed` et `resolved` séparément. Une amélioration peut laisser des croisements. Regarde les images signalées avant export.

Le MCP applique cette passe par défaut à `motion_match`, `create_motion` et `play_motion` en solo. Utilise `self_collision=False` pour garder la gestuelle originale. Pour les duos, vérifie chaque personnage séparément puis utilise `separate_bodies` pour les contacts entre acteurs. Ce traitement travaille sur les images clés échantillonnées à 30 Hz. Il ne garantit pas les contacts entre deux échantillons, entre les doigts ou entre des plis de vêtements.

## Voir les collisions du maillage

Dans **Tissu**, **Collisions du maillage** corrige la surface affichée, après la simulation des vêtements. Active **Afficher les croisements** pour voir en rouge les triangles concernés, même quand la correction est coupée. Compare avec et sans correction sur la même image.

La passe suit cet ordre :

1. Le tissu froissé qui s'est retourné sur lui-même est lissé.
2. Là où un bras ou une cuisse appuie, la chair et les vêtements cèdent de moitié de chaque côté, jusqu'à 3 cm.
3. Chaque vêtement passe au-dessus de la couche du dessous.
4. La peau ou le tissu couvert au repos rentre sous son vêtement. Les bords et les ourlets restent des lignes propres.

Un croisement plus profond, un poignet très plié ou un membre enfoncé dans le corps peuvent rester visibles. La passe prend 5 à 40 ms par image selon le personnage : coupe-la si la lecture ralentit.

- MCP : `garment_settings(triangles=True, highlight=True)` règle la vue du personnage sélectionné. Coupe le surlignage avant un rendu propre.
- `scan_mesh_contacts(start=0, end=60)` enregistre une copie du projet puis compare les surfaces sans et avec correction sur cet intervalle, indépendamment de la vue. Le CSV donne les nombres de paires de triangles par image. Une paire persistante compte une fois à chaque image. Des triangles peuvent être cachés sous une autre couche.
- La correction géométrique est propre à Stride. Les clés d'animation corrigées avec Auto-collisions passent en FBX, les déformations locales des sommets ne sont pas incluses dans cet export.
