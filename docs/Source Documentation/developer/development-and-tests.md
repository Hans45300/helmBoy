# D�veloppement et tests cibl�s

@page development_and_tests D�veloppement et tests cibl�s

## Cibles principales

Le projet CMake configure les cibles JUCE `HelmBoyPlugin` et
`HelmBoyStandalone`. Les formats du plug-in sont contr�l�s par `BUILD_VST3`,
`BUILD_AU`, `BUILD_LV2` et `BUILD_AAX`; VST3, AU et LV2 sont activ�s par d�faut,
AAX ne l�est pas. Les formats effectivement produits d�pendent des SDK et de la
plateforme. Le standalone d�pend des pilotes activ�s et de la disponibilit�
optionnelle du SDK ASIO sur Windows.

## Traces de d�marrage standalone

Les jalons d�taill�s du d�marrage standalone sont d�sactiv�s par d�faut pour
�viter des �critures synchrones dans le journal pendant l�initialisation. Pour
les activer lors d�un diagnostic, d�finir `HELMBOY_ENABLE_STARTUP_TRACE=1` � la
compilation. Les traces sont �crites dans le fichier `startup_trace.log` du
r�pertoire de journaux de l�application et incluent les horodatages des phases
de d�marrage.

Le d�marrage standalone cr�e maintenant l��diteur et tente de d�marrer l�audio
une seule fois, sans reprises temporis�es ni watchdog qui force la fermeture.
En cas d��chec, l�application GUI affiche un message et reste ouverte; en mode
headless, elle termine proprement. Les contr�les de readiness du peer et du
p�riph�rique, le repli vers le p�riph�rique par d�faut apr�s un �tat audio
sauvegard� invalide, ainsi que les protections de dur�e de vie des callbacks
restent actifs.

Validation manuelle recommand�e : d�marrer et fermer plusieurs fois le GUI
avec un p�riph�rique disponible; essayer un p�riph�rique indisponible et un �tat
audio sauvegard� invalide; v�rifier que le GUI reste utilisable apr�s un �chec,
que le mode headless termine proprement en cas d��chec et que les deux modes
d�marrent normalement avec une configuration valide.

## Tests optionnels

Les options de tests cibl�s sont d�sactiv�es par d�faut :

- `HELMBOY_BUILD_MIDI_TESTS` ajoute `HelmBoyMidiTests` et le test CTest
  `Midi2ManagerTests`.
- `HELMBOY_BUILD_EFFECT_TESTS` ajoute `HelmBoyEffectTests` et le test CTest
  `StereoEffectsTests`.
- `HELMBOY_BUILD_SVF_TESTS` ajoute `HelmBoySVFTests` et le test CTest
  `StateVariableFilterTests`, couvrant l'att�nuation passe-bas, le bypass et la
  stabilit� des sorties 12/24 dB sur plusieurs taux d'�chantillonnage, tailles
  de bloc et plages de coupure/r�sonance.
- `HELMBOY_BUILD_UNDO_HISTORY_TESTS` ajoute `HelmBoyUndoHistoryTests` et le test
  CTest `UndoHistoryTests`, couvrant les bornes, l'ordre undo/redo, la
  suppression de la branche redo, l'�viction au-del� de la capacit� et le reset.
- `HELMBOY_BUILD_WAVEFORM_SELECTION_TESTS` ajoute `HelmBoyWaveformSelectionTests`
  et le test CTest `WaveformSelectionTests`, couvrant la formule et la table
  Saw M�bius, les r�gles d�indexation et de labels Osc/LFO, les plages de
  param�tres et la g�om�trie des cellules.

La cible Undo/Redo se valide avec les commandes suivantes depuis la racine :

```powershell
cmake -S . -B build -DHELMBOY_RUN_TESTS=ON -DHELMBOY_BUILD_UNDO_HISTORY_TESTS=ON
cmake --build build --config Debug --target HelmBoyUndoHistoryTests
ctest --test-dir build -C Debug -R UndoHistoryTests --output-on-failure
```

