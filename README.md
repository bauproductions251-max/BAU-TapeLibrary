# B.A.U TAPE LIBRARY

Plugin de efectos VST3 para Windows (FL Studio y Ableton Live). La interfaz es una colección de casetes:
a la izquierda la caja de efectos, en el centro el deck, a la derecha la caja de presets.

- Abrís una caja haciendo clic en su tapa o en su cabecera.
- Arrastrás un casete al deck. Un casete de efecto se suma a la cadena (hasta 4); un casete de preset reemplaza la cadena entera.
- Las 4 bahías del deck muestran la cadena; clic en una para editar sus controles. EJECT saca el casete seleccionado.
- PLAY activa los efectos, STOP deja pasar el audio sin efectos (con un fundido corto, sin clics).

## Efectos y presets

Efectos: REVERB 01, DELAY 02, CHORUS 03, SATURATION 04, TAPE WOW 05, RADIO FILTER 06, PHASER 07, FLANGER 08.
El EQ 09 solo aparece dentro del preset OLD RADIO.

Presets: MIDNIGHT (Reverb + Delay), OLD RADIO (Saturation + EQ), DREAM (Chorus + Reverb),
DARK VOCAL (Delay + Saturation), LOST MEMORY (Tape Wow + Reverb), BLUE HOUR (Chorus + Delay),
EMPTY ROOM (Reverb + Radio Filter), BROKEN SIGNAL (Saturation + Radio Filter).

## Instalar en Windows

Con el plugin ya compilado (carpeta `BAU TAPE LIBRARY.vst3`):

1. Copiá la carpeta `BAU TAPE LIBRARY.vst3` a `C:\Program Files\Common Files\VST3\`
   (o ejecutá `scripts\install_windows.bat` como administrador).
2. **FL Studio:** Options > Manage plugins > Find installed plugins.
3. **Ableton Live:** Preferences > Plug-ins, activá "Use VST3 System Folders" y tocá Rescan.

## Conseguir el VST3 compilado

### Opción A: GitHub Actions (no necesitás instalar nada)

1. Subí esta carpeta a un repositorio de GitHub.
2. Pestaña **Actions** > **Windows VST3** > **Run workflow** (también corre solo en cada push).
3. Cuando termina, bajá el artefacto `BAU-TAPE-LIBRARY-win64-vst3` (un ZIP con el `.vst3`).

### Opción B: compilar en tu PC

Necesitás Visual Studio 2022 (carga de trabajo "Desarrollo para el escritorio con C++"), CMake y conexión a internet
(CMake descarga JUCE 8.0.6 la primera vez).

```
scripts\build_windows.bat
```

Eso genera la solución de Visual Studio en `build\BAU_TapeLibrary.sln` y compila el plugin en
`build\BAU_TapeLibrary_artefacts\Release\VST3\BAU TAPE LIBRARY.vst3`.

## Estructura

```
Source/
  PluginProcessor.*      parámetros (APVTS), cadena de efectos, PLAY/STOP, estado
  PluginEditor.*         ventana: tres zonas, escalado, arrastre entre ellas
  DSP/                   un motor por efecto + EffectChain (4 slots) + EffectFactory
  UI/                    Cassette, CassetteBox, TapePlayer, LCDDisplay, EffectControls,
                         DeckModel (reglas del deck), Materials (metal, plástico, tornillos)
  Presets/PresetManager.h  los 8 presets con todos sus valores
tests/                   pruebas automáticas (DSP, cadena, procesador, presets, lógica del deck, render)
scripts/                 build_windows.bat, install_windows.bat
.github/workflows/       compilación de Windows en GitHub Actions
```

Los parámetros son `slot1_type` ... `slot4_type`, `slot{n}_p1` ... `slot{n}_p4` y `play`; todos son automatizables
desde el host.

## Pruebas

```
cmake -S . -B build -DBAU_BUILD_PLUGIN=OFF
cmake --build build --target dsp_tests
./build/tests/dsp_tests
```

Para guardar imágenes de la interfaz renderizadas sin pantalla: definí `BAU_PREVIEW_DIR` con una carpeta antes de correr las pruebas.

## Licencias

JUCE tiene licencia dual (AGPLv3 o comercial). Para distribuir el plugin necesitás elegir una y cumplirla; revisá
las condiciones vigentes en la web de JUCE antes de vender o publicar una versión cerrada.

## Qué está probado y qué no

Probado (en Linux, en la máquina de desarrollo):

- 83 pruebas automáticas: los 9 efectos en 44.1/48/96 kHz, mono y estéreo, bloques de 1, 7 y 512 muestras, con todos los mandos al mínimo y al máximo (sin NaN ni explosiones); los 8 con control MIX dejan la señal intacta con MIX en 0 en todas esas configuraciones;
  ausencia de saltos al cambiar de cassette, al hacer PLAY/STOP; escritura de parámetros hacia el host (en gestos, tipo al final);
  cadena, procesador, estado corrupto, presets, reglas de arrastre del deck y render de la interfaz sin pantalla.
- El plugin completo compila como VST3 en Release sin avisos propios.
- `pluginval` 1.0.4 pasa en el nivel 5 y en el nivel 10 (el más estricto) sobre ese build de Linux: abre el editor, procesa audio,
  guarda y restaura estado, automatiza y recibe valores aleatorios en los parámetros.

**No probado** (necesita Windows o una persona):

- La compilación en Windows. El workflow está escrito pero no se ejecutó.
- La carga y el uso real en FL Studio y Ableton Live.
- El arrastre con el ratón en una ventana real y las animaciones en movimiento (solo se revisaron imágenes fijas).
- El sonido a oído. Las pruebas comprueban propiedades numéricas, no si te gusta cómo suena cada preset.
- El consumo de CPU.
