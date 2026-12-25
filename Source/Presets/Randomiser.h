#pragma once
#include "../Parameters/Parameters.h"
namespace wp
{
constexpr const char* kCatNames[] = { "", "Rod Configuration", "Material", "Excitation", "Water Motion", "Inharmonic Spectrum", "Resonance Interaction", "Experimental", "Modulation", "Effects" };
// cats: bit (1 << (int) Cat). locks: one flag per parameter. Values are changed in place.
void randomise (float* values, uint32_t cats, float amount, const bool* locks, uint32_t seed);
// Renders a short phrase offline and sets the trim so that the patch is audible and safe. Returns false if it is silent.
bool autoLevel (float* values);
// Randomise + autoLevel, retrying with new seeds until the result is a playable sound.
void randomiseMusically (float* values, uint32_t cats, float amount, const bool* locks, uint32_t seed);
void randomisePattern (float* values, uint32_t seed);
}
