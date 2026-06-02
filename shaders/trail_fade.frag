#version 430 core

in vec2 uv;
uniform float uDecay;
out vec4 fragColor;

void main() {
    // jenom ztmavi to co uz je ve framebufferu
    fragColor = vec4(0.0, 0.0, 0.0, 1.0 - uDecay);
}
