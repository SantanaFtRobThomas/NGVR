#pragma once
// displayGeometry (+0x90) is emptied in the UI job while the image-space pass may walk it: storage freed before count zeroed

namespace ngvr::uilists
{
    void Install();
}
