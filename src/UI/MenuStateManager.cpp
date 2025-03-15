#include "MenuStateManager.h"

void MenuStateManager::scrollEffectList(int direction)
{
    using MM = MenuMode;
    if (currentMode == MM::InputFxList && !inputEffects.empty())
    {
        currentEffectIndex = (currentEffectIndex + direction + (int)inputEffects.size())
                             % (int)inputEffects.size();
    }
    else if (currentMode == MM::TrackFxList && !trackEffects.empty())
    {
        currentEffectIndex = (currentEffectIndex + direction + (int)trackEffects.size())
                             % (int)trackEffects.size();
    }
}

void MenuStateManager::scrollEffectParams(int direction)
{
    using MM = MenuMode;
    if ((currentMode == MM::InputFxEdit || currentMode == MM::InputFxParamValue)
         && !getCurrentEffectName().isEmpty())
    {
        int paramCount = (int)inputEffectParams[getCurrentEffectName()].params.size();
        if (paramCount > 0)
            currentParamIndex = (currentParamIndex + direction + paramCount) % paramCount;
    }
    else if ((currentMode == MM::TrackFxEdit || currentMode == MM::TrackFxParamValue)
             && !getCurrentEffectName().isEmpty())
    {
        int paramCount = (int)trackEffectParams[getCurrentEffectName()].params.size();
        if (paramCount > 0)
            currentParamIndex = (currentParamIndex + direction + paramCount) % paramCount;
    }
}