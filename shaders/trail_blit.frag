#version 430 core

in vec2 uv;
uniform sampler2D uScreenTex;
out vec4 fragColor;

void main() {
    // trail render - nakombinuj nova a stara
    fragColor = texture(uScreenTex, uv);
}
