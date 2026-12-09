# Paramètres et état

@page state_and_parameters Paramètres et état

## Définition et exposition des paramètres

Les définitions centrales sont dans `mopo::Parameters`. Chaque `ValueDetails`
associe un nom de contrôle à sa plage et à sa valeur par défaut. Les modules
créent les valeurs DSP avec `HelmBoyModule`; `SynthBase::controls_` expose la
table commune aux widgets, à la sauvegarde et au pont de paramètres du plug-in.

`HelmPlugin` crée un `ValueBridge` pour chaque contrôle et l’enregistre auprès
de JUCE. Le pont convertit entre l’échelle normalisée de l’hôte et l’échelle
interne décrite par les métadonnées du paramètre. Il notifie l’hôte des gestes
et changements issus de l’interface. Depuis le point 21.5, chaque contrôle
utilise l’ID explicite stable `helmboy_` suivi de son nom mopo; les wrappers
peuvent dériver leur identifiant ou symbole de format de cet ID. L’ordre
d’enregistrement, les plages et les conversions restent inchangés. L’utilisateur
confirme l’absence d’historique d’utilisation antérieur : aucune migration
d’anciens projets n’est requise. La validation porte sur l’unicité des IDs
après adaptation par wrapper et le rappel stable des nouveaux projets sauvegardés.

## Changements de valeur

- Un changement GUI utilise `SynthBase::valueChanged` et entre dans la file
  concurrente de contrôles; `processControlChanges` applique les valeurs au
  graphe pendant le traitement audio.
- Une modification de l’hôte passe par `HelmPlugin::parameterChanged`, puis
  `valueChangedExternal`; la valeur est mise en file pour le moteur et une
  notification GUI est préparée.
- Une valeur de modulation est un état de connexion distinct. Le changement
  est mis en file, puis `processModulationChanges` met à jour l’intensité et
  connecte/déconnecte la route dans `HelmBoyEngine`.
- Les gestes GUI appellent `beginChangeGesture`/`endChangeGesture`; ce sont des
  notifications d’automation, pas le calcul DSP lui-même.

Les files évitent de faire muter directement le graphe à partir de tous les
contextes appelants, mais cela ne signifie pas que toute l’interface de
`SynthBase` est lock-free. La sérialisation et les mutations d’état utilisent
également les sections critiques fournies par chaque hôte.

## Format des patches

### LFO Bend and Fold

The six mono and two poly LFOs add `*_bend` (-1..1, default 0),
`*_fold_amount` (0..1, default 0), and `*_fold_threshold` (0.05..1,
default 1). These 24 definitions and host bridges are appended; existing
host parameter IDs, registration order, ranges and normalization are unchanged.
The existing named-control serialization includes these values and modulation
routes. `LoadSave::prepareState` supplies neutral defaults for absent fields;
no schema migration or factory-preset rewrite is required.

`HelmBoyEngine` creates mono modulation destinations and `HelmBoyVoiceHandler`
creates mono-plus-poly destinations through `HelmBoyModule`. At each control-rate
evaluation, `HelmBoyLfo` sanitizes the summed shaping targets using
`OscillatorShaper::setTargets` and evaluates them immediately, like its existing
Phase and Stretch controls. This is not the audio oscillators' per-sample
5 ms shaping smoother.

Phase offset and Stretch precede Bend; Fold precedes the existing Amplitude
multiplier. Periodic LFOs retain their mathematical `Wave::wave` evaluation.
The shared `FixedPointWaveLookup::preprocessBendSegments` algorithm prepares
separate segment metadata from these mathematical shapes during static table
initialization, not during audio processing. `OscillatorShaper::Frame::bend`
curves progress within each monotonic segment with exponent `4^-bend`, keeping
plateaus and extrema in place. Random waveforms use the same curvature between
their existing interpolation endpoints; S&H retains its held portion and random
cycle advancement is unchanged. Neutral Bend returns the original value exactly.

Fold reuses `OscillatorShaper::Frame::fold`, including its progressive bypass
mix, drive, bias and threshold reflection. It deliberately does not use the
audio oscillators' 7 Hz DC blocker, which would remove slow modulation.
No phase-source, retrigger, PRNG, or voice-lifecycle behavior is changed.
The added block-rate shaping uses fixed-size state and arithmetic without
allocation, locks, filesystem operations or GUI access.

`LfoSection` reuses `OscillatorShapeControls` for the five-knob row.
`WaveViewer` calls the shared `HelmBoyLfo::evaluateWaveform` evaluator for base
and effective-target previews, including the existing random-point telemetry.
Its LFO timer remains at 30 Hz; shaped paths use 2048 points and are rebuilt
only when controls or telemetry change. No DC mean is subtracted.

Focused regressions are in `HelmBoyLfoWaveformTests` (neutral/invalid controls,
periodic and random shaping, stationary Fold and block-partition endpoints)
and `HelmBoyPresetLibraryTests` (missing-field defaults, values and mono/poly
modulation-route save/load). They have not been executed for this change.
Owner validation must cover those suites, existing oscillator shaping tests,
plugin parameter order/automation recall, preset and bank round trips, HiDPI
layout, and listening/runtime checks in standalone and the affected hosts
on GCC, Apple Clang/Clang and MSVC builds.