Le ring d'historique est born� � 256 �tapes. Chaque �tape contient un index de
contr�le et deux valeursdoubleat`; avec la pr�cision double actuelle, son
stockage fixe est de 6 KiB maximum. Le suivi des gestes est pr�allou� une fois
par contr�le; append, Undo et Redo sont en O(1). Le co�t runtime et la
r�activit� en h�te restent � mesurer par le propri�taire.

Le script `utilities/Invoke-SVFTests.ps1` configure un r�pertoire isol�,
compile la cible SVF en Release, lance uniquement `StateVariableFilterTests`
et analyse le rapport JUnit. Il conserve le journal, le rapport et un r�sum�
dans `build/svf-tests/test-reports/`. Depuis la racine du d�p�t :

```powershell
.\utilities\Invoke-SVFTests.ps1
```

Le script accepte `-BuildDirectory`, `-Generator`, `-Configuration`,
`-Parallelism`, `-SkipConfigure` et `-SkipBuild`. Les options de saut supposent
que le r�pertoire contient d�j� une configuration ou un binaire utilisable.
Le script ne supprime pas le r�pertoire de build. Une erreur CMake, de
compilation, CTest ou du rapport JUnit produit un code de sortie non nul.

Exemple PowerShell � lancer localement depuis la racine pour les cibles MIDI
et effets, si un build Debug existe ou doit �tre configur� :

```powershell
cmake -S . -B build -DHELMBOY_BUILD_MIDI_TESTS=ON -DHELMBOY_BUILD_EFFECT_TESTS=ON
cmake --build build --config Debug --target HelmBoyMidiTests HelmBoyEffectTests
ctest --test-dir build -C Debug --output-on-failure
```

Les tests MIDI v�rifient le d�codeur UMP et certains callbacks isol�s. Les tests
d�effets couvrent le reset logique de `Memory`, la suppression d'une queue de
feedback du d�lai, le ping-pong st�r�o, le reset du moteur Reverb, le plafond du limiteur,
son rel�chement, son bypass, le lien st�r�o et les positions centre/gauche/droite
du Pan. Ils ne remplacent pas un essai audio, une validation
de preset, ni un test dans chaque h�te/formats.

La demande de reset des effets est ex�cut�e au thread audio avec fondu de 10 ms
avant et apr�s le reset silencieux au bloc. V�rification manuelle propri�taire
recommand�e : changer de patch et revenir � Init avec delay/reverb actifs,
feedback �lev� et freeze activ�, r�p�ter dans plugin et standalone, puis
�couter les transitions et surveiller la charge CPU. Cette �coute n'est pas
remplac�e par le test cibl� de m�moire/d�lai.

Le test SVF ne fixe pas de seuil de performance, car les mesures de temps de
traitement d�pendent de la machine et de la charge. Pour comparer le co�t d'une
modification du filtre, mesurer en Release dans le m�me h�te avec le m�me preset,
la m�me polyphonie, le m�me taux d'�chantillonnage, la m�me taille de bloc et les
m�mes r�glages de modulation. Cette caract�risation n'implique pas que le rendu
ou l'impl�mentation du filtre ait �t� modifi�.

Ces assertions SVF sont des garde-fous techniques de r�ponse, de bypass et de
stabilit�; elles ne d�terminent pas si une variation du filtre est plus musicale.
Pour juger une am�lioration sonore, comparer la r�f�rence et la variante �
niveau �gal, avec les m�mes presets, r�glages, modulation et automation, puis
consigner l'�coute et les mesures avant/apr�s. Un d�faut de calcul n'est pas
requis pour qu'une exp�rimentation musicale soit pertinente.

Les options `HELMBOY_ENABLE_BIQUAD_JUCE_PATH` et
`HELMBOY_ENABLE_SVF_JUCE_PATH` sont activ�es par d�faut dans `CMakeLists.txt`.
Reverb utilise toujours JUCE : son ancien r�seau comb/all-pass et l'option
`HELMBOY_ENABLE_REVERB_JUCE_PATH` ont �t� supprim�s; une ancienne entr�e de
cache ne s�lectionne plus d'autre impl�mentation. `juce_audio_basics` est une
d�pendance publique de `mopo`, requise par l'en-t�te de Reverb. Les options
`HELMBOY_DEBUG_*` et les cibles de tests ont des valeurs distinctes; v�rifier
le cache CMake utilis� avant de conclure quel chemin de filtre a �t� compil�.

Le test st�r�o compare Reverb � une instance JUCE de r�f�rence � 44,1, 48 et
96 kHz, avec des blocs de 64 et 128 �chantillons, des changements de Wet,
Width et Freeze et un reset. Les v�rifications du signal sec et de l'effacement
des queues sont conserv�es. Ces tests sont � ex�cuter par le propri�taire du
projet; leur ajout ne constitue pas un r�sultat de validation. Apr�s recompilation,
comparer aussi les presets existants dans les cibles plugin et standalone,
notamment avec Freeze, modulation, changement de patch et retour � Init.

## Texte des param�tres h�te (21.1)

La cible opt-in `HelmBoyParameterTextTests` v�rifie le contrat de `ValueBridge`
sans pointeur DSP : argument fourni, unit�s, libell�s, conversions non lin�aires,
valeurs n�gatives, �tapes discr�tes, erreurs de saisie, limites de longueur,
locale et allers-retours sur les d�finitions de param�tres. Elle v�rifie aussi
la conservation des formules de normalisation et des m�tadonn�es. Elle ne
remplace pas des tests de rappel de session ni une �coute de comparaison.

Commandes PowerShell propos�es au propri�taire, non ex�cut�es par l'assistant :

```powershell
cmake -S . -B build -DHELMBOY_RUN_TESTS=ON -DHELMBOY_BUILD_PARAMETER_TEXT_TESTS=ON
cmake --build build --config Release --target HelmBoyParameterTextTests
ctest --test-dir build -C Release -R '^ParameterTextTests$' --output-on-failure
```

Compiler aussi les cibles plugin et standalone concern�es avec MSVC, GCC et
Apple Clang. Dans les �diteurs g�n�riques des h�tes maintenus, v�rifier les
pourcentages sign�s, dur�es, fr�quences, choix et toggles, puis la saisie avec
et sans unit�. V�rifier les gestes, l'automation et le rappel d'une session
existante avec l'�diteur ouvert puis ferm�. Dans HelmBoy, v�rifier la saisie
num�rique GUI et comparer les m�mes presets avant/apr�s sans changement de son.
Les affichages h�te utilisent d�sormais les valeurs pr�sent�es et les unit�s
d�clar�es; leurs valeurs num�riques d'automation restent normalis�es comme
auparavant. Le propri�taire confirme la compilation et les tests du point 21.1
le 2026-11-04. Cette validation n'a pas �t� r�p�t�e par l'assistant. La sortie
CTest Windows Release fournie par le propri�taire confirme `ParameterTextTests`
r�ussi; les h�tes et sc�narios de validation ne sont pas pr�cis�s.

## Notifications des param�tres h�te (21.2)

La cible opt-in `HelmBoyParameterNotificationTests` v�rifie les noms stables,
le snapshot atomique, la r�cursion, les gestes h�te, deux callbacks simultan�s,
les producteurs concurrents, le secours de saturation, l'ordre UI/h�te et le
rebouclage des num�ros d'ordre. Elle affiche un temps indicatif pour 40000
publications concurrentes, sans seuil universel de performance. Ses attentes
et synchronisations de test ne font pas partie du code audio de production.

Le compteur de tests intercepte uniquement les appels C++ ordinaires � `new`
du thread observ�. Il ne prouve pas l'absence de malloc direct, d'allocations
align�es, d'allocations dans le runtime TLS ou dans les wrappers. Le contr�le
des producteurs explicites de ConcurrentQueue compl�te cet audit de source,
sans remplacer un profileur d'allocations dans l'h�te r�el.

Commandes PowerShell propos�es au propri�taire, non ex�cut�es par l'assistant :

```powershell
cmake -S . -B build -DHELMBOY_RUN_TESTS=ON -DHELMBOY_BUILD_PARAMETER_TEXT_TESTS=ON -DHELMBOY_BUILD_PARAMETER_NOTIFICATION_TESTS=ON -DHELMBOY_BUILD_UNDO_HISTORY_TESTS=ON
cmake --build build --config Release --target HelmBoyParameterTextTests HelmBoyParameterNotificationTests HelmBoyUndoHistoryTests
ctest --test-dir build -C Release -R '^(ParameterTextTests|ParameterNotificationTests|UndoHistoryTests)$' --output-on-failure
```

Compiler les produits plugin et standalone avec MSVC, GCC et Apple Clang.
Mesurer les allocations d�s la premi�re automation d'un thread h�te, pas
seulement apr�s �chauffement, puis la charge et la contention sous automation
dense. Comparer � une r�f�rence avant modification aux m�mes fr�quences,
tailles de bloc, polyphonie et presets, avec l'�diteur ouvert puis ferm�.
V�rifier valeur finale, rappel de session, MIDI Learn, gestes, absence de boucle
h�te, absence d'enregistrement de l'automation dans Undo/Redo, changements de
patch et Init. Sous forte saturation, v�rifier la politique de coalescence
document�e et l'absence de r�version par un message plus ancien. R�p�ter
l'ouverture/fermeture de l'�diteur et les cycles de destruction de l'instance.
Utiliser un d�tecteur de courses sur une cible compatible, sans remplacer
l'�coute et la validation h�te. Le propri�taire confirme la compilation Windows
et les tests de comportement standalone sous Windows le 2026-11-04; cette
validation n'a pas �t� r�p�t�e par l'assistant. Deux sorties CTest fournies par
le propri�taire confirment chacune 50 ex�cutions cons�cutives r�ussies de
`ParameterNotificationTests` sous Windows Release (`--repeat until-fail:50`),
sans �chec : 10,40 s pour le premier run et 3,68 s pour le second. Lors du
second run, les dur�es affich�es par ex�cution sont de 0,07 � 0,09 s. Ces temps
incluent le processus et son initialisation; ils ne mesurent ni la latence des
callbacks audio ni leur pire temps d'ex�cution. Ces r�sultats valident les
assertions de cette cible sur ces essais, sans prouver l'absence de toute course
ni remplacer le profilage en h�te.
La validation plugin/h�te, les autres plateformes et les mesures runtime
d'allocations/contention restent � confirmer.
Le point 21.4 est impl�ment� : compilation et tests standalone Windows confirm�s
par le propri�taire le 2026-11-04, validation h�te/export encore en attente.
Le point 21.5 est impl�ment� : les IDs explicites sont ajout�s; tests automatis�s,
build et rappel de session avec cette version restent � valider par le propri�taire.

## Reset h�te du plugin (21.3)

La cible opt-in `HelmBoyHostResetTests` instancie le vrai plugin sans ouvrir son
�diteur. Elle couvre reset avant pr�paration, r�p�tition, reset apr�s arr�t,
voix maintenues/sustain, queues d'effets/Freeze, �tat s�rialis� et routes conserv�s,
param�tres en attente, invalidation des �v�nements clavier et reprise des notes.
Les fr�quences 44,1/48/96 kHz et blocs de 32/128/256 sont exerc�s. Un cas
arp�giateur v�rifie v�locit�, d�duplication, notes fractionnaires, sustain et
reprise; un autre couvre son activation dans le plugin. Le compteur d'allocations
ne voit que le `new` C++ ordinaire du thread observ�, pas toutes les allocations
du runtime ni les lib�rations; il ne constitue pas un certificat temps r�el.
L'initialisation JUCE GUI n�cessaire au plugin peut exiger une session graphique
ou un affichage virtuel dans un environnement Linux sans �cran.

Commandes PowerShell propos�es au propri�taire, non ex�cut�es par l'assistant :

```powershell
cmake -S . -B build -DHELMBOY_RUN_TESTS=ON -DHELMBOY_BUILD_HOST_RESET_TESTS=ON -DHELMBOY_BUILD_EFFECT_TESTS=ON
cmake --build build --config Release --target HelmBoyHostResetTests HelmBoyEffectTests
ctest --test-dir build -C Release -R '^(HostResetTests|StereoEffectsTests)$' --output-on-failure
```

Compiler aussi plugin et standalone avec MSVC, GCC et Apple Clang. En h�te,
v�rifier arr�t/reprise, d�sactivation/r�activation, export hors ligne, r�p�tition
du reset, changement de fr�quence et de taille de bloc, �diteur ouvert/ferm� et
fermeture de session. Tester arp, sustain, longues releases, feedback �lev� et
Freeze : silence sans ancien r�sidu apr�s reset, puis nouvelles notes normales,
sans changement des param�tres ni des routes. V�rifier �galement l'absence de
r�gression des motifs d'arp�giateur et de leur co�t sur des accords charg�s.
Le reset est une coupure h�te, non le fondu musical de changement de patch;
ne pas exiger une continuit� sonore d'une commande demandant le silence.

Avec un profileur, contr�ler allocations et lib�rations dans le reset, ainsi
que l'absence de nouvelle attente. Contr�ler sous d�tecteur de courses les
fronti�res de callbacks et le nettoyage clavier, en respectant les exigences
de s�rialisation des op�rations d'�tat/cycle de vie. Si un reset arrive pendant
un bloc, v�rifier le reset � sa fronti�re et la sortie silencieuse; aucun test
ajout� ne certifie tous les sc�narios de concurrence h�te. V�rifier le nettoyage
diff�r� du clavier � la r�ouverture de l'�diteur et les nouvelles notes MIDI.
Le propri�taire confirme la compilation Windows et les tests standalone du
point 21.3 le 2026-11-04. Cette validation n'a pas �t� r�p�t�e par l'assistant.
Les `HostResetTests` automatis�s passent dans l'ex�cution CTest cibl�e Windows
Release rapport�e ci-dessous. Les contr�les d'allocations, compilations sur les
autres plateformes et essais plugin/h�te restent � confirmer.
Le standalone ne d�clenchant pas ce contrat plugin, ses tests ne valident pas
� eux seuls le callback de reset h�te.

## Dur�e des queues h�te (21.4)

`HelmBoyTailTests` couvre release, bypass/mix, chorus, feedback d�lai sign�,
limites +/-1, r�verb�ration normale/Freeze, modulation pertinente, entr�es
invalides, historique et protection des conversions wrapper jusqu'� 384 kHz.
`HelmBoyHostResetTests` couvre aussi les snapshots avant consommation audio,
les modifications de routage, le maintien d'un ancien rapport apr�s bypass,
son effacement au reset et l'absence de mutation d'�tat/latence par la requ�te.
`TailLengthTests` et `StereoEffectsTests` passent dans l'ex�cution CTest cibl�e
Windows Release rapport�e ci-dessous; l'assistant ne les a pas ex�cut�s.

Commandes PowerShell propos�es au propri�taire :

```powershell
cmake -S . -B build -DHELMBOY_RUN_TESTS=ON -DHELMBOY_BUILD_TAIL_TESTS=ON -DHELMBOY_BUILD_HOST_RESET_TESTS=ON
cmake --build build --config Release --target HelmBoyTailTests HelmBoyHostResetTests
ctest --test-dir build -C Release -R '^(TailLengthTests|HostResetTests)$' --output-on-failure
```

Compiler les produits affect�s avec MSVC, GCC et Apple Clang. Dans les h�tes
VST3 puis les autres formats maintenus, comparer rendus � longueur explicite et
automatique : effets bypass�s, mix nul, release long, chorus, d�lai court/long,
tempo synchronis� tr�s lent, feedback n�gatif/proche de +/-1, r�verb�ration et
Freeze. Mesurer le temps jusqu'� -100 dB et inspecter les r�sidus, sans confondre
seuil relatif et silence absolu. R�p�ter apr�s automation, modulation de mix,
bypass/feedback/release, changement de preset, arr�t/reprise et reset.

V�rifier suspension et CPU apr�s silence, vieillissement des rapports, rappel
de session et absence de modification de latence ou d'automation. Tester les
requ�tes avant pr�paration, pendant les modifications et � haute fr�quence
audio, avec profileur d'allocations et d�tecteur de courses si disponible.
Contr�ler qu'une queue infinie n'est pas convertie en compteur n�gatif ou petit;
les formats sans infini v�rifi� re�oivent un plafond fini de repli, pas une
garantie de couvrir Freeze. Un export automatique peut �tre tr�s long : pr�voir
une longueur explicite pour les r�glages non d�croissants. Consigner ce compromis
et le comportement de chaque format; compilation seule et succ�s des tests de
formule ne prouvent pas que les h�tes respectent la d�claration. Le propri�taire
confirme la compilation Windows et les tests standalone Windows du point 21.4
le 2026-11-04, sans r�p�tition par l'assistant. Les tests automatis�s du calcul
et des snapshots passent dans l'ex�cution CTest cibl�e Windows Release rapport�e
ci-dessous. Les autres plateformes, les essais d'export/suspension et les
mesures de queues longues/Freeze restent � confirmer. Les essais standalone
ne valident pas � eux seuls la d�claration ni son interpr�tation par les h�tes.

## Documentation API

La r�f�rence Doxygen est configur�e dans `Doxyfile`; les pages Markdown du
r�pertoire sont aussi ses entr�es. La proc�dure et le chemin de sortie sont
d�crits dans [le README Doxygen](../README.md). La sortie HTML n�est pas une
source : ne pas modifier ni r�g�n�rer ses fichiers dans une t�che documentaire
sans besoin explicite.

## Discipline de validation

Point 21.5 impl�ment� : `ValueBridge` d�rive maintenant de
`AudioProcessorParameterWithID` et utilise l'ID stable `helmboy_` suivi du nom
existant de contr�le mopo. L'ordre d'enregistrement, les plages, defaults et
conversions restent inchang�s. Les wrappers JUCE de la r�vision d60b7a7803
exposent des mappings diff�rents : hash positif 31 bits en VST3, hash UInt32 et
tri par version hint puis hash en AU, ID explicite en AUv3, symbole URI en LV2.
Le test `ParameterTextTests` v�rifie les IDs explicites de tous les contr�les,
leur unicit�, l'absence de collision des hashes VST3/AU et AAX et les caract�res
compatibles avec les symboles LV2. Le propri�taire a compil� la cible et fourni le r�sultat CTest Windows Release
du 2026-11-04 : test r�ussi (1/1, z�ro �chec, 0,18 s). Il confirme
�galement une compilation MSVC Release sans erreur avec la commande
`./utilities/buildAndCompile.ps1 -BuildMode All -Config Release` le
2026-11-04. Le mode All compile le plugin VST3, le plugin LV2 et le
standalone.

L'utilisateur confirme l'absence d'historique d'utilisation : aucun rappel d'anciens
projets ni migration depuis les IDs d'index n'est requis. Proc�dure de validation
future : sauvegarder puis rouvrir, avec cette m�me version, un projet contenant
les param�tres et automations repr�sentatifs dans chaque format/h�te disponible;
les IDs et valeurs doivent rester stables. VST3 : Ableton/Cubase; LV2 : h�te Linux.
AU/AUv3 n'ont jamais �t� disponibles : le workflow Apple n'a jamais fonctionn�.

R�sultat CTest cibl� Windows Release fourni par le propri�taire le 2026-11-04 :
`ParameterTextTests`, `ParameterNotificationTests`, `HostResetTests`,
`TailLengthTests` et `StereoEffectsTests` passent (5/5, z�ro �chec, 1,01 s).
Le propri�taire confirme �galement une compilation Linux avec les derni�res
modifications; le compilateur et les cibles exactes ne sont pas pr�cis�s. Ces
r�sultats n'ont pas �t� reproduits par l'assistant et ne valident pas les essais
d'h�te/export, les mesures d'allocation ou les autres plateformes.

Pour un changement documentaire, v�rifier les liens relatifs, les chemins
mentionn�s, les identifiants de param�tres et les d�clarations d�options contre
le source. Pour un changement DSP ou d�h�te, les v�rifications locales
pertinentes sont compilation des cibles touch�es, tests CTest cibl�s, �coute et
validation dans l�h�te vis�. Les commandes de ce guide sont destin�es �
l�utilisateur; aucun r�sultat de compilation ou d��coute n�est implicite.
