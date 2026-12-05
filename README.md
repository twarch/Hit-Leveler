# Hit Leveler

Egalise le niveau de chaque coup (kick, snare...) sans compresser : detection du coup,
mesure du peak sur une courte fenetre grace au lookahead, gain constant applique sur tout le coup.

- `Source/HitLevelerDSP.h` : coeur DSP (sans JUCE), identique au JSFX.
- `Source/PluginProcessor.*`, `Source/PluginEditor.*` : plugin JUCE (VST3, AU, Standalone) et interface.
- `Tests/test_dsp.cpp` : banc de test (coups synthetiques). `Tests/snapshot.cpp` : rendu PNG de l'interface.
- `.github/workflows/build.yml` : build automatique macOS (AU + VST3, universal) et Windows (VST3).

Licence : JUCE est sous AGPLv3 (ou licence commerciale). Usage perso et partage gratuit du code source : OK.

## macOS, premiere ouverture
Les plugins ne sont pas notarises. Apres avoir depose les fichiers dans
`~/Library/Audio/Plug-Ins/VST3` et `~/Library/Audio/Plug-Ins/Components`, lancer une fois :

    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Hit Leveler.vst3"
    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Hit Leveler.component"
