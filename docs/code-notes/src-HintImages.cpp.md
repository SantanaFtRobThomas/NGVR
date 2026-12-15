# Comments from src/HintImages.cpp

Every comment taken out of `src/HintImages.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 14**, before `constexpr std::uintptr_t kAddImage = 0x1c9b9c0;`:

BSScaleformImageLoader's add (Fallout4.exe 0x141c9b9c0, reached from the menus' BSScaleformExternalTexture setters
0x141b1de60, 0x141b1def0, 0x141b1df40 through BSScaleformManager +0x28): the image's name is its NiTexture's (+0x10, through
0x141b1df90), CRC'd into the loader's map; the picture is the NiTexture's renderer texture's (+0x38) shader view, whose
resource and size it reads (0x141820b40, 0x14181c3a0) and hands to Scaleform's texture manager. Its prologue, to know it.

**Line 21**, before `struct External`:

BSScaleformExternalTexture's layout (CommonLibF4's), the NiTexture a plain pointer: these are never given back, so its count
never falls to 0 and its vtable is never called for the delete.

**Line 31**, before `struct alignas(8) FakeNiTexture`:

The parts of an NiTexture the loader reads: its count (+8), name (+0x10), renderer texture (+0x38); 0x48 in all.

**Line 101**, before `auto* renderer = new RE::BSGraphics::Texture{};`:

Kept for the session: the renderer's texture (srView +0, texture +8; CommonLibF4's BSGraphics::Texture, 0x40), the
NiTexture naming it, and the external texture handed over.
