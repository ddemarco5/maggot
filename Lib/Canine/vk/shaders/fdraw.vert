// fdraw.vert - Shapes, for fdraw_vk.cpp.
#version 460

// The same as in fdraw.frag
layout( push_constant ) uniform Constants_t {
	mat4 ToPicture;				// From model space. Depth is from 0 to 1, and y points up
	float fDepthBias;
	uint nAlphaReference;
	uint nTexture;
	uint nSampler;
	float fMipBias;
} Constants;

layout( location = 0 ) in vec3 Position;
layout( location = 1 ) in vec4 Color;
layout( location = 2 ) in vec2 ST;

layout( location = 0 ) out vec4 PixelColor;
layout( location = 1 ) out vec2 PixelST;

// Shapes that are drawn twice get the same depth twice.
invariant gl_Position;

void main() {
	gl_Position = Constants.ToPicture * vec4( Position, 1.0 );
	gl_Position.z += Constants.fDepthBias * gl_Position.w;
	gl_PointSize = 1.0;
	PixelColor = Color;
	PixelST = ST;
}
