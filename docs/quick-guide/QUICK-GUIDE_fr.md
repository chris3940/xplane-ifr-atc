# IFR AI ATC 0.9 — guide rapide

Pour la simulation uniquement. Un contrôleur aérien à la voix pour les vols IFR en Europe, dans X-Plane 12 : vous parlez à la radio, il répond, suit votre vol et vous passe d'un contrôleur à l'autre, de la clairance au parking.

## 1. Ce qu'il faut

| | |
|---|---|
| X-Plane 12 | essayé en vol sous Linux ; les versions Windows et Mac sont nouvelles et cherchent des testeurs |
| Clé API Mistral | à créer sur console.mistral.ai. Elle sert à vous comprendre et à parler. Mistral facture l'usage sur votre compte, selon ses propres conditions |
| Compte SimBrief | gratuit. L'ATC travaille à partir de votre plan de vol SimBrief |
| Micro et internet | pendant tout le vol |
| Données de navigation | un abonnement à jour (Navigraph) dans `Custom Data` est fortement recommandé. Sans lui, le plugin utilise les données fournies avec X-Plane, qui vieillissent ; ce cas a été très peu essayé |

Vos enregistrements de voix sont envoyés à Mistral pour être transcrits. Sans internet, il n'y a pas d'ATC.

## 2. Installation

1. Quittez X-Plane. Décompressez l'archive et copiez le dossier `xplane_ifr_atc` dans `X-Plane 12/Resources/plugins/`. Pour une mise à jour, mettez d'abord de côté son fichier `data/settings.json`, copiez le nouveau dossier par-dessus l'ancien, puis remettez ce fichier : il contient vos réglages. Votre clé Mistral est rangée ailleurs et reste en place.
2. Lancez X-Plane et ouvrez **Plugins > IFR AI ATC > IFR AI ATC window**.
3. Onglet **Réglages** : copiez votre clé Mistral, puis cliquez sur *Coller la clé*. L'étiquette devient « Clé enregistrée ». La clé n'est jamais affichée.
4. Dans les réglages clavier ou joystick de X-Plane, cherchez « ptt » et affectez **IFR AI ATC: Push-to-Talk**.
5. Toujours dans **Réglages** : tapez votre immatriculation, choisissez COM1 ou COM2, puis cliquez sur *Micro (3 s)*, parlez, et écoutez ce qui a été enregistré.
6. Pour n'entendre qu'un seul contrôleur, activez *Couper l'ATC de X-Plane*.

## 3. Avant chaque vol

1. Préparez le vol sur SimBrief, avec l'immatriculation saisie dans les réglages.
2. Dans l'onglet **Plan**, tapez votre identifiant pilote SimBrief (un nombre, dans les réglages de votre compte SimBrief), puis cliquez sur *Importer*. L'identifiant est retenu.
3. Chargez la même route dans le FMS de l'avion. Le plugin ne le fait pas à votre place.
4. Laissez la SID et la STAR pour plus tard : **c'est l'ATC qui les choisit**, d'après le vent et les données de navigation. Elles peuvent différer de celles de SimBrief. Entrez-les dans le FMS une fois données par l'ATC.

Avec l'avion OpenTBM, un plan déjà importé là-bas est repris ou proposé : pas de second import.

## 4. Un vol, appel par appel

Maintenez la touche pour parler, parlez en anglais, relâchez. L'ATC répond après quelques secondes. Voici des exemples ; l'onglet **Vol** indique quoi dire au bon moment.

| quand | vous dites |
|---|---|
| Au parking, sur le Sol | « Annecy Ground, November One One One Romeo Charlie, **request IFR clearance to Nice** » |
| Clairance reçue | collationnez la SID, la montée initiale, le transpondeur et le QNH |
| Moteur en route | « November Romeo Charlie, **ready to taxi** » |
| Au point d'attente | « November Romeo Charlie, holding point Delta, runway 22, **ready for departure** » |
| À chaque nouveau contrôleur | « Chambery Approach, November One One One Romeo Charlie, **passing 5000 feet, climbing to 6500 feet** » |
| Prêt à descendre | « November Romeo Charlie, **request descent** » |
| Avec la Tour, en finale | « Nice Tower, November One One One Romeo Charlie, **established runway 04 Left** » |
| Après l'atterrissage | « November Romeo Charlie, **runway 04 Left vacated** », puis « **at the stand** » pour clore le vol |

