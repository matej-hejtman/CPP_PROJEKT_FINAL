#version 430 core

out vec2 uv;

void main() {
    // fullscreen triangle, ne jen pulka obrazovky
    // predtim tu byl trojuhelnik (-1,-1),(-1,1),(1,-1) a delal diagonalni bordel
    vec2 pos;
    if (gl_VertexID == 0) {
        pos = vec2(-1.0, -1.0);
    } else if (gl_VertexID == 1) {
        pos = vec2(3.0, -1.0);
    } else {
        pos = vec2(-1.0, 3.0);
    }
    uv = pos * 0.5 + 0.5;
    gl_Position = vec4(pos, 0.0, 1.0);
}
