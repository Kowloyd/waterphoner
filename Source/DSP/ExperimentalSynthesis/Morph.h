#pragma once
// Spectral morphing: a continuous path through five resonator states, blended over the current patch.
#include "../../Parameters/Parameters.h"
namespace wp
{
constexpr int kMorphParams[] = { P::bowLvl, P::bowPos, P::inharm, P::specDens, P::specClus, P::specDisp, P::specDet, P::specStr, P::rodPart, P::rodDamp, P::netCpl, P::watTurb, P::watDrift, P::specNoise, P::specNL, P::bodyMix, P::specRot, P::rubLvl };
constexpr float kMorphScenes[5][std::size (kMorphParams)] = {
    { 0.8f, 0.85f, 1.00f, 0.70f, 0.0f, 0.10f, 0.10f, 0.0f, 0.50f, 0.35f, 0.30f, 0.2f, 0.35f, 0.10f, 0.15f, 0.50f, 0.0f, 0.0f },   // authentic
    { 1.0f, 0.62f, 1.05f, 0.45f, 0.0f, 0.05f, 0.05f, 0.0f, 0.68f, 0.15f, 0.20f, 0.1f, 0.25f, 0.20f, 0.30f, 0.25f, 0.0f, 0.1f },   // bowed metallic
    { 0.7f, 0.50f, 1.50f, 0.85f, 0.0f, 0.55f, 0.55f, 0.3f, 0.60f, 0.20f, 0.45f, 0.3f, 0.45f, 0.10f, 0.40f, 0.40f, 0.2f, 0.2f },   // inharmonic
    { 0.5f, 0.35f, 1.20f, 1.00f, 0.6f, 0.35f, 0.40f, 0.0f, 0.75f, 0.05f, 0.70f, 0.7f, 0.70f, 0.35f, 0.20f, 0.15f, 0.5f, 0.5f },   // clouds
    { 0.4f, 0.25f, 1.80f, 0.90f, 0.3f, 0.90f, 0.80f, 0.7f, 0.85f, 0.10f, 0.90f, 1.0f, 0.90f, 0.60f, 0.80f, 0.55f, 0.8f, 0.8f } };  // abstract
inline void applyMorph (float* p)
{
    const float amt = p[P::morphAmt]; if (amt <= 0.0005f) return;
    const float x = p[P::morph] * 4; const int i = std::min (3, (int) x); const float f = x - (float) i;
    const bool bow = p[P::bowLvl] > 0.02f || p[P::rubLvl] > 0.02f;
    for (size_t k = 0; k < std::size (kMorphParams); ++k)
    {
        const int id = kMorphParams[k];
        if ((id == P::bowLvl || id == P::rubLvl) && ! bow) continue;       // never add a bow to a purely struck patch
        p[id] = lerp (p[id], lerp (kMorphScenes[i][k], kMorphScenes[i + 1][k], f), amt);
    }
}
}