### Oscillator Bend and Fold

Les paramÃ¨tres `osc_1_bend`, `osc_2_bend` et `sub_bend` ont une plage de
`-1..1` et un dÃ©faut de `0`. Les paramÃ¨tres `*_fold_amount` vont de `0..1`
(dÃ©faut `0`), tandis que les paramÃ¨tres `*_fold_threshold` vont de `0.05..1`
(dÃ©faut `1`). Ils sont enregistrÃ©s comme destinations de modulation mono et
poly et sont inclus dans la sauvegarde des contrÃ´les et des routes. OSC1, OSC2
et SUB exposent ces contrÃ´les, ainsi que Phase et Stretch, sous leur
visualiseur. Les commandes utilisent les identifiants existants; les
paramÃ¨tres hÃ´te restent aprÃ¨s les paramÃ¨tres hÃ´te dÃ©jÃ  publiÃ©s.

AprÃ¨s le dÃ©calage et l'Ã©tirement de phase, Bend agit sur le cycle entier : chaque
partie montante ou descendante suit `dÃ©but + Ã©cart * pow(progression, 4^-bend)`.
Les parties sont dÃ©limitÃ©es par chaque changement de direction, aussi petit
soit-il, de la forme idÃ©ale de l'onde (sans ondulation de Gibbs) ; un plateau
appartient Ã  la partie qui le contient. La forme idÃ©ale est la ligne 0 des
tables, sauf pour les formes en escalier et Saw Mobius, dont la ligne 0 est une
somme de Fourier : on utilise alors l'escalier exact et `Wave::sawMobius`. Une
tolÃ©rance de `1e-9` fois l'amplitude absorbe seulement le bruit d'arrondi.
Parties, Ã©carts et progression aux deux bornes de chaque intervalle de table
sont calculÃ©s une seule fois Ã  la construction des tables ; la progression est
interpolÃ©e linÃ©airement, donc les plateaux restent plats et les ondulations ne
sont pas amplifiÃ©es par la pente infinie de `pow` prÃ¨s de zÃ©ro. Le mÃªme
dÃ©calage est ajoutÃ© Ã  toutes les tables band-limitÃ©es, ce qui garde le signal
continu aux jonctions, oÃ¹ la progression vaut exactement 0 ou 1. Les extrema et
plateaux restent en place. Ã€ zÃ©ro, la lecture linÃ©aire existante est utilisÃ©e.
Le Fold applique Ã  chaque composante d'unisson (ou Ã 
SUB) un gain et un biais croissants, puis rÃ©flÃ©chit le signal de faÃ§on rÃ©pÃ©tÃ©e
entre les deux seuils. Un coupe-DC Ã  7 Hz est appliquÃ© par oscillateur et par
voix de synthÃ¨se avant les gains et la modulation en anneau. Son Ã©tat est
rÃ©initialisÃ© Ã  l'Ã©chantillon de redÃ©clenchement. La FM et la modulation de
phase entre oscillateurs conservent leurs sources d'origine.

Les cibles de modulation sont lissÃ©es par Ã©chantillon (environ 5 ms sur la
plage entiÃ¨re) et prises immÃ©diatement au redÃ©clenchement. Sous 5 % de Fold
Amount, le DSP raccorde progressivement le signal direct au Fold et attÃ©nue
la correction DC pour Ã©viter un saut sur les formes qui dÃ©passent Â±1.
Ã€ zÃ©ro, le Fold et son coupe-DC n'altÃ¨rent pas le signal, quel que soit le
seuil. Les anciens patches sans ces paramÃ¨tres conservent le trajet neutre.

### Oscillator shaping preview

`WaveViewer` binds Phase, Stretch, Bend, Fold Amount and Fold Threshold for
OSC1, OSC2 and SUB. Its 60 Hz GUI timer reads effective modulation targets
through the existing `FullInterface::copyModulatedValue` snapshot API.
An unavailable snapshot retains the last valid value; disabling animation
or removing the routing restores the base-value preview. LFO refresh remains
at 30 Hz.

`sampleOscillatorPreview` uses the full-band `FixedPointWave` table, the
engine's phase offset/stretch convention, cycle-level Bend, and
`OscillatorShaper::Frame::fold`. It samples 2047 unique phases (avoiding a
grid aligned exclusively to table boundaries), subtracts their arithmetic
mean when Fold Amount is positive, and closes the displayed cycle separately.
Sampling storage is sized when the controls are bound. Paths and the cached
image, including the effective-value overlay, are rebuilt on GUI changes
or changed telemetry, outside `paint`.

This is an instantaneous single-cycle preview, not audio capture. It does
not reconstruct pitch-dependent band limiting, unison, FM, hard sync, SUB
Shuffle, per-sample control smoothing or the audio DC blocker's transient
response. No audio-thread processing or persisted parameter contract changes.
The optional `HelmBoyWaveformSelectionTests` target includes neutral/Bend
and Fold/DC-mean preview regressions.