![Au sol : la dernière instruction et ce qu'il faut collationner](images/ground-fr.png)
![Changement de contrôleur](images/transfer-fr.png)

**Trois habitudes qui font que tout marche :**

- **Collationnez les chiffres** : piste, niveau, cap, vitesse, QNH, transpondeur, fréquence. Ceux qui manquent encore restent orange sous *Dernière instruction*. Si l'un est faux, l'ATC le répète, deux fois au plus. Une instruction restée sans réponse est répétée aussi, trois fois au plus.
- **Après un transfert, changez de fréquence et appelez.** Le nouveau contrôleur attend votre appel avant de donner quoi que ce soit. *Mettre en attente* prépare la fréquence, *Échanger*, dans l'onglet Fréquences, la rend active.
- **Volez ce qui est autorisé, rien de plus.** *En vigueur* montre le niveau, ou l'altitude et son QNH, le prochain point autorisé ou votre cap radar, la vitesse et le transpondeur. L'ATC voit votre vrai niveau : s'il dit *check altimeter setting*, vérifiez STD ou le QNH.

## 5. Ce que vous pouvez demander

| vous dites | la réponse |
|---|---|
| « Request direct PELAD » | accordé si le point est devant vous sur la route et si le relief le permet. Vous pouvez aussi l'épeler : « Papa Echo Lima Alpha Delta » |
| « Request flight level 190 » | accordé ou refusé, selon le relief et la distance de la descente. Milliers entiers seulement |
| « Request higher » ou « request descent » | un nouveau niveau si c'est possible |
| « Request QNH » | le QNH en vigueur |
| « Say again » | la dernière instruction, répétée |
| « Radio check » | vous dit si vous êtes entendu |

## 6. La fenêtre

Elle suit la langue de X-Plane : français, ou anglais pour toutes les autres. Ce que dit l'ATC reste en anglais. Le bouton « - » la replie en deux lignes.

| onglet | à quoi il sert |
|---|---|
| **Vol** | contrôleur, dernière instruction, quoi collationner ou dire, valeurs en vigueur |
| **Fréquences** | contrôleurs là où vous êtes, à l'aéroport le plus proche et à destination. Un clic en met une en attente |
| **Radio** | tout ce qui a été dit depuis le début, le plus récent en premier |
| **Plan** | import SimBrief, procédures données par l'ATC, route qu'il suit, phase du vol |
| **Réglages** | clé, données de navigation, immatriculation, radio, comportement de l'ATC, voix |
| **À propos** | version, auteur, licences |

Une étiquette violette « corrigée » signale une fréquence ajoutée au plugin à la main, parce qu'elle manque ou qu'elle est fausse dans les données de navigation.

**Comportement de l'ATC, dans Réglages :**

| réglage | à la livraison | ce qu'il change |
|---|---|---|
| Vecteurs à chaque arrivée | non | caps radar jusqu'en finale, pour s'entraîner. Refusés si aucune altitude de sécurité n'est connue |
| Raccourcis dès que possible | non | directs proposés quand ils font gagner de la distance |
| Attentes publiées | oui | environ une arrivée sur trois peut recevoir une attente de 3 à 7 minutes, là où les cartes en publient une |
| ILS de préférence | non | l'ILS quand la piste d'arrivée en a un |
| Annonces de trafic | oui | avions proches annoncés, pour information seulement |

## 7. Si quelque chose ne va pas

| ce que vous voyez | que faire |
|---|---|
| macOS bloque le plugin | Il n'est pas signé par Apple. Quittez X-Plane, ouvrez le Terminal dans le dossier qui contient `X-Plane 12`, puis tapez `xattr -dr com.apple.quarantine "X-Plane 12/Resources/plugins/xplane_ifr_atc"` |
| L'ATC ne répond pas | Vérifiez que la fenêtre nomme un contrôleur sur votre fréquence et que la radio est alimentée. Si elle l'est : *Réglages > Avancé > Ignorer l'alimentation radio* |
| « Il manque la clé Mistral » | Collez-la de nouveau dans *Réglages* |
| « Le service vocal ne répond pas » | Mistral est saturé ou la connexion est coupée. Attendez un peu, puis répétez votre appel |
| Vous êtes mal compris | Faites l'essai du micro. Attendez un instant après avoir appuyé, parlez posément, relâchez après le dernier mot |
| L'échange tourne en rond | *Réglages > Avancé > Reprendre à zéro* |
| Vous êtes sur la mauvaise fréquence | L'onglet Vol le dit. *Fréquences* montre la bonne |
| Vous avez démarré en vol, ou l'ATC a perdu le fil | *Plan > Phase du vol* : ENR, ARR ou APP y reprend l'ATC. L'avion ne bouge pas |
| Vous ne pouvez pas parler à voix haute | *Réglages > Avancé > Écrire au lieu de parler*, puis tapez dans l'onglet **Radio** |

**Pour signaler un problème**, envoyez ces deux fichiers, copiés avant de relancer X-Plane, avec l'heure et ce que vous attendiez :

- `X-Plane 12/Log.txt`
- `X-Plane 12/Resources/plugins/xplane_ifr_atc/Resources/transcript.log`

Relisez-les d'abord pour retirer ce qui est personnel. N'envoyez jamais votre clé Mistral. Les signalements se font sur github.com/chris3940/xplane-ifr-atc, *Issues*.

## 8. Limites à connaître

- **Europe et anglais seulement.** La plupart des vols ont eu lieu en France, dans les Alpes, en Italie du Nord et en Suisse, avec quelques-uns vers l'Allemagne. Les procédures américaines ne sont pas gérées.
- **Les approches RNAV sont les plus essayées**, les ILS beaucoup moins.
- L'ATC ne vous sépare pas des autres avions, et ses réponses aux demandes de niveau ne tiennent pas compte du trafic.
- Il peut se tromper. **Vous restez responsable du relief** : vérifiez chaque niveau sur votre carte.
- Le VFR, OpenAI et le mode hors ligne viennent du plugin d'origine. Ils ne sont plus pris en charge.

---

© 2026 Christopher P. Potter. D'après « Welly's ATC » de thWelly. Logiciel libre, GPL-3.0-or-later. Projet indépendant, sans lien avec Laminar Research, Mistral AI, SimBrief ou Navigraph.
