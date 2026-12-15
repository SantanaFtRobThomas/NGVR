#pragma once
#include "MathLogic.h"
#include "WorkshopLogic.h"

#include <string>
#include <string_view>

namespace ngvr::workshop
{
    // call once, at plugin load
    void InstallPatches();
    void OnGameData();
    // each frame on the game's update thread
    void Update();
    // set from the game's WorkshopModeEvent; any thread
    bool InMode();
    // [Workshop] fBuildTimescale is undone around saves and loads so the save keeps the game's own timescale; any thread
    void OnSaving(bool a_before);
    void OnLoadStarting();
    // as of the last Update; any thread
    bool StickRotates();
    // safe from any thread
    bool StickBrowses();
    void SetBrowseGripHeld(bool a_held);
    // as of the last Update; any thread
    bool GripMoveStick();
    // as of the last Update; any thread
    bool Holding();
    bool HoldingWire();
    bool PointedTakesWire();
    // unlike Holding: the game sets its placement item also while a placed thing is only pointed at (NoEditItem)
    bool Taken();
    // as of the last Update; any thread
    std::string HeldName();
    // as of the last Update; any thread
    bool Pointing();
    // safe from any thread
    bool TwoModes();
    // safe from any thread
    TwoMode CurrentTwoMode();
    ModeTap TapTwoMode();
    // safe from any thread
    bool HidesSpawnPieces();
    // stick right turns as the right trigger does, -1 to 1; stick up is further off
    void SetStick(float a_turn, float a_push);
    bool TurnsByStep();
    // the game's move mode starts with Accept held past a quarter of a second; any thread
    bool Adjusting();
    // stick values already past the dead zone; a_up is LB held (bOffGripRaises)
    void SetMoveStick(float a_x, float a_y, bool a_up);
    // as of the last Update; any thread
    bool Nudging();
    // step, turnstep and frame apply at once, the rest at the next Update; any thread
    std::string Nudge(std::string_view a_name);
    // pressed as A by Input.cpp (TakePlace) so the game puts it down its own way; dropped after 3 s
    void AskPlace();
    bool TakePlace();
    // in the game's world; any thread
    bool NudgeAxes(math::Vec3& a_origin, math::Vec3 a_axes[3]);
    // the line as the game was handed it, in the game's world; any thread
    bool PointerBeam(math::Vec3& a_from, math::Vec3& a_to);
    // in game units; any thread
    float PointerReach();
}
