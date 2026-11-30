#pragma once

#include <cstdint>

// How the fragment shader treats an object.
enum class ObjectShading : uint32_t
{
	LIT = 0,	// sun, sky, lamps and shadows
	UNLIT = 1,	// its own colour, e.g. a glowing sign
	SKY = 2,	// the sky gradient and sun disc, for a dome around the camera
	// Lit, but only where its texture is: the texture's alpha cuts it out (dithered, so a part-covered
	// texel shows as a speckle), e.g. paint on a wall.
	CUTOUT = 3,
	// Light scattered in the air, e.g. a lamp's beam: its tint's colour, glowing, see-through by the tint's alpha
	// times its vertex colour's red (1 where it's thickest, 0 where it's gone), and fading out where its surface
	// is seen edge-on and close to the camera, so it has no hard edges. Drawn with the transparent objects.
	BEAM = 4,
	// Lit like LIT, but with no sun highlight: a rough surface that never shines, e.g. asphalt.
	MATTE = 5
};
