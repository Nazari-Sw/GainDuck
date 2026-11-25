# GainDuck — by Nazari Software

Plugin VST3 de sidechain / ducking de volumen. Baja el volumen de la pista siguiendo una curva cada vez que entra el bombo (o al ritmo del tempo), para dejar espacio al kick.

## Controles

| Control | Qué hace |
|---|---|
| **Curvas** (8) | Classic Pump, Hard Cut, Soft Swell, Snap, Long Tail, Gate, Double, Linear |
| **Trigger** | `Tempo Sync`: sigue el tempo del DAW (necesita el transporte en play) · `MIDI Note`: cada nota MIDI reinicia la curva · `Audio Sidechain`: lo dispara el audio de otra pista (p. ej. el bombo) |
| **Rate** | Duración de un ciclo: 1/1, 1/2, 1/4, 1/8, 1/16, tresillos (T) y con puntillo (D) |
| **Band** | `Full Range`, `Lows Only` (solo baja los graves, ideal para bajos) o `Highs Only` |
| **Depth** | Cuánto baja el volumen (0–100 %) |
| **Smooth** | Duración del fundido anti-click (en Tempo Sync la bajada empieza antes del golpe para llegar al fondo justo a tiempo) |
| **Length** | Comprime la curva dentro del ciclo (más corto = el volumen vuelve antes) |
| **Offset** | Adelanta o atrasa la curva (solo en Tempo Sync) |
| **Threshold** | Sensibilidad del disparo por audio (solo en Audio Sidechain) |
| **Crossover** | Frecuencia de corte entre graves y agudos (en Lows/Highs Only) |
| **Output** | Ganancia de salida |

Doble clic en una perilla la vuelve a su valor por defecto.

### Uso del sidechain de audio
1. Pon GainDuck en la pista que quieres que "bombee" (bajo, pads…).
2. Elige **Trigger → Audio Sidechain**.
3. En tu DAW, envía la pista del bombo a la entrada sidechain de GainDuck (en Ableton: menú de sidechain del plugin; en FL Studio: enrutar el mixer del kick al mixer de GainDuck como sidechain; en Reaper: canales 3/4 de la pista).
4. Ajusta **Threshold** hasta que la curva se dispare con cada golpe.

## Compilar

Requisitos: CMake 3.22+ y un compilador C++17.
- **Windows:** Visual Studio 2022 (con "Desarrollo de escritorio con C++")
- **macOS:** Xcode / Command Line Tools
- **Linux:** g++ y las librerías de desarrollo de ALSA, X11 y FreeType

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

La primera vez CMake descarga JUCE automáticamente. El plugin queda en:
`build/GainDuck_artefacts/Release/VST3/GainDuck.vst3`

### Compilar automáticamente en GitHub
Sube esta carpeta a un repositorio de GitHub. El workflow en `.github/workflows/build.yml` compila GainDuck para **Windows, macOS y Linux** en cada push; los `.vst3` se descargan desde la pestaña **Actions → (la ejecución) → Artifacts**.

## Instalar

Copia la carpeta `GainDuck.vst3` a:
- **Windows:** `C:\Program Files\Common Files\VST3\`
- **macOS:** `/Library/Audio/Plug-Ins/VST3/` (si macOS lo bloquea: `xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/GainDuck.vst3`)
- **Linux:** `~/.vst3/`

Después vuelve a escanear plugins en tu DAW. Aparece como **GainDuck** del fabricante **Nazari Software**.

## Personalizar
- Logo: `Resources/logo.png` (PNG con transparencia)
- Curvas: `Source/Curves.h`
- Interfaz: `Source/PluginEditor.cpp`
- Versión, nombre y fabricante: `CMakeLists.txt`

GainDuck usa JUCE (https://juce.com). Para distribuirlo comercialmente revisa la licencia de JUCE (AGPLv3 o licencia comercial) y la licencia del SDK de VST3 de Steinberg.

© 2026 Nazari Software
