# dji-rc-to-vjoy

> Bridge GUI tra il radiocomando **DJI Phantom** e i simulatori di volo
> Windows tramite [vJoy](http://vjoystick.sourceforge.net).

Trasforma il tuo radiocomando DJI in un joystick virtuale per usarlo in
HELI-X, AirSim, RealFlight e qualsiasi altro simulatore che supporta i
joystick HID standard.

Questo progetto è un fork riscritto da **Giuseppe De Solda** del lavoro
console originale di [Matsemann/mDjiController](https://github.com/Matsemann/mDjiController).
La logica seriale e il reverse engineering del protocollo DJI sono di
Matsemann; tutto il resto (interfaccia grafica, calibrazione, profili
multipli, riduzione a tray, build CMake) è stato aggiunto in questo fork.

![dji-rc-to-vjoy in uso](in_use.png)

---

## Caratteristiche

- **Interfaccia grafica** moderna basata su Dear ImGui + DirectX 11.
- **Auto-detect delle porte COM**: niente più numeri da inserire a mano.
- **Visualizzazione live** dei due stick analogici e della rotella della
  camera, con LED virtuali per le levette a 3 posizioni.
- **Calibrazione guidata** in due step (centro + range), con possibilità di
  regolare deadzone e inversione per ogni asse.
- **Profili multipli** salvati in `%APPDATA%\dji-rc-to-vjoy\profiles\`,
  utili per usare configurazioni diverse a seconda del simulatore.
- **Riduzione a tray** vicino all'orologio con menu Show / Quit.
- **Auto-start opzionale** all'avvio dell'applicazione.
- **Single-exe**: l'eseguibile e `vJoyInterface.dll` sono tutto ciò che serve.

---

## Requisiti

Per **eseguire** l'applicazione:

- Windows 10 / 11 (64-bit).
- Driver USB di DJI:
  [DJI WIN Driver Installer](http://www.dji.com/product/phantom-2/download).
- [vJoy](http://vjoystick.sourceforge.net/site/index.php/download-a-install/72-download)
  installato e configurato (almeno il device 1 attivo, con assi
  X, Y, Z, Rx, Ry e 6 pulsanti).

Per **compilare** dai sorgenti:

- Visual Studio 2022 (o solo i Build Tools 2022) con il workload "Desktop
  development with C++".
- CMake 3.20 o successivo.
- Connessione internet alla prima `cmake configure` (per scaricare Dear ImGui
  via FetchContent).

---

## Installazione (uso veloce)

1. Scarica l'ultima release pre-compilata dalla pagina
   [Releases](https://github.com/giuseppedesolda/dji-rc-to-vjoy/releases) di
   GitHub (oppure compila tu stesso, vedi sotto).
2. Installa il driver DJI e installa vJoy.
3. In **Configure vJoy** abilita il device 1 con almeno gli assi
   `X, Y, Z, Rx, Ry` e 6 pulsanti.
4. Collega il radiocomando DJI via USB e accendilo.
5. Avvia `dji-rc-to-vjoy.exe`.

---

## Compilazione dai sorgenti

Apri un *Developer Command Prompt for VS 2022* nella cartella del progetto e
lancia:

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

L'eseguibile finito si trova in `build\Release\dji-rc-to-vjoy.exe` e la DLL
necessaria (`vJoyInterface.dll`) viene copiata accanto automaticamente.

In alternativa puoi aprire `build\dji-rc-to-vjoy.sln` in Visual Studio e
buildare da lì (premi <kbd>F5</kbd> per debug o <kbd>Ctrl+Shift+B</kbd> per
build).

---

## Guida all'uso

### Connessione

1. Collega il radiocomando via USB e accendilo.
2. Avvia l'app: nel pannello in alto a sinistra, il dropdown "COM port"
   mostra la lista delle porte seriali rilevate (cerca quella che contiene
   "DJI USB Virtual COM"). Se non compare, premi **Refresh**.
3. Imposta "vJoy ID" sul device che hai configurato in vJoy (di default `1`).
4. Premi **Connect**. Lo stato passa a "Running" in verde.

Se vuoi che si connetta da solo all'avvio, attiva la checkbox
**Auto-start on launch**.

### Calibrazione

1. Assicurati che lo stato sia "Running".
2. Premi **Calibrate...** nel pannello "Profile".
3. **Step 1 — Center**: lascia gli stick fermi al centro e premi
   *Capture (1s)*. L'app campiona per un secondo e calcola lo zero medio per
   ogni asse.
4. **Step 2 — Range**: muovi entrambi gli stick a tutti gli estremi (cerchi
   completi, tutti e quattro gli angoli) e ruota la rotella della camera da
   un capo all'altro. Quando sei soddisfatto, premi *Done*.
5. Premi **Apply & save**: il profilo attivo viene salvato.

### Deadzone e inversione

Sotto la calibrazione c'è il pannello *Axis settings*: per ogni asse puoi
regolare la deadzone (zona morta intorno al centro, fino a 200 unità) e
attivare/disattivare l'inversione del segno.

> Nota: la rotella della camera ha `invert = true` di default per mantenere
> la stessa direzione del progetto originale. Togli la spunta se nel tuo
> simulatore va al contrario.

### Profili

- Crea un profilo nuovo: scrivi un nome (es. *AirSim*, *Heli-X*) nella
  casella e premi **New**.
- Cambia profilo attivo dal dropdown: il profilo precedente, se modificato,
  viene salvato automaticamente.
- **Save** salva manualmente il profilo corrente; quando vedi `(unsaved)` in
  giallo significa che ci sono modifiche non salvate.
- **Delete** elimina il profilo corrente (richiesta conferma).

I file dei profili sono in:
```
%APPDATA%\dji-rc-to-vjoy\profiles\<nome>.ini
```

### Tray

Premendo il pulsante minimizza (`_`) la finestra sparisce e compare l'icona
vicino all'orologio:
- **Click sinistro** sull'icona → ripristina la finestra.
- **Click destro** → menu con *Show* / *Quit*.

Mentre è in tray il bridge DJI → vJoy continua a funzionare normalmente,
quindi puoi giocare lasciando l'app nascosta.

---

## Risoluzione problemi

**La porta COM non compare**
Apri Gestione Dispositivi (Device Manager) e verifica che alla voce *Porte
(COM e LPT)* sia presente "DJI USB Virtual COM (COMx)". In caso contrario
reinstalla il driver DJI. Chiudi qualsiasi software DJI Assistant in
esecuzione: blocca la porta seriale.

**vJoy non si acquisisce**
Apri *Configure vJoy* e assicurati che il device che hai scelto sia abilitato
con almeno 5 assi (X, Y, Z, Rx, Ry) e 6 pulsanti.

**Gli stick non leggono ±1000 esatti**
Normale: ogni controller ha piccole variazioni meccaniche. Esegui una
calibrazione (passo 2) e l'app rimappa il range reale a -1000..+1000.

**Un asse risponde al contrario nel simulatore**
Spunta il checkbox *invert* del pannello *Axis settings*. Salva il profilo.

---

## Struttura del progetto

```
dji-rc-to-vjoy/
├── CMakeLists.txt          # build con FetchContent per ImGui
├── inc/                    # header vJoy
├── lib/amd64/              # vJoy import lib + DLL (Windows x64)
├── src/
│   ├── Main.cpp            # entry point WinMain
│   ├── App.cpp/h           # GUI ImGui + DX11 + system tray
│   ├── Controller.cpp/h    # worker thread DJI -> vJoy
│   ├── Serial.cpp/h        # COM port + auto-detect
│   ├── Joystick.cpp/h      # interfaccia vJoy
│   ├── Calibration.cpp/h   # profili e algoritmo di calibrazione
│   ├── Config.cpp/h        # persistenza in %APPDATA%
│   └── app.manifest        # DPI awareness, common controls v6
├── README.md
├── LICENSE                 # MIT (Giuseppe De Solda)
└── LICENSE-upstream        # Apache 2.0 (Matsemann, lavoro originale)
```

---

## Pubblicare il progetto su GitHub

Il repository locale è già inizializzato con il primo commit. Per pubblicarlo:

1. Crea un repository **vuoto** su [github.com](https://github.com/new) con
   nome `dji-rc-to-vjoy` (lascia non spuntate le caselle "Initialize with
   README", "Add .gitignore" e "Add a license", altrimenti GitHub crea un
   commit iniziale che andrebbe in conflitto).
2. Dalla cartella del progetto, collega il remote e fai push:

```
git remote add origin https://github.com/<tuo-utente>/dji-rc-to-vjoy.git
git branch -M main
git push -u origin main
```

> Sostituisci `<tuo-utente>` con il tuo nome utente GitHub. Nel README ho
> usato `giuseppedesolda` come placeholder negli URL: aggiornalo se il tuo
> profilo è diverso.

---

## Licenza

Questo fork è rilasciato sotto licenza [MIT](LICENSE) © 2026
**Giuseppe De Solda**.

Il lavoro originale di Matsemann è rilasciato sotto Apache License 2.0; il
testo della licenza originale è conservato in [LICENSE-upstream](LICENSE-upstream)
e continua ad applicarsi alle porzioni di codice derivate dall'upstream.

---

## Crediti

- [Matsemann](https://github.com/Matsemann/mDjiController) — progetto
  console originale e reverse engineering del protocollo seriale del DJI
  Phantom.
- [Dear ImGui](https://github.com/ocornut/imgui) di Omar Cornut — libreria
  GUI immediate-mode.
- [vJoy](http://vjoystick.sourceforge.net) — driver del joystick virtuale.

Per altri modelli di radiocomando DJI vedi i fork citati nell'upstream:

- DJI Mavic Mini: [justin97530/miniDjiController](https://github.com/justin97530/miniDjiController)
- DJI Mini 2: [usatenko/DjiMini2RCasJoystick](https://github.com/usatenko/DjiMini2RCasJoystick)
- DJI Phantom 3: [mishavoloshchuk/mDjiController](https://github.com/mishavoloshchuk/mDjiController)
- DJI Mavic 3 (RC-N1): [IvanYaky/DJI_RC-N1_SIMULATOR_FLY_DCL](https://github.com/IvanYaky/DJI_RC-N1_SIMULATOR_FLY_DCL)
