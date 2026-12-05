# 06 · État et feuille de route

> Ce document dit ce qui est **fait et vérifié**, ce qui est **en cours**, et ce
> qu'il reste à financer. Il ne promet rien qui ne soit pas déjà dans le code.

---

## 1. Où en est le prototype

### Fait et vérifié sur la montre

| Domaine | État | Preuve |
|---|---|---|
| Compagnon animé, nom, statut, mémoire | ✅ | captures, journal de démarrage |
| Six actions et surcouches | ✅ | captures, tests des quatre états |
| Bluetooth : découverte, mariage, combat, divorce | ✅ | journal des deux montres |
| Bébés : collection, grossesse, naissance, divorce | ✅ | 1 576 vérifications, captures |
| Caractères, points de vie et pouvoirs | ✅ | tests `personnalites et pouvoirs` |
| Pouvoirs entre deux montres | ✅ | carte miroir, `ACK`, trois bugs corrigés (v0.18) |
| Cache-cache | ✅ | distance par RSSI, bip, « TROUVE ! » (v0.19) |
| Persistance v5 et migrations v1 → v5 | ✅ | tests de relecture v2, v3 et v4 |
| Studio et atelier | ✅ | compilation et flash depuis le panneau |
| Tests du cœur sur cible | ✅ | `1576 verifications, 0 test(s) en echec` |

### Fait, mais à revalider sur une paire fraîche

| Sujet | Pourquoi |
|---|---|
| **Dialogue complet mariage / combat** | corrigé (pile, ordre, retournement de lien), mais la campagne à deux montres doit être rejouée avec les deux firmwares à jour |
| **Compte à rebours des deux côtés** | corrigé, flashé sur montre 1, compilé pour montre 2 ; à confirmer sur la paire |
| **Vol de bébé** | implémenté et testé au niveau du cœur ; scénario complet à rejouer |

### Non mesuré

| Sujet | Ce qu'il faut |
|---|---|
| **Autonomie** | instrumenter la consommation (écran allumé, BLE en advertising, animations) |
| **Portée Bluetooth** | mesurer en intérieur et en extérieur, avec et sans obstacles |
| **Tactile en conditions réelles** | usage au doigt, gant, écran humide |
| **Robustesse dans le temps** | plusieurs semaines d'utilisation, extinctions répétées |

---

## 2. Les chantiers, par ordre de priorité

### Phase 1 — Consolider le prototype (en cours)

1. **Rejouer la campagne à deux montres** : mariage, combat, bébé, vol, divorce,
   avec le journal des deux côtés. C'est la recette de sortie du prototype.
2. **Mesurer l'autonomie** : une pince de mesure ou un compteur entre la
   batterie et la carte, sur des scénarios types (veille, advertising,
   animation, session de jeu).
3. **Stabiliser les textes** : police étendue (accents), libellés définitifs.
4. **Figer les délais** : grossesse (1 h ?), acceptation (25 s), scan (15 s),
   pouvoirs (30 min ?), après mesure de l'usage réel.
5. **Jouer les pouvoirs** : cinq caractères, un seul usage — il faut une vraie
   session de jeu pour calibrer les dégâts et la fréquence.

**Critère de sortie** : deux montres, trois sessions, zéro redémarrage, journal
propre, autonomie chiffrée.

### Phase 2 — Sécuriser

