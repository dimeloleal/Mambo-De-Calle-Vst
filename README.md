# Mambo de Calle (VST3, JUCE 8)

## Arquitectura
- `Source/Generator.h`: motor musical (C++ puro).
- `Source/MidiExport.h`: archivos MIDI.
- `Source/Plugin.h`: reloj de FL Studio, salida MIDI, piano de prueba, guardado.
- `Source/Editor.h`: interfaz (controles | portada | controles).
- `tests/make_library.cpp`: prueba del motor y biblioteca de 500 patrones.

## Cómo genera
Cada sección tiene celdas rítmicas propias de medio compás. Se arma una frase de 2 compases que se
repite, con respuesta cada 4. El mambo añade densidad y relleno; el verso deja espacio. Los acordes
usan inversiones cercanas. La síncopa anticipa el acorde siguiente. La semilla cambia el ritmo sin
tocar tonalidad ni progresión.

## Compilar en Windows
1. Instala Visual Studio 2022 Community (carga "Desarrollo para el escritorio con C++"), CMake y Git.
2. En esta carpeta: `cmake -B build -A x64`
3. `cmake --build build --config Release` (la primera vez descarga JUCE).
4. Copia la carpeta `Mambo de Calle.vst3` de `build/MamboDeCalle_artefacts/Release/VST3/` a
   `C:\Program Files\Common Files\VST3\`.

Sin instalar nada: sube el proyecto a GitHub, abre Actions > "VST3 Windows" y descarga el resultado.

## Etapas de prueba
1. Motor: `cmake --build build --config Release --target make_library` y ejecútalo.
2. Audio: abre la versión Standalone y pulsa Reproducir.
3. FL Studio: Options > Manage plugins > Find installed plugins. Añade Mambo de Calle y pulsa Play.
4. MIDI: arrastra el botón al Piano roll, o usa Exportar MIDI.

## Piano externo en FL Studio
En el engranaje del wrapper de Mambo de Calle, pon "MIDI output port" en 1. En el otro piano,
pon "MIDI input port" en 1 (dentro de Patcher también puedes conectar el cable MIDI).
Para que solo suene el piano externo, baja el volumen del canal de Mambo de Calle.

## Alternativas
Si FL Studio no acepta el arrastre, exporta el MIDI y arrastra el archivo desde el Explorador.
Los controles no están expuestos todavía para automatización.
Introducción y Final se repiten en bucle durante la reproducción: para usarlos una vez, pasa su MIDI a la playlist.
