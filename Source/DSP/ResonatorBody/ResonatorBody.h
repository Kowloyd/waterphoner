#pragma once
// ENGINE 2: steel bowl. Mode 0 is the air cavity (Helmholtz), the others are clamped circular-plate modes.
#include "../../Parameters/Parameters.h"
namespace wp
{
struct ResonatorBody
{
    alignas (64) float hz[kBodyModes] {}, dec[kBodyModes] {}, gain[kBodyModes] {}, couple[kBodyModes] {};
    static constexpr float kPlate[kBodyModes] = { 0, 1, 2.081f, 3.414f, 3.893f, 5.005f, 5.984f, 6.829f, 7.908f, 8.720f, 10.31f, 12.02f };

    void compute (const float* p, float fs)
    {
        const float R = p[P::bodySize] * 0.5f, h = p[P::bodyThick] * 0.001f;
        const float plate = 0.4694f * h / (R * R) * 5270.0f;
        const float fill = 0.15f + 0.6f * p[P::watAmt];                                   // water reduces the air volume, loads the metal
        const float neckR = R * 0.25f, vol = kPi * R * R * (0.75f * R) * (1.0f - fill);
        const float cav = 343.0f / (2 * kPi) * std::sqrt (kPi * neckR * neckR / (vol * (0.1f + 1.7f * neckR)));
        const float load = 1.0f / std::sqrt (1.0f + 0.9f * fill);
        const float t60 = lerp (3.5f, 0.12f, std::sqrt (p[P::bodyDamp]));
        for (int i = 0; i < kBodyModes; ++i)
        {
            hz[i] = i == 0 ? cav : plate * kPlate[i] * load;
            const float k = hz[i] / 1500.0f;
            dec[i] = (1.0f + (0.2f + 4.0f * p[P::bodyHF]) * k) / t60;
            const float colour = std::exp2 ((p[P::bodyCol] * 2 - 1) * 1.6f * ((float) i / (kBodyModes - 1) * 2 - 1));
            gain[i] = (i == 0 ? 1.6f * p[P::bodyCav] : 0.35f + 0.9f * p[P::bodyRes]) * colour * (hz[i] < fs * 0.45f ? 1.0f : 0.0f);
            couple[i] = (i == 0 ? p[P::bodyCav] : 1.0f / (1.0f + 0.15f * (float) i)) * (i & 1 ? 1.0f : -1.0f) * (hz[i] < fs * 0.45f ? 1.0f : 0.0f);
        }
    }
};
}
