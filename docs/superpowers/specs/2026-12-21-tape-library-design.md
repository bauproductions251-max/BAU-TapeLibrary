# B.A.U — TAPE LIBRARY: diseño

Fecha: 2026-12-21. Fuente de requisitos: brief original del usuario (attachment.txt). Este documento fija el enfoque aprobado; el brief sigue siendo la referencia para la lista completa de efectos, presets y controles.

## Intención y por qué

Un plugin de efectos VST3 para Windows (FL Studio y Ableton Live) que se sienta como una colección física de casetes de 1998–2003 y no como un plugin con perillas. El usuario lo quiere como producto real de la marca B.A.U, y pidió explícitamente que **parezca algo real**: la interfaz debe leerse como objetos manufacturados (plástico, metal, papel impreso), no como gráficos planos.

## Objetivos

- 8 efectos con DSP real (reverb, delay, chorus, saturación, tape wow, radio filter, phaser, flanger) más un EQ simple para el preset OLD RADIO.
- Interfaz de tres zonas: caja de efectos (izquierda), deck de casete (centro), caja de presets (derecha).
- Arrastrar casetes al deck para cargar efectos o presets completos; cadena de varios efectos.
- Parámetros con APVTS, automatizables desde el host, estado persistente.
- Entrega: proyecto CMake/JUCE, workflow de GitHub Actions que compila el VST3 para Windows y lo empaqueta en ZIP, e instrucciones de instalación.

## No objetivos

- Formatos distintos de VST3 (sin AU, AAX ni CLAP).
- Otras plataformas que Windows x64 para la build oficial.
- Sistema de presets de usuario con carpetas (basta guardar y cargar el estado del plugin).

## Anti-objetivos (fallaría aunque compile)

- Que parezca un plugin moderno plano, con perillas grandes genéricas o neón.
- Que el DSP sea un placeholder o que el audio thread asigne memoria o bloquee.
- Declarar "probado en FL Studio/Ableton" sin haberlo probado.

## Restricciones

- El entorno de trabajo es Linux (g++ 13, clang, cmake 3.28); no hay MinGW, Visual Studio ni JUCE preinstalado. No puedo producir el `.vst3` de Windows desde acá.
- JUCE se obtiene con CMake FetchContent (requiere que el workspace llegue a GitHub; se verifica al empezar).
- Licencia de JUCE: el usuario debe elegir la suya (AGPL/comercial) si distribuye; se documenta en el README.
- Los recursos de la galería WebKnobMan solo se usarían si son CC0 o CC BY; no se usarán por defecto (ver Approaches).

## Approaches considerados

1. **Todo dibujado por código con `juce::Graphics` (elegido).** Casetes, cajas, deck, LCD y texturas procedurales (gradientes, ruido, brillos, sombras). Control total, sin problemas de licencia, resizable sin pérdida. Costo: el realismo depende de un buen trabajo de render.
2. **Imágenes pregeneradas/escaneadas como assets.** Más fotorrealista a priori, pero no hay forma de generarlas acá, aumenta el tamaño del plugin y complica el escalado.
3. **Mezcla: código para los objetos grandes y tiras de WebKnobMan para los controles chicos.** Útil solo si un control concreto queda mal dibujado; se deja como opción posterior y solo con licencias CC0/CC BY.

Elegido: 1, con la puerta abierta a 3 para controles puntuales. (El usuario aprobó el enfoque general; la elección entre 1 y 3 es decisión mía, no suya.)

## Diseño

### DSP

- Un motor por efecto en `Source/DSP/*.h`, con `prepare(sampleRate, maxBlock, numChannels)`, `reset()` y `process(AudioBuffer&)`.
- Reverb: `juce::dsp::Reverb`. Delay: línea propia con feedback y filtro. Chorus y flanger: delay modulado por LFO con interpolación. Saturación: waveshaper (tanh) con tono y mezcla. Tape wow: modulación lenta de un delay corto. Radio filter: band-pass. Phaser: etapas all-pass. EQ: filtros IIR para OLD RADIO.
- Parámetros suavizados (`SmoothedValue`), buffers reservados en `prepare`, sin asignaciones ni locks en `processBlock`.
- Cadena de hasta N slots (N=4 propuesto): cada slot guarda un tipo de efecto y sus parámetros. Los cambios de tipo desde la UI pasan al audio thread mediante estructuras atómicas/lock-free.
- Todos los parámetros de todos los efectos existen en el APVTS con IDs estables (`slot1_type`, `slot1_p1`…); la UI les da nombres según el efecto cargado.

