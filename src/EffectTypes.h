#pragma once

// Define the effect type enum in the global namespace for simplicity
enum class VLEffectType
{
    Reverb,
    Delay,
    PitchShift,
    Filter,
    Distortion,
    Chorus,
    Count // Keep this at the end to automatically track enum size
};
