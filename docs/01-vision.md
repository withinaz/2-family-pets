# 01 · La vision

> **En une phrase** : deux montres, deux compagnons, une relation qui dure —
> un objet affectif à deux qui vit sans téléphone, sans cloud et sans compte.

---

## Le problème

Les objets connectés affectifs existent, mais ils sont presque toujours
**pensés pour un seul utilisateur** : un bracelet qui suit son sommeil, une
enceinte qui parle, un tamagotchi dans une poche. Dès qu'il s'agit de **deux
personnes**, il faut un téléphone, un compte, une application, un serveur — et
l'objet perd ce qui faisait sa valeur : être un objet à soi, qui ne dépend de
rien.

Le second problème est la **mémoire**. Un compagnon virtuel qui oublie tout à
l'extinction n'est pas un compagnon : c'est un jouet. La plupart des objets de
ce type repartent de zéro à chaque batterie vide.

## L'idée

**Deux montres identiques forment un produit.** Chacune porte un compagnon ;
les deux compagnons se rencontrent en Bluetooth, se marient, se battent, font
des bébés, divorcent. Rien ne sort des montres.

Trois convictions guident la conception :

1. **La relation est le contenu.** Pas de niveaux, pas de score : une mémoire de
   couple. Ce qui compte, c'est ce qui s'est passé entre les deux personnes.
2. **L'objet est le personnage.** La montre n'est pas un écran de contrôle : on
   la porte, on la regarde, on la touche. Le compagnon occupe tout l'écran.
3. **La contrainte est un argument.** Pas de serveur, pas de compte, pas
   d'abonnement : c'est plus simple, plus rassurant, et cela retire au produit
   son coût récurrent.

## Le produit

| Élément | Description |
|---|---|
| **Matériel** | deux montres à écran AMOLED 410 × 502, ESP32-S3, Bluetooth 5, batterie |
| **Logiciel** | un firmware dédié, sans application mobile obligatoire |
| **Expérience** | six actions : chercher, marier, battre, divorcer, bébés, vol de bébé |
| **Collection** | dix bébés par couple, dix silhouettes, dix teintes, **cinq caractères**, une grossesse d'une heure |
| **Personnalisation** | nom, animation, icône de lanceur, réglés depuis un studio local |
| **Mémoire** | tout survit à l'extinction, sauf ce que le divorce efface |

### Ce que voit l'utilisateur

1. Il déballe deux montres, les allume, choisit (ou garde) le nom de son
   compagnon.
2. Les deux montres se trouvent en Bluetooth — pas de routeur, pas de compte.
3. Elles se marient : chacune joue sa scène, l'autre accepte.
4. Elles se battent : le combat est simulé, les deux montres affichent le même
   verdict.
5. Elles font un bébé : une heure de grossesse, puis une naissance, une
   silhouette et une couleur uniques.
6. Elles divorcent : tout s'efface, des deux côtés. C'est la règle du jeu.

### Ce qui rend le produit désirable

- **C'est une paire.** On n'achète pas une montre, on achète un duo — un objet
  de couple, un cadeau à deux.
- **C'est vivant.** Le compagnon a une humeur, un historique, des enfants. Il
  se passe quelque chose entre deux sessions.
- **C'est personnel.** Chaque paire peut avoir ses créatures, son nom, son
  animation. Le studio rend la personnalisation accessible sans code.
- **C'est collectionnable.** Dix silhouettes, dix couleurs : la collection
  complète est un objectif en soi, et un sujet de conversation.
- **C'est souverain.** Aucune donnée ne part, aucun service ne peut fermer.

## Pour qui

| Public | Ce qu'il cherche | Ce que le produit apporte |
|---|---|---|
| **Couples** | un objet à deux, discret, affectif | une paire, une relation qui se construit |
| **Familles** | un rituel partagé, sans écran de téléphone | la collection de bébés, les couleurs, les naissances |
| **Amateurs de hardware** | un objet ouvert, réparable, personnalisable | firmware publié, studio local, composant réutilisable |
| **Cadeau** | une idée originale à deux | un coffret de deux montres, prêt à usage |

## Le modèle économique (hypothèses)

> Cette section décrit des **pistes**, pas des engagements. Aucun chiffre de
> marché n'est avancé ici : il n'a pas été mesuré.

- **Vente de la paire** : le produit de base est un duo de montres, avec deux
  compagnons pré-installés et un câble de charge.
- **Personnalisation** : des packs de créatures, d'animations et d'icônes ;
  le studio permet aussi au client de fournir ses propres visuels.
- **Collection** : des séries limitées de silhouettes ou de teintes, dans
  l'esprit d'une collection à compléter.
- **Pas d'abonnement** : c'est un choix de conception et un argument de vente.
  Le logiciel ne dépend d'aucun service.

## La campagne de financement

Le prototype est le meilleur argument : il **fonctionne**. La campagne doit
montrer :

1. **La démonstration** : deux montres, une demande en mariage, un bébé qui
   naît, un divorce qui efface tout.
2. **La preuve technique** : 1 576 vérifications, un protocole documenté, un
   studio, un historique de bugs corrigés — ce dépôt.
3. **La promesse** : un objet à deux, sans cloud, personnalisable, dont on
   connaît déjà l'expérience.

### Ce que le financement doit couvrir

| Poste | Contenu |
|---|---|
| **Boîtier** | conception mécanique, prototypage, outillage |
| **Électronique** | carte finale, batterie, charge, certification |
| **Industrialisation** | test de production, gravure, assemblage |
| **Logiciel** | appairage sécurisé, finitions, outils de production |
| **Campagne** | vidéo, photographie, logistique, échantillons |

Les montants, les quantités et le calendrier restent à établir avec les
partenaires industriels ; ils ne sont pas inventés ici.

## Les risques, et comment ils sont traités

| Risque | Réalité | Réponse |
|---|---|---|
| **Autonomie insuffisante** | non mesurée à ce jour | instrumenter la consommation avant de figer le boîtier ; c'est le premier chantier |
| **Bluetooth peu fiable** | corrigé sur le prototype (voir bugs 3 à 5) | reconnexion, réessais, séquence rejouée, journalisation |
| **Sécurité** | pas d'appairage cryptographique aujourd'hui | lien de couple chiffré avant commercialisation |
| **Coût du boîtier** | inconnu | chiffrer avec un industriel, arbitrer matériaux et volume |
| **Adoption** | hypothèse | la démonstration à deux est le meilleur test ; mesurer lors de la campagne |

## Ce que ce dépôt démontre

- Le **produit existe** : firmware complet, six actions, collection, studio.
- Les **décisions sont assumées** : déterminisme, persistance versionnée,
  dessin plutôt qu'images, absence de cloud.
- Les **difficultés sont documentées** : chaque bug majeur a un symptôme, une
  mesure, une cause et un correctif.
- La **suite est claire** : boîtier, autonomie, sécurité, industrialisation.

C'est la base sur laquelle un investisseur ou un partenaire peut travailler.
