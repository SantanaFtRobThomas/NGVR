# NGVR wishlist

Parked and planned work, numbered so logs and commits can refer to it. The must-haves are in `PLAN.md`; this is
what comes after or alongside them.

1. **DLSS / DLAA (and FSR for AMD) per eye.** Where the GPU is the limit, upscale each eye from a lower render
   resolution; where it isn't, DLAA replaces the game's TAA, which has one history and smears between the eyes.
   Route: NVIDIA Streamline as FO4 Community Shaders (GPL-3.0, same game version) and CSAH-VR (GPL-3.0, per-eye on
   FO4VR) do it; the Streamline SDK is MIT and its runtime DLLs are redistributable with the mod. Needs motion
   vectors (render target 32, `kGBufferMotionVectors`) and depth per eye, and the jitter fed to the camera. Measure
   first: `tools/testrun.sh` with the fake headset at `iEyeWidth=2624 iEyeHeight=2860` in a downtown cell gives the
   pure render cost per frame (no compositor wait).
