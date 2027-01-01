# Hawai 100F nativo

Versión nativa (C++/JUCE) del sinte web: VST3 y programa para Windows con ASIO. Android más adelante.

Etapa actual: motor nativo, pedalera y RV-4; panel JUCE interactivo en ajuste visual, con 18 faders, 10 selectores, control RANGE de 7 posiciones y teclado de 37 teclas. La validación visual/funcional final queda pendiente de compilación.

Los efectos ejecutan el mismo código que la web (`web/`), sobre las piezas de audio reescritas en C++ (`src/fx/`).
Para traer cambios de la web: `node tools/bundle.mjs <repo-web>`.
Las perillas de los efectos se guardan con el proyecto, pero todavía no se pueden automatizar desde el DAW.

## Instalar
- `Hawai100F.exe`: se abre directo. En *Options > Audio/MIDI settings* elegí ASIO y tu teclado MIDI.
- VST3: descomprimí el zip y copiá `Hawai 100F.vst3` en `C:\Program Files\Common Files\VST3`.

## Comparar el sonido con la web
    tsx tools/gen.mts <repo-web>            # regenera presets
    tsx tests/reference.mts <repo-web> ref.f32
    g++ -O2 -std=c++17 tests/render.cpp -o render && ./render ref.f32

## Licencias
JUCE se usa bajo AGPLv3 o la licencia de JUCE; revisarlo antes de distribuir el programa.
