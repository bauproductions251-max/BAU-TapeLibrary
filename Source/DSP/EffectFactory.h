#pragma once

#include "EffectTypes.h"
#include "DelayEngine.h"
#include "ChorusEngine.h"
#include "FlangerEngine.h"
#include "TapeWowEngine.h"
#include "SaturationEngine.h"
#include "RadioFilterEngine.h"
#include "PhaserEngine.h"
#include "EQEngine.h"
#include "ReverbEngine.h"
#include <memory>

// Creates the engine for a given type (nullptr for EffectType::None).
// Each DSP task adds its case here.
inline std::unique_ptr<Effect> makeEffect (EffectType type)
{
    switch (type)
    {
        case EffectType::Delay:   return std::make_unique<DelayEngine>();
        case EffectType::Chorus:  return std::make_unique<ChorusEngine>();
        case EffectType::Flanger: return std::make_unique<FlangerEngine>();
        case EffectType::TapeWow: return std::make_unique<TapeWowEngine>();
        case EffectType::Saturation:  return std::make_unique<SaturationEngine>();
        case EffectType::RadioFilter: return std::make_unique<RadioFilterEngine>();
        case EffectType::Phaser:      return std::make_unique<PhaserEngine>();
        case EffectType::EQ:          return std::make_unique<EQEngine>();
        case EffectType::Reverb:      return std::make_unique<ReverbEngine>();
        case EffectType::None:    break;
    }
    return nullptr;
}