Les contrôles de décalage de phase ajoutés pour OSC 1/2, Sub et les huit LFO
ont des identifiants `*_phase_offset`, une plage de `-180..180` degrés et une
valeur par défaut de `0`. Les anciens patches qui ne contiennent pas ces clés
conservent ainsi leur phase existante. Les nouveaux paramètres hôte sont
enregistrés après la séquence historique afin de préserver les indices déjà
publiés.

Les indices des formes LFO existantes restent inchangés : S&H vaut 11 et S&G
vaut 12; Smooth Random est ajouté à l’indice 13. Les trois formes aléatoires
utilisent un état PRNG local par instance et avancent selon les cycles franchis,
indépendamment du découpage en blocs. La nouvelle séquence aléatoire n’est pas
identique aux anciennes séquences issues de `std::rand()`.

Les formes d’oscillateur conservent leurs index bruts 0 à 10; Saw Möbius est
ajouté à l’index 11 pour Osc 1/2 et Sub. Les valeurs des presets JSON existants
restent donc inchangées. En revanche, `ValueBridge` normalise les automations
hôte à partir des bornes du paramètre : l’extension de 0..10 à 0..11 change
cette correspondance normalisée pour ces contrôles. La compatibilité des
automations existantes doit être vérifiée dans les hôtes concernés.

S&H conserve sa valeur sur les 90 premiers pour cent du cycle puis utilise un
fondu cosinus vers la valeur suivante sur les 10 derniers pour cent. Cette
valeur suivante est pré-tirée afin que le signal soit continu au wrap. S&G
raccorde sa valeur cible précédente à la suivante; Smooth Random reporte le
dernier point du cycle comme premier point du cycle suivant. Les points exacts
utilisés sont publiés au viewer via la télémétrie UI dédiée, sans les ajouter
aux sources de modulation.

La suite facultative `HELMBOY_BUILD_LFO_WAVEFORM_TESTS` couvre les indices,
les plages et valeurs par défaut de phase, les interpolations et la stabilité
des sorties aléatoires selon la taille de bloc. Elle nécessite également
`HELMBOY_RUN_TESTS=ON`.

Un patch est un objet JSON versionné. Les métadonnées de premier niveau
comprennent notamment `synth_version`, `patch_name`, `folder_name`, `author` et
`license`. L’objet `settings` contient les valeurs nommées des contrôles et la
liste `modulations`, chaque route décrivant sa source, sa destination et son
intensité. Les champs absents ne signifient pas qu’un contrôle est invalide :
le chargeur fournit sa valeur par défaut déclarée.

Les paramètres du limiteur sont `limiter_ceiling` (défaut `0`, plage `-12..0`
dB) et `limiter_release` (défaut `100`, plage `5..500` ms); `limiter_on` reste
son interrupteur indépendant. Les 1?220 patches suivis contiennent ces deux
clés à leurs valeurs par défaut, placées alphabétiquement autour de
`limiter_on`. Leur ajout ne modifie pas les autres valeurs ni les modulations.

Le paramètre `pan` va de `-1` (gauche) à `+1` (droite), avec `0` au centre.
Son défaut `0` figure dans les 1?220 patches, entre `osc_mix` et
`pitch_bend_range` dans `settings`.

Le chargement suit deux étapes :

1. `LoadSave::prepareState` valide et transforme une copie de l’objet avant la
section critique. Il traite les anciennes enveloppes de format, les aliases de
contrôles, les migrations de routes, les nombres non finis, les contrôles
inconnus et les valeurs hors plage.
2. `LoadSave::applyPreparedState` applique les valeurs reconnues, reconstruit
les connexions de modulation et restaure les métadonnées. Cette fonction ne
prend pas elle-même le verrou; son appelant protège les mutations. `SynthBase`
prépare d’abord l’état, puis applique le résultat dans sa section critique.

Des exemples de migrations versionnées dans l’implémentation convertissent les
anciens patches (par exemple le format antérieur à 0.4.1, le mélangeur ajouté
après 0.5.0 et les changements de niveau/unisson jusqu’à 0.8.6). Ajouter une
migration seulement pour une rupture réelle de schéma et conserver une valeur
par défaut sûre pour les nouveaux contrôles.

## Presets et configuration

`LoadSave` gère séparément l’état d’un patch et la configuration locale : racine
de patches personnalisée, mappings MIDI, périphériques, taille de fenêtre et
préférences. Le navigateur de patches est une vue de ces fichiers et banques;
les programmes hôte du plug-in ont leur propre liste chargée depuis les patches
disponibles. Ne pas confondre un numéro de programme d’hôte avec un index global
permanent du format JSON.

Les points d’entrée à consulter avant de modifier ce flux sont
`SynthBase::loadFromVar`, `HelmPlugin::getStateInformation`,
`HelmPlugin::setStateInformation`, `LoadSave::stateToVar`,
`LoadSave::prepareState` et `LoadSave::applyPreparedState`.
