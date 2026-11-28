// Melee.h - a swing that lands where it touches, not where the game's animation says.
#pragma once

namespace ngvr::melee
{
    // Each frame, on the game's update thread.
    void Update();

    // [Melee] bShove: a hand has let go of a_actor, so it isn't shoved for fShoveCooldownSeconds (PLANCK stamps the let-go as a shove).
    // The game's update thread, as Update.
    void LetGoOf(RE::Actor* a_actor);

    // Stops the game's own melee hit, whose reach and cone have nothing to do with where your hand went. Call when the game's data is ready.
    void InstallHooks();

    // What's the swing's speed made of the damage, for the hit being made. Scaled while Update is landing one.
    float DamageScaleNow();

    // [Melee] sTriggerWeapons: the drawn melee weapon's trigger still goes to the game (the Ripper's rev). Any thread.
    bool TriggerWeaponOut();

    // [Melee] bPainGrunts: a_actor says its race's Hit topic (sPainTopics), once each fPainGruntCooldownSeconds; a_why for the log. Any
    // thread the game's own say can run on: the update thread, as a shove, a take or a bump.
    void PainGrunt(RE::Actor* a_actor, const char* a_why);
}
