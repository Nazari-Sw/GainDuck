#pragma once

#include <juce_core/juce_core.h>
#include <cmath>

// Curvas de ducking de GainDuck (Nazari Software).
// Cada curva recibe t en [0, 1] (posición dentro del ciclo) y devuelve la
// ganancia relativa: 0 = volumen totalmente bajado, 1 = volumen normal.
namespace gd
{
inline float smooth (float e0, float e1, float x)
{
    x = juce::jlimit (0.0f, 1.0f, (x - e0) / (e1 - e0));
    return x * x * (3.0f - 2.0f * x);
}

inline const juce::StringArray& curveNames()
{
    static const juce::StringArray names { "Classic Pump", "Hard Cut", "Soft Swell", "Snap",
                                           "Long Tail", "Gate", "Double", "Linear" };
    return names;
}

inline float curveGain (int curve, float t)
{
    if (t >= 1.0f) return 1.0f;
    if (t < 0.0f)  t = 0.0f;

    switch (curve)
    {
        case 0:  return smooth (0.0f, 0.8f, t);                                     // Classic Pump
        case 1:  return smooth (0.22f, 0.30f, t);                                   // Hard Cut
        case 2:  return t * t;                                                       // Soft Swell
        case 3:  return 1.0f - std::pow (1.0f - t, 5.0f);                            // Snap
        case 4:  return (1.0f - std::exp (-4.0f * t)) / (1.0f - std::exp (-4.0f));   // Long Tail
        case 5:  return t < 0.48f ? 0.0f : smooth (0.48f, 0.52f, t);                 // Gate
        case 6:                                                                      // Double
            if (t < 0.5f) return smooth (0.0f, 0.4f, t);
            return 1.0f - 0.6f * smooth (0.5f, 0.515f, t) * (1.0f - smooth (0.52f, 0.85f, t));
        default: return t;                                                           // Linear
    }
}

inline const juce::StringArray& rateNames()
{
    static const juce::StringArray names { "1/1", "1/2", "1/4", "1/8", "1/16", "1/4 T", "1/8 T", "1/4 D" };
    return names;
}

inline double rateInBeats (int index)
{
    static const double beats[] { 4.0, 2.0, 1.0, 0.5, 0.25, 2.0 / 3.0, 1.0 / 3.0, 1.5 };
    return beats[juce::jlimit (0, 7, index)];
}
} // namespace gd
