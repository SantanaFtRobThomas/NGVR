# Comments from src/PixelTrace.h

Every comment taken out of `src/PixelTrace.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

PixelTrace.h - [Debug] sPixelTrace: follows one pixel through one eye of one frame and logs every draw that changes its colour or depth.
It stalls on the GPU for each draw of that frame, so it's only for finding what paints what.

**Line 10**, after `void Install(ID3D11Device* a_device, ID3D11DeviceContext* a_context);`: reads the setting; nothing happens unless it's set

**Line 12**, after `void EyeEnd(int a_eye);`: the eye's world render is done

**Line 13**, after `void ImagespaceEnd(int a_eye);`: its image-space pass is done
