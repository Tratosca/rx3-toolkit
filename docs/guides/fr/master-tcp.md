<!-- SPDX-License-Identifier: MPL-2.0 -->
# Master TCP

[English](../en/master-tcp.md) | [Tous les guides](../README.md)

Utilisez le mix stéréo du RX3 pour piloter vos lumières ou écouter le son par un câble USB-B direct. Vous pouvez lire vos morceaux sans préparer de stems.

## Préparer la clé

1. Vérifiez que le RX3 utilise le firmware **1.20**. Dans Modules, sélectionnez **1.20**, désactivez **Samples** et activez **Master TCP**. Les deux fonctions utilisent la même sortie de la table de mixage.
2. Ajoutez [Morceau en cours](now-playing.md) pour envoyer aussi la position, le tempo ou les phrases aux lumières. Ces données passent séparément par le port UDP 50123.
3. Créez la clé avec le compte qui recevra le son. Chargez le mod et reliez directement le port USB-B arrière à votre ordinateur. Attendez que la carte réseau AlphaTheta obtienne une adresse locale.

## Choisir un seul récepteur

- Dans le Toolkit sous Windows, ouvrez **Master TCP**, choisissez une sortie et démarrez la réception. Laissez le Toolkit ouvert. Vérifiez la fréquence et la file d'attente pendant la lecture. Arrêtez la réception avant de changer de sortie.
- Si votre version personnalisée de QLC+ PEO dispose de l'entrée directe, choisissez **Auto Show > Živě > Vstup > RX3 Master TCP** à la place. Vous pouvez fermer le Toolkit. La version standard de QLC+ nécessite une entrée audio, par exemple un câble virtuel alimenté par le Toolkit.

En cas de coupure, vérifiez le câble USB et fermez les autres récepteurs. La détection utilise le port UDP 50132. L'ordinateur se connecte au port TCP 50132 du lecteur. Limitez les règles du pare-feu à la carte USB. Si les adresses changent, utilisez la plage `169.254.0.0/16`. Le journal de la clé se trouve dans `RX3_RUNTIME/audio-link.log`.

## Protéger l'association

Sous Windows, le Toolkit conserve le fichier d'association dans `%LOCALAPPDATA%\XDJ-RX3 Toolkit\audio-link\pair`. L'image USB contient une copie. Toute personne disposant de cette image peut l'utiliser. Le son et l'association circulent en clair. Utilisez une liaison directe et privée. Gardez ces fichiers hors des dossiers partagés et des rapports de bogue.