1. **Appairage** (bonding NimBLE) à la première rencontre.
2. **Secret de couple** dérivé de l'appairage, qui authentifie les trames
   (version 2 du protocole, champ d'authentification dans les drapeaux libres).
3. **Anti-rejeu** renforcé (fenêtre temporelle en plus du `seq`).
4. **Mode « jouet »** explicite, sans appairage, pour les démonstrations.

**Critère de sortie** : une trame forgée par un tiers est rejetée ; un
appairage perdu peut être refait sans effacer la mémoire du couple.

### Phase 3 — Industrialiser

1. **Boîtier** : conception mécanique, matériaux, fixation, charge.
2. **Carte finale** : composants, batterie, connecteur, certification.
3. **Test de production** : un banc qui vérifie écran, tactile, BLE, mémoire,
   et grave l'identifiant.
4. **Firmware de production** : sans bancs d'essai, sans journaux verbeux,
   avec un mode démonstration.
5. **Documentation client** : premier démarrage, appairage, charge, entretien.

**Critère de sortie** : une paire sortie de boîte fonctionne sans ordinateur.

### Phase 4 — Étendre (après la campagne)

| Piste | Intérêt | Coût |
|---|---|---|
| **Packs de créatures** | contenu additionnel, personnalisation | faible |
| **Séries limitées de silhouettes** | collection, saisonnalité | faible |
| **Sons et vibrations** | présence, retour tactile | moyen |
| **Application compagnon** | sauvegarde, mise à jour, partage | moyen |
| **Troisième montre** | familles, groupes | élevé (protocole de groupe) |

---

## 3. Ce que le financement doit permettre

| Poste | Contenu | Dépendance |
|---|---|---|
| **Boîtier** | design, prototype, outillage | Phase 3 |
| **Électronique** | carte finale, batterie, charge | Phase 1 (autonomie) |
| **Certification** | radio, sécurité, marquage | Phase 3 |
| **Logiciel** | appairage, finitions, production | Phase 2 |
| **Campagne** | vidéo, photo, échantillons, logistique | Phase 1 |
| **Stock** | première série | après campagne |

Les montants ne sont pas inventés ici : ils dépendent du choix du boîtier, du
volume de la première série et du partenaire industriel. La fourchette doit être
établie **avant** la campagne, avec au moins un devis ferme par poste.

---

## 4. Les risques, et ce qui les réduit

| Risque | Impact | Réduction |
|---|---|---|
| **Autonomie trop faible** | produit inutilisable | mesurer avant le boîtier ; l'écran AMOLED et le BLE sont les deux postes à optimiser |
| **Bluetooth instable** | expérience cassée | reconnexion, réessais, idempotence, journal (déjà en place) |
| **Boîtier trop cher** | prix de vente | arbitrer matériaux et volume, prototyper tôt |
| **Sécurité** | confiance, conformité | appairage avant commercialisation |
| **Dépendance à un fournisseur** | rupture | la carte est standard, le firmware est autonome |
| **Adoption** | campagne | la démonstration à deux est le meilleur test ; mesurer les précommandes |

---

## 5. Les indicateurs à suivre

| Indicateur | Pourquoi | Où le lire |
|---|---|---|
| **Autonomie** (heures) | usage réel | mesure externe |
| **Taux de sessions sans redémarrage** | robustesse | journal de démarrage |
| **Temps de mariage / combat** | fluidité perçue | journal (horodatage) |
| **Taux de bébés volés** | équilibre du jeu | compteurs de l'état (`steal_count`) |
| **Nombre de bébés par couple** | intérêt pour la collection | `baby_count` |
| **Taux de divorce** | engagement | `divorce_count` |

Les compteurs existent déjà dans l'état (`marry_count`, `fight_count`,
`divorce_count`, `steal_count`, `born_count`) : ils peuvent remonter des
statistiques **sans aucune donnée personnelle**, si un mode télémétrie
optionnel est ajouté un jour.

---

## 6. Ce qui ne sera pas fait

- **Pas de cloud obligatoire.** Le jeu doit fonctionner sans Internet, même si
  une application optionnelle voit le jour.
- **Pas d'abonnement.** Le produit s'achète, il ne se loue pas.
- **Pas de monnaie virtuelle ni de mécanique de paiement dans le jeu.** La
  collection est un contenu, pas une économie.
- **Pas de collecte de données personnelles.** Les identifiants sont des
  nombres dérivés de la MAC, pas des comptes.

---

## 7. En résumé

Le prototype est **avancé** : le jeu complet existe, il est testé, il est
documenté, et ses défauts sont connus. Ce qui manque n'est pas une idée ni du
code : c'est du **boîtier**, de l'**autonomie mesurée**, de la **sécurité** et de
la **production**. C'est exactement le périmètre d'un financement.
