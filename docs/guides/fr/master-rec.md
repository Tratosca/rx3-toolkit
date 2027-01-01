<!-- SPDX-License-Identifier: MPL-2.0 -->
# MASTER REC

[English](../en/master-rec.md) | [Tous les guides](../README.md)

**Ce guide est pour vous si** vous enregistrez vos sets sur le RX3 et voulez une seconde copie, ou enregistrer sur la clé USB1.

D'origine, le RX3 enregistre uniquement sur USB2. MASTER REC ajoute un choix :

| Réglage | Les deux clés branchées | USB1 seule | USB2 seule |
| --- | --- | --- | --- |
| **USB1+2** | les deux à la fois | USB1 | USB2 |
| **USB1** | USB1 | USB1 | pas d'enregistrement |
| **USB2** | USB2 | pas d'enregistrement | USB2 |

## L'utiliser

1. Activez **MASTER REC** dans **Modules > Affichage** et installez le mod. Il démarre sur USB1+2.
2. Pour changer sur la platine, maintenez **MENU (UTILITY)** et descendez jusqu'au menu RX3 TOOLKIT. La ligne **MASTER REC** propose les trois réglages.
3. Appuyez sur le bouton **MASTER REC** comme d'habitude.

Un changement compte à partir de l'enregistrement suivant.

Les enregistrements vont dans le dossier **PIONEER REC** de chaque clé : `REC001.WAV`, `REC002.WAV`, etc. Les deux clés reçoivent le même son. **TRACK MARK** coupe les deux fichiers au même endroit.

Les numéros peuvent différer d'une clé à l'autre. Un numéro déjà pris sur USB1 est sauté : rien n'est écrasé.

## Bon à savoir

- **USB2 passe d'abord.** Si USB1 est pleine, protégée en écriture ou trop lente, l'enregistrement sur USB2 continue. L'écran ne vous le dit pas : vérifiez la copie sur USB1 avant de compter dessus.
- **Vous retirez USB1 ou appuyez sur son USB STOP** pendant USB1+2 : l'enregistrement sur USB2 continue. USB STOP ferme d'abord la copie.
- **Vous retirez USB2** pendant USB1+2 : les deux enregistrements s'arrêtent là. La copie sur USB1 est fermée proprement.
- **Vous appuyez sur USB STOP pour USB1** en enregistrant sur USB1 seule : l'enregistrement est fermé d'abord, puis la clé est libérée.
- **Vous retirez une clé sans USB STOP** pendant qu'elle enregistre : son dernier fichier y reste sous le nom `RECTMP.WAV` et peut être incomplet.
