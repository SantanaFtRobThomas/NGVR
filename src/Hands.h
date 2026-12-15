#pragma once
#include "Headset.h"
#include "HandLogic.h"
#include "MirrorLogic.h"
#include "WristLogic.h"

#include <memory>
#include <vector>

namespace RE { class Setting; class TESForm; }
namespace ngvr::stab { struct Pin; }

namespace ngvr::hands
{
    // before the game's first frame
    void InstallHooks();

    // after the game's forms have loaded
    void OnGameData();

    // call before changing a game setting in memory, so Fallout4Prefs.ini keeps its current value; any thread
    void KeepOutOfPrefs(RE::Setting* a_setting);

    std::string FormKey(const RE::TESForm* a_form);
    // at plugin load, as the game can write its prefs before GameDataReady
    void InstallPrefsGuard();

    bool Adjusting();
    // any thread
    std::uint32_t ShotsFired();
    void AskToAdjust();

    // axes as the game's: x right, y up, z back; any thread
    bool WorldHead(Xform& a_out);

    // any thread
    bool WorldHand(int a_side, Xform& a_out);

    // in the hand bone's frame and units; any thread
    bool FingerTipInHand(int a_side, math::Vec3& a_out);
    // frame, units and threads as FingerTipInHand
    bool KnuckleInHand(int a_side, math::Vec3& a_out);

    // callers from the camera update run before the headset places the camera, so this puts hands where they're drawn
    math::Vec3 ViewShift();
    // from the camera's update; zero with [Physics] bHandsAtView on, as ViewShift already has it
    math::Vec3 DrawnShift();

    // in the room's centimetres along the headset's right, up and forward; any thread
    bool GameMoveFromHead(const math::Vec3& a_move, FromHead& a_out);

    // unit a_along; any thread
    bool WorldPointing(int a_side, math::Vec3& a_from, math::Vec3& a_along);

    // on the frame WorldWeapon gives, in units
    struct WeaponLine
    {
        math::Vec3    a, b;
        std::uint32_t serial = 0;
        bool          any = false;
        std::shared_ptr<const std::vector<std::vector<math::Vec3>>> parts;
    };

    // any thread
    bool WorldWeapon(Xform& a_out, WeaponLine& a_line);

    // unit direction, in the world; any thread
    bool WorldMuzzle(math::Vec3& a_from, math::Vec3& a_along);

    // on the weapon node's own frame; any thread
    bool HeldBox(math::Vec3& a_lo, math::Vec3& a_hi);

    // for logs; any thread
    bool DrawnWeaponAt(math::Vec3& a_out);

    // call just before each eye draws, as the eye's render copies the lights' place
    void NoteBeamsAtEye(int a_eye);

    bool GunOut();

    bool PickPoint(math::Vec3& a_world);
    std::uint32_t PickRef();

    // tracking space in metres, from the last frame's eyes
    bool TrackFromWorld(const math::Vec3& a_world, math::Vec3& a_track);
    // tracking metres in, game world units out
    bool WorldFromTrack(const math::Vec3& a_track, const math::Vec3& a_trackDir, math::Vec3& a_world, math::Vec3& a_worldDir);

    bool SwungOut();

    bool FistsOut();

    bool BipodOwnsClick();
    void BipodClicked();

    // from the game's thread at the blow; BladeStuck from any thread
    void StickBlade(const stab::Pin& a_pin, RE::NiAVObject* a_node);
    bool BladeStuck();
    float BladeDepthShare();

    bool LeftGripOnGun();
    // 0 left, 1 right, -1 the head's; any thread
    int PickHand();
    // any thread
    bool PickFound();
    // an ObjectRefHandle's value; any thread
    bool OtherHandsRef(std::uint32_t& a_handle);
    // side 0 left, 1 right, -1 the head's; any thread
    bool GameHandsRef(std::uint32_t& a_handle, int& a_side);

    // any thread
    bool Carried();
    // any thread
    bool InRetakeZone();
    // any thread
    bool GunGripTaken();

    // degrees, up negative; [Reload] bWorkLever's stroke
    bool WristOnTwoHands(float& a_downDegrees);
    // game units, away negative; [Reload] bWorkPump's stroke
    bool PalmBackOnTwoHands(float& a_backUnits);

    // in the hand bone's frame, from the ready pose's right hand, the left mirrored; any thread
    Xform GunInHand(int a_side);

    // in the hand bone's axes, from where bHeldInGrip puts it; any thread
    Xform MagazineHold();

    // any thread
    math::Mat3 ControllerAxesInHand(int a_side);

    // any thread
    Xform RoundHold();

    // any thread
    bool AdjustingMagazine();
    // in the off hand bone's axes, as MagazineHold gives them
    void SetMagazineHoldFrom(const Xform& a_hold);
    bool LearningByHand();
    bool LearnGunHidden();

    // any thread
    bool SavedBreech(const std::string& a_key, std::string& a_text, bool* a_fromPatch = nullptr);
    // the name's case aside; any thread
    bool SavedWeaponValue(const std::string& a_key, std::string_view a_name, std::string& a_value);

    // only where the game keeps models still, as their points are read
    mirror::Plane MirrorPlaneOf(RE::NiAVObject* a_root, const RE::NiAVObject* a_top, int& a_meshes);

    // render thread, as the adjust mode saves
    void SaveBreech(const std::string& a_key, const std::string& a_name, const std::string& a_text);

    // once a frame, on a frame just read, before anything else reads it
    void SteadyHands(Frame& a_frame);

    // call before the eyes are rendered
    void Update(const Frame& a_frame);

    // first-person space; render thread
    struct Targets
    {
        bool valid = false;
        math::Vec3 head;
        math::Vec3 gazeForward, gazeUp;   // the head's axes in the game's
        float heading = 0;
        bool tracked[2]{ false, false };
        Xform hand[2];
        arm::wrist::Limit wrist[2];
    };
    const Targets& LastTargets();

    // call after Update on the same thread, once the body's arms are posed
    void LayArmsOnBody(const bool a_has[2], const math::Vec3 a_shoulder[2], const math::Vec3 a_elbow[2], const float a_forearm[2]);

    bool FirstPersonHead(float a_out[3]);
    const char* UpdateExit();
    void HoldTrace(float& a_live, float& a_used);
}
