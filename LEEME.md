# THE MANAGER STUDIO MASTER

## Compilar en Windows 10/11 (x64)
1. Instala Visual Studio 2022 ("Desarrollo para escritorio con C++"), CMake y Git.
2. En "x64 Native Tools Command Prompt", dentro de esta carpeta:

       cmake -B build -G "Visual Studio 17 2022" -A x64
       cmake --build build --config Release

3. Copia `build\TMSM_artefacts\Release\VST3\THE MANAGER STUDIO MASTER.vst3`
   a `C:\Program Files\Common Files\VST3` y vuelve a escanear en tu DAW.

## Estructura
`Dsp.h` medición, `PluginProcessor` audio, parámetros y presets, `PluginEditor` interfaz.

## Pendiente
Inglés, comparación A/B, referencia desde archivo de audio, pantalla de configuración,
edición manual de meta y límite (hoy vía presets o automatización del DAW) e instalador.

## Antes de publicar
Valida con pluginval y con las señales de prueba EBU Tech 3341. Revisa la licencia de JUCE.
