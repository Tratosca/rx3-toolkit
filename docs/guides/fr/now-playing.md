<!-- SPDX-License-Identifier: MPL-2.0 -->
# Morceau en cours

[English](../en/now-playing.md) | [Tous les guides](../README.md)

**Ce guide est pour vous si** vous diffusez vos sets en stream ou alimentez un écran VJ. Vous voulez le titre et le BPM dans votre overlay ou votre liste de morceaux pendant que le RX3 joue seul, sans rekordbox ni PRO DJ LINK. Il faut être à l'aise avec un terminal : le module transmet les données, il ne crée pas d'overlay et n'enregistre pas de liste de morceaux.

## Le mettre en place

1. Activez **Morceau en cours** dans **Modules > Diffusion** et installez le mod.
2. Reliez le port **USB-B** arrière du RX3 à l'ordinateur avec un câble USB direct.
3. Téléchargez le code source du projet (sur GitHub, **Code > Download ZIP**), installez Python 3, ouvrez un terminal dans ce dossier et lancez :

   ```sh
   python3 scripts/now_playing.py
   ```

4. Autorisez le **port UDP 50123** entrant dans le pare-feu de l'ordinateur.

Chaque ligne affichée donne l'état des deux decks, à chaque changement sur un deck et de toute façon toutes les deux secondes :

```text
{"type": "now-playing", "reason": "change", "decks": [
  {"deck": 1, "loaded": true, "onAir": true, "title": "PANIC", "bpm": 146.0, ...},
  {"deck": 2, "loaded": false, ...}]}
```

`onAir` indique quelle voie est ouverte sur la table, pour que votre overlay affiche le morceau que le public entend vraiment.

## Le brancher sur votre stream

Exécutez `python3 scripts/now_playing.py --telemetry` pour inclure la position des temps, les phrases et l'état de l'analyse. Le récepteur peut écarter les données de l'ancien morceau grâce aux identifiants de session, de deck et de chargement. Par défaut, seul l'état des decks apparaît.

Envoyez la sortie vers l'outil qui construit votre overlay ou votre liste de morceaux. `--changes-only` supprime les répétitions :

```sh
python3 scripts/now_playing.py --changes-only | votre-outil-overlay
```

## Limites

- La position du temps et les phrases dépendent de l'analyse du morceau sur la clé. Un changement de morceau efface les phrases précédentes. Pour transmettre le mix stéréo par le même câble, ajoutez [Master TCP](master-tcp.md).
- Les données ne sont pas protégées. Tout appareil sur la liaison USB peut les lire, ou envoyer de fausses données à votre récepteur : utilisez un câble direct, pas un réseau partagé.
