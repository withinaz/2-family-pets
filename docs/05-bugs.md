# 05 · Les bugs

> Un prototype se juge autant à ce qui a cassé qu'à ce qui marche. Chaque bug
> ci-dessous a un **symptôme**, une **mesure**, une **cause**, un **correctif**
> et une **preuve**. Les numéros sont propres à ce document ; le README en
> résume neuf dans un tableau.

---

## 1. L'écran strié — 216 erreurs SPI en 48 s

**Version** : v0.1 → v0.2 · **Gravité** : bloquant

**Symptôme.** L'écran affiche des bandes horizontales, l'image se déchire, et
le journal crache des erreurs en continu.

**Mesure.** `spi_device_queue_trans()` renvoie `ESP_ERR_NO_MEM` (0x101) ;
jusqu'à **216 erreurs en 48 s**. La dalle abandonne des bandes entières.

**Cause.** Le pilote Waveshare allouait un tampon de rebond de la taille d'un
écran complet (410 × 502 × 2 = 32 Ko) **par transaction**. Avec le Bluetooth
activé, la RAM interne n'en avait plus assez. Le décodeur GIF de LVGL ajoutait
sa propre charge et faisait déborder la file QSPI même après les premiers
réglages.

**Correctif.** Trois changements, tous nécessaires :

1. transferts découpés en **8 Ko** (`.max_transfer_sz = 8 * 1024`) ;
2. tampons LVGL à **50 lignes** au lieu de 100 (82 Ko au lieu de 164 Ko) ;
3. le GIF est converti en **images RGB565** à la compilation : un blit au lieu
   d'un décodage.

**Preuve.** Après correction : **0 erreur SPI sur 42 s** avec l'animation à
60 ms, et `TAMA/BLE: advertising` sans échec d'allocation.

**Leçon.** Un écran et une pile Bluetooth se disputent la même RAM interne. Le
budget doit être calculé **avant** d'ajouter une fonctionnalité, pas après.

---

## 2. La moitié des icônes ne répondaient pas

