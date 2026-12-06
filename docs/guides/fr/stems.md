<!-- SPDX-License-Identifier: MPL-2.0 -->
# Stems

[English](../en/stems.md) | [Tous les guides](../README.md)

**Ce guide est pour vous si** vous voulez couper la voix pour un passage acapella, retirer la batterie pour un break ou faire monter l'instru sous une voix. Tout se fait sur le RX3, sans ordinateur dans la cabine.

Chaque morceau préparé a trois parties : **VOCAL**, **DRUMS** et **INST** (tout le reste, basse comprise). Votre ordinateur les sépare avant le set. Le RX3 se contente de les jouer.

## Avant le set : préparer la playlist

<p align="center"><img src="../../images/guides/fr/app-stems-prepare.png" width="720" alt="L'écran Stems de l'application : Ouvrir depuis la clé USB, la playlist Friday Night Fever sélectionnée et le bouton Préparer les stems en haut à droite."></p>

1. Exportez votre playlist depuis rekordbox sur la clé USB, fermez rekordbox, puis sélectionnez la clé en bas de la barre latérale de l'application.
2. Ouvrez **Stems**, cliquez sur **Ouvrir depuis la clé USB** (ou **Ouvrir le XML** pour un export rekordbox Library XML) et choisissez la **Playlist**.
3. La première fois seulement, cliquez sur **Installer les outils de préparation**. C'est un téléchargement unique d'environ 1,5 Go, qui demande une connexion internet une seule fois.
4. Cliquez sur **Préparer les stems**. L'application affiche une estimation de la durée. Gardez l'ordinateur branché et empêchez sa mise en veille jusqu'à la fin de la playlist.

Chaque morceau reçoit un fichier de stems dans `RX3_STEMS` sur la clé, avec ses formes d'onde Blue, RGB et 3Band. Les morceaux déjà préparés sont conservés : relancer **Préparer les stems** n'ajoute que ce qui manque. Vous pouvez donc compléter la playlist et relancer.

> [!TIP]
> Commencez par une courte playlist sur une clé de test, et essayez-la chez vous avant votre première date avec les stems.

## Vérifier le résultat

<p align="center"><img src="../../images/guides/fr/app-stems-preview.png" width="640" alt="La carte Prévisualisation : la forme d'onde d'un morceau avec les boutons Original, INST, VOCAL et DRUMS et un bouton de lecture."></p>

Dans **Prévisualisation**, choisissez un morceau, lancez la lecture et activez ou coupez **INST**, **VOCAL** et **DRUMS**. Cliquez sur la forme d'onde pour aller au refrain ou au drop. Écoutez s'il reste de la voix dans l'instru ou si un kick arrive en retard. La séparation est bonne, pas parfaite, et certains morceaux se séparent mieux que d'autres.

Vérifiez ensuite que le module **Stems** est activé dans **Modules** (il l'est par défaut) et installez le mod depuis **Installer le mod**.

## Sur le RX3

<p align="center"><img src="../../images/deck-stems.png" width="720" alt="L'écran du RX3 avec STEMS ouvert : sur le deck 1, VOCAL est coupé, INST et DRUMS jouent. Le deck 2 joue un morceau sans stems et affiche NO STEMS."></p>

| Pour | Faites |
| --- | --- |
| Ouvrir les stems | Touchez **STEMS** sur l'écran (à la place de GRID). |
| Couper ou rétablir une partie | Touchez **INST**, **VOCAL** ou **DRUMS**. Un bouton éteint est coupé. |
| Doser une partie | Maintenez le bouton un instant, puis glissez vers la gauche ou la droite. |
| Utiliser les pads | En mode **SLIP LOOP** : pad **5** INST (rouge), **6** VOCAL (vert), **7** DRUMS (bleu). Le pad 8 garde sa boucle. |
| Sortir une partie en écho | Avant de rebrancher, réglez **Pads des stems** sur **Couper sur 1 à 3, écho sur 5 à 7** dans l'app (Modules, Stems). Ou réglez **STEM PADS** sur **CUT 1-3 + ECHO 5-7** dans **MENU (UTILITY)**. Les pads **5** à **7** coupent une partie en répétant son dernier temps quatre fois, de plus en plus bas. Les pads **1** à **3** la rétablissent. |
| Fermer le panneau | Touchez de nouveau **STEMS**, ou appuyez sur un bouton de mode de pad. Vos coupures restent en place. |

- La forme d'onde suit les parties actives : coupez la batterie et ses crêtes disparaissent de la forme d'onde.
- Charger un nouveau morceau rétablit les trois parties à plein niveau.
- Un morceau sans stems affiche **NO STEMS** et se joue normalement. Morceaux préparés et morceaux ordinaires peuvent cohabiter sur la même clé.

## En cas de souci

| Vous voyez | Ce que ça veut dire |
| --- | --- |
| **NO STEMS** | Le morceau n'a pas été préparé, ou ce n'est pas le fichier qui a été préparé. Préparez-le dans l'application. |
| **STEMS ERR** | Les stems n'ont pas pu être chargés. Le morceau lui-même se joue normalement. Les deux decks partagent la mémoire des stems : un long morceau sur l'autre deck peut empêcher le chargement du second. Un fichier de stems abîmé est aussi refusé : préparez de nouveau le morceau. |
| L'application refuse un morceau | Il est trop long pour le RX3 : environ 25 minutes avec la batterie, environ 31 minutes avec la voix seule. Utilisez un edit plus court. |

Les stems préparés avec une ancienne version de l'application ne sont pas à refaire. Le prochain lancement de **Préparer les stems** les met à niveau en VOCAL, DRUMS et INST.

La case **Générer aussi des stems compatibles OverCue** concerne les DJ qui jouent aussi sur des CDJ-3000 modifiés avec OverCue. Elle est expérimentale et demande plus de place sur la clé. Sinon, laissez-la décochée.
