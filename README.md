# CRUCIBLE (nome provvisorio)

Synth FM di INFEED in cui la distorsione entra nella FM.

Stato: **fase 1** — motore audio con interfaccia provvisoria (elenco di manopole).

- `Source/CrucibleEngine.h` — il motore (senza JUCE): oscillatori A e B con XY, modulatori C e D, FORGE, due filtri (prima / dentro / dopo la distorsione), DRIVE con mix e CORE, HEAT, TEMPER, unison, BITE, Sub Lock.
- `Source/PluginProcessor.*` — il plugin JUCE 8.0.10 (VST3 e AU).
- `tests/engine_test.cpp` — test automatici del motore.

Ogni push su `main` compila per Mac e Windows e mette gli zip nel ramo `bin`.

Prossime fasi: interfaccia "acciaio fuso", MOTION e modulazione con MPE, SEED, preset.

## Installazione
- **Mac**: `CRUCIBLE-x.y.z-Mac-Installer.pkg` (ramo `bin`). Installa VST3 e Audio Unit in /Library/Audio/Plug-Ins e sostituisce la versione vecchia. Il pacchetto non è firmato con un certificato Apple: la prima volta clic destro > Apri, oppure Impostazioni > Privacy e sicurezza > Apri comunque.
- **Windows**: `CRUCIBLE-x.y.z-Windows-Installer.exe`. Installa il VST3 in Common Files\VST3.
- I preset salvati dall'utente (INFEED/CRUCIBLE/Presets) non vengono toccati.
