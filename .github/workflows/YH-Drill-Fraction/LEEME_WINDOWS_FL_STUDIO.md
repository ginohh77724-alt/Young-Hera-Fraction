# YH - Drill Fraction (Deep House) - Guía para Windows y FL Studio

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

## 4. Cómo usarlo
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

## Si algo falla
Copia el mensaje de error completo y pégalo en el chat.
