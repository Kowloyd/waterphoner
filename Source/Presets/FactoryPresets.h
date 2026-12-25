#pragma once
#include "../Parameters/Parameters.h"
#include <map>
namespace wp
{
struct FactoryPreset { std::string name, category, tags, settings, errors; };
struct PresetText    { std::string name, category, tags; };
const std::vector<FactoryPreset>& factoryPresets();
void applyPreset (const FactoryPreset&, float* values);                     // defaults + settings + level trim
std::string serialise (const float* values, const std::string& name, const std::string& category, const std::string& tags);
bool deserialise (const std::string& text, float* values, PresetText& info);  // unknown ids ignored, missing ids default
}
