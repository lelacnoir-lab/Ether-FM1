# ETHER 1.9

**String Machine firmware for the M-VAVE FM-1**

<img src="docs/ether-hub.jpg" alt="Logo ETHER avec une nappe fuchsia sur fond noir" width="360">

[Ether](https://github.com/lelacnoir-lab/Ether-FM1/raw/refs/heads/main/docs/Ether.mp4) — téléchargement vidéo MP4

ETHER combines a Strings section and a melodic Solo section. Layer them or split the keyboard, with chords on the left and Solo on the right. It offers 14 shared voices, 128 factory presets and 128 user slots.

## Installation et prise en main

Télécharge ETHER 1.9 depuis la [Release v1.9](https://github.com/lelacnoir-lab/Ether-FM1/releases/tag/v1.9). Le paquet cible le FM-1 et son identifiant USB est FM-1_28401801. Sauvegarde tes sons, conserve ton installateur précédent et branche un seul FM-1 en USB.

Décompresse le ZIP et ouvre **Installer Ether.html** dans Chrome ou Edge. Vérifie le modèle détecté avant de confirmer l’installation. Le FWSC est aussi fourni séparément.

- **HOME / PRESETS** parcourt les sons d’usine F001–F128 et les sons utilisateur U001–U128.
- **SEL** choisit NOTE ou CHORD. En mode CHORD, SEL donne accès à HARMONY.
- **EDIT → KEYBOARD SPLIT** active le partage du clavier avec K1, puis K2 fixe la première note de la zone Solo.
- **ENV** modifie les enveloppes Strings et Solo. **LFO** donne accès à Animate, au trémolo et à la molette MIDI.
- **FX** règle les effets. Un appui long ouvre FX SEND. **GLO** règle Analog et Spread, et un appui long ouvre les réglages MIDI.
- **SAVE** enregistre les réglages de son Strings et Solo dans USER. Les anciens sons restent lisibles et peuvent être resauvegardés au nouveau format. Un appui long sur **REC** coupe les notes bloquées.

## Essai FM-1

Avec le build d’essai 1.8.2, le créateur a validé sur son FM-1 les réglages livrés dans la 1.9. La compilation de publication change le numéro de version.

## Sources et crédits

Consulte [les instructions de compilation](ETHER-BUILD.md) et [les licences](LICENSING.md). ETHER reprend la plateforme de [Clipper FM-1](https://github.com/isod89/clipper-fm1), issue de SLOOP et Felucca, et s’inspire du Waldorf Streichfett. Le code dérivé est sous GPL-3.0-only.
