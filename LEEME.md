# VocalPaint 0.1 (motor + Backverb)

## Compilar en Windows
Requiere Visual Studio 2022 ("Desarrollo para escritorio con C++"), CMake y Git.

    cmake -B build
    cmake --build build --config Release

Sin instalar nada: sube la carpeta a un repositorio de GitHub y descarga el artefacto
"VocalPaint-VST3" desde la pestaña Actions.

## Instalar
Copia `VocalPaint.vst3` (carpeta completa) a `C:\Program Files\Common Files\VST3\`.
En Live 12: Settings > Plug-Ins > activa la carpeta VST3 del sistema > Rescan.

## Probar
1. Inserta VocalPaint en la pista vocal.
2. Activa Capture, da Play en Live, graba el fragmento y desactiva Capture.
3. Ajusta Inicio (segundos desde el comienzo de la captura) y Duracion sobre una palabra.
4. Reproduce el mismo tramo: oiras la voz con el Backverb.

## Limites de esta version
- Interfaz generica (sin forma de onda) y un solo evento.
- La captura (max. 120 s) NO se guarda con el proyecto.
- Si mueves el clip o saltas en bucle, puede hacer falta recapturar.
- Licencia de JUCE: revisala antes de distribuir.

## Diseno de la interfaz (siguiente fase)
    [ marca ] [Capture] [Play] [Solo | With Song]     [Undo][Redo][Clear][BPM][Exportar]
    [Backverb][Stutter][Throw][Deep][High][Tape stop][Doubler]
    [ regla en compases ------------------------------------------------------ ]
    [ forma de onda + transitorios + bloques de color arrastrables ----------- ]
    [ controles del evento seleccionado ]          [Escuchar][Duplicar][Borrar]
Fondo #0E0A18, acento violeta #9B6CFF, un color por efecto, ventana redimensionable.

## Orden previsto
Editor y eventos multiples > Stutter > Throw > Deep/High > Tape stop > Doubler > exportar.
