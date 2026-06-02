#version 430 core

in vec2 uv;
uniform sampler2D uImage;
uniform sampler2D uBloom;
uniform float uStrength;
uniform float uChromaticAberration;
uniform float uVignetteStrength;
uniform float uVignetteRadius;
out vec4 fragColor;

vec3 sampleScene(vec2 uv) {
    // chromatic aberration - rozdelim do RGB kanalu
    vec2 dir = uv - vec2(0.5);
    float dist = length(dir);
    vec2 offset = vec2(0.0);
    if (dist > 0.000001 && uChromaticAberration > 0.0) {
        offset = (dir / dist) * (uChromaticAberration * 0.0015 * dist);
    }

    float red = texture(uImage, uv + offset).r;
    float green = texture(uImage, uv).g;
    float blue = texture(uImage, uv - offset).b;
    return vec3(red, green, blue);
}

vec3 applyVignette(vec3 color, vec2 uv) {
    // stmavim na okrajich
    float dist = length(uv - vec2(0.5));
    float vignette = smoothstep(uVignetteRadius, uVignetteRadius - 0.45, dist);
    return color * mix(1.0, vignette, uVignetteStrength);
}

void main()
{
    vec3 base = sampleScene(uv);
    vec3 bloom = texture(uBloom, uv).rgb;
    vec3 color = applyVignette(base + bloom * uStrength, uv);
    fragColor = vec4(color, 1.0);
}