### Presets

- `PresetManager.h` define los 8 presets del brief como cadenas con valores de parámetros concretos. Cargar un preset reemplaza la cadena completa.
- Mapeo de los pedidos ambiguos: "Filter" de EMPTY ROOM = radio filter; "EQ" de OLD RADIO = el EQ simple.

### Interfaz (criterio: que parezca real)

- Casetes: carcasa translúcida con reflejos, tornillos, ventana con carretes y cinta visible, etiqueta impresa con número, nombre y tipografía chica retro, color propio por efecto.
- Cajas: estuche de plástico con bisagra, tapa que se abre con animación y sombra proyectada.
- Deck: panel de metal plateado cepillado, relieves y biseles, botones PLAY/STOP/EJECT con recorrido, slot de inserción, LCD con retroiluminación y tipografía de segmentos, contador de cinta.
- Materiales procedurales: ruido fino para plástico/metal, brillos especulares con gradientes, oclusión ambiental con sombras suaves, desgaste leve.
- Animaciones con `juce::Timer`/`ComponentAnimator` en el hilo de UI: apertura de caja, hover, arrastre, inserción y expulsión, cambios del LCD. Los carretes giran mientras está en PLAY.
- Controles: perillas chicas con estilo de panel de equipo de los 90, y las que correspondan al efecto cargado (SIZE/DECAY/MIX/DAMPING, etc.).
- Resizable con relación de aspecto fija y escalado de todo el render.
- Drag-and-drop con `DragAndDropContainer`/`DragAndDropTarget`: el casete arrastrado se dibuja como imagen, el deck resalta al pasar por encima.

### Estructura

Según el brief (`Source/`, `DSP/`, `UI/`, `Presets/`), más `CMakeLists.txt`, `.github/workflows/windows-vst3.yml`, `tests/` (test offline del DSP) y `README.md` con instalación en Windows.

### Build y verificación

- Test offline en Linux (sin JUCE GUI): cada motor procesa impulsos y senos a 44.1/48/96 kHz sin NaN, sin explosiones de feedback y con la mezcla correcta; se compila lo que se pueda de JUCE en Linux (módulos de DSP) para comprobar la sintaxis.
- El workflow de GitHub Actions compila en `windows-latest` con MSVC y sube el ZIP con el `.vst3`.
- Lo que queda sin probar desde acá se declara: la UI en pantalla, el arrastre real, la carga en FL Studio y Ableton, y la apariencia final.

## Decidido por el usuario

- Tres zonas de interfaz, 8 efectos, 8 presets, estética 1998–2003 y paleta del brief.
- Que parezca algo real.

## Decidido por mí (marcar si no gustan)

- Todo dibujado por código; sin assets externos por defecto.
- Cadena de 4 slots; EQ simple para OLD RADIO; "Filter" = radio filter.
- GitHub Actions como vía de build en Windows (el usuario no confirmó si tiene PC con Visual Studio).
- Pruebas DSP offline en Linux como única verificación automática.

## Decisiones añadidas tras la revisión (mías)

- **Cadena en el deck:** el deck muestra hasta 4 bahías de casete en fila; la seleccionada se ve insertada en la bahía principal, con su LCD y sus controles. Clic en una bahía la selecciona.
- **Soltar un efecto:** sobre una bahía concreta, reemplaza ese slot; sobre la bahía principal, ocupa el primer slot libre, y si la cadena está llena reemplaza el seleccionado. Nunca se rechaza un drop.
- **EJECT:** saca el slot seleccionado (con animación) y la cadena se compacta.
- **Preset:** reemplaza toda la cadena y selecciona el slot 1; un preset de 2 efectos llena 2 bahías.
- **EQ de OLD RADIO:** aparece como un casete "EQ 09" solo cuando lo trae un preset; no está en la caja de efectos.
- **PLAY/STOP:** STOP deja pasar el audio sin efectos (bypass con crossfade de ~20 ms); PLAY los activa. Es un parámetro `play` del APVTS, automatizable y guardado con el estado. Arranca en PLAY para que al insertar un casete se oiga de inmediato. Una cadena vacía es passthrough. El indicador del LCD muestra ACTIVE o BYPASS según ese estado.

## Para el que construye

- Detalles de cada algoritmo (coeficientes, rangos, curvas), valores exactos de los presets y la composición visual fina quedan a criterio del builder, respetando lo anterior.
