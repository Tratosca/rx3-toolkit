<!-- SPDX-License-Identifier: MPL-2.0 -->
<h1 align="center">XDJ-RX3 Toolkit</h1>

<p align="center">
  <b>Plus de possibilités sur votre XDJ-RX3, directement depuis votre clé USB rekordbox.</b><br>
  Stems, mixage harmonique, pads de samples et Beat Jump plus longs. Sans flasher de firmware.
</p>

<p align="center">
  <a href="../../releases"><img alt="Dernière version" src="https://img.shields.io/github/v/release/Tratosca/rx3-toolkit?style=flat-square&color=ff5c00"></a>
  <a href="LICENSE"><img alt="Licence MPL-2.0" src="https://img.shields.io/badge/license-MPL--2.0-blue?style=flat-square"></a>
  <img alt="Firmware RX3 1.19 et 1.20" src="https://img.shields.io/badge/XDJ--RX3%20firmware-1.19%20%7C%201.20-black?style=flat-square">
  <img alt="macOS, Windows et Linux" src="https://img.shields.io/badge/macOS%20%7C%20Windows%20%7C%20Linux-lightgrey?style=flat-square">
</p>

<p align="center"><a href="README.md">English</a> | <b>Français</b></p>

<p align="center"><a href="https://buymeacoffee.com/tratosca"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" height="48" alt="Offrez-moi un café"></a></p>

<p align="center"><img src="docs/images/deck-stems.png" width="800" alt="L'écran du RX3 avec le panneau STEMS ouvert : sur le deck 1, VOCAL est coupé pendant que INST et DRUMS continuent ; le deck 2 joue un morceau sans stems (NO STEMS)."></p>

<p align="center">
  <a href="#stems">Stems</a> |
  <a href="#mixage-harmonique">Tonalité</a> |
  <a href="#samples">Samples</a> |
  <a href="#beat-jump">Beat Jump</a> |
  <a href="#browse">BROWSE</a> |
  <a href="#préparer-votre-clé-usb">Préparer</a> |
  <a href="#sur-le-rx3">Jouer</a> |
  <a href="#revenir-à-la-platine-dorigine">Platine d'origine</a> |
  <a href="#faq">FAQ</a>
</p>

Des fonctions que le XDJ-RX3 n'a jamais eues, qui tournent sur la platine elle-même, sans ordinateur en cabine : stems, transposition, samples, Beat Jump amélioré, troisième colonne dans BROWSE, coupe de bandes dans le BEAT FX comme sur les vraies DJM, etc.

L'application pour ordinateur prépare votre clé USB rekordbox : stems, samples, votre logo et les mods que vous choisissez. Branchez la clé sur le RX3 : les mods tournent dans la mémoire de la platine, et votre musique n'est pas modifiée. Sur l'écran tactile, KEY et STEMS prennent la place de ZOOM et GRID, et SAMPLES celle de STATUS. Tout le reste de la platine fonctionne comme d'habitude.

## Stems

Le RX3 a enfin des stems. Chaque morceau préparé a **VOCAL**, **DRUMS** et **INST** (tout le reste, basse comprise). Votre ordinateur fait la séparation avant le set.

- Touchez **STEMS** sur l'écran. Touchez une partie pour la couper, touchez-la de nouveau pour la rétablir. Maintenez et faites glisser une partie pour doser son niveau.
- En **SLIP LOOP**, le pad **5** est INST (rouge), le **6** VOCAL (vert), le **7** DRUMS (bleu). Le pad 8 garde sa boucle.
- Les waveforms Blue, RGB et 3Band suivent les parties actives.
- Un morceau sans stems affiche **NO STEMS** et garde ses pads habituels. Morceaux préparés et morceaux ordinaires peuvent cohabiter sur la clé.
- Si les stems d'un morceau ne peuvent pas être chargés, le panneau affiche **STEMS ERR** et le morceau joue normalement ([pourquoi](#faq)).

[Guide Stems](docs/guides/fr/stems.md)

## Mixage harmonique

Le RX3 affiche la tonalité de chaque morceau ; il peut maintenant la changer, et trouver la transposition qui tombe juste.

<p align="center"><img src="docs/images/deck-key.png" width="640" alt="Le panneau KEY sur les deux decks : le deck 1 en 1A, le deck 2 en 4A avec KEY SYNC -2 proposé à côté de sa tonalité."></p>

