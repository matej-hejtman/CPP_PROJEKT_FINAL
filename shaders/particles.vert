#version 430 core

layout(std430, binding = 0) readonly buffer PositionTypes {
    vec4 positionTypes[];
};

layout(std430, binding = 4) readonly buffer SpeciesStyle {
    vec4 speciesStyle[];
};

uniform mat4 uViewProjection;
uniform float uParticleSize;
uniform float uViewportHeight;
uniform uint uSpeciesCount;
uniform uint uRenderStride;

out vec4 vColor;

void main() {
    vec4 positionType = positionTypes[gl_VertexID * int(uRenderStride)];
    uint type = min(uint(positionType.w + 0.5), 15u);
    vec4 clip = uViewProjection * vec4(positionType.xyz, 1.0);
    gl_Position = clip;

    float distanceScale = uViewportHeight / max(clip.w, 1.0);
    // scale podle distance od kamery
    gl_PointSize = clamp(uParticleSize * distanceScale * 0.08, 1.0, 32.0);
    vColor = speciesStyle[type];
}