**Version** : v0.4 · **Gravité** : majeur (l'application semblait cassée)

**Symptôme.** On touche « Marier », rien ne se passe. On touche le texte,
ça marche. On touche un autre endroit du dessin, ça marche une fois sur deux.

**Cause.** Le pictogramme était composé de plusieurs objets LVGL (anneaux,
traits, arcs) posés **au-dessus** du bouton. Ces objets étaient cliquables : le
doigt touchait l'anneau, pas le bouton. Et l'événement était lu sur l'objet
d'origine, pas sur la cible courante, ce qui perdait les appuis remontés.

**Correctif.**

- Chaque icône devient une **tuile de 78 × 66** qui contient le dessin **et** sa
  légende : une seule cible.
- Tous les enfants décoratifs perdent le droit au clic et ajoutent
  `LV_OBJ_FLAG_EVENT_BUBBLE` (`make_passive`).
- L'événement est lu sur `lv_event_get_current_target()`.

**Preuve.** Un journal d'appui a été ajouté (`appui icone N`) et un banc
`XZ_TAMATAP` parcourt les six icônes : chacune ouvre bien sa page.

**Leçon.** En LVGL, un dessin est un objet. S'il est au-dessus d'un bouton, il
le remplace. La règle « tout ce qui est décoratif n'est pas cliquable » est
maintenant systématique.

---

## 3. La barre d'état orange

**Version** : v0.3 · **Gravité** : esthétique, mais très visible

**Symptôme.** Une bande orange de 50 px en haut de l'écran, avec l'heure et la
batterie du système, qui mangeait le haut du compagnon.

**Cause.** Le lanceur Brookesia affiche sa barre d'état par défaut. L'application
avait beau être construite avec `use_status_bar = false`, le **lanceur** gardait
la sienne.

**Correctif.** Le stylesheet Brookesia du projet hôte passe la barre en
`ESP_BROOKESIA_STATUS_BAR_VISUAL_MODE_HIDE`. C'est un réglage du projet, pas du
composant.

**Preuve.** Capture du lanceur : un seul écran, une seule icône, aucun bandeau.

**Leçon.** Les composants héritent de l'interface de leur hôte. Un composant
« plein écran » doit documenter ce que l'hôte doit masquer.

---

## 4. La montre redémarrait pendant un mariage ou un combat

**Version** : v0.12 → v0.13 · **Gravité** : bloquant

**Symptôme.** On envoie une demande ; la montre qui la reçoit redémarre. Parfois
la demande arrive avec ~10 s de retard, parfois la montre qui a demandé devient
muette.

**Cause.** Deux problèmes cumulés :

1. la tâche **NimBLE host** n'avait que **4 Ko** de pile ; le décodage d'une
   trame de 72 octets, avec les appels GATT, la faisait déborder ;
2. le **décodage était fait dans le callback** GATT, c'est-à-dire dans la tâche
   NimBLE, au pire endroit.

**Correctif.**

- Pile NimBLE portée à **8 Ko** (`CONFIG_BT_NIMBLE_HOST_TASK_STACK_SIZE=8192`).
- Le callback ne fait plus que **copier la trame dans une file** ; le décodage
  et le traitement se font sur la tâche de travail (`tama_ble_poll()`), à
  10 Ko.

**Preuve.** Après correction, une réception de mariage ne redémarre plus la
montre. Le journal de démarrage suivant indique la cause du redémarrage
précédent (`panic`, `watchdog`, `tension trop basse`), ce qui rend le diagnostic
immédiat.

**Leçon.** Un callback Bluetooth n'est pas un endroit où travailler : c'est un
endroit où **copier et sortir**.

> **Reste à revalider** : le dialogue complet entre deux montres (demande,
> acceptation, réponse) sur une paire fraîchement flashée. C'est la campagne en
> cours de la feuille de route.

---

## 5. La liste des partenaires se reconstruisait sous le doigt

**Version** : v0.13 · **Gravité** : majeur

**Symptôme.** On veut choisir un partenaire ; la ligne disparaît au moment où
on la touche. Parfois la montre redémarre.

**Mesure.** Le journal montre la liste reconstruite **2 à 3 fois par seconde**
pendant un scan.

**Cause.** La liste était reconstruite à chaque événement de scan, sans se
demander si un doigt était posé. Détruire un objet LVGL pendant qu'il traite un
appui provoque un accès invalide.

**Correctif.**

- La liste n'est reconstruite **que lorsqu'un pair change** (nouveau, disparu,
  renommé).
- Elle n'est **jamais** reconstruite pendant qu'un doigt est posé (drapeau
  d'appui).
- La recherche s'arrête à l'échéance, quelle que soit la page.

**Preuve.** Journal : une ligne par pair toutes les 10 s, plus de reconstruction
en rafale ; les choix passent.

**Leçon.** Une interface qui se reconstruit est une interface qui se bat avec
le doigt. Il faut un **état stable** pendant l'interaction.

---

## 6. La recherche Bluetooth ne s'arrêtait jamais

**Version** : v0.12 → v0.13 · **Gravité** : majeur (batterie, radio)

**Symptôme.** Le scan continuait indéfiniment ; la radio restait occupée, et les
envois suivants échouaient.

**Cause.** Le scan était arrêté par un timer **conditionné à la page
Partenaires visible**. Si l'utilisateur changeait de page, le timer ne s'exécutait
plus et le scan continuait.

**Correctif.** L'arrêt du scan est déclenché par l'échéance elle-même (15 s),
sans dépendre de la page. La page ne fait qu'afficher l'état.

**Preuve.** Journal : `scan stop` à 15 s, même en quittant la page.

**Leçon.** Un timer d'arrêt ne doit jamais dépendre de ce qui est affiché.

---

## 7. La réponse au mariage se perdait

**Version** : v0.12 · **Gravité** : bloquant pour le jeu à deux

**Symptôme.** La demande part, l'autre montre accepte… et le demandeur reste sur
« en attente » puis affiche « pas de réponse ».

**Cause.** La montre qui a ouvert la connexion est **client**. L'autre ne peut
pas envoyer de notification : elle n'a pas d'abonnement sur ce lien. La réponse
partait donc dans un sens qui n'existe pas.

**Correctif.** **Retournement de lien** : après l'écriture (et l'accusé ATT), le
demandeur **ferme** le lien ; celui qui répond ouvre une **connexion neuve** et
**écrit** sa réponse dans RX. L'écriture est retentée trois fois, avec une pause
croissante, sur un lien neuf à chaque fois.

**Preuve.** Mariage accepté connu des deux côtés, y compris quand la notification
échoue ; le journal montre la connexion entrante et l'écriture.

**Leçon.** En BLE, « répondre » n'est pas symétrique de « demander ». Le sens
qui marche toujours est **client → serveur**.

---

## 8. Une demande restait bloquée 54 secondes

**Version** : v0.12 · **Gravité** : majeur (l'application semblait figée)

**Symptôme.** Après un envoi, l'écran restait sur « en attente » bien au-delà
des 25 s prévues.

**Mesure.** **54 s** entre l'envoi et l'affichage du refus.

**Cause.** `wait_reply()` attendait sur un sémaphore sans **pomper** la file de
messages : la réponse arrivait dans la file, mais personne ne la lisait avant
l'expiration.

**Correctif.** L'attente est découpée en tranches courtes, et chaque tranche
pompe la file de messages. La réponse est traitée dès qu'elle arrive.

**Preuve.** Délai ramené à l'échéance prévue (25 s), et le renvoi à 9 s est
respecté.

**Leçon.** Attendre un événement, ce n'est pas attendre un sémaphore : il faut
faire avancer ce qui produit l'événement.

---

## 9. « Fermer » manquait du côté de celui qui demande

**Version** : v0.12 · **Gravité** : majeur (écran sans issue)

**Symptôme.** Après un envoi, si l'autre montre ne répondait pas, la carte
restait affichée **sans bouton**. Impossible de revenir à l'accueil.

**Cause.** La carte était construite avec deux boutons pour une demande reçue,
et aucun pour une demande envoyée.

**Correctif.** Une seule règle : **« Fermer » est toujours présent**, quel que
soit l'état (demande envoyée, acceptée, refusée, sans réponse). Les boutons
d'acceptation ne s'ajoutent que pour une demande **reçue**.

**Preuve.** Les quatre états ont été capturés : chacun a un bouton.

**Leçon.** Une surcouche doit toujours avoir une sortie, même si le réseau ne
répond pas.

---

## 10. Le compte à rebours n'apparaissait que sur une montre

**Version** : v0.15 · **Gravité** : majeur (le bug le plus retors)

**Symptôme.** « Faire un bebe » depuis montre 1 : montre 1 affiche le compte à
rebours, montre 2 non — alors que la grossesse est bien en mémoire des deux
côtés.

**Mesure.** Le journal de montre 1 disait `grossesse : Miette (garde
191F4E80)`, donc montre 1 était la montre qui **recevait** la demande et elle
avait bien l'état. C'est l'**affichage** qui ne suivait pas.

**Cause.** Deux défauts distincts :

1. la montre qui reçoit écrivait l'état, puis répondait à l'autre, **et
   seulement ensuite** prévenait son écran. Or `send_msg` peut reprendre jusqu'à
   trois fois : l'écran restait figé pendant ce temps ;
2. si l'utilisateur était sur la page « Bebes », la carte de grossesse n'avait
   **jamais été construite** : le compte à rebours n'avait aucun objet à mettre
   à jour.

**Correctif.**

- Ordre inversé : **état → écran → réponse**.
- La page se **répare toute seule** : si la carte manque, elle est reconstruite
  dans la seconde (auto-guérison à 1 Hz).
- Le compte à rebours est **journalisé une fois par minute**
  (`compte a rebours : Bebe dans 42 min`).
- La demande de bébé devient **idempotente** : le nonce de réponse est tiré de
  la demande (`nonce_req ^ identifiant`), donc une demande renvoyée redonne le
  **même** bébé ; la montre qui le garde déjà **confirme** au lieu de refuser
  « déjà enceinte ». Le demandeur réessaie une fois à 9 s.

**Preuve.** Les deux montres affichent le décompte ; le journal le prouve sur
chacune. Les refus sont journalisés avec leur raison (« pas marié », « déjà
enceinte », « maison pleine »).

**Leçon.** Le bug n'était pas dans le calcul, mais dans **l'ordre des effets**
et dans **la reconstruction de l'interface**. Un état juste ne suffit pas : il
faut que l'écran qui le montre existe.

---

## 11. Un ACK perdu laissait une montre enceinte et l'autre pas

**Version** : v0.14 → v0.15 · **Gravité** : majeur (état asymétrique)

**Symptôme.** Après un « Faire un bebe », une montre garde la grossesse, l'autre
non. Impossible de rejouer : la seconde demande est refusée « déjà enceinte ».

**Cause.** La montre qui répondait tirait un **nonce aléatoire**
(`esp_random()`) pour l'ACK. Si l'ACK se perdait et que la demande était renvoyée,
elle produisait un **bébé différent** — donc un refus, puisque la montre était
déjà enceinte d'un autre bébé.

**Correctif.** Nonce **déterministe** : `ack.nonce = m->nonce ^ device_id`. Une
demande renvoyée redonne exactement le même bébé ; la montre le reconnaît et
**confirme**. Le demandeur réessaie une fois à 9 s, puis abandonne proprement.

**Preuve.** Test du cœur : deux appels avec la même demande donnent le même
identifiant de bébé. Sur la montre : rejeu d'une demande → « confirmé ».

**Leçon.** Une réponse doit être **recalculable** à partir de la demande. Un
aléa dans un acquittement casse l'idempotence.

---

## 12. Le bouton retour de la page « Bebes » ne répondait pas

**Version** : v0.15 · **Gravité** : majeur (navigation impossible)

**Symptôme.** Le chevron en haut à gauche ne réagit pas. Il faut passer par le
geste système pour sortir.

**Cause.** Le bouton était un rond de **44 px posé à 8, 8**, donc collé au bord
de la dalle. Les premiers pixels du bord ne répondent pas toujours au doigt, et
44 px est juste à la limite du confortable.

**Correctif.** Une cible de **62 × 62** à 14, 8, avec le rond de 44 px dessiné à
+9, +9 : le rond commence à **22 px du bord**. Même correction sur la page
« Réseau ».

**Preuve.** Capture et test tactile : le bouton répond, y compris au pouce.

**Leçon.** La cible tactile n'est pas le dessin. Elle doit être plus grande, et
jamais collée au bord.

---

## 13. Coutures en rayons, goutte bancale, joues invisibles

**Version** : v0.16 · **Gravité** : visuel (mais c'est le produit)

**Symptôme.** À l'échelle 1:1, les silhouettes montraient :

- un **liseré clair en rayons** sur les formes remplies (elles sont composées de
  triangles) ;
- une **goutte** qui ressemblait à un drapeau, avec un seul flanc ;
- des **joues invisibles** sur les bébés roses ou magenta.

**Cause.**

1. les triangles adjacents partageaient une arête, et le lissage laissait un
   pixel à 75 % de couleur : une couture visible ;
2. la goutte n'échantillonnait que la moitié de la courbe (`sin(t)` positif) ;
3. les joues étaient roses, sur un bébé rose.

**Correctif.**

1. chaque triangle est **gonflé de 2,5 px** autour de son centre de gravité :
   les voisins se recouvrent ;
2. la goutte parcourt un **tour complet** (`x = sin(t) · |sin(t/2)|^1,6`) ;
3. les joues passent en **blanc translucide** (40 %) : la teinte du bébé passe
   au travers.

**Preuve.** Captures à l'échelle 1:1 avant/après : plus de couture, goutte
symétrique, joues visibles sur les dix teintes.

**Leçon.** Un rendu se juge à l'échelle réelle, pas dans une vignette. Les trois
défauts étaient invisibles à 136 px.

---

## 14. Le test de migration v3 était faux (et il a révélé un vrai bug)

**Version** : v0.14 · **Gravité** : tests (donc confiance)

**Symptôme.** Deux tests échouent après le passage en v3 :

- `tama_codec_unpack` relisait une longueur **périmée** (`n`) au lieu de la
  nouvelle ;
- le test « rétrogradation v1 » fabriquait un faux blob v1 en tronquant un blob
  v3 — invalide, puisque la v3 insère `baby_count` **au milieu** de la charge.

**Cause.** Un reliquat de variable dans le codec, et un test qui testait une
chose qui n'existe pas (on ne rétrograde pas un blob : on relit un ancien).

**Correctif.**

- Capturer `n2` après la relecture et vérifier `n2 > n`.
- Remplacer le faux test par `test_v2_migration`, avec un **vrai écrivain v2**
  à la main (les champs v2, dans l'ordre v2).

**Preuve.** `relecture d'une sauvegarde v2` et `relecture d'une sauvegarde v3`
passent, ainsi que la relecture d'une sauvegarde v2.

**Leçon.** Un test qui échoue peut avoir raison contre le code **et** contre
lui-même. Il faut se demander si le test décrit un cas réel.

---

## 15. Le garde-fou de fraîcheur ne marchait pas sous PowerShell

**Version** : v0.7 · **Gravité** : moyen (flash d'un mauvais binaire)

**Symptôme.** Le panneau proposait de flasher un binaire compilé avant la
dernière modification du code.

**Cause.** Le script utilise `Get-FileHash`, absent du PowerShell lancé par le
plugin (version restreinte). L'empreinte revenait vide, la comparaison était
toujours « à jour ».

**Correctif.** Empreintes calculées en **.NET** (`SHA256.Create()`), disponibles
partout. `dist/<montre>/build.json` porte les empreintes du GIF, de l'icône, du
nom et du binaire ; le flash refuse un binaire plus vieux que le code, et le
panneau grise « Flasher » en nommant la raison.

**Preuve.** Un binaire volontairement dépassé est refusé avec un message clair.

**Leçon.** Un garde-fou silencieux est pire que pas de garde-fou : il donne
confiance à tort.

---

## 16. Les petits bugs qui comptent quand même

| Bug | Cause | Correctif |
|---|---|---|
| « Divorcer » exigeait d'être marié | condition héritée du mariage | le divorce n'a **aucun** pré-requis, il efface la mémoire des deux côtés |
| « Marie avec … » gardait un nom figé | le nom était copié au mariage | la mémoire garde l'**identifiant**, le libellé suit le nom **annoncé** |
| Le nom du compagnon n'apparaissait pas dans la découverte | l'advertising annonçait `TP-XXXX` | on annonce le **nom du compagnon** (11 octets, UTF-8 respecté) |
| La grossesse durait un temps absurde après un retour d'horloge | échéance absolue dans le passé | si `now + 120 < started_at`, la grossesse **se réancre** |
| Le divorce laissait les bébés | oubli de la collection | le divorce efface **bébés et grossesse** |
| Un `-O2` sur `main` gelait le système | optimisation du moteur audio | rester en `-Og` ; la marge se gagne autrement |
| Le WiFi réessayait en boucle et volait la radio | boucle de reconnexion | une seule tentative, le BLE ne dépend pas du WiFi |

---

## 17. Les pièges des pouvoirs (v0.17)

La v0.17 n'a pas provoqué de plantage, mais elle a demandé **trois décisions**
qui ressemblent à des bugs quand on les découvre. Elles sont écrites ici parce
qu'elles sont faciles à casser en refactorant.

**Une aura qui bloque ne doit pas consumer l'attaquante.** Si la piranha partait
quand même, le joueur perdrait son unique pouvoir pour rien. `tama_power_fire()`
rend `-1` **sans écrire `used`** : la piranha pourra repartir après les trente
minutes de protection. C'est une ligne de code, et c'est toute la différence
entre « protégé » et « puni ».

**Le terroriste meurt même protégé.** L'aura annule les dégâts, pas l'explosion :
il disparaît, son pouvoir est consommé, et la carte de résultat dit « Une aura a
tout absorbe ». C'est une règle de jeu assumée — mais elle doit être testée,
sinon un refactor « symétrique » la ferait disparaître.

**Un rattrapage doit être borné.** La piranha continue montre éteinte et
rattrape tous les coups dus au rallumage. La boucle est plafonnée à **64 coups**,
et un effet dont l'échéance est à plus de deux durées dans le futur (horloge
revenue en arrière) est **effacé** au lieu de durer des heures. Sans ce garde,
une horloge qui saute peut vider la collection d'un coup.

> **Et un piège de protocole** : un `POWER` reçu deux fois ne doit pas frapper
> deux fois. La montre compare `power_seq` et `power_last` avant d'appliquer, et
> se contente d'acquitter. C'est le même principe que l'idempotence du bébé
> (bug n° 11), appliqué à un effet dans le temps.

---

## 18. Le pouvoir qui s'appliquait au mauvais bébé (v0.18)

Trois bugs pour le prix d'un, trouvés en mettant **deux** montres en face pour
la première fois. Sur une seule montre, tout semblait marcher.

**Symptôme 1 — l'autre montre acquitte, mais rien ne s'affiche.** On lance une
piranha ; le journal de l'émetteur dit `pouvoir : l'autre montre a suivi`, et
chez l'autre, rien : pas de carte, pas de dégâts.

**Cause.** Le récepteur appelait `tama_power_fire()` avec l'identifiant du bébé
de l'**émetteur**. Ce bébé n'existe pas dans sa collection : la fonction rendait
`0`, et le code acquittait quand même. Un acquittement ne prouvait donc rien.

**Symptôme 2 — une aura devient un terroriste.** L'émetteur lance une aura ;
l'autre montre joue une **explosion** orange et parle de terroriste.

**Cause.** Les identifiants de bébés sont des nombres de 32 bits ; deux bébés
différents, nés sur deux montres, peuvent porter **le même numéro**. Le
récepteur cherchait « son » bébé par identifiant, le trouvait, et appliquait le
caractère de *son* bébé — ici un terroriste — au lieu de celui annoncé.

**Symptôme 3 — le message part sans caractère.** Le terroriste explose, meurt,
et la carte de l'autre montre ne sait plus quel pouvoir représenter.

**Cause.** `fire_power()` lisait le nom et le caractère **après**
`tama_power_fire()`. Or le terroriste se retire de la collection en explosant :
la lecture suivante trouvait un emplacement vide, donc `perso = 0`.

**Correctif.** Trois champs, dans cet ordre :

1. le **génome** du bébé part dans la trame (`genome[8]`), avec le caractère
   **figé avant le tir** ;
2. à la réception, on compare le génome : même bébé → on rejoue ; bébé inconnu
   ou épuisé → **carte miroir**, même animation, nom du compagnon, **aucun état
   touché**, aucune sauvegarde, mais un `ACK` quand même ;
3. l'acquittement exige de **refermer le lien** après l'envoi, comme pour le
   mariage ; sinon l'autre montre ne peut pas ouvrir le sien. Délais de 6 s puis
   12 s, et **balayage de 4 s** si le pair a quitté le cache.

**Preuve, sur les deux montres** :

```
pouvoir recu de 191F4E80 : piranha, 1 mort(s), applique
pouvoir de l'autre montre : aura chez Maki (nonce 1764870000, bebe 3F2A9C11 pas a nous), affiche sans y toucher
```

La première ligne est le bébé partagé (rejoué) ; les deux suivantes sont des
cartes miroir : l'état des deux collections reste intact.

> **La leçon** : un acquittement doit dire *ce qui a été fait*, pas seulement
> *que le message est arrivé*. Et un identifiant n'est pas une identité — le
> génome, lui, en est une.

---

## 19. Le bip qui sifflait (v0.19)

Le cache-cache a un retour sonore : plus on approche, plus le bip est rapide.
Trois bugs de son, tous trouvés à l'oreille.

**Symptôme 1 — un tic qui traverse la pièce.** La première version émettait une
**onde carrée à 3 kHz** : stridente, agressive, audible à travers une pièce.

**Cause.** Une onde carrée contient toutes les harmoniques ; à 3 kHz, elles
montent très haut. **Correctif** : une **sinusoïde à 1,4 kHz**, 6 ms, avec un
fondu de 2 ms de chaque côté.

**Symptôme 2 — un sifflement continu après le premier bip.** Le tic partait
bien, puis le son ne s'arrêtait plus.

**Cause.** Entre deux bips, le flux I2S n'était plus alimenté. La DMA, à court
de données, **rejoue le dernier tampon** — le tic — en boucle. **Correctif** :
écrire du **silence** entre les bips, jusqu'à la période suivante. Le flux ne se
vide jamais.

**Symptôme 3 — un sifflement en quittant la page.** Le bip s'arrêtait, on
revenait à l'accueil, et un sifflement strident restait une seconde.

**Cause.** Le codec était **coupé en plein flux**. **Correctif** : écrire deux
tampons de silence, **mettre en mute**, puis fermer.

> **Et un garde-fou de jeu** : le RSSI saute de 10 dBm sans qu'on bouge. La
> distance est lissée (72 % / 28 %) et la victoire exige **1 m tenu 1,2 s** sur
> la valeur lissée : on ne gagne pas en agitant la montre.

**Preuve** : une ligne par seconde dans le journal, de quoi calibrer à la main :

```
cache-cache : 9AAC9B5A -63 dBm, ~3.4 m, barre 62, bip 800 ms
```

---

## Ce que ces bugs disent du projet

1. **Les bugs d'ordre** sont les plus coûteux : ordre des tâches, ordre des
   écritures, ordre des couches. Presque tous les bugs « incompréhensibles » de
   ce projet étaient un ordre implicite.
2. **Le journal est l'outil principal.** Chaque correction a été précédée d'une
   ligne de journal qui prouvait l'hypothèse. Les logs ne sont pas un luxe de
   développement : c'est ce qui rend un objet autonome diagnosticable.
3. **Les tests ont trouvé des bugs que la montre ne montrait pas** (migration,
   idempotence). Et la montre a trouvé des bugs que les tests ne pouvaient pas
   voir (pile, tactile, ordre des effets).
4. **Un état juste ne suffit pas** : il faut que l'écran qui le montre existe,
   au bon moment. C'est le bug n° 10, le plus instructif du projet.