- **Key Shift** : touchez **KEY**, puis **-1** / **+1** pour transposer un deck par demi-tons, jusqu'à 12 dans chaque sens. Touchez la tonalité au centre pour revenir à l'originale.
- **Key Sync** : sur le deck qui n'est pas MASTER, un bouton **KEY SYNC** propose la plus petite transposition qui l'accorde avec le deck MASTER.
- **Key Match amélioré** : en plus des correspondances vertes du RX3, BROWSE peut signaler d'autres transpositions qui peuvent fonctionner, comme les déplacements Energy Boost sur la roue Camelot : +2 en jaune, +7 en orange, +4 en rouge (expérimental).
- **Tonalité réelle** *(optionnel)* : MASTER TEMPO désactivé, la platine affiche la tonalité que vous entendez vraiment quand TEMPO bouge. Un "~" signifie que vous êtes entre deux tonalités.

Vous réglez la plage de Key Sync (1 à 12 demi-tons) et ses règles dans l'application ou sur la platine, dans UTILITY.

[Guide Mixage harmonique](docs/guides/fr/harmonic-mixing.md)

## Samples

Les pads jouent vos propres sons, chargés depuis la clé.

<p align="center"><img src="docs/images/deck-samples.png" width="640" alt="L'onglet SAMPLES ouvert : une barre bleue règle le volume de la banque, affiché VOL 70."></p>

- Jusqu'à huit de vos sons sur les pads de performance, huit secondes chacun.
- Chaque pad joue une fois, tant qu'il est maintenu, en boucle, ou en **Lecture/arrêt** (appuyez de nouveau pour l'arrêter avant la fin), avec son propre niveau et sa propre couleur.
- Touchez **SAMPLES** (à la place habituelle de STATUS) pour passer les pads sur les samples ; faites glisser la barre pour le volume de la banque, touchez **VOL** pour le remettre à zéro. Touchez de nouveau SAMPLES, ou appuyez sur un bouton de mode de pad, pour retrouver vos pads.
- Avec **SHIFT arrête tous les pads** activé dans la banque, SHIFT seul les fait taire. Jusqu'à quatre sons jouent en même temps sur les deux decks.
- Vous composez la banque dans l'application, l'essayez dans **Jouer les pads**, puis l'enregistrez sur la clé.

[Guide Samples](docs/guides/fr/samples.md)

## Beat Jump

Le Beat Jump va jusqu'à 32 temps au lieu de 16, et répond à chaque appui immédiatement, sans attente.

- **Beat Jump de 32 temps** : en mode de pad BEAT JUMP, les pads **7** et **8** sautent de 32 temps en arrière et en avant au lieu de 8, pour de vrais mix en phase.
- **Beat Jump immédiat** : des appuis répétés sautent tout de suite au lieu d'attendre le prochain pas quantifié.
- **D'autres réglages sous le capot** pour des Beat Jump bien plus réactifs que d'origine, comme sur Serato.

## BROWSE

La liste des morceaux gagne une troisième colonne, des couleurs pour les déplacements Energy Boost et une recherche qui ignore les accents.

<p align="center"><img src="docs/images/deck-browse.png" width="640" alt="La liste TRACK de BROWSE avec la troisième colonne sur KEY. Par rapport au deck MASTER en 1A, l'icône devant chaque artiste est verte pour une tonalité compatible, jaune pour un Energy Boost +2 et rouge pour +4."></p>

