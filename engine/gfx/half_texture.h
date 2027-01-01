// The smaller versions of a texture, as the original makes them.
#pragma once
#include "gfx/image.h"

namespace rr {

// Every 2 x 2 texels as their mean, in the colours of the texture if it has a palette: as the original makes its half
// textures. The half one has none.
Image halved(const Image& image);

}  // namespace rr
