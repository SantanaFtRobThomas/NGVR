In the folder ../fo4-vr-plus, I'm working on adding many quality of life features to Fallout 4 VR. 

However, this is not great for a number of reasons:
1. The F4VR executable is based off an old build, there have been many performance, stability etc updates since 2018, so it would be nice to take advantage of those.
2. To get a good experience requires a ridiculously complex stack of mods that provide various features, which can get confusing and difficult to install.
3. Many popular mods require a VR build, or don't even work well with VR builds.

So, I propose going the other way round: an all-in-one F4SE mod that turns the _base game_ into a VR game, bringing across features from the Vr game and all its mods into a single, efficient, easy-to-install, and configurable mod.

Investigate the feasibility of this, with the following must-have features:

1. Performant VR rendering (of course)
2. Full motion controls support.
3. Guns that:
    a. Can be manually reloaded
    b. Collide with world objects
    c. Support two hand grip
4. Softbody physics HIGGS-style, with melee combat which actually collides with enemies.
5. Support for UI mods such as FallUI
6. Projected and wrist-mounted Pip-Boy
7. HUD on the hands
8. A fully-configurable FRIK(-style) body
9. Support for seated play naturally (as in FRIK)

There are more features to come, but this is a good starting point for a feasibility investigation. If you deem it _is_ feasible, then start by creating a PLAN.md.

In the `gam` drive, there exists a Fallout 4 fresh install. You will need to install F4SE to start, and take it from there.

The aforementioned folder has a DEVELOPING.md which may be a good place to start: I'd guess you'd need to Ghidra Fallout4.exe, and take a look at the mods that already exist in the VR stack for ideas where to start.

Be aware of copyright, and licences when doing so. I want to release this as a public, open source project.

Given we're starting ground-up, possibly even use Rust or some other modern language, but that's up to you.
