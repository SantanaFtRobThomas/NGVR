#pragma once

namespace ngvr::melee
{
    // each frame, on the game's update thread
    void Update();

    // the game's update thread; no shove for fShoveCooldownSeconds after a let-go, which PLANCK stamps as a shove
    void LetGoOf(RE::Actor* a_actor);

    // the game's melee reach and cone ignore where the hand went; call once the game's data is ready
    void InstallHooks();

    // any thread; sTriggerWeapons' trigger still goes to the game, for the Ripper's rev
    bool TriggerWeaponOut();

    // any thread the game's own say can run on: the update thread, as a shove, take or bump
    void PainGrunt(RE::Actor* a_actor, const char* a_why);
}
