#pragma once
#include "../Core/Common.h"
#include <string>
#include <vector>
namespace wp
{
enum class Kind { F, L, I, B, C };
enum class Cat  { None, Rod, Mat, Exc, Wat, Spc, Net, Xpr, Mod, Fx, Count };
enum class Group { Rod, RodEdit, Body, Bow, Strike, Rub, Pluck, Water, Spectrum, Network, Morph, Feedback, Instability, Grain,
                   Voice, Env, Perf, Master, Arp, ArpCustom, Seq, SeqStep, ModEnv, Lfo, LfoShape, Matrix,
                   FxMain, FxDrive, FxTone, FxMod, FxDelay, FxSpace, FxFreeze, FxStereo };

enum P : int
{
#define F(id,...) id,
#define L(id,...) id,
#define I(id,...) id,
#define B(id,...) id,
#define C(id,...) id,
#include "ParameterList.h"
#undef F
#undef L
#undef I
#undef B
#undef C
    kNumFixed
};
constexpr int kNumVoiceParams = P::grMix;

// Parameter arrays appended after the fixed list ------------------------------------------------
constexpr int kNumLfos = 4, kNumSlots = 12, kSteps = 16, kLfoShape = 8;
enum RodField  { rfLen, rfThk, rfDmp, rfLvl, rfPan, kRodFields };
enum LfoField  { lfWave, lfSync, lfRate, lfDiv, lfPhase, lfDepth, lfFade, lfDelay, lfRetrig, lfStereo, kLfoFields };
enum SlotField { sfSrc, sfDst, sfAmt, kSlotFields };
enum StepField { stOn, stVel, stGate, stAcc, stProb, stPitch, stRatchet, stBow, stStrike, stWater, stInharm, stDens, stMorph, stInst, kStepFields };

constexpr int kRodBase   = kNumFixed;
constexpr int kLfoBase   = kRodBase + kMaxRods * kRodFields;
constexpr int kShapeBase = kLfoBase + kNumLfos * kLfoFields;
constexpr int kSlotBase  = kShapeBase + kNumLfos * kLfoShape;
constexpr int kArpBase   = kSlotBase + kNumSlots * kSlotFields;
constexpr int kStepBase  = kArpBase + 8;
constexpr int kNumParams = kStepBase + kSteps * kStepFields;

constexpr int rodP (int rod, int f)   { return kRodBase + rod * kRodFields + f; }
constexpr int lfoP (int l, int f)     { return kLfoBase + l * kLfoFields + f; }
constexpr int shapeP (int l, int i)   { return kShapeBase + l * kLfoShape + i; }
constexpr int slotP (int s, int f)    { return kSlotBase + s * kSlotFields + f; }
constexpr int stepP (int s, int f)    { return kStepBase + s * kStepFields + f; }

enum ModSrc { msOff, msLfo1, msLfo2, msLfo3, msLfo4, msModEnv, msAmpEnv, msVel, msKey, msWheel, msPress, msSlide, msBend, msNoteRnd, msRandGen, kNumModSrc };

struct ModDest { const char* name; int param; };
const std::vector<ModDest>& modDests();        // index 0 = Off

struct ParamDef
{
    std::string id, name; Group group; Kind kind; float min, max, def; Cat cat; std::vector<std::string> choices;
    float toNorm (float v) const
    {
        v = clampv (v, min, max);
        return kind == Kind::L ? std::log (v / min) / std::log (max / min) : (v - min) / (max - min);
    }
    float fromNorm (float n) const
    {
        n = clamp01 (n);
        if (kind == Kind::L) return min * std::pow (max / min, n);
        const float v = min + n * (max - min);
        return (kind == Kind::F) ? v : std::round (v);
    }
    bool discrete() const { return kind == Kind::I || kind == Kind::B || kind == Kind::C; }
};
const std::vector<ParamDef>& paramDefs();
int  findParam (const std::string& id);        // -1 when unknown
void fillDefaults (float* values);

constexpr float kDivBeats[] = { 4, 2, 4.0f/3, 1, 2.0f/3, 0.5f, 1.0f/3, 0.25f, 1.0f/6, 0.125f };
}