- **3ème colonne BROWSE** *(optionnel)* : BPM, tonalité Camelot, artiste, durée ou note.
- **Touchez un en-tête de colonne pour trier par ordre alphabétique**, touchez-le de nouveau pour inverser.
- Avec **Key Match amélioré**, les couleurs comparent chaque morceau au deck MASTER (voir [Mixage harmonique](#mixage-harmonique)).
- **Recherche sans accents** *(optionnel)* : "NINO" trouve "NIÑO".

[Guide BROWSE](docs/guides/fr/browse.md)

## Écran et extras

De plus petits ajouts au RX3. Tous optionnels, tous désactivés tant que vous ne les choisissez pas :

| | |
| --- | --- |
| **Logo** | Votre image sur l'écran principal du RX3 ([guide](docs/guides/fr/logo.md)). |
| **Thème clair** | La platine démarre en LIGHT ; **SHIFT + SHORTCUT** passe de DARK à LIGHT et inversement. |
| **Mode trou du cul** | Masque les titres : touchez l'œil devant le titre d'un deck pour le masquer ou l'afficher. Ne soyez pas ce DJ-là, s'il vous plaît. |
| **FX FREQUENCY** | Choisissez les fréquences que le BEAT FX traite (les boutons COLOR FX SPACE, DUB ECHO et SWEEP deviennent LOW, MID et HIGH ; [guide](docs/guides/fr/fx-frequency.md)). |
| **Morceau en cours** | Envoie le titre, le BPM, le tempo et l'état à l'antenne de chaque deck à un ordinateur branché sur le port USB-B arrière ([guide](docs/guides/fr/now-playing.md)). |

## Le menu RX3 TOOLKIT

<p align="center"><img src="docs/images/deck-menu.png" width="640" alt="UTILITY en fin de liste : chaque mod sur ON, avec les règles Energy Boost, la plage et le mode de Key Sync, et la troisième colonne sur KEY."></p>

Maintenez **MENU (UTILITY)** et descendez jusqu'en bas. **RX3 TOOLKIT** affiche la version, puis chaque mod présent sur la clé, **ON** ou **OFF**, avec ses réglages.

- Appuyez sur le sélecteur rotatif sur une ligne pour la modifier. La plage et le mode de Key Sync et les règles Energy Boost changent immédiatement.
- Activer ou désactiver un mod, ou changer la troisième colonne de BROWSE, affiche **AFTER REPLUG** jusqu'à ce que vous rebranchiez la clé, ce qui [arrête la musique](#sur-le-rx3).
- Vos choix sont enregistrés sur la clé.

## Ce qu'il vous faut

- Un XDJ-RX3 en firmware **1.19 ou 1.20**. Les autres versions ne sont pas prises en charge.
- Un ordinateur Mac, Windows ou Linux (sous Linux, installez `libwebkit2gtk`). Les stems demandent aussi Python 3.10 à 3.13 depuis [python.org](https://www.python.org/downloads/) (3.12 au maximum sur Mac Intel), une connexion internet une fois et environ 1,5 Go d'espace. Sur Mac Intel, les stems n'ont été essayés que sous Rosetta pour l'instant ([#21](https://github.com/Tratosca/rx3-toolkit/issues/21)).
- Une clé USB rekordbox (FAT32 ou exFAT) avec de la place pour les stems. Commencez avec une clé de rechange et une courte playlist.

## Avant un set

- **Brancher la clé du mod arrête la musique** : faites-le avant de jouer, jamais en plein set.
- Essayez d'abord votre clé chez vous, et gardez une clé rekordbox d'origine dans votre sac.
- **Le mod peut planter**, y compris en plein set ([ce qui se passe alors](#faq)).
- Un mod non officiel peut affecter votre garantie ([FAQ](#faq)). Vous êtes responsable des droits sur la musique que vous préparez et jouez.

## Préparer votre clé USB

### 1. Vérifiez le firmware

Sans la clé, allumez le RX3, maintenez **MENU (UTILITY)** et descendez jusqu'à la version. Autre chose que **1.19** ou **1.20** : arrêtez-vous là et mettez à jour ([page firmware d'AlphaTheta](https://support.alphatheta.com/en-US/articles/5097637194137?product=4416587179673)).

### 2. Exportez et choisissez la clé

Exportez une playlist de rekordbox vers la clé USB et fermez rekordbox. Téléchargez l'application depuis les [Releases](../../releases), ouvrez-la et choisissez **la clé elle-même**, pas son dossier `PIONEER` ou `Contents`. Le **Tutoriel** de l'application reprend les mêmes étapes, en anglais ou en français.

### 3. Préparez les stems *(optionnel)*

<p align="center"><img src="docs/images/app-stems.png" width="640" alt="L'aperçu Stems dans l'application : la waveform d'un morceau avec les boutons Original, INST, VOCAL et DRUMS."></p>

1. Ouvrez **Stems** et choisissez une playlist (depuis la clé ou un XML de bibliothèque rekordbox).
2. La première fois, cliquez sur **Installer les outils de préparation** (un téléchargement unique).
3. Cliquez sur **Préparer les stems** et gardez l'ordinateur éveillé jusqu'à la fin de la playlist.
4. Écoutez quelques morceaux dans l'aperçu : passez de Original à INST, VOCAL et DRUMS, et vérifiez le calage.

Chaque morceau reçoit un fichier dans `RX3_STEMS` sur la clé.

### 4. Choisissez vos mods

Dans **Modules**, activez ce que vous voulez. Certains mods sont activés par défaut, d'autres dépendent de mods qui s'activent automatiquement quand il le faut.

- **Samples** : créez une banque, ajoutez des sons, réglez l'extrait, le niveau, la couleur et le mode de chaque pad, essayez-la dans **Jouer les pads**, puis **Enregistrer sur la clé USB**.
- **Logo** : choisissez une image et cadrez-la dans l'aperçu.
- **Rapport de dépannage** : laissez-le désactivé pendant vos sets ; activez-le si vous avez besoin d'un rapport pour signaler un problème.

### 5. Installez le mod

Ouvrez **Installer le mod** et vérifiez le récapitulatif : clé, mods, logo, et si les stems et les samples sont déjà sur la clé. L'installation ne prépare pas les stems et n'enregistre pas les samples à votre place.

La première fois, lisez et acceptez les conditions pour que l'application puisse récupérer la clé dont elle a besoin ([ce qu'elle télécharge](#faq)). Installez ensuite, puis éjectez proprement la clé.

```text
Clé USB/
├── autoexec.bin    le mod ; renommer ou supprimer ce fichier désactive le mod
├── Contents/       votre musique
├── PIONEER/        votre bibliothèque rekordbox
├── RX3_RUNTIME/    samples et réglages
└── RX3_STEMS/      un fichier par morceau préparé
```

## Sur le RX3

> [!CAUTION]
> **Brancher la clé du mod redémarre rapidement la platine. La musique s'arrête et les deux decks sont vidés.**
> Ne la branchez jamais pendant un set, ni quand quelque chose passe par le RX3. Branchez-la avant de jouer.

1. Allumez le RX3 **sans** la clé et attendez qu'il soit prêt.
2. Branchez la clé et laissez-la en place pendant que la platine redémarre pour charger le mod. Une courte ligne en haut de l'écran le confirme alors, par exemple `RX3 TOOLKIT ON 1.1.1 - MODS: 8`.
3. Chargez un morceau et vérifiez la lecture normale, puis essayez une fonction à la fois, sur les deux decks.

## Revenir à la platine d'origine

1. Arrêtez la lecture.
2. Éteignez le RX3.
3. Retirez la clé du mod.
4. Rallumez la platine.

Débrancher la clé pendant que le RX3 est allumé n'arrête pas le mod : éteignez la platine.

## FAQ

<details>
<summary><b>Est-ce que ça annule ma garantie ?</b></summary>

C'est possible. Le mod n'écrit rien sur le RX3, et un redémarrage sans la clé vous rend la platine d'origine. Mais il n'est pas officiel : Pioneer DJ et AlphaTheta ne sont pas tenus d'assurer le support d'une platine qui l'a fait tourner. Vous l'utilisez sur votre propre matériel, à vos risques. [Position juridique](LEGAL.md#warranty-and-risk) (en anglais).

</details>

<details>
<summary><b>Est-ce un firmware modifié ?</b></summary>

Non. La clé lance un mod qui tourne en mémoire ; rien n'est écrit sur le RX3. Un redémarrage sans la clé vous rend la platine d'origine. [Fonctionnement](REFERENCES.md#2-how-a-mod-runs-without-flashing-anything) (en anglais).

</details>

<details>
<summary><b>Comment brancher la clé sans charger le mod ?</b></summary>

Maintenez **SHIFT** sur l'un des decks pendant que vous branchez la clé, jusqu'à ce que le RX3 la détecte. La platine reste d'origine pour ce branchement. Cela n'arrête pas un mod déjà en marche : pour cela, voyez [Revenir à la platine d'origine](#revenir-à-la-platine-dorigine).

</details>

<details>
<summary><b>Que se passe-t-il si la platine plante ?</b></summary>

Avec la clé du mod branchée, la platine redémarre d'elle-même en quelques secondes, decks vides : rechargez vos morceaux, puis passez le mod suspect sur OFF dans le [menu RX3 TOOLKIT](#le-menu-rx3-toolkit). Un deuxième plantage dans les dix minutes la redémarre sans les mods ; un troisième la laisse arrêtée : éteignez la platine, retirez la clé et rallumez-la.

</details>

<details>
<summary><b>Pourquoi STEMS affiche STEMS ERR ?</b></summary>

Les stems de ce morceau n'ont pas pu être chargés ; le morceau lui-même joue normalement. Les deux decks partagent la mémoire des stems : avec un long morceau déjà chargé sur l'autre deck, le second peut être refusé. Un fichier de stems endommagé, ou qui ne correspond plus à son morceau, est refusé aussi : préparez de nouveau le morceau dans l'application. [Limites des stems](mod/modules/stems/README.md) (en anglais).

</details>

<details>
<summary><b>J'ai préparé des stems avec une ancienne version. Dois-je tout refaire ?</b></summary>

Non. Le prochain passage de **Préparer les stems** met les anciens fichiers de stems à jour en VOCAL, DRUMS et INST, et garde leur voix si le morceau n'a pas changé. L'application garde une sauvegarde des fichiers v0.5.2 qu'elle remplace.

</details>

<details>
<summary><b>Pourquoi l'application télécharge-t-elle le paquet de sources de Pioneer ?</b></summary>

Le mod a besoin d'une clé qui se trouve dans ce paquet publié. La première fois, après que vous avez accepté les conditions, l'application le télécharge (environ 250 Mo), le vérifie avec des empreintes connues, ne garde que la clé sur votre ordinateur et supprime le reste. Elle n'envoie rien nulle part. Vous pouvez supprimer la clé dans **Options d'installation**. [Détails](REFERENCES.md#doc-extract-initramfs) (en anglais).

</details>

<details>
<summary><b>J'ai réinstallé et un mod est toujours sur OFF. Pourquoi ?</b></summary>

Un mod que vous passez sur OFF dans le menu RX3 TOOLKIT reste désactivé sur cette clé, même après une nouvelle installation, jusqu'à ce que vous le repassiez sur ON depuis ce menu.

</details>

<details>
<summary><b>Comment réutiliser la clé pour des sets rekordbox ordinaires ?</b></summary>

Dans l'application, utilisez **Retirer les modules de cette clé USB**. Votre musique, vos stems et vos samples restent dessus.

</details>

<details>
<summary><b>Pourquoi les stems sont-ils préparés sur l'ordinateur ?</b></summary>

Les modèles de séparation sont bien trop lourds pour le RX3. Votre ordinateur prépare les fichiers une fois ; la platine ne fait que les charger et les mixer. Les outils restent sur votre ordinateur, dans `RX3 Stem Studio`, dans les données d'application de votre compte.

</details>

<details>
<summary><b>Et si je mets à jour le firmware du RX3 ?</b></summary>

Vérifiez d'abord ici les versions prises en charge. Démarrez une fois sans la clé du mod, puis réinstallez le mod avec l'application.

</details>

<details>
<summary><b>Est-ce que des données quittent le RX3 ou mon ordinateur ?</b></summary>

Non, sauf avec le module optionnel Morceau en cours, qui envoie l'état des morceaux et des decks à un ordinateur branché sur le port USB-B arrière. La préparation des stems se fait sur votre ordinateur.

</details>

## Pour aller plus loin

| | |
| --- | --- |
| [Guides utilisateur](docs/guides/README.md) | Chaque fonction pas à pas, en anglais et en français |
| [Référence des modules](mod/modules) | Détails techniques et limites de chaque module (en anglais) |
| [Dépannage](REFERENCES.md#doc-troubleshooting) | Quand un morceau, une clé ou une fonction se comporte mal (en anglais) |
| [Feuille de route](https://github.com/users/Tratosca/projects/1) | Ce qui arrive ensuite |
| [Changelog](CHANGELOG.md) | Les changements de chaque version (en anglais) |
| [Fonctionnement](REFERENCES.md) | La référence technique (en anglais) |
| [Contribuer](CONTRIBUTING.md) | Compiler, tester et ajouter des modules (en anglais) |
| [Position juridique](LEGAL.md) | Logiciel, sources, clés et distribution (en anglais) |

Un problème ? Ouvrez une [issue](../../issues) avec la version de votre firmware, la version de l'application, les mods choisis et ce sur quoi vous avez appuyé ; activez **Rapport de dépannage** et joignez `RX3_RUNTIME/session.txt` depuis la clé. Ne joignez jamais votre clé, des fichiers de firmware ou votre musique.

## Licence

[Mozilla Public License 2.0](LICENSE). Les logiciels tiers sont listés dans [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Les clés, les logiciels du fabricant et la musique ne sont pas inclus.

Pioneer DJ, AlphaTheta, rekordbox et XDJ-RX3 sont des marques de leurs propriétaires respectifs, citées ici pour identifier les produits compatibles. Merci à toutes celles et ceux qui ont documenté le RX3, testé les premières versions et partagé des idées.
