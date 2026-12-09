# THROWBACK — Sekko's Lab

Efecto de memoria y degradación vintage (VST3 para el mixer, como RC-20 o ToneFLX).
THROWBACK escucha lo que entra, guarda fragmentos ("memorias") y los devuelve más tarde,
cada vez más gastados: cinta, deriva de pitch, saturación, cortes, bit-crush. El audio
original (dry) pasa siempre al 100 %; MIX solo controla cuánta memoria se suma encima.

## Instalación (Windows)

1. Descarga `Throwback-x.y.z-Windows-Setup.exe` (pestaña **Actions** → último build → *Artifacts*, o en *Releases*).
2. Ejecútalo. Instala:
   - `C:\Program Files\Common Files\VST3\Throwback.vst3`
   - la app independiente en `C:\Program Files\Throwback`
3. En FL Studio: *Options → Manage plugins → Find more plugins*. Cárgalo en un slot del **Mixer**.

Los presets de usuario se guardan en `Documentos\THROWBACK\Presets`.

## Controles

| Control | Qué hace |
|---|---|
| **BACKIFIER** (knob grande) | Macro global de degradación. Cuanto más alto, más rápido envejecen las memorias. La chica se columpia más y caen hojas. |
| **AMOUNT** | Frecuencia y nivel de los recuerdos. Más pájaros en el cuadro. |
| **MIX** | Envío de las memorias (el dry no cambia). Brotan flores. |
| **Línea de pitch** (abajo a la derecha) | ±12 semitonos, solo para las memorias. Doble clic = 0. |
| **FREEZE** | Deja de capturar; las memorias siguen evolucionando. |
| **CLEAR** | Borra la memoria. Doble clic para confirmar ("¿SEGURO?"). |
| **ADVANCED** | Perfil, comportamiento, timing (Sync 1/4–1/32 o Free), generaciones, recortes de degradación (incluye low-cut y dynamic drift), BLUR, captura, voces, colisiones y salida. |
| **Nombre del preset** | Clic para abrir la librería: Factory (100), User, Favoritos, búsqueda. |
| **Save** (abajo a la izquierda) | Save / Save As. Clic derecho en un preset de usuario: Rename / Delete. |
| **Esquina inferior derecha** | Arrastra para redimensionar; clic para elegir tamaño (75–200 %). |

Las generaciones nacen al reproducir una memoria y por re-grabación probabilística, nunca solo por tiempo.
Al parar el transporte las memorias se desvanecen pero se conservan, y se guardan con el proyecto.

## Compilar

Requisitos: CMake ≥ 3.22, Visual Studio 2022 (o Ninja + MSVC). JUCE 8.0.4 se descarga solo.

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Throwback_VST3 Throwback_Standalone tbtest
build\tbtest_artefacts\Release\tbtest.exe Resources\factory_presets.json 20
```

`tbtest` pasa los 100 presets por el motor y comprueba que no haya NaN, picos, ni que se toque el dry con MIX = 0.
GitHub Actions (`.github/workflows/build-windows.yml`) hace todo esto y genera el instalador con Inno Setup.
Para publicar una versión: crea un tag `v1.0.0`.

## Estructura

```
Source/DSP       Motor: MemoryEngine, Degradation, BlurReverb, parámetros
Source/Presets   PresetManager (factory + usuario + favoritos)
Source/Plugin    Processor y editor
Source/UI        Cuadro animado, knobs de madera, panel avanzado, librería
Resources        Pintura, marco, knobs, flores, fuentes, factory_presets.json
tools            make_presets.py, tbtest, tbsnap (capturas de la UI)
installer        Script de Inno Setup
```

## Créditos y licencias

© Sekko's Lab. Uso personal.
Fuentes: Monsieur La Doulaise y Cormorant Garamond — SIL Open Font License 1.1.
Framework: JUCE 8 (licencia JUCE / AGPLv3).
