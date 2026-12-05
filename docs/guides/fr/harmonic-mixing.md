<!-- SPDX-License-Identifier: MPL-2.0 -->
# Mixage harmonique

[English](../en/harmonic-mixing.md) | [Tous les guides](../README.md)

**Ce guide est pour vous si** vous mixez avec la roue Camelot, ou si vous voulez que le morceau suivant tombe juste avec celui qui joue, sans deviner. Savoir ce que veulent dire 8A ou 3B suffit ; pas besoin de solfège.

Quatre modules travaillent ensemble. Activez ceux qui vous intéressent dans **Modules > Mixage harmonique** :

| Module | Ce qu'il ajoute | Activé par défaut |
| --- | --- | --- |
| **Key Shift** | Des boutons -1 / +1 demi-ton sur chaque deck | Oui |
| **Key Sync** | Un bouton qui accorde le deck avec le deck MASTER | Oui |
| **Key Match amélioré** | Les couleurs Energy Boost dans BROWSE, en plus des correspondances vertes du RX3 | Ajouté avec Key Sync |
| **Tonalité réelle** | La tonalité réellement entendue quand MASTER TEMPO est désactivé | Non |

## Key Shift : transposer par demi-tons

<p align="center"><img src="../../images/deck-key.png" width="720" alt="Le panneau KEY sur les deux decks : le deck 1 en 1A, le deck 2 en 4A avec KEY SYNC -2 proposé à côté de sa tonalité."></p>

1. Touchez **KEY** sur l'écran (à la place de ZOOM).
2. Sur chaque deck, touchez **-1** ou **+1** pour transposer d'un demi-ton, jusqu'à 12 dans chaque sens. La tonalité au centre suit, par exemple `8A (-2)`.
3. Touchez la tonalité au centre pour revenir à la tonalité d'origine.

Charger un autre morceau ramène ce deck à sa tonalité d'origine. La tonalité au centre prend sa couleur sur la roue Camelot.

## Key Sync : s'accorder en une touche

Sur le deck qui n'est **pas** MASTER, un bouton **KEY SYNC** apparaît à côté de la tonalité, avec la transposition proposée, par exemple **KEY SYNC -2**. Touchez-le pour l'appliquer. Si les decks sont déjà accordés, ou si aucune transposition dans votre limite ne convient, le deck vous l'indique au lieu de proposer une transposition.

<p align="center"><img src="../../images/guides/fr/app-key-sync.png" width="640" alt="Les réglages Key Sync dans l'application : Mode KEY SYNC sur Tonalité compatible la plus proche et Transposition maximale sur plus ou moins 1 demi-ton."></p>

Deux réglages, dans l'application ou sur la platine :

- **Mode KEY SYNC** : **Tonalité compatible la plus proche** (par défaut) vise n'importe quelle tonalité que le RX3 et Key Match amélioré jugent compatible. **Même tonalité que le MASTER** vise exactement la même tonalité.
- **Transposition maximale** : de 1 à 12 demi-tons, 1 par défaut. Key Sync ne propose jamais plus.

## Key Match amélioré : plus de couleurs dans BROWSE

<p align="center"><img src="../../images/deck-browse.png" width="720" alt="BROWSE avec la troisième colonne sur KEY. Par rapport au deck MASTER en 1A, l'icône devant chaque artiste est verte pour une tonalité compatible, jaune pour un Energy Boost +2 et rouge pour +4."></p>

Le RX3 marque déjà en vert les morceaux compatibles dans BROWSE. Key Match amélioré ajoute les Energy Boost que vous cochez dans l'application :

<p align="center"><img src="../../images/guides/fr/app-key-match.png" width="640" alt="Les réglages Key Match amélioré : correspondances vertes natives, puis cases à cocher Energy Boost +2 (jaune), Energy Boost +7 (orange) et +4 expérimental (rouge)."></p>

| Couleur | Déplacement sur la roue Camelot | Exemple depuis 8A |
| --- | --- | --- |
| Vert | Les correspondances du RX3 | Selon les réglages de votre RX3 |
| Jaune | Energy Boost +2 | 10A |
| Orange | Energy Boost +7 | 3A |
| Rouge | +4, expérimental | 12A |

Ce sont des pistes pour des transitions courtes, pas une garantie que deux mélodies se superposent bien. Le saut rouge +4 peut sonner faux : écoutez avant de vous lancer.

## Tonalité réelle : quand MASTER TEMPO est désactivé

MASTER TEMPO désactivé, le fader TEMPO change la hauteur en même temps que la vitesse. Poussez un morceau en 1A de 6 % et vous entendez du 8A. Avec **Tonalité réelle**, la platine affiche la tonalité réellement entendue, et Key Sync comme les couleurs de BROWSE la suivent.

<p align="center"><img src="../../images/guides/deck-heard-key.png" width="720" alt="Le deck 1 deux fois : à gauche 1A à 0,00 % de tempo ; à droite 8A~ à +2,95 % de tempo."></p>

Un **~** après la tonalité, comme dans `8A~`, signifie que le tempo vous place entre deux tonalités : la platine affiche la plus proche. Avec MASTER TEMPO activé, rien ne change.

## Sur la platine : le menu RX3 TOOLKIT

<p align="center"><img src="../../images/deck-menu.png" width="640" alt="UTILITY en fin de liste : ENERGY BOOST +2 +4 +7, KEY SYNC ON, SYNC RANGE 6 SEMITONES, SYNC MODE NEAREST MATCH."></p>

Maintenez **MENU (UTILITY)** et descendez jusqu'en bas. **ENERGY BOOST**, **SYNC RANGE** et **SYNC MODE** changent immédiatement, en plein set si besoin, et sont enregistrés sur la clé.
