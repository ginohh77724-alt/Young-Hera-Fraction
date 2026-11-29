# YH - Drill Fraction - Guía para Windows y FL Studio

## 1. Instalar lo necesario (una sola vez)
1. **Visual Studio 2022 Community** (gratis). En el instalador marca **"Desarrollo de escritorio con C++"**. Ya incluye CMake.
2. **Git para Windows** (https://git-scm.com). CMake lo usa para descargar JUCE solo.

## 2. Compilar
1. Descomprime esta carpeta, por ejemplo en `C:\YH-Drill-Fraction`.
2. Menú Inicio > escribe **"Developer PowerShell for VS 2022"** y ábrelo.
3. Copia y pega, una línea a la vez:
```
cd C:\YH-Drill-Fraction
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
La primera vez descarga JUCE y tarda entre 10 y 25 minutos. Es normal.

## 3. Instalar en FL Studio
1. El plugin queda en:
   `build\YHDrillFraction_artefacts\Release\VST3\YH - Drill Fraction.vst3`
2. Copia esa carpeta/archivo a `C:\Program Files\Common Files\VST3\`
3. En FL Studio: **Options > Manage plugins > Find installed plugins** (Start scan).
4. **Add > YH - Drill Fraction** (aparece como instrumento).
Si quieres probarlo sin FL: `build\YHDrillFraction_artefacts\Release\Standalone\YH - Drill Fraction.exe`.

## 4. Género, subgénero y entrenamiento con MIDIs
- **GENRE / SUBGENRE**: elige el estilo. Cambia la progresión, los acordes, la melodía, el bajo y el groove de los drums. Al cambiar de subgénero se ajustan también el swing y el BPM interno (Standalone) a valores típicos del estilo.
- **KEY / SCALE**: en `Auto` el estilo elige. También puedes fijar la tonalidad y la escala (Minor, Dorian, Harmonic Minor, Phrygian).
- Cada GENERATE crea 4 compases: progresión de 4 acordes, pregunta melódica en los compases 1-2 y respuesta variada (transposición, inversión parcial o repetición) en los 3-4, que termina en tónica o quinta.
- **TRAIN MELODY MIDIs / TRAIN DRUMS MIDIs**: elige una carpeta con archivos `.mid` del subgénero seleccionado. El plugin aprende y guarda un modelo JSON en `%APPDATA%\YH - Drill Fraction\models`. Hay un modelo de melodía y uno de drums por subgénero.
  - Melodía: usa la pista con el registro más agudo (mínimo 6 notas) y aprende saltos entre grados de la escala, ritmo en 16 pasos, densidad y rango.
  - Drums: lee el canal 10 (o todo el archivo si no hay canal 10) y aprende dónde cae cada instrumento y con qué fuerza.
- **STYLE AI / TRAINED %**: 0% = solo reglas del estilo, 100% = lo aprendido de tus MIDIs. Sin modelo entrenado no tiene efecto.
- Cada sección tiene además un cuadro **MIDI DRAG** para arrastrar el loop como `.mid`.

## 5. Cómo usarlo
- **LOAD DRUM KIT / BASS KIT / LOAD SOUNDS**: elige una carpeta con tus samples (.wav, .aif, .flac).
  - Batería: se clasifica por el nombre del archivo (kick, clap/snare, hat, open, perc). Lo que no se reconozca va a perc.
  - Bass y Melody: si el nombre incluye la nota (ej. `Sub_A1.wav`, `Pad_C3.wav`) se afina bien. Sin nota se asume C2 (bass) y C4 (melody). Convención C4 = nota 60.
- **GENERATE**: crea un patrón nuevo de ritmo, bajo y melodía que nunca repite uno anterior. Cambia también los samples sin repetir el último.
- **AUTO GENERATE**: genera uno nuevo cada 1, 2, 4 u 8 loops.
- El generador suena con el transporte de FL (Play). Dentro del DAW usa el tempo de FL; el knob BPM es solo para el Standalone.
- **EXPORT WAV OR DRAG TO PATTERN** (uno por sección): clic = guarda un WAV de 2 compases, listo para loop. Arrastrar = suelta el WAV en la Playlist. Los stems salen sin procesar (antes del bus).
- **Bus**: Fusion (Limpio / Vintage / Punch, Mix 1-100, Drive, Density), SSL EQ y SSL Bus Compressor con medidor GR. Arrastra la cabecera de un módulo para cambiar el orden.
- **MIDI TO PIANO ROLL**: al activarlo, el generador interno se silencia y solo suena lo que toques desde el Piano Roll:
  - Bass: notas C2 a B3
  - Batería: C4 kick, D4 clap, E4 hat cerrado, F4 hat abierto, G4 perc
  - Melody: C5 en adelante
  (nombres de nota según FL Studio, donde C5 = nota 60)
- Los patrones duran 4 compases. Los hi-hat rolls usan semicorcheas (no hay rejilla más fina), y los arpegios de Dark Trap van en corcheas.

## Si algo falla
Copia el mensaje de error completo y pégalo en el chat.
